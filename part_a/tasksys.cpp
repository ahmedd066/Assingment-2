#include "tasksys.h"

#ifdef TRACE_BUSY
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
static inline long long now_ns() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
#define BUSY_BEGIN long long _busy_t0 = now_ns();
#define BUSY_END(id) busy_ns_[id] += now_ns() - _busy_t0;
#else
#define BUSY_BEGIN
#define BUSY_END(id)
#endif

#ifdef TRACE_BUSY
// The test driver never destroys the task system, so also report at exit.
static std::vector<TaskSystemParallelThreadPoolSleeping*>& busy_registry() {
    static std::vector<TaskSystemParallelThreadPoolSleeping*> r;
    return r;
}
static void report_all_busy_at_exit() {
    for (auto* p : busy_registry()) p->reportBusy();
}
#endif

IRunnable::~IRunnable() {}

ITaskSystem::ITaskSystem(int num_threads) {}
ITaskSystem::~ITaskSystem() {}

/*
 * ================================================================
 * Serial task system implementation
 * ================================================================
 */

const char* TaskSystemSerial::name() {
    return "Serial";
}

TaskSystemSerial::TaskSystemSerial(int num_threads): ITaskSystem(num_threads) {
}

TaskSystemSerial::~TaskSystemSerial() {}

void TaskSystemSerial::run(IRunnable* runnable, int num_total_tasks) {
    for (int i = 0; i < num_total_tasks; i++) {
        runnable->runTask(i, num_total_tasks);
    }
}

TaskID TaskSystemSerial::runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                          const std::vector<TaskID>& deps) {
    // You do not need to implement this method.
    return 0;
}

void TaskSystemSerial::sync() {
    // You do not need to implement this method.
    return;
}

/*
 * ================================================================
 * Parallel + Always Spawn
 *
 * Every run() spawns num_threads-1 threads and the calling thread acts as
 * the last worker, so at most num_threads threads are ever used. Tasks are
 * claimed dynamically via an atomic counter, so uneven task costs balance
 * themselves. join() establishes the happens-before edge that makes every
 * task's effects visible to the caller when run() returns.
 * ================================================================
 */

const char* TaskSystemParallelSpawn::name() {
    return "Parallel + Always Spawn";
}

TaskSystemParallelSpawn::TaskSystemParallelSpawn(int num_threads): ITaskSystem(num_threads) {
    num_threads_ = num_threads < 1 ? 1 : num_threads;
}

TaskSystemParallelSpawn::~TaskSystemParallelSpawn() {}

void TaskSystemParallelSpawn::run(IRunnable* runnable, int num_total_tasks) {
    if (num_total_tasks <= 0) return;

    std::atomic<int> next(0);
    auto worker = [&]() {
        for (;;) {
            int i = next.fetch_add(1, std::memory_order_relaxed);
            if (i >= num_total_tasks) break;
            runnable->runTask(i, num_total_tasks);
        }
    };

    // No point in more threads than tasks.
    int nthreads = num_threads_ < num_total_tasks ? num_threads_ : num_total_tasks;
    std::vector<std::thread> threads;
    threads.reserve(nthreads - 1);
    for (int t = 0; t < nthreads - 1; t++) {
        threads.emplace_back(worker);
    }
    worker();  // calling thread participates
    for (auto& th : threads) th.join();
}

TaskID TaskSystemParallelSpawn::runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                                 const std::vector<TaskID>& deps) {
    // You do not need to implement this method.
    return 0;
}

void TaskSystemParallelSpawn::sync() {
    // You do not need to implement this method.
    return;
}

/*
 * ================================================================
 * Parallel Thread Pool Spinning
 *
 * num_threads-1 persistent workers plus the calling thread. All shared
 * state lives under one mutex; idle workers spin (lock, check, unlock).
 * Task completion is counted in num_done_, so run() returns only when
 * every task has FINISHED (not merely been claimed). Because next_task_,
 * runnable_ and num_total_ are read together under the lock, a worker can
 * never pair a stale runnable with a new launch's task index.
 * ================================================================
 */

const char* TaskSystemParallelThreadPoolSpinning::name() {
    return "Parallel + Thread Pool + Spin";
}

TaskSystemParallelThreadPoolSpinning::TaskSystemParallelThreadPoolSpinning(int num_threads): ITaskSystem(num_threads) {
    runnable_ = nullptr;
    num_total_ = 0;
    next_task_ = 0;
    num_done_ = 0;
    stop_ = false;
    int nworkers = (num_threads < 1 ? 1 : num_threads) - 1;
    for (int t = 0; t < nworkers; t++) {
        workers_.emplace_back(&TaskSystemParallelThreadPoolSpinning::workerLoop, this);
    }
}

TaskSystemParallelThreadPoolSpinning::~TaskSystemParallelThreadPoolSpinning() {
    stop_.store(true, std::memory_order_release);
    for (auto& th : workers_) th.join();
}

bool TaskSystemParallelThreadPoolSpinning::tryRunOne() {
    // Cheap lock-free pre-check so idle spinners don't fight over the mutex.
    if (next_task_.load(std::memory_order_acquire) >= num_total_.load(std::memory_order_acquire))
        return false;

    IRunnable* r;
    int n, i;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        // Re-check under the lock: the launch may have been claimed or retired.
        if (next_task_.load(std::memory_order_relaxed) >= num_total_.load(std::memory_order_relaxed))
            return false;
        i = next_task_.load(std::memory_order_relaxed);
        next_task_.store(i + 1, std::memory_order_relaxed);
        r = runnable_;
        n = num_total_.load(std::memory_order_relaxed);
    }
    r->runTask(i, n);
    num_done_.fetch_add(1, std::memory_order_acq_rel);
    return true;
}

void TaskSystemParallelThreadPoolSpinning::workerLoop() {
    while (!stop_.load(std::memory_order_acquire)) {
        tryRunOne();
    }
}

void TaskSystemParallelThreadPoolSpinning::run(IRunnable* runnable, int num_total_tasks) {
    if (num_total_tasks <= 0) return;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        runnable_ = runnable;
        num_done_.store(0, std::memory_order_relaxed);
        next_task_.store(0, std::memory_order_relaxed);
        // Publish the launch last: spinners only look at work once total > 0.
        num_total_.store(num_total_tasks, std::memory_order_release);
    }
    // Caller helps, then spins (lock-free) until all tasks have finished.
    while (num_done_.load(std::memory_order_acquire) < num_total_tasks) {
        tryRunOne();
    }
    // Retire the launch so no worker can claim from it afterwards.
    std::lock_guard<std::mutex> lk(mtx_);
    num_total_.store(0, std::memory_order_release);
    next_task_.store(0, std::memory_order_release);
    runnable_ = nullptr;
}

TaskID TaskSystemParallelThreadPoolSpinning::runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                                              const std::vector<TaskID>& deps) {
    // You do not need to implement this method.
    return 0;
}

void TaskSystemParallelThreadPoolSpinning::sync() {
    // You do not need to implement this method.
    return;
}

/*
 * ================================================================
 * Parallel Thread Pool Sleeping
 *
 * num_threads-1 persistent workers sleep on cv_work_; the caller of run()
 * also executes tasks, then sleeps on cv_done_ until stragglers finish. Every wait uses a predicate evaluated under the mutex,
 * so a notification sent between "check" and "wait" cannot be lost: the
 * check and the atomic release-and-block are one step inside wait().
 *
 * The mutex is taken once per launch per worker, NOT once per task. Tasks
 * are claimed lock-free with a CAS on a 64-bit word holding (generation,
 * next index); the generation makes a late worker's claim fail instead of
 * stealing a task from a newer launch. Workers add up the tasks they ran
 * and bump num_done_ once; whoever completes the count locks/unlocks the
 * mutex and then notifies, so the caller cannot miss the wake-up.
 * ================================================================
 */

const char* TaskSystemParallelThreadPoolSleeping::name() {
    return "Parallel + Thread Pool + Sleep";
}

TaskSystemParallelThreadPoolSleeping::TaskSystemParallelThreadPoolSleeping(int num_threads): ITaskSystem(num_threads) {
    runnable_ = nullptr;
    num_total_ = 0;
    gen_ = 0;
    stop_ = false;
    state_.store(0);
    num_done_.store(0);
    // The calling thread of run() also executes tasks, so it is the
    // num_threads-th thread: never more than num_threads threads in total.
    int nworkers = (num_threads < 1 ? 1 : num_threads) - 1;
    num_participants_ = nworkers + 1;   // the caller of run() has id == nworkers
    busy_ns_.assign(num_participants_, 0);
    reported_ = false;
#ifdef TRACE_BUSY
    if (busy_registry().empty()) std::atexit(report_all_busy_at_exit);
    busy_registry().push_back(this);
#endif
    for (int t = 0; t < nworkers; t++) {
        workers_.emplace_back(&TaskSystemParallelThreadPoolSleeping::workerLoop, this, t);
    }
}

TaskSystemParallelThreadPoolSleeping::~TaskSystemParallelThreadPoolSleeping() {
    {
        std::lock_guard<std::mutex> lk(mtx_);
        stop_ = true;
    }
    cv_work_.notify_all();
    for (auto& th : workers_) th.join();
#ifdef TRACE_BUSY
    reportBusy();
    busy_registry().erase(std::remove(busy_registry().begin(), busy_registry().end(), this),
                          busy_registry().end());
#endif
}

void TaskSystemParallelThreadPoolSleeping::reportBusy() {
#ifdef TRACE_BUSY
    if (reported_) return;
    reported_ = true;
    double sum = 0, mx = 0;
    for (long long b : busy_ns_) { sum += (double)b; if ((double)b > mx) mx = (double)b; }
    if (sum <= 0) return;
    double mean = sum / busy_ns_.size();
    fprintf(stderr, "[busy ms per thread]");
    for (long long b : busy_ns_) fprintf(stderr, " %.1f", b / 1e6);
    fprintf(stderr, "  | mean %.1f max %.1f  R = tmax/tmean = %.3f\n", mean / 1e6, mx / 1e6, mx / mean);
#endif
}

void TaskSystemParallelThreadPoolSleeping::workerLoop(int id) {
    unsigned my_gen = 0;
    for (;;) {
        IRunnable* r;
        int n;
        {
            std::unique_lock<std::mutex> lk(mtx_);
            // Check-then-sleep is atomic inside wait(): a launch published
            // before we get here is seen by the predicate, one published
            // after we block wakes us. No wake-up can be lost.
            cv_work_.wait(lk, [&] { return stop_ || gen_ != my_gen; });
            if (stop_) return;
            my_gen = gen_;
            r = runnable_;
            n = num_total_;
        }

        int ran = 0;
#if defined(STATIC_BLOCK)
        // Static contiguous blocks: thread id runs tasks [id*n/P, (id+1)*n/P).
        {
            int lo = (int)((long long)id * n / num_participants_);
            int hi = (int)((long long)(id + 1) * n / num_participants_);
            for (int i = lo; i < hi; i++) {
                BUSY_BEGIN
                r->runTask(i, n);
                BUSY_END(id)
                ran++;
            }
        }
#elif defined(STATIC_ASSIGN)
        // Static interleaved assignment: thread id runs tasks id, id+P, id+2P, ...
        for (int i = id; i < n; i += num_participants_) {
            BUSY_BEGIN
            r->runTask(i, n);
            BUSY_END(id)
            ran++;
        }
#else
        // Claim tasks lock-free until this launch has none left.
        for (;;) {
            unsigned long long s = state_.load(std::memory_order_acquire);
            if ((unsigned)(s >> 32) != my_gen) break;        // a newer launch
            int idx = (int)(s & 0xffffffffULL);
            if (idx >= n) break;                              // nothing left
            if (!state_.compare_exchange_weak(s, s + 1, std::memory_order_acq_rel))
                continue;
            BUSY_BEGIN
            r->runTask(idx, n);
            BUSY_END(id)
            ran++;
        }
#endif

        if (ran > 0) {
            int prev = num_done_.fetch_add(ran, std::memory_order_acq_rel);
            if (prev + ran == n) {
                // Last finisher. Taking the lock before notify guarantees the
                // caller is either not yet checking (will see the new count)
                // or already asleep (will be woken).
                { std::lock_guard<std::mutex> lk(mtx_); }
                cv_done_.notify_one();
            }
        }
    }
}

void TaskSystemParallelThreadPoolSleeping::run(IRunnable* runnable, int num_total_tasks) {
    if (num_total_tasks <= 0) return;
    const int n = num_total_tasks;

    unsigned g;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        runnable_ = runnable;
        num_total_ = n;
        num_done_.store(0, std::memory_order_relaxed);
        g = ++gen_;
        state_.store(((unsigned long long)g << 32), std::memory_order_release);
    }
    cv_work_.notify_all();

    // The caller helps. For tiny launches it may finish everything before
    // any worker has even woken up, avoiding both wake-up latencies.
    int ran = 0;
    const int me = num_participants_ - 1;   // the caller's slot
    (void)me;
#if defined(STATIC_BLOCK)
    {
        int lo = (int)((long long)me * n / num_participants_);
        int hi = (int)((long long)(me + 1) * n / num_participants_);
        for (int i = lo; i < hi; i++) {
            BUSY_BEGIN
            runnable->runTask(i, n);
            BUSY_END(me)
            ran++;
        }
    }
#elif defined(STATIC_ASSIGN)
    for (int i = me; i < n; i += num_participants_) {
        BUSY_BEGIN
        runnable->runTask(i, n);
        BUSY_END(me)
        ran++;
    }
#else
    for (;;) {
        unsigned long long s = state_.load(std::memory_order_acquire);
        if ((unsigned)(s >> 32) != g) break;
        int idx = (int)(s & 0xffffffffULL);
        if (idx >= n) break;
        if (!state_.compare_exchange_weak(s, s + 1, std::memory_order_acq_rel))
            continue;
        BUSY_BEGIN
        runnable->runTask(idx, n);
        BUSY_END(me)
        ran++;
    }
#endif
    if (ran > 0) num_done_.fetch_add(ran, std::memory_order_acq_rel);

    // Everything claimed; wait (asleep) for tasks still running on workers.
    if (num_done_.load(std::memory_order_acquire) == n) return;
    std::unique_lock<std::mutex> lk(mtx_);
    cv_done_.wait(lk, [&] { return num_done_.load(std::memory_order_acquire) == n; });
}

TaskID TaskSystemParallelThreadPoolSleeping::runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                                    const std::vector<TaskID>& deps) {

    //
    // TODO: CS149 students will implement this method in Part B.
    //

    return 0;
}

void TaskSystemParallelThreadPoolSleeping::sync() {

    //
    // TODO: CS149 students will modify the implementation of this method in Part B.
    //

    return;
}
