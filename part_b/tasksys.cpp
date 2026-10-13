#include "tasksys.h"
#include <algorithm>

IRunnable::~IRunnable() {}
ITaskSystem::ITaskSystem(int num_threads) {}
ITaskSystem::~ITaskSystem() {}

TaskSystemSerial::TaskSystemSerial(int num_threads)
    : ITaskSystem(num_threads), next_id_(0) {}
TaskSystemSerial::~TaskSystemSerial() {}
const char* TaskSystemSerial::name() { return "Serial"; }
void TaskSystemSerial::run(IRunnable* runnable, int num_total_tasks) {
    for (int i = 0; i < num_total_tasks; ++i) runnable->runTask(i, num_total_tasks);
}
TaskID TaskSystemSerial::runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                          const std::vector<TaskID>& deps) {
    run(runnable, num_total_tasks);
    return next_id_++;
}
void TaskSystemSerial::sync() {}

TaskSystemParallelSpawn::TaskSystemParallelSpawn(int num_threads)
    : ITaskSystem(num_threads), num_threads_(std::max(1, num_threads)), next_id_(0) {}
TaskSystemParallelSpawn::~TaskSystemParallelSpawn() {}
const char* TaskSystemParallelSpawn::name() { return "Parallel + Always Spawn"; }
void TaskSystemParallelSpawn::run(IRunnable* runnable, int num_total_tasks) {
    if (num_total_tasks <= 0) return;
    const int total_workers = std::min(num_threads_, num_total_tasks);
    std::atomic<int> next_task(0);
    std::vector<std::thread> workers;
    workers.reserve(total_workers);
    for (int i = 1; i < total_workers; ++i) {
        workers.emplace_back([&]() {
            int t;
            while ((t = next_task.fetch_add(1, std::memory_order_relaxed)) < num_total_tasks)
                runnable->runTask(t, num_total_tasks);
        });
    }
    int t;
    while ((t = next_task.fetch_add(1, std::memory_order_relaxed)) < num_total_tasks)
        runnable->runTask(t, num_total_tasks);
    for (std::thread& w : workers) w.join();
}
TaskID TaskSystemParallelSpawn::runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                                 const std::vector<TaskID>& deps) {
    run(runnable, num_total_tasks);
    return next_id_++;
}
void TaskSystemParallelSpawn::sync() {}

TaskSystemParallelThreadPoolSpinning::TaskSystemParallelThreadPoolSpinning(int num_threads)
    : ITaskSystem(num_threads), next_id_(0) {}
TaskSystemParallelThreadPoolSpinning::~TaskSystemParallelThreadPoolSpinning() {}
const char* TaskSystemParallelThreadPoolSpinning::name() { return "Parallel + Thread Pool + Spin"; }
void TaskSystemParallelThreadPoolSpinning::run(IRunnable* runnable, int num_total_tasks) {
    for (int i = 0; i < num_total_tasks; ++i) runnable->runTask(i, num_total_tasks);
}
TaskID TaskSystemParallelThreadPoolSpinning::runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                                              const std::vector<TaskID>& deps) {
    run(runnable, num_total_tasks);
    return next_id_++;
}
void TaskSystemParallelThreadPoolSpinning::sync() {}

TaskSystemParallelThreadPoolSleeping::TaskSystemParallelThreadPoolSleeping(int num_threads)
    : ITaskSystem(num_threads), num_workers_(std::max(1, num_threads) - 1),
      stop_(false), outstanding_(0) {
    workers_.reserve(num_workers_);
    for (int i = 0; i < num_workers_; ++i)
        workers_.emplace_back(&TaskSystemParallelThreadPoolSleeping::workerLoop, this);
}

TaskSystemParallelThreadPoolSleeping::~TaskSystemParallelThreadPoolSleeping() {
    sync();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
    }
    work_cv_.notify_all();
    for (std::thread& w : workers_) w.join();
}

const char* TaskSystemParallelThreadPoolSleeping::name() { return "Parallel + Thread Pool + Sleep"; }

void TaskSystemParallelThreadPoolSleeping::finishLocked(Launch* l, int& pushed_tasks) {
    std::vector<Launch*> stack;
    stack.push_back(l);
    while (!stack.empty()) {
        Launch* c = stack.back();
        stack.pop_back();
        c->done = true;
        --outstanding_;
        for (size_t i = 0; i < c->dependents.size(); ++i) {
            Launch* d = c->dependents[i];
            if (--d->pending_deps == 0) {
                if (d->total_tasks == 0) {
                    stack.push_back(d);
                } else {
                    ready_.push_back(d);
                    pushed_tasks += d->total_tasks;
                }
            }
        }
        std::vector<Launch*>().swap(c->dependents);
    }
}

void TaskSystemParallelThreadPoolSleeping::completeLaunch(Launch* l) {
    int pushed = 0;
    bool all_done;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        finishLocked(l, pushed);
        all_done = (outstanding_ == 0);
    }
    if (pushed > 0) {
        if (pushed == 1) work_cv_.notify_one(); else work_cv_.notify_all();
        done_cv_.notify_all();  
    } else if (all_done) {
        done_cv_.notify_all();
    }
}

void TaskSystemParallelThreadPoolSleeping::removeFromReady(Launch* l) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ready_.empty() && ready_.front() == l) {
        ready_.pop_front();
    } else {
        std::deque<Launch*>::iterator it = std::find(ready_.begin(), ready_.end(), l);
        if (it != ready_.end()) ready_.erase(it);
    }
}

void TaskSystemParallelThreadPoolSleeping::runLaunch(Launch* l) {
    const int total = l->total_tasks;
    for (;;) {
        int id = l->next.fetch_add(1, std::memory_order_relaxed);
        if (id >= total) return;
        if (id == total - 1) removeFromReady(l);
        l->runnable->runTask(id, total);
        if (l->remaining.fetch_sub(1, std::memory_order_acq_rel) == 1)
            completeLaunch(l);
    }
}

void TaskSystemParallelThreadPoolSleeping::workerLoop() {
    for (;;) {
        Launch* l;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            work_cv_.wait(lock, [this]() { return stop_ || !ready_.empty(); });
            if (ready_.empty()) return; 
            l = ready_.front();
        }
        runLaunch(l);
    }
}

TaskID TaskSystemParallelThreadPoolSleeping::runAsyncWithDeps(
        IRunnable* runnable, int num_total_tasks, const std::vector<TaskID>& deps) {
    Launch* launch = new Launch(runnable, std::max(0, num_total_tasks));
    TaskID id;
    int pushed = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        id = static_cast<TaskID>(launches_.size());
        launches_.push_back(std::unique_ptr<Launch>(launch));
        ++outstanding_;

        for (size_t i = 0; i < deps.size(); ++i) {
            TaskID d = deps[i];
            if (d < 0 || d >= id) continue;         
            Launch* parent = launches_[d].get();
            if (parent->done) continue;            
            if (!parent->dependents.empty() && parent->dependents.back() == launch) continue;
            ++launch->pending_deps;
            parent->dependents.push_back(launch);
        }

        if (launch->pending_deps == 0) {
            if (launch->total_tasks == 0) {
                finishLocked(launch, pushed);
            } else {
                ready_.push_back(launch);
                pushed += launch->total_tasks;
            }
        }
    }
    if (pushed > 0) {
        if (pushed == 1) work_cv_.notify_one(); else work_cv_.notify_all();
    }
    return id;
}

void TaskSystemParallelThreadPoolSleeping::run(IRunnable* runnable, int num_total_tasks) {
    runAsyncWithDeps(runnable, num_total_tasks, std::vector<TaskID>());
    sync();
}

void TaskSystemParallelThreadPoolSleeping::sync() {
    for (;;) {
        Launch* l = NULL;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            done_cv_.wait(lock, [this]() { return outstanding_ == 0 || !ready_.empty(); });
            if (outstanding_ == 0) return;
            l = ready_.front();
        }
        runLaunch(l); 
    }
}
