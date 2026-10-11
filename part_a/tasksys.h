#ifndef _TASKSYS_H
#define _TASKSYS_H

#include "itasksys.h"

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>

/*
 * TaskSystemSerial: serial task execution engine.
 */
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

/*
 * TaskSystemParallelSpawn: spawns threads in every run() call and joins
 * them before returning. Tasks are handed out dynamically.
 */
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

/*
 * TaskSystemParallelThreadPoolSpinning: persistent pool of num_threads-1
 * workers that spin waiting for work; the calling thread also works and
 * spins until the launch has completed.
 */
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
        // Try to claim and execute one task. Returns true if a task was run.
        bool tryRunOne();
        void workerLoop();

        std::vector<std::thread> workers_;
        // Writes happen under mtx_. The atomics exist so idle spinners can
        // poll without touching the mutex (cheap read-only polling).
        std::mutex mtx_;
        IRunnable* runnable_;
        std::atomic<int> num_total_;
        std::atomic<int> next_task_;
        std::atomic<int> num_done_;
        std::atomic<bool> stop_;
};

/*
 * TaskSystemParallelThreadPoolSleeping: persistent pool of num_threads-1
 * workers that sleep on a condition variable when idle; the caller of
 * run() helps, then sleeps until the launch has completed.
 */
class TaskSystemParallelThreadPoolSleeping: public ITaskSystem {
    public:
        TaskSystemParallelThreadPoolSleeping(int num_threads);
        ~TaskSystemParallelThreadPoolSleeping();
        const char* name();
        void run(IRunnable* runnable, int num_total_tasks);
        TaskID runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                const std::vector<TaskID>& deps);
        void sync();
        void reportBusy();                  // debug aid: prints per-thread busy time (-DTRACE_BUSY)
    private:
        void workerLoop(int id);
        bool reported_;

        int num_participants_;              // workers + the calling thread
        std::vector<long long> busy_ns_;    // per-thread busy time (only filled with -DTRACE_BUSY)
        std::vector<std::thread> workers_;
        std::mutex mtx_;                    // protects runnable_, num_total_, gen_, stop_
        std::condition_variable cv_work_;   // idle workers sleep here
        std::condition_variable cv_done_;   // run() sleeps here
        IRunnable* runnable_;
        int num_total_;
        unsigned gen_;                      // launch counter, bumped per run()
        bool stop_;
        // High 32 bits: generation, low 32 bits: next unclaimed task index.
        // Claiming is a lock-free CAS that only succeeds for the CURRENT
        // generation, so a late worker can never grab a task from a newer launch.
        std::atomic<unsigned long long> state_;
        std::atomic<int> num_done_;
};

#endif
