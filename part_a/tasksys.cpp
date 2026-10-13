#include "tasksys.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <chrono>
#if defined(__x86_64__) || defined(__i386__)
#include <immintrin.h>
#endif

#ifdef TRACE_BUSY
static inline long long now_ns() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
#define BUSY_BEGIN long long _t0 = now_ns();
#define BUSY_END(id) busy_ns_[id] += now_ns() - _t0;
#else
#define BUSY_BEGIN
#define BUSY_END(id)
#endif

IRunnable::~IRunnable() {}
ITaskSystem::ITaskSystem(int num_threads) {}
ITaskSystem::~ITaskSystem() {}

static const ull_t CLOSED_IDX = 0xffffffffULL;   

static inline void cpu_relax() {
#if defined(__x86_64__) || defined(__i386__)
    _mm_pause();
#elif defined(__aarch64__)
    asm volatile("yield");
#endif
}

static inline void backoff(int& spins) {
    if (++spins < 128) cpu_relax();
    else std::this_thread::yield();
}

static inline int claimLoop(std::atomic<ull_t>& state, unsigned g, IRunnable* r, int n) {
    int ran = 0;
    for (;;) {
        ull_t s = state.load();
        if ((unsigned)(s >> 32) != g) break;
        unsigned idx = (unsigned)(s & 0xffffffffULL);
        if (idx >= (unsigned)n) break;
        if (!state.compare_exchange_weak(s, s + 1)) continue;
        r->runTask((int)idx, n);
        ran++;
    }
    return ran;
}

const char* TaskSystemSerial::name() { return "Serial"; }
TaskSystemSerial::TaskSystemSerial(int num_threads): ITaskSystem(num_threads) {}
TaskSystemSerial::~TaskSystemSerial() {}
void TaskSystemSerial::run(IRunnable* runnable, int num_total_tasks) {
    for (int i = 0; i < num_total_tasks; i++) runnable->runTask(i, num_total_tasks);
}
TaskID TaskSystemSerial::runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                          const std::vector<TaskID>& deps) {
    run(runnable, num_total_tasks);
    return 0;
}
void TaskSystemSerial::sync() {}

const char* TaskSystemParallelSpawn::name() { return "Parallel + Always Spawn"; }
TaskSystemParallelSpawn::TaskSystemParallelSpawn(int num_threads): ITaskSystem(num_threads) {
    num_threads_ = num_threads < 1 ? 1 : num_threads;
}
TaskSystemParallelSpawn::~TaskSystemParallelSpawn() {}

namespace {
struct PaddedCounter {
    char a[64];
    std::atomic<int> v;
    char b[64];
    PaddedCounter() : v(0) {}
};
}

void TaskSystemParallelSpawn::run(IRunnable* runnable, int num_total_tasks) {
    const int n = num_total_tasks;
    if (n <= 0) return;
    int nthreads = std::min(num_threads_, n);
    if (nthreads == 1) {
        for (int i = 0; i < n; i++) runnable->runTask(i, n);
        return;
    }
    PaddedCounter next;
    PaddedCounter* nextp = &next;
    auto worker = [nextp, runnable, n]() {
        for (;;) {
            int i = nextp->v.fetch_add(1, std::memory_order_relaxed);
            if (i >= n) break;
            runnable->runTask(i, n);
        }
    };
    std::vector<std::thread> threads;
    threads.reserve(nthreads - 1);
    for (int t = 0; t < nthreads - 1; t++) threads.emplace_back(worker);
    worker();                                   
    for (auto& th : threads) th.join();         
}
TaskID TaskSystemParallelSpawn::runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                                 const std::vector<TaskID>& deps) {
    run(runnable, num_total_tasks);
    return 0;
}
void TaskSystemParallelSpawn::sync() {}

const char* TaskSystemParallelThreadPoolSpinning::name() { return "Parallel + Thread Pool + Spin"; }

TaskSystemParallelThreadPoolSpinning::TaskSystemParallelThreadPoolSpinning(int num_threads)
    : ITaskSystem(num_threads) {
    num_threads_ = num_threads < 1 ? 1 : num_threads;
    stop_.store(false);
    runnable_.store(nullptr);
    total_.store(0);
    gen_ = 0;
    state_.store(CLOSED_IDX);       
    done_.store(0);
    for (int t = 0; t < num_threads_ - 1; t++)
        workers_.emplace_back(&TaskSystemParallelThreadPoolSpinning::workerLoop, this);
}

TaskSystemParallelThreadPoolSpinning::~TaskSystemParallelThreadPoolSpinning() {
    stop_.store(true);
    for (auto& th : workers_) th.join();
}

void TaskSystemParallelThreadPoolSpinning::workerLoop() {
    unsigned my_gen = 0;
    int spins = 0;
    while (!stop_.load(std::memory_order_relaxed)) {
        ull_t s = state_.load();
        unsigned g = (unsigned)(s >> 32);
        if (g == my_gen || (s & 0xffffffffULL) == CLOSED_IDX) {
            backoff(spins);
            continue;
        }
        spins = 0;
        IRunnable* r = runnable_.load();
        int n = total_.load();
        my_gen = g;
        int ran = claimLoop(state_, g, r, n);
        if (ran > 0) done_.fetch_add(ran);
    }
}

void TaskSystemParallelThreadPoolSpinning::run(IRunnable* runnable, int num_total_tasks) {
    const int n = num_total_tasks;
    if (n <= 0) return;
    if (num_threads_ == 1 || n == 1) {         
        for (int i = 0; i < n; i++) runnable->runTask(i, n);
        return;
    }
    unsigned g = ++gen_;
    done_.store(0);
    runnable_.store(runnable);
    total_.store(n);
    state_.store((ull_t)g << 32);              

    int ran = claimLoop(state_, g, runnable, n);   
    if (ran > 0) done_.fetch_add(ran);

    int spins = 0;
    while (done_.load() < n) backoff(spins);    

    state_.store(((ull_t)g << 32) | CLOSED_IDX);  
}
TaskID TaskSystemParallelThreadPoolSpinning::runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                                              const std::vector<TaskID>& deps) {
    run(runnable, num_total_tasks);
    return 0;
}
void TaskSystemParallelThreadPoolSpinning::sync() {}

const char* TaskSystemParallelThreadPoolSleeping::name() { return "Parallel + Thread Pool + Sleep"; }

TaskSystemParallelThreadPoolSleeping::TaskSystemParallelThreadPoolSleeping(int num_threads)
    : ITaskSystem(num_threads) {
    runnable_ = nullptr;
    num_total_ = 0;
    gen_ = 0;
    stop_ = false;
    state_.store(CLOSED_IDX);
    num_done_.store(0);
    num_workers_ = (num_threads < 1 ? 1 : num_threads) - 1;
    num_participants_ = num_workers_ + 1;       
    busy_ns_.assign(num_participants_, 0);
    reported_ = false;
    for (int t = 0; t < num_workers_; t++)
        workers_.emplace_back(&TaskSystemParallelThreadPoolSleeping::workerLoop, this, t);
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

int TaskSystemParallelThreadPoolSleeping::runShare(int id, IRunnable* r, int n, unsigned g) {
    int ran = 0;
#if defined(STATIC_BLOCK)
    int lo = (int)((long long)id * n / num_participants_);
    int hi = (int)((long long)(id + 1) * n / num_participants_);
    for (int i = lo; i < hi; i++) { BUSY_BEGIN r->runTask(i, n); BUSY_END(id) ran++; }
#elif defined(STATIC_ASSIGN)
    for (int i = id; i < n; i += num_participants_) { BUSY_BEGIN r->runTask(i, n); BUSY_END(id) ran++; }
#else
    for (;;) {
        ull_t s = state_.load();
        if ((unsigned)(s >> 32) != g) break;
        unsigned idx = (unsigned)(s & 0xffffffffULL);
        if (idx >= (unsigned)n) break;
        if (!state_.compare_exchange_weak(s, s + 1)) continue;
        BUSY_BEGIN
        r->runTask((int)idx, n);
        BUSY_END(id)
        ran++;
    }
#endif
    return ran;
}

void TaskSystemParallelThreadPoolSleeping::workerLoop(int id) {
    unsigned my_gen = 0;
    for (;;) {
        IRunnable* r;
        int n;
        {
            std::unique_lock<std::mutex> lk(mtx_);
            cv_work_.wait(lk, [&] { return stop_ || gen_ != my_gen; });
            if (stop_) return;
            my_gen = gen_;
            r = runnable_;
            n = num_total_;
        }
        int ran = runShare(id, r, n, my_gen);
        if (ran > 0) {
            int prev = num_done_.fetch_add(ran);
            if (prev + ran == n) {
                { std::lock_guard<std::mutex> lk(mtx_); }   
                cv_done_.notify_one();
            }
        }
    }
}

void TaskSystemParallelThreadPoolSleeping::run(IRunnable* runnable, int num_total_tasks) {
    const int n = num_total_tasks;
    if (n <= 0) return;
    if (num_workers_ == 0 || n == 1) {          
        for (int i = 0; i < n; i++) runnable->runTask(i, n);
        return;
    }

    unsigned g;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        runnable_ = runnable;
        num_total_ = n;
        num_done_.store(0);
        g = ++gen_;
        state_.store((ull_t)g << 32);
    }
#if defined(STATIC_BLOCK) || defined(STATIC_ASSIGN)
    cv_work_.notify_all();                  
#else
    
    if (n - 1 >= num_workers_) cv_work_.notify_all();
    else for (int i = 0; i < n - 1; i++) cv_work_.notify_one();
#endif

    int ran = runShare(num_workers_, runnable, n, g);   
    if (ran > 0) num_done_.fetch_add(ran);

    if (num_done_.load() == n) return;
    std::unique_lock<std::mutex> lk(mtx_);
    cv_done_.wait(lk, [&] { return num_done_.load() == n; });
}

TaskID TaskSystemParallelThreadPoolSleeping::runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                                              const std::vector<TaskID>& deps) {
    run(runnable, num_total_tasks);  
    return 0;
}
void TaskSystemParallelThreadPoolSleeping::sync() {}
