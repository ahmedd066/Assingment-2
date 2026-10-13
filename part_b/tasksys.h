#ifndef _TASKSYS_H
#define _TASKSYS_H

#include "itasksys.h"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

class TaskSystemSerial : public ITaskSystem {
public:
    TaskSystemSerial(int num_threads);
    ~TaskSystemSerial();
    const char* name();
    void run(IRunnable* runnable, int num_total_tasks);
    TaskID runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                            const std::vector<TaskID>& deps);
    void sync();
private:
    TaskID next_id_;
};

class TaskSystemParallelSpawn : public ITaskSystem {
public:
    TaskSystemParallelSpawn(int num_threads);
    ~TaskSystemParallelSpawn();
    const char* name();
    void run(IRunnable* runnable, int num_total_tasks);
    TaskID runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                            const std::vector<TaskID>& deps);
    void sync();
private:
    int num_threads_;
    TaskID next_id_;
};

class TaskSystemParallelThreadPoolSpinning : public ITaskSystem {
public:
    TaskSystemParallelThreadPoolSpinning(int num_threads);
    ~TaskSystemParallelThreadPoolSpinning();
    const char* name();
    void run(IRunnable* runnable, int num_total_tasks);
    TaskID runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                            const std::vector<TaskID>& deps);
    void sync();
private:
    TaskID next_id_;
};

class TaskSystemParallelThreadPoolSleeping : public ITaskSystem {
public:
    TaskSystemParallelThreadPoolSleeping(int num_threads);
    ~TaskSystemParallelThreadPoolSleeping();
    const char* name();
    void run(IRunnable* runnable, int num_total_tasks);
    TaskID runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                            const std::vector<TaskID>& deps);
    void sync();

private:
    struct Launch {
        IRunnable* runnable;
        int total_tasks;
        char pad0[64];
        std::atomic<int> next;        
        char pad1[64]
        std::atomic<int> remaining;   
        char pad2[64]
        int pending_deps;             
        bool done;                    
        std::vector<Launch*> dependents;  
        Launch(IRunnable* r, int n)
            : runnable(r), total_tasks(n), next(0), remaining(n),
              pending_deps(0), done(false) {}
    };

    void workerLoop();
    void runLaunch(Launch* l);        
    void removeFromReady(Launch* l);
    void completeLaunch(Launch* l);   
    void finishLocked(Launch* l, int& pushed_tasks);

    int num_workers_;
    std::vector<std::thread> workers_;
    std::mutex mutex_;
    std::condition_variable work_cv_;   
    std::condition_variable done_cv_;   
    bool stop_
    int outstanding_;                   
    std::vector<std::unique_ptr<Launch> > launches_;  
    std::deque<Launch*> ready_;       
};

#endif
