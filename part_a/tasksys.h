#ifndef _TASKSYS_H
#define _TASKSYS_H

#include "itasksys.h"

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>

typedef unsigned long long ull_t;

class TaskSystemSerial: public ITaskSystem {
    public:
        TaskSystemSerial(int num_threads);
        ~TaskSystemSerial();
        const char* name();
        void run(IRunnable* runnable, int num_total_tasks);
        TaskID runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                const std::vector<TaskID>& deps);
        void sync();
};

class TaskSystemParallelSpawn: public ITaskSystem {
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
};

class TaskSystemParallelThreadPoolSpinning: public ITaskSystem {
    public:
        TaskSystemParallelThreadPoolSpinning(int num_threads);
        ~TaskSystemParallelThreadPoolSpinning();
        const char* name();
        void run(IRunnable* runnable, int num_total_tasks);
        TaskID runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                const std::vector<TaskID>& deps);
        void sync();
    private:
        void workerLoop();

        int num_threads_;
        std::vector<std::thread> workers_;
        std::atomic<bool> stop_;
        std::atomic<IRunnable*> runnable_;
        std::atomic<int> total_;
        unsigned gen_;                      
        char pad0_[64];
        std::atomic<ull_t> state_;        
        char pad1_[64];
        std::atomic<int> done_;            
        char pad2_[64];
};

class TaskSystemParallelThreadPoolSleeping: public ITaskSystem {
    public:
        TaskSystemParallelThreadPoolSleeping(int num_threads);
        ~TaskSystemParallelThreadPoolSleeping();
        const char* name();
        void run(IRunnable* runnable, int num_total_tasks);
        TaskID runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                const std::vector<TaskID>& deps);
        void sync();
        void reportBusy();
    private:
        void workerLoop(int id);
        int runShare(int id, IRunnable* r, int n, unsigned g);

        int num_workers_;
        int num_participants_;              
        std::vector<std::thread> workers_;
        std::mutex mtx_;                   
        std::condition_variable cv_work_;
        std::condition_variable cv_done_;
        IRunnable* runnable_;
        int num_total_;
        unsigned gen_;
        bool stop_;
        char pad0_[64];
        std::atomic<ull_t> state_;
        char pad1_[64];
        std::atomic<int> num_done_;
        char pad2_[64];
        std::vector<long long> busy_ns_;
        bool reported_;
};

#endif
