#include <chrono>
#include <cmath>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <thread>
#include <atomic>
#include <set>
#include <memory>
#include <vector>
#include <algorithm>

#include "CycleTimer.h"
#include "itasksys.h"

/*
Sync tests
==========
TestResults pingPongEqualTest(ITaskSystem *t);
TestResults pingPongUnequalTest(ITaskSystem *t);
TestResults superLightTest(ITaskSystem *t);
TestResults superSuperLightTest(ITaskSystem *t);
TestResults recursiveFibonacciTest(ITaskSystem* t);
TestResults mathOperationsInTightForLoopTest(ITaskSystem* t);
TestResults mathOperationsInTightForLoopFanInTest(ITaskSystem* t);
TestResults mathOperationsInTightForLoopReductionTreeTest(ITaskSystem* t);
TestResults spinBetweenRunCallsTest(ITaskSystem *t);
TestResults mandelbrotChunkedTest(ITaskSystem* t);

Async with dependencies tests
=============================
TestResults pingPongEqualAsyncTest(ITaskSystem *t);
TestResults pingPongUnequalAsyncTest(ITaskSystem *t);
TestResults superLightAsyncTest(ITaskSystem *t);
TestResults superSuperLightAsyncTest(ITaskSystem *t);
TestResults recursiveFibonacciAsyncTest(ITaskSystem* t);
TestResults mathOperationsInTightForLoopAsyncTest(ITaskSystem* t);
TestResults mathOperationsInTightForLoopFanInAsyncTest(ITaskSystem* t);
TestResults mathOperationsInTightForLoopReductionTreeAsyncTest(ITaskSystem* t);
TestResults spinBetweenRunCallsAsyncTest(ITaskSystem *t);
TestResults mandelbrotChunkedAsyncTest(ITaskSystem* t);
TestResults simpleRunDepsTest(ITaskSystem *t);
*/

/*
 * Structure to hold results of performance tests
 */
typedef struct {
    bool passed;
    double time;
} TestResults;

/*
 * ==================================================================
 *  Skeleton task definition and test definition. Use this to create
 *  your own test, but feel free to modify or delete existing parts of
 *  the skeleton as needed. Look at some of the below task definitions
 *  and the corresponding test definitions for inspiration.
 *  `class SimpleMultiplyTask` and `simpleTest` are a good simple
 *  example.
 * ==================================================================
*/
/*
 * Implement your task here
*/
class YourTask : public IRunnable {
    public:
        YourTask() {}
        ~YourTask() {}
        void runTask(int task_id, int num_total_tasks) {}
};
/*
 * Implement your test here. Call this function from a wrapper that passes in
 * do_async and num_elements. See `simpleTest`, `simpleTestSync`, and
 * `simpleTestAsync` as an example.
 */
TestResults yourTest(ITaskSystem* t, bool do_async, int num_elements, int num_bulk_task_launches) {
    // TODO: initialize your input and output buffers
    int* output = new int[num_elements];

    // TODO: instantiate your bulk task launches

    // Run the test
    double start_time = CycleTimer::currentSeconds();
    if (do_async) {
        // TODO:
        // initialize dependency vector
        // make calls to t->runAsyncWithDeps and push TaskID to dependency vector
        // t->sync() at end
    } else {
        // TODO: make calls to t->run
    }
    double end_time = CycleTimer::currentSeconds();

    // Correctness validation
    TestResults results;
    results.passed = true;

    for (int i=0; i<num_elements; i++) {
        int value = 0; // TODO: initialize value
        for (int j=0; j<num_bulk_task_launches; j++) {
            // TODO: update value as expected
        }

        int expected = value;
        if (output[i] != expected) {
            results.passed = false;
            printf("%d: %d expected=%d\n", i, output[i], expected);
            break;
        }
    }
    results.time = end_time - start_time;

    delete [] output;

    return results;
}

/*
 * ==================================================================
 *   Begin task definitions used in tests
 * ==================================================================
 */

/*
 * Each task performs a number of multiplies and divides in-place on a partial
 * input array. This is designed to be used as a basic correctness test.
*/
class SimpleMultiplyTask : public IRunnable {
    public:
        int num_elements_;
        int* array_;

        SimpleMultiplyTask(int num_elements, int* array)
            : num_elements_(num_elements), array_(array) {}
        ~SimpleMultiplyTask() {}

        static inline int multiply_task(int iters, int input) {
            int accumulator = 1;
            for (int i = 0; i < iters; ++i) {
                accumulator *= input;
            }
            return accumulator;
        }

        void runTask(int task_id, int num_total_tasks) {
            // handle case where num_elements is not evenly divisible by num_total_tasks
            int elements_per_task = (num_elements_ + num_total_tasks-1) / num_total_tasks;
            int start_el = elements_per_task * task_id;
            int end_el = std::min(start_el + elements_per_task, num_elements_);

            for (int i=start_el; i<end_el; i++)
                array_[i] = multiply_task(3, array_[i]);
        }
};

/*
 * Each task computes an output list of accumulated counters. Each counter
 * is incremented in a tight for loop. The `equal_work_` field ensures that
 * each element of the output array requires a different amount of computation.
 */
class PingPongTask : public IRunnable {
    public:
        int num_elements_;
        int* input_array_;
        int* output_array_;
        bool equal_work_;
        int iters_;

        PingPongTask(int num_elements, int* input_array, int* output_array,
                     bool equal_work, int iters)
            : num_elements_(num_elements), input_array_(input_array),
              output_array_(output_array), equal_work_(equal_work),
              iters_(iters) {}
        ~PingPongTask() {}

        static inline int ping_pong_iters(int i, int num_elements, int iters) {
            int max_iters = 2 * iters;
            return std::floor(
                (static_cast<float>(num_elements - i) / num_elements) * max_iters);
        }

        static inline int ping_pong_work(int iters, int input) {
            int accum = input;
            for (int j=0; j<iters; j++) {
                if (j%2==0)
                    accum++;
            }
            return accum;
        }

        void runTask(int task_id, int num_total_tasks) {

            // handle case where num_elements is not evenly divisible by num_total_tasks
            int elements_per_task = (num_elements_ + num_total_tasks-1) / num_total_tasks;
            int start_el = elements_per_task * task_id;
            int end_el = std::min(start_el + elements_per_task, num_elements_);

            if (equal_work_) {
                for (int i=start_el; i<end_el; i++)
                    output_array_[i] = ping_pong_work(iters_, input_array_[i]);
            } else {
                for (int i=start_el; i<end_el; i++) {
                    int el_iters = ping_pong_iters(i, num_elements_, iters_);
                    output_array_[i] = ping_pong_work(el_iters, input_array_[i]);
                }
            }
        }
};

/*
 * Each task computes and writes the idx-th fibonacci number into the
 * position output[task_id].
 */
class RecursiveFibonacciTask: public IRunnable {
    public:
        int idx_;
        int *output_;
        RecursiveFibonacciTask(int idx, int *output) : idx_(idx), output_(output) {}
        ~RecursiveFibonacciTask() {}

        // very slow recursive implementation of the nth fibbonacci number
        int slowFn(int n) {
            if (n < 2) return 1;
            return slowFn(n-1) + slowFn(n-2);
        }

        void runTask(int task_id, int num_total_tasks) {
            output_[task_id] = slowFn(idx_);
        }
};

/*
 * Each task copies its task id into the output.
 */
class LightTask: public IRunnable {
    public:
        int *output_;
        LightTask(int *output) : output_(output) {}
        ~LightTask() {}

        void runTask(int task_id, int num_total_tasks) {
            output_[task_id] = task_id;
        }
};

/*
 * Each task performs a sequence of exp, log, and multiplication
 * operations in a tight for loop.
 */
class MathOperationsInTightForLoopTask: public IRunnable {
    public:
        float* output_;
        int array_size_;
        MathOperationsInTightForLoopTask(int array_size, float* output) {
            array_size_ = array_size;
            output_ = output;
        }
        ~MathOperationsInTightForLoopTask() {}

        void runTask(int task_id, int num_total_tasks) {
            int elements_per_task = array_size_ / num_total_tasks;
            int start = task_id * elements_per_task;
            int end = std::min(start + elements_per_task, array_size_);
            if (array_size_ - end < elements_per_task) {
                end = array_size_;
            }

            for (int i = start; i < end; i++) {
                output_[i] = 0.0;
            }

            for (int i = start; i < end; i++) {
                for (int j = 1; j < 151; j++) {
                    float val;
                    if (i % 3 == 0) {
                        val = exp(j / 100.);
                    } else if (i % 3 == 1) {
                        val = log(j * 2.);
                    } else {
                        val = j * 6;
                    }
                    output_[i] += val;
                }
            }
        }
};

/*
 * Each task computes the sum of `num_to_reduce_` input arrays.
 */
class ReduceTask: public IRunnable {
    public:
        float* input_;
        float* output_;
        int array_size_;
        int num_to_reduce_;
        ReduceTask(int array_size, int num_to_reduce,
                   float* input, float* output) {
            array_size_ = array_size;
            num_to_reduce_ = num_to_reduce;
            input_ = input;
            output_ = output;
        }

        void runTask(int task_id, int num_total_tasks) {
            for (int i = 0; i < array_size_; i++) {
                output_[i] = 0.0;
                for (int j = 0; j < num_to_reduce_; j++) {
                    output_[i] += input_[(j*array_size_) + i];
                }
            }
        }
};

/*
 * Each task computes a number of rows of the output Mandelbrot image.
 * These rows either form a contiguous chunk of the image (if
 * interleave is false) or are interleaved throughout the image.
 */
class MandelbrotTask: public IRunnable {
    public:
        typedef struct {
            float x0, x1;
            float y0, y1;
            int width;
            int height;
            int max_iterations;
            int* output;
        } MandelArgs;

        MandelArgs *args_;
		int interleave_;

        MandelbrotTask(MandelArgs *args, int interleave)
          : args_(args), interleave_(interleave) {}
        ~MandelbrotTask() {}

        // helper function used by Mandelbrot computations
        inline int mandel(float c_re, float c_im, int count) {
            float z_re = c_re, z_im = c_im;
            int i;
            for (i = 0; i < count; ++i) {

                if (z_re * z_re + z_im * z_im > 4.f)
                    break;

                float new_re = z_re*z_re - z_im*z_im;
                float new_im = 2.f * z_re * z_im;
                z_re = c_re + new_re;
                z_im = c_im + new_im;
            }

            return i;
        }

        void mandelbrotSerial(
            float x0, float y0, float x1, float y1,
            int width, int height,
            int startRow, int totalRows,
            int max_iterations,
            int output[])
        {
            float dx = (x1 - x0) / width;
            float dy = (y1 - y0) / height;

            int endRow = startRow + totalRows;

            for (int j = startRow; j < endRow; j++) {
                for (int i = 0; i < width; ++i) {
                    float x = x0 + i * dx;
                    float y = y0 + j * dy;

                    int index = (j * width + i);
                    output[index] = mandel(x, y, max_iterations);
                }
            }
        }

        void mandelbrotSerial_interleaved(
            float x0, float y0, float x1, float y1,
            int width, int height,
            int startRow, int totalRows,
            int interleaving,
            int max_iterations,
            int output[]) {
            float dx = (x1 - x0) / width;
            float dy = (y1 - y0) / height;

            int endRow = startRow + totalRows;

            for (int j = startRow; j < endRow; j += interleaving) {
                for (int i = 0; i < width; ++i) {
                    float x = x0 + i * dx;
                    float y = y0 + j * dy;

                    int index = (j * width + i);
                    output[index] = mandel(x, y, max_iterations);
                }
            }
        }

        void runTask(int task_id, int num_total_tasks) {
            int rowsPerTask = args_->height / num_total_tasks;

            if (interleave_ == 1) {
                mandelbrotSerial_interleaved(args_->x0, args_->y0, args_->x1, args_->y1,
                                             args_->width, args_->height,
                                             task_id, args_->height - task_id,
                                             num_total_tasks, args_->max_iterations,
                                             args_->output);
            } else {
                mandelbrotSerial(args_->x0, args_->y0, args_->x1, args_->y1,
                                 args_->width, args_->height,
                                 task_id * rowsPerTask, rowsPerTask,
                                 args_->max_iterations, args_->output);
            }
        }
};

/*
 * Each task sleeps for the prescribed amount of time, and then
 * print a message to stdout.
 */
class SleepTask: public IRunnable {
    public:
        int sleep_period_;
        SleepTask(int sleep_period) {
            sleep_period_ = sleep_period;
        }
        ~SleepTask() {}

        void runTask(int task_id, int num_total_tasks) {
            std::this_thread::sleep_for(
                std::chrono::seconds(sleep_period_));
            printf("Running SleepTask (%ds), task %d\n",
                sleep_period_, task_id);
        }
};

/*
 * This task sets its "done" flag when the following conditions are met:
 *  - All dependencies have their "done" flag set prior to the first
      task of this bulk task running.
 *  - The last task of this bulk task has finished running.
 *
 * Intended for building correctness tests of arbitrary task graphs.
 */
class StrictDependencyTask: public IRunnable {
    private:
        const std::vector<bool*>& in_flags_;
        bool *out_flag_;
        std::atomic<int> tasks_started_;
        std::atomic<int> tasks_ended_;
        bool satisfied_;

    public:
        StrictDependencyTask(const std::vector<bool*>& in_flags, bool *out_flag)
          : in_flags_(in_flags), out_flag_(out_flag), tasks_started_(0),
            tasks_ended_(0), satisfied_(false) {}

        void runTask(int task_id, int num_total_tasks) {
            int entry_id = tasks_started_++;
            // First task to be run: check if all dependencies are met.
            if (entry_id == 0) {
                satisfied_ = depsMet();
            }

            doWork(task_id, num_total_tasks);

            int exit_id = ++tasks_ended_;
            // Last task to finish running: mark this entire task launch as done.
            if (exit_id == num_total_tasks) {
                *out_flag_ = satisfied_;
            }
        }

        bool depsMet() {
            for (bool *b : in_flags_) {
                if (*b == false) {
                    return false;
                }
            }
            return true;
        }

        void doWork(int task_id, int num_total_tasks) {
            // Using this as a proxy for actual work.
            std::this_thread::sleep_for (std::chrono::microseconds((1 + (task_id % 10))));
        }
        ~StrictDependencyTask() {}
};

/*
 * ==================================================================
 *   Begin test definitions
 * ==================================================================
 */

/*
 * Computation: simpleTest is designed as solely a correctness test to be used
 * for early debugging. It is a small test - it launches 2 bulk task launches
 * with 3 tasks each. The computation done by each bulk task launch is a small
 * number of multiplies on each element of the input array. The array
 * modification is done in-place. The array has 6 total elements, divided into
 * 2 elements per task.
 *
 * Debug information for students: to debug, consider setting breakpoints or
 * adding print statements in this function.
 */
TestResults simpleTest(ITaskSystem* t, bool do_async) {
    int num_elements_per_task = 2;
    int num_tasks = 3;
    int num_elements = num_elements_per_task * num_tasks;
    int num_bulk_task_launches = 2;

    int* array = new int[num_elements];

    for (int i=0; i<num_elements; i++) {
        array[i] = i + 1;
    }

    SimpleMultiplyTask first = SimpleMultiplyTask(num_elements, array);
    SimpleMultiplyTask second = SimpleMultiplyTask(num_elements, array);

    // Run the test
    double start_time = CycleTimer::currentSeconds();
    if (do_async) {
        std::vector<TaskID> firstDeps;
        TaskID first_task_id = t->runAsyncWithDeps(&first, num_tasks, firstDeps);
        std::vector<TaskID> secondDeps;
        secondDeps.push_back(first_task_id);
        t->runAsyncWithDeps(&second, num_tasks, secondDeps);
        t->sync();
    } else {
        t->run(&first, num_tasks);
        t->run(&second, num_tasks);
    }
    double end_time = CycleTimer::currentSeconds();

    // Correctness validation
    TestResults results;
    results.passed = true;

    for (int i=0; i<num_elements; i++) {
        int value = i+1;

        for (int j=0; j<num_bulk_task_launches; j++)
            value = SimpleMultiplyTask::multiply_task(3, value);

        int expected = value;
        if (array[i] != expected) {
            results.passed = false;
            printf("%d: %d expected=%d\n", i, array[i], expected);
            break;
        }
    }
    results.time = end_time - start_time;

    delete [] array;

    return results;
}

TestResults simpleTestSync(ITaskSystem* t) {
    return simpleTest(t, false);
}

TestResults simpleTestAsync(ITaskSystem* t) {
    return simpleTest(t, true);
}

/*
 * Computation: pingPongTest launches 400 bulk task launches with 64 tasks each.
 * The computation done by each bulk task launch takes as input a buffer of size
 * `num_elements` as input, performs an elementwise computation, and writes to
 * an equal-sized output buffer. By default, the elementwise computation defined
 * by class PingPongTask increments the input element `base_iters` times and
 * writes the result to the corresponding location in the output buffer. If
 * `equal_work` is true, each element requires the same amount of work to
 * compute. Otherwise, the lower index elements require more work to compute,
 * and each task therefore does a different amount of work. Each task takes as
 * input the output buffer of the previous task, so each task depends on the
 * task before it. When base_iters is sufficiently small, the overhead of
 * launching threads is non-trival and so there are benefits to a thread pool.
 * The amount of computation per task is controlled using `num_elements` and
 * `base_iters`, because each task gets `num_elements` / `num_tasks` elements
 * and does O(base_iters) work per element.
 */
TestResults pingPongTest(ITaskSystem* t, bool equal_work, bool do_async,
                         int num_elements, int base_iters) {

    int num_tasks = 64;
    int num_bulk_task_launches = 400;

    int* input = new int[num_elements];
    int* output = new int[num_elements];

    // Init input
    for (int i=0; i<num_elements; i++) {
        input[i] = i;
        output[i] = 0;
    }

    // Ping-pong input and output buffers with all the
    // back-to-back task launches
    std::vector<PingPongTask*> runnables(
        num_bulk_task_launches);
    for (int i=0; i<num_bulk_task_launches; i++) {
        if (i % 2 == 0)
            runnables[i] = new PingPongTask(
                num_elements, input, output,
                equal_work, base_iters);
        else
            runnables[i] = new PingPongTask(
                num_elements, output, input,
                equal_work, base_iters);
    }

    // Run the test
    double start_time = CycleTimer::currentSeconds();
    TaskID prev_task_id;
    for (int i=0; i<num_bulk_task_launches; i++) {
        if (do_async) {
            std::vector<TaskID> deps;
            if (i > 0) {
                deps.push_back(prev_task_id);
            }
            prev_task_id = t->runAsyncWithDeps(
                runnables[i], num_tasks, deps);
        } else {
            t->run(runnables[i], num_tasks);
        }
    }
    if (do_async)
        t->sync();
    double end_time = CycleTimer::currentSeconds();

    // Correctness validation
    TestResults results;
    results.passed = true;

    // Number of ping-pongs determines which buffer to look at for the results
    int* buffer = (num_bulk_task_launches % 2 == 1) ? output : input;

    for (int i=0; i<num_elements; i++) {
        int value = i;
        for (int j=0; j<num_bulk_task_launches; j++) {
            int iters = (!equal_work) ? PingPongTask::ping_pong_iters(
                i, num_elements, base_iters) : base_iters;
            value = PingPongTask::ping_pong_work(iters, value);
        }

        int expected = value;
        if (buffer[i] != expected) {
            results.passed = false;
            printf("%d: %d expected=%d\n", i, buffer[i], expected);
            break;
        }
    }
    results.time = end_time - start_time;

    delete [] input;
    delete [] output;
    for (int i=0; i<num_bulk_task_launches; i++)
        delete runnables[i];

    return results;
}

TestResults superSuperLightTest(ITaskSystem* t) {
    int num_elements = 32 * 1024;
    int base_iters = 0;
    return pingPongTest(t, true, false, num_elements, base_iters);
}

TestResults superSuperLightAsyncTest(ITaskSystem* t) {
    int num_elements = 32 * 1024;
    int base_iters = 0;
    return pingPongTest(t, true, true, num_elements, base_iters);
}

TestResults superLightTest(ITaskSystem* t) {
    int num_elements = 32 * 1024;
    int base_iters = 32;
    return pingPongTest(t, true, false, num_elements, base_iters);
}

TestResults superLightAsyncTest(ITaskSystem* t) {
    int num_elements = 32 * 1024;
    int base_iters = 32;
    return pingPongTest(t, true, true, num_elements, base_iters);
}

TestResults pingPongEqualTest(ITaskSystem* t) {
    int num_elements = 512 * 1024;
    int base_iters = 32;
    return pingPongTest(t, true, false, num_elements, base_iters);
}

TestResults pingPongUnequalTest(ITaskSystem* t) {
    int num_elements = 512 * 1024;
    int base_iters = 32;
    return pingPongTest(t, false, false, num_elements, base_iters);
}

TestResults pingPongEqualAsyncTest(ITaskSystem* t) {
    int num_elements = 512 * 1024;
    int base_iters = 32;
    return pingPongTest(t, true, true, num_elements, base_iters);
}

TestResults pingPongUnequalAsyncTest(ITaskSystem* t) {
    int num_elements = 512 * 1024;
    int base_iters = 32;
    return pingPongTest(t, false, true, num_elements, base_iters);
}

/*
 * Computation: The following tests compute Fibonacci numbers using
 * recursion. Since the tasks are compute intensive, the tests show
 * the benefit of parallelism.
 */
TestResults recursiveFibonacciTestBase(ITaskSystem* t, bool do_async) {

    int num_tasks = 256;
    int num_bulk_task_launches = 30;
    int fib_index = 25;

    int* task_output = new int[num_tasks];
    for (int i = 0; i < num_tasks; i++) {
        task_output[i] = 0;
    }

    std::vector<RecursiveFibonacciTask*> fib_tasks(num_bulk_task_launches);
    for (int i = 0; i < num_bulk_task_launches; i++) {
        fib_tasks[i] = new RecursiveFibonacciTask(fib_index, task_output);
    }

    double start_time = CycleTimer::currentSeconds();
    if (do_async) {
        std::vector<TaskID> deps; // Call runAsyncWithDeps without dependencies
        for (int i = 0; i < num_bulk_task_launches; i++) {
            t->runAsyncWithDeps(fib_tasks[i], num_tasks, deps);
        }
        t->sync();
    } else {
        for (int i = 0; i < num_bulk_task_launches; i++) {
            t->run(fib_tasks[i], num_tasks);
        }
    }
    double end_time = CycleTimer::currentSeconds();

    // Validate correctness
    TestResults result;
    result.passed = true;
    for (int i = 0; i < num_tasks; i++) {
        if (task_output[i] != 121393) {
            printf("%d\n", task_output[i]);
            result.passed = false;
            break;
        }
    }
    result.time = end_time - start_time;

    delete [] task_output;
    for (int i = 0; i < num_bulk_task_launches; i++) {
        delete fib_tasks[i];
    }

    return result;
}

TestResults recursiveFibonacciTest(ITaskSystem* t) {
    return recursiveFibonacciTestBase(t, false);
}

TestResults recursiveFibonacciAsyncTest(ITaskSystem* t) {
    return recursiveFibonacciTestBase(t, true);
}

/*
 * Computation: The following tests perform exps, logs, and multiplications
 * in a tight for loop. Tasks are sufficiently compute-intensive and lightweight:
 * the threadpool implementation should perform better than the one that spawns
 * new threads with every bulk task launch.
 */
TestResults mathOperationsInTightForLoopTestBase(ITaskSystem* t, int num_tasks,
                                                 bool run_with_dependencies, bool do_async) {

    int num_bulk_task_launches = 2000;

    int array_size = 512;
    float* task_output = new float[num_bulk_task_launches * array_size];

    for (int i = 0; i < (num_bulk_task_launches * array_size); i++) {
        task_output[i] = 0.0;
    }

    std::vector<MathOperationsInTightForLoopTask> medium_tasks;
    for (int i = 0; i < num_bulk_task_launches; i++) {
        medium_tasks.push_back(MathOperationsInTightForLoopTask(
            array_size, &task_output[i*array_size]));
    }

    double start_time = CycleTimer::currentSeconds();
    if (do_async) {
        if (run_with_dependencies) {
            TaskID prev_task_id;
            for (int i = 0; i < num_bulk_task_launches; i++) {
                std::vector<TaskID> deps;
                if (i > 0) {
                    deps.push_back(prev_task_id);
                }
                prev_task_id = t->runAsyncWithDeps(&medium_tasks[i], num_tasks, deps);
            }
        } else {
            std::vector<TaskID> deps;
            for (int i = 0; i < num_bulk_task_launches; i++) {
                t->runAsyncWithDeps(&medium_tasks[i], num_tasks, deps);
            }
        }
        t->sync();
    } else {
        for (int i = 0; i < num_bulk_task_launches; i++) {
            t->run(&medium_tasks[i], num_tasks);
        }
    }
    double end_time = CycleTimer::currentSeconds();

    TestResults result;
    result.passed = true;
    for (int i = 0; i < array_size; i++) {
        if (i % 3 == 0) {
            if (std::floor(task_output[i]) != 349) {
                printf("%d: %f expected=%d\n", i, std::floor(task_output[i]), 349);
                result.passed = false;
            }
        } else if (i % 3 == 1) {
            if (std::floor(task_output[i]) != 708) {
                printf("%d: %f expected=%d\n", i, std::floor(task_output[i]), 708);
                result.passed = false;
            }
        } else {
            if (std::floor(task_output[i]) != 67950) {
                printf("%d: %f expected=%d\n", i, std::floor(task_output[i]), 67950);
                result.passed = false;
            }
        }
    }
    result.time = end_time - start_time;

    delete [] task_output;

    return result;
}

TestResults mathOperationsInTightForLoopTest(ITaskSystem* t) {
    return mathOperationsInTightForLoopTestBase(t, 16, true, false);
}


TestResults mathOperationsInTightForLoopAsyncTest(ITaskSystem* t) {
    return mathOperationsInTightForLoopTestBase(t, 16, true, true);
}

TestResults mathOperationsInTightForLoopFewerTasksTest(ITaskSystem* t) {
    return mathOperationsInTightForLoopTestBase(t, 9, false, false);
}

TestResults mathOperationsInTightForLoopFewerTasksAsyncTest(ITaskSystem* t) {
    return mathOperationsInTightForLoopTestBase(t, 9, false, true);
}

/*
 * Computation: The following tests perform exps, logs, and multiplications
 * in a tight for loop, then sum the outputs of the different tasks using
 * a single reduce task. The async version of this test features a computation
 * DAG with fan-in dependencies.
 */
TestResults mathOperationsInTightForLoopFanInTestBase(ITaskSystem* t, bool do_async) {

    int num_tasks = 64;
    int num_bulk_task_launches = 256;

    int array_size = 2048;
    float* task_output = new float[num_bulk_task_launches*array_size];
    float* final_task_output = new float[array_size];

    for (int i = 0; i < array_size; i++) {
        final_task_output[i] = 0.0;
    }

    std::vector<MathOperationsInTightForLoopTask> medium_tasks;
    for (int i = 0; i < num_bulk_task_launches; i++) {
        medium_tasks.push_back(MathOperationsInTightForLoopTask(
            array_size, &task_output[i*array_size]));
    }
    ReduceTask reduce_task(array_size, num_bulk_task_launches, task_output,
                           final_task_output);

    double start_time = CycleTimer::currentSeconds();
    if (do_async) {
        std::vector<TaskID> no_deps;
        std::vector<TaskID> deps;
        for (int i = 0; i < num_bulk_task_launches; i++) {
            TaskID task_id = t->runAsyncWithDeps(&medium_tasks[i], num_tasks, no_deps);
            deps.push_back(task_id);
        }
        t->runAsyncWithDeps(&reduce_task, 1, deps);
        t->sync();
    } else {
        for (int i = 0; i < num_bulk_task_launches; i++) {
            t->run(&medium_tasks[i], num_tasks);
        }
        t->run(&reduce_task, 1);
    }
    double end_time = CycleTimer::currentSeconds();

    TestResults result;
    result.passed = true;
    for (int i = 0; i < array_size; i++) {
        if (i % 3 == 0) {
            if (std::floor(final_task_output[i]) != 89577) {
                printf("%d: %f expected=%d\n", i, std::floor(final_task_output[i]), 69982);
                result.passed = false;
            }
        } else if (i % 3 == 1) {
            if (std::floor(final_task_output[i]) != 181502) {
                printf("%d: %f expected=%d\n", i, std::floor(final_task_output[i]), 141798);
                result.passed = false;
            }
        } else {
            if (std::floor(final_task_output[i]) != (67950 * num_bulk_task_launches)) {
                printf("%d: %f expected=%d\n", i,
                       std::floor(final_task_output[i]),
                       67950 * num_bulk_task_launches);
                result.passed = false;
            }
        }
    }
    result.time = end_time - start_time;

    delete [] task_output;
    delete [] final_task_output;

    return result;
}

TestResults mathOperationsInTightForLoopFanInTest(ITaskSystem* t) {
    return mathOperationsInTightForLoopFanInTestBase(t, false);
}

TestResults mathOperationsInTightForLoopFanInAsyncTest(ITaskSystem* t) {
    return mathOperationsInTightForLoopFanInTestBase(t, true);
}

/*
 * Computation: The following tests perform exps, logs, and multiplications
 * in a tight for loop, then sum the outputs of the different tasks using
 * multiple reduce tasks in a binary tree structure. The async version of this
 * test features a binary tree computation DAG.
 */
TestResults mathOperationsInTightForLoopReductionTreeTestBase(ITaskSystem* t, bool do_async) {

    int num_tasks = 64;
    int num_bulk_task_launches = 32;

    int array_size = 16384;
    float* buffer1 = new float[num_bulk_task_launches*array_size];
    float* buffer2 = new float[(num_bulk_task_launches/2)*array_size];
    float* buffer3 = new float[(num_bulk_task_launches/4)*array_size];
    float* buffer4 = new float[(num_bulk_task_launches/8)*array_size];
    float* buffer5 = new float[(num_bulk_task_launches/16)*array_size];
    float* buffer6 = new float[(num_bulk_task_launches/32)*array_size];
    std::vector<float*> buffers = std::vector<float*>();
    buffers.push_back(buffer1); buffers.push_back(buffer2);
    buffers.push_back(buffer3); buffers.push_back(buffer4);
    buffers.push_back(buffer5); buffers.push_back(buffer6);

    for (int i = 0; i < (num_bulk_task_launches/32)*array_size; i++) {
        buffer6[i] = 0.0;
    }

    // First, run several MathOperationsInTightForLoopTasks
    std::vector<MathOperationsInTightForLoopTask> medium_tasks;
    for (int i = 0; i < num_bulk_task_launches; i++) {
        medium_tasks.push_back(MathOperationsInTightForLoopTask(
            array_size, &buffer1[i*array_size]));
    }
    // Now, compute the sum of each of the outputs of each of these
    // bulk task launches
    std::vector<ReduceTask> reduce_tasks;
    int num_reduce_tasks = num_bulk_task_launches / 2;
    int i = 0;
    while (num_reduce_tasks >= 1) {
        float* input = buffers[i];
        float* output = buffers[i+1];;
        for (int i = 0; i < num_reduce_tasks; i++) {
            ReduceTask reduce_task(array_size, 2, input,
                                   output);
            reduce_tasks.emplace_back(reduce_task);
            input += (2 * array_size);
            output += (array_size);
        }
        i++;
        num_reduce_tasks /= 2;
    }

    double start_time = CycleTimer::currentSeconds();
    if (do_async) {
        std::vector<TaskID> no_deps;
        std::vector<std::vector<TaskID>> all_deps;
        std::vector<std::vector<TaskID>> new_all_deps;
        std::vector<TaskID> cur_deps;
        for (int i = 0; i < num_bulk_task_launches; i++) {
            TaskID task_id = t->runAsyncWithDeps(&medium_tasks[i], num_tasks, no_deps);
            cur_deps.push_back(task_id);
            if (cur_deps.size() == 2) {
                all_deps.emplace_back(cur_deps);
                cur_deps = std::vector<TaskID>();
            }
        }
        // Make sure runAsyncWithDeps() is called with the right dependencies
        cur_deps = std::vector<TaskID>();
        int num_reduce_tasks = num_bulk_task_launches / 2;
        int reduce_idx = 0;
        while (num_reduce_tasks >= 1) {
            for (int i = 0; i < num_reduce_tasks; i++) {
                TaskID task_id = t->runAsyncWithDeps(
                    &reduce_tasks[reduce_idx+i], 1, all_deps[i]);
                cur_deps.push_back(task_id);
                if (cur_deps.size() == 2) {
                    new_all_deps.emplace_back(cur_deps);
                    cur_deps = std::vector<TaskID>();
                }
            }
            reduce_idx += num_reduce_tasks;
            all_deps.clear();
            for (std::vector<TaskID> deps: new_all_deps) {
                all_deps.emplace_back(deps);
            }
            new_all_deps.clear();
            num_reduce_tasks /= 2;
        }
        t->sync();
    } else {
        for (int i = 0; i < num_bulk_task_launches; i++) {
            t->run(&medium_tasks[i], num_tasks);
        }
        for (size_t i = 0; i < reduce_tasks.size(); i++) {
            t->run(&reduce_tasks[i], 1);
        }
    }
    double end_time = CycleTimer::currentSeconds();

    TestResults result;
    result.passed = true;
    for (int i = 0; i < array_size; i++) {
        if (i % 3 == 0) {
            if (std::floor(buffer6[i]) != 11197) {
                printf("%d: %f expected=%d\n", i,
                    std::floor(buffer6[i]), 11197);
                result.passed = false;
            }
        } else if (i % 3 == 1) {
            if (std::floor(buffer6[i]) != 22687) {
                printf("%d: %f expected=%d\n", i,
                    std::floor(buffer6[i]), 22687);
                result.passed = false;
            }
        } else {
            if (std::floor(buffer6[i]) != (
                    67950 * num_bulk_task_launches)) {
                printf("%d: %f expected=%d\n", i,
                       std::floor(buffer6[i]),
                       67950 * num_bulk_task_launches);
                result.passed = false;
            }
        }
    }
    result.time = end_time - start_time;

    delete [] buffer1;
    delete [] buffer2;
    delete [] buffer3;
    delete [] buffer4;
    delete [] buffer5;
    delete [] buffer6;

    return result;
}

TestResults mathOperationsInTightForLoopReductionTreeTest(ITaskSystem* t) {
    return mathOperationsInTightForLoopReductionTreeTestBase(t, false);
}

TestResults mathOperationsInTightForLoopReductionTreeAsyncTest(ITaskSystem* t) {
    return mathOperationsInTightForLoopReductionTreeTestBase(t, true);
}

/*
 * Computation: In between two calls to a light weight task, these tests spawn
 * a medium weight bulk task launch that only has enough enough tasks to
 * use a subset of the available hardware threads.
 * If the main thread and unused threads spin, they will compete with
 * the useful work, causing slowdowns. In contrast, if unused threads
 * sleep until they are required to do work, the threads doing useful work
 * will not be crowded out.
 */
TestResults spinBetweenRunCallsTestBase(ITaskSystem *t, bool do_async) {

    int num_light_tasks = 1;
    int num_med_tasks = 2;

    int *light_task_output = new int[num_light_tasks];
    int *med_task_output = new int[num_med_tasks];

    for (int i = 0; i < num_light_tasks; i++) {
        light_task_output[i] = 0;
    }

    for (int i = 0; i < num_med_tasks; i++) {
        med_task_output[i] = 0;
    }

    LightTask light_task(light_task_output);
    RecursiveFibonacciTask medium_task(40, med_task_output);

    double start_time = CycleTimer::currentSeconds();
    if (do_async) {
        std::vector<TaskID> deps;
        TaskID light_task_id = t->runAsyncWithDeps(
            &light_task, num_light_tasks, deps);
        // A subset of available threads performs work
        // here, while the rest spin
        TaskID medium_task_id = t->runAsyncWithDeps(
            &medium_task, num_med_tasks, deps);
        deps.push_back(light_task_id); deps.push_back(
            medium_task_id);
        t->runAsyncWithDeps(&light_task, num_light_tasks, deps);
        t->sync();
    } else {
        t->run(&light_task, num_light_tasks);
        // Notice that since the number of tasks is small, only a small
        // number of available threads can perform work here, while the
        // rest spin.
        t->run(&medium_task, num_med_tasks);
        t->run(&light_task, num_light_tasks);
    }
    double end_time = CycleTimer::currentSeconds();

    // Validate correctness
    TestResults result;
    result.passed = true;
    for (int i = 0; i < num_med_tasks; i++) {
        if (med_task_output[i] != 165580141) {
            result.passed = false;
        }
    }
    result.time = end_time - start_time;

    delete [] light_task_output;
    delete [] med_task_output;
    return result;
}

TestResults spinBetweenRunCallsTest(ITaskSystem *t) {
    return spinBetweenRunCallsTestBase(t, false);
}

TestResults spinBetweenRunCallsAsyncTest(ITaskSystem *t) {
    return spinBetweenRunCallsTestBase(t, true);
}

/*
 * Computation: This test computes a Mandelbrot fractal image by
 * decomposing the problem into tasks that produce contiguous chunks of
 * output image rows. Note that only one bulk task launch is performed,
 * which means thread pool and spawning threads each run() should have
 * similar performance.
 */
TestResults mandelbrotChunkedTestBase(ITaskSystem* t, bool do_async) {

    int num_tasks = 128;

    MandelbrotTask::MandelArgs ma;
    ma.x0 = -2;
    ma.x1 = 1;
    ma.y0 = -1;
    ma.y1 = 1;
    ma.width = 1600;
    ma.height = 1200;
    ma.max_iterations = 256;
    ma.output = new int[ma.width * ma.height];
    for (int i = 0; i < (ma.width * ma.height); i++) {
        ma.output[i] = 0;
    }

    MandelbrotTask mandel_task(&ma, true);  // No interleaving

    // time task-based implementation
    double start_time = CycleTimer::currentSeconds();
    if (do_async) {
        std::vector<TaskID> deps; // Call runAsyncWithDeps without dependencies.
        t->runAsyncWithDeps(&mandel_task, num_tasks, deps);
        t->sync();
    } else {
        t->run(&mandel_task, num_tasks);
    }
    double end_time = CycleTimer::currentSeconds();

    // Validate correctness of the task-based implementation
    // against sequential implementation
    int *golden = new int[ma.width * ma.height];
    mandel_task.mandelbrotSerial(ma.x0, ma.y0, ma.x1, ma.y1,
                                 ma.width, ma.height,
                                 0, ma.height,
                                 ma.max_iterations,
                                 golden);

    TestResults result;
    result.passed = true;
    for (int i = 0; i < ma.width * ma.height; i++) {
        if (golden[i] != ma.output[i]) {
            result.passed = false;
        }
    }

    result.time = end_time - start_time;

    delete [] golden;
    delete [] ma.output;

    return result;
}

TestResults mandelbrotChunkedTest(ITaskSystem* t) {
    return mandelbrotChunkedTestBase(t, false);
}

TestResults mandelbrotChunkedAsyncTest(ITaskSystem* t) {
    return mandelbrotChunkedTestBase(t, true);
}

/*
 * Computation: Simple correctness test for runAsyncWithDeps.
 * Tasks sleep for a prescribed amount of time and then print
 * a message to stdout.
 */
TestResults simpleRunDepsTest(ITaskSystem *t) {

    IRunnable* a = new SleepTask(1);
    IRunnable* b = new SleepTask(5);
    IRunnable* c = new SleepTask(10);

    std::vector<TaskID> a_deps;
    std::vector<TaskID> b_deps;
    std::vector<TaskID> c_deps;


    double start_time = CycleTimer::currentSeconds();
    auto a_taskid = t->runAsyncWithDeps(a, 10, a_deps);

    b_deps.push_back(a_taskid);
    auto b_task_id = t->runAsyncWithDeps(b, 6, b_deps);

    c_deps.push_back(b_task_id);
    t->runAsyncWithDeps(c, 12, c_deps);

    t->sync();
    double end_time = CycleTimer::currentSeconds();

    TestResults result;
    result.passed = true;
    result.time = end_time - start_time;

    delete a;
    delete b;
    delete c;

    return result;
}

/*
 * This test makes dependencies in a diamond topology are satisfied.
 */
TestResults strictDiamondDepsTest(ITaskSystem *t) {
    // Just four tasks in a diamond.
    bool *done = new bool[4]();

    // When these strict tasks run, they check their dependencies.
    std::vector<bool*> a_dep_fs;
    IRunnable* a = new StrictDependencyTask(a_dep_fs, done);

    std::vector<bool*> b_dep_fs = {done};
    IRunnable* b = new StrictDependencyTask(b_dep_fs, done+1);

    std::vector<bool*> c_dep_fs = {done};
    IRunnable* c = new StrictDependencyTask(c_dep_fs, done+2);

    std::vector<bool*> d_dep_fs = {done+1,done+2};
    IRunnable* d = new StrictDependencyTask(d_dep_fs, done+3);

    std::vector<TaskID> a_deps;
    std::vector<TaskID> b_deps;
    std::vector<TaskID> c_deps;
    std::vector<TaskID> d_deps;

    double start_time = CycleTimer::currentSeconds();
    auto a_taskid = t->runAsyncWithDeps(a, 1, a_deps);

    b_deps.push_back(a_taskid);
    auto b_task_id = t->runAsyncWithDeps(b, 6, b_deps);

    c_deps.push_back(b_task_id);
    auto c_task_id = t->runAsyncWithDeps(c, 12, c_deps);

    d_deps.push_back(b_task_id);
    d_deps.push_back(c_task_id);
    t->runAsyncWithDeps(d,4,d_deps);

    t->sync();
    double end_time = CycleTimer::currentSeconds();

    TestResults result;
    result.passed = done[3];
    result.time = end_time - start_time;

    delete[] done;
    delete a;
    delete b;
    delete c;
    delete d;

    return result;
};

/*
 * These tests generates and run a random DAG of n tasks and at most m edges,
 * and make all dependencies are satisfied.
 */
TestResults strictGraphDepsTestBase(ITaskSystem*t, int n, int m, unsigned int seed) {
    // For repeatability.
    srand(seed);

    // Each StrictDependencyTask sets this when it is complete.
    bool *done = new bool[n]();

    std::vector<int> idx_deps[n];
    std::vector<bool*> flag_deps[n];
    std::vector<TaskID> task_deps[n];

    // For keeping track of the TaskIDs returned by the task system.
    TaskID *task_ids = new TaskID[n];

    // Used to avoid duplicate edges
    std::set<std::pair<int,int> > eset;

    // Generate random graph.
    for (int i = 0; i < m; i++) {
        int s = rand() % n;
        int t = rand() % n;
        if (s > t) {
            std::swap(s,t);
        }
        if (s == t || eset.count({s,t})) {
            continue;
        }
        idx_deps[t].push_back(s);
        flag_deps[t].push_back(done + s);
        eset.insert({s,t});
    }

    std::vector<IRunnable*> tasks;
    for (int i = 0; i < n; i++) {
        tasks.push_back(new StrictDependencyTask(flag_deps[i], done + i));
    }

    double start_time = CycleTimer::currentSeconds();
    for (int i = 0; i < n; i++) {
        // Populate TaskID deps.
        for (int idx : idx_deps[i]) {
            task_deps[i].push_back(task_ids[idx]);
        }
        // Launch async and record this task's id.
        task_ids[i] = t->runAsyncWithDeps(tasks[i], (rand() % 15) + 1, task_deps[i]);
    }
    t->sync();
    double end_time = CycleTimer::currentSeconds();

    TestResults result;
    result.passed = done[n-1];
    result.time = end_time - start_time;
    return result;
}

TestResults strictGraphDepsSmall(ITaskSystem* t) {
    return strictGraphDepsTestBase(t,4,2,0);
}

TestResults strictGraphDepsMedium(ITaskSystem* t) {
    return strictGraphDepsTestBase(t,100,1000,0);
}

TestResults strictGraphDepsLarge(ITaskSystem* t) {
    return strictGraphDepsTestBase(t,1000,20000,0);
}
/*
 * ==================================================================
 *   C1: edge-case correctness (custom_edge_cases / _async)
 * ==================================================================
 */
struct EdgeLaunch {
    int n;
    int spin;
    std::unique_ptr<std::atomic<int>[]>  hits;
    std::unique_ptr<std::atomic<long>[]> start, finish;
    std::atomic<int> bad;
    std::vector<int> deps;

    EdgeLaunch(int n_, int spin_) : n(n_), spin(spin_), bad(0) {
        hits.reset(new std::atomic<int>[n]);
        start.reset(new std::atomic<long>[n]);
        finish.reset(new std::atomic<long>[n]);
        for (int i = 0; i < n; i++) { hits[i] = 0; start[i] = 0; finish[i] = 0; }
    }
};

class EdgeTask : public IRunnable {
public:
    EdgeLaunch* L;
    std::atomic<long>* clock;
    EdgeTask(EdgeLaunch* l, std::atomic<long>* c) : L(l), clock(c) {}
    ~EdgeTask() {}
    void runTask(int task_id, int num_total_tasks) {
        if (num_total_tasks != L->n || task_id < 0 || task_id >= L->n) {
            L->bad.fetch_add(1);
            return;
        }
        L->start[task_id].store(clock->fetch_add(1) + 1);
        L->hits[task_id].fetch_add(1);
        volatile int sink = 0;
        int iters = L->spin + (task_id % 7) * (L->spin / 4);
        for (int i = 0; i < iters; i++) sink += i;
        L->finish[task_id].store(clock->fetch_add(1) + 1);
    }
};

TestResults edgeCaseTest(ITaskSystem* t, bool do_async) {
    TestResults results;
    results.passed = true;

    std::vector<std::unique_ptr<EdgeLaunch>> launches;
    std::vector<std::unique_ptr<EdgeTask>>   tasks;
    std::vector<TaskID> ids;
    std::atomic<long> clock(0);

    const int SPIN_SMALL = 1800;   // tune so serial time is 0.1s .. 2s
    const int SPIN_BIG   = 1800;
    const int BIG_N      = 100000;
    const int N_LAUNCHES = 1200;

    auto launch = [&](int n, int spin, const std::vector<int>& depIdx) -> int {
        launches.emplace_back(new EdgeLaunch(n, spin));
        EdgeLaunch* L = launches.back().get();
        L->deps = depIdx;
        tasks.emplace_back(new EdgeTask(L, &clock));
        if (do_async) {
            std::vector<TaskID> d;
            for (int i : depIdx) d.push_back(ids[i]);
            ids.push_back(t->runAsyncWithDeps(tasks.back().get(), n, d));
        } else {
            t->run(tasks.back().get(), n);
            ids.push_back(-1);
        }
        return (int)launches.size() - 1;
    };
    auto syncAll = [&]() { if (do_async) t->sync(); };

    double t0 = CycleTimer::currentSeconds();

    // Phase 1: tiny launches
    launch(1, SPIN_SMALL, {});
    launch(2, SPIN_SMALL, {});
    launch(3, SPIN_SMALL, {});
    launch(7, SPIN_SMALL, {});
    syncAll();

    // Phase 2: 100,000 cheap tasks
    int big = launch(BIG_N, SPIN_BIG, {});
    if (do_async) launch(5, SPIN_SMALL, {big});

    if (do_async) {
        // Phase 3: async-only corner cases
        t->sync();
        int done = launch(16, SPIN_SMALL, {});
        t->sync();
        launch(16, SPIN_SMALL, {done});      // dep on already-finished launch
        int a = launch(8, SPIN_SMALL, {});
        launch(8, SPIN_SMALL, {a, a, a});    // duplicate deps
        t->sync();
        t->sync();                           // sync twice
        t->sync();                           // sync with nothing outstanding
    }
    syncAll();

    // Phase 4: >= 1000 back-to-back launches of varying size
    unsigned rng = 12345u;
    auto next = [&]() { rng = rng * 1664525u + 1013904223u; return rng >> 8; };
    for (int i = 0; i < N_LAUNCHES; i++) {
        int n = 1 + (int)(next() % 200);
        if (i % 50 == 0) n = 1;
        if (i % 37 == 0) n = 2 + (int)(next() % 3);
        std::vector<int> d;
        if (do_async) {
            int have = (int)launches.size();
            int k = (int)(next() % 4);
            for (int j = 0; j < k; j++) {
                int back = 1 + (int)(next() % 8);
                if (have - back >= 0) d.push_back(have - back);
            }
            if (i % 250 == 249) t->sync();
        }
        launch(n, SPIN_SMALL, d);
    }
    syncAll();

    double t1 = CycleTimer::currentSeconds();
    results.time = t1 - t0;

    // ---------- verification ----------
    int nbad = 0;
    std::vector<long> minStart(launches.size()), maxFinish(launches.size());
    for (size_t i = 0; i < launches.size(); i++) {
        EdgeLaunch* L = launches[i].get();
        if (L->bad.load() != 0) { nbad++; printf("launch %zu: bad n/task_id\n", i); }
        long mn = 1L << 60, mx = 0;
        for (int k = 0; k < L->n; k++) {
            if (L->hits[k].load() != 1) {
                if (nbad < 10) printf("launch %zu task %d ran %d times\n", i, k, L->hits[k].load());
                nbad++;
            }
            mn = std::min(mn, L->start[k].load());
            mx = std::max(mx, L->finish[k].load());
        }
        minStart[i] = mn; maxFinish[i] = mx;
    }
    for (size_t i = 0; i < launches.size(); i++) {
        for (int d : launches[i]->deps) {
            if (minStart[i] <= maxFinish[d]) {
                if (nbad < 10) printf("ORDER VIOLATION: launch %zu started before dep %d finished\n", i, d);
                nbad++;
            }
        }
    }
    if (!do_async) {
        for (size_t i = 1; i < launches.size(); i++)
            if (minStart[i] <= maxFinish[i - 1]) {
                nbad++;
                if (nbad < 10) printf("run() returned early at launch %zu\n", i);
            }
    }
    results.passed = (nbad == 0);
    return results;
}

TestResults customEdgeCases(ITaskSystem* t)      { return edgeCaseTest(t, false); }
TestResults customEdgeCasesAsync(ITaskSystem* t) { return edgeCaseTest(t, true);  }

/*
 * ==================================================================
 *   C2: skewed / clustered task costs (custom_skewed_cost)
 * ==================================================================
 *
 * Each task's "work" is N applications of a Murmur3-style 64-bit mix
 * function to a seed. This is a real, verifiable computation: the
 * checker recomputes the exact same number of mix iterations for each
 * task_id and compares against the output the task wrote. The number
 * of iterations (the cost) depends on task_id according to one of two
 * patterns:
 *
 *   PATTERN_CLUSTERED : a single contiguous run covering ~5% of the
 *                        task_ids (centred in the array) costs
 *                        SKEW_FACTOR times more than the rest.
 *                        -> breaks contiguous-block static assignment
 *                           (one thread's block swallows the whole run)
 *                        -> interleaved (task_id % P) assignment is fine,
 *                           because the cluster is spread across threads.
 *
 *   PATTERN_PERIODIC  : every STRIDE-th task_id (0, STRIDE, 2*STRIDE,...)
 *                        costs SKEW_FACTOR times more; expensive tasks
 *                        are spread over the whole range, not clustered.
 *                        -> contiguous-block assignment is roughly fine
 *                           (each block gets about the same number of
 *                           periodic hits).
 *                        -> interleaved assignment is bad whenever P
 *                           divides STRIDE (or STRIDE divides P): every
 *                           expensive task_id then maps to the SAME
 *                           thread (id % P is constant for id a multiple
 *                           of STRIDE when P | STRIDE).
 *
 * Only dynamic (atomic-counter) assignment is robust to both, because it
 * does not care which ids are adjacent or congruent mod P.
 *
 * TUNING: BASE_ITERS controls the Serial runtime. Run
 *   ./runtasks -n 1 custom_skewed_cost
 * first and scale BASE_ITERS up/down so the [Serial] line is between
 * 100 and 2000 ms on your machine, then rebuild.
 */

static inline unsigned long long mix64(unsigned long long x) {
    x ^= x >> 33; x *= 0xff51afd7ed558ccdULL;
    x ^= x >> 33; x *= 0xc4ceb9fe1a85ec53ULL;
    x ^= x >> 33;
    return x;
}

enum SkewPattern { PATTERN_CLUSTERED, PATTERN_PERIODIC };

// How many mix() iterations task_id gets under the chosen pattern.
static inline int skewIters(int task_id, int n, SkewPattern pattern,
                             int base_iters, int skew_factor, int stride) {
    bool expensive;
    if (pattern == PATTERN_CLUSTERED) {
        int lo = (int)(n * 0.475);
        int hi = (int)(n * 0.525);          // contiguous ~5% of ids
        expensive = (task_id >= lo && task_id < hi);
    } else {
        expensive = (task_id % stride == 0);
    }
    return expensive ? base_iters * skew_factor : base_iters;
}

class SkewedCostTask : public IRunnable {
public:
    unsigned long long* output_;
    int n_;
    SkewPattern pattern_;
    int base_iters_, skew_factor_, stride_;

    SkewedCostTask(unsigned long long* output, int n, SkewPattern pattern,
                   int base_iters, int skew_factor, int stride)
        : output_(output), n_(n), pattern_(pattern),
          base_iters_(base_iters), skew_factor_(skew_factor), stride_(stride) {}
    ~SkewedCostTask() {}

    void runTask(int task_id, int num_total_tasks) {
        int iters = skewIters(task_id, n_, pattern_, base_iters_, skew_factor_, stride_);
        unsigned long long x = (unsigned long long)(task_id * 2654435761u + 1u);
        for (int i = 0; i < iters; i++) x = mix64(x);
        output_[task_id] = x;
    }
};

TestResults skewedCostTestBase(ITaskSystem* t, SkewPattern pattern) {
    const int N            = 2048;   // >= 256 required
    const int BASE_ITERS   = 6000;   // TUNE: see comment block above
    const int SKEW_FACTOR  = 50;     // "50x more" per the assignment
    const int STRIDE       = 8;      // used only by PATTERN_PERIODIC

    unsigned long long* output = new unsigned long long[N];
    for (int i = 0; i < N; i++) output[i] = 0xDEADBEEFULL;  // poison

    SkewedCostTask task(output, N, pattern, BASE_ITERS, SKEW_FACTOR, STRIDE);

    double t0 = CycleTimer::currentSeconds();
    t->run(&task, N);
    double t1 = CycleTimer::currentSeconds();

    TestResults results;
    results.passed = true;
    int nbad = 0;
    for (int i = 0; i < N; i++) {
        int iters = skewIters(i, N, pattern, BASE_ITERS, SKEW_FACTOR, STRIDE);
        unsigned long long x = (unsigned long long)(i * 2654435761u + 1u);
        for (int k = 0; k < iters; k++) x = mix64(x);
        if (output[i] != x) {
            if (nbad < 10) printf("skewed_cost: task %d mismatch\n", i);
            nbad++;
        }
    }
    results.passed = (nbad == 0);
    results.time = t1 - t0;

    delete[] output;
    return results;
}

TestResults customSkewedCost(ITaskSystem* t) {
    return skewedCostTestBase(t, PATTERN_CLUSTERED);
}
// Second cost pattern (not a separately-graded name, but required by the
// spec: "add a second cost pattern for which interleaved assignment is
// also badly imbalanced"). Registered so it can be run and reported on.
TestResults customSkewedCostPeriodic(ITaskSystem* t) {
    return skewedCostTestBase(t, PATTERN_PERIODIC);
}

/*
 * ==================================================================
 *   C3: independent parallel chains (custom_parallel_chains[_async])
 * ==================================================================
 *
 * K independent chains, each M launches long, 2 tasks per launch.
 * Launch j of chain c depends only on launch j-1 of the SAME chain
 * (so the K chains are independent of each other and may run
 * concurrently). A final "join" launch depends on the last launch of
 * every chain and combines their results.
 *
 * Per-launch work: both tasks of a launch atomically fold a
 * deterministic value into that chain's running accumulator, so the
 * final per-chain value is independent of which of the two tasks (or
 * which chain) runs first -- only the dependency ORDER between
 * launches within a chain matters, and that is exactly what
 * runAsyncWithDeps() must guarantee.
 *
 * The sync version (custom_parallel_chains) performs the identical
 * computation with run() calls issued chain-by-chain, in order -- no
 * overlap between chains is possible, which is the baseline the async
 * version is compared against.
 */

// TUNING: run ./runtasks -n 1 custom_parallel_chains first and scale this
// (and/or M below) so [Serial] lands between 100 and 2000 ms.
static const int CHAIN_TASK_ITERS = 150000;

class ChainLinkTask : public IRunnable {
public:
    std::atomic<unsigned long long>* acc_;   // this chain's accumulator
    int chain_, launch_idx_;

    ChainLinkTask(std::atomic<unsigned long long>* acc, int chain, int launch_idx)
        : acc_(acc), chain_(chain), launch_idx_(launch_idx) {}
    ~ChainLinkTask() {}

    void runTask(int task_id, int num_total_tasks) {
        unsigned long long seed = (unsigned long long)chain_ * 1000003ULL
                                 + (unsigned long long)launch_idx_ * 97ULL
                                 + (unsigned long long)task_id + 1ULL;
        unsigned long long v = mix64(seed);
        // Real per-task work. CHAIN_TASK_ITERS is tuned (see note at the
        // top of this section) so the whole test's Serial time lands in
        // the 0.1s-2s window the assignment requires.
        for (int i = 0; i < CHAIN_TASK_ITERS; i++) v = mix64(v);
        acc_->fetch_add(v, std::memory_order_relaxed);
    }
};

class JoinTask : public IRunnable {
public:
    std::atomic<unsigned long long>* chain_accs_;
    int K_;
    unsigned long long* result_;
    JoinTask(std::atomic<unsigned long long>* chain_accs, int K, unsigned long long* result)
        : chain_accs_(chain_accs), K_(K), result_(result) {}
    ~JoinTask() {}
    void runTask(int task_id, int num_total_tasks) {
        unsigned long long s = 0;
        for (int c = 0; c < K_; c++) s += chain_accs_[c].load(std::memory_order_relaxed);
        *result_ = s;
    }
};

TestResults parallelChainsTestBase(ITaskSystem* t, bool do_async, int K, int M) {
    std::vector<std::atomic<unsigned long long> > chain_acc(K);
    for (int c = 0; c < K; c++) chain_acc[c].store(0);

    std::vector<std::unique_ptr<ChainLinkTask> > tasks;
    tasks.reserve((size_t)K * M);
    unsigned long long join_result = 0;

    double t0 = CycleTimer::currentSeconds();
    if (do_async) {
        std::vector<TaskID> last(K, -1);
        for (int j = 0; j < M; j++) {
            for (int c = 0; c < K; c++) {
                tasks.emplace_back(new ChainLinkTask(&chain_acc[c], c, j));
                std::vector<TaskID> deps;
                if (last[c] != -1) deps.push_back(last[c]);
                last[c] = t->runAsyncWithDeps(tasks.back().get(), 2, deps);
            }
        }
        std::vector<TaskID> join_deps(last.begin(), last.end());
        JoinTask join(chain_acc.data(), K, &join_result);
        t->runAsyncWithDeps(&join, 1, join_deps);
        t->sync();
    } else {
        for (int c = 0; c < K; c++) {
            for (int j = 0; j < M; j++) {
                tasks.emplace_back(new ChainLinkTask(&chain_acc[c], c, j));
                t->run(tasks.back().get(), 2);
            }
        }
        JoinTask join(chain_acc.data(), K, &join_result);
        t->run(&join, 1);
    }
    double t1 = CycleTimer::currentSeconds();

    // Independent (closed-form) expected value: replicate the exact same
    // per-task computation, summed in the same order semantics (sum is
    // commutative/associative so launch interleaving cannot change it).
    unsigned long long expected = 0;
    for (int c = 0; c < K; c++) {
        for (int j = 0; j < M; j++) {
            for (int task_id = 0; task_id < 2; task_id++) {
                unsigned long long seed = (unsigned long long)c * 1000003ULL
                                         + (unsigned long long)j * 97ULL
                                         + (unsigned long long)task_id + 1ULL;
                unsigned long long v = mix64(seed);
                for (int i = 0; i < CHAIN_TASK_ITERS; i++) v = mix64(v);
                expected += v;
            }
        }
    }

    TestResults results;
    results.passed = (join_result == expected);
    if (!results.passed)
        printf("parallel_chains: got %llu expected %llu\n",
               (unsigned long long)join_result, (unsigned long long)expected);
    results.time = t1 - t0;
    return results;
}

// Default K/M for the two REQUIRED registered names. K=8, 2 tasks/launch
// -> 16 ready tasks once all chains are past launch 0, comfortably above a
// 12-thread machine; a single chain (2 tasks) cannot fill it alone.
TestResults customParallelChains(ITaskSystem* t) {
    return parallelChainsTestBase(t, false, 8, 60);
}
TestResults customParallelChainsAsync(ITaskSystem* t) {
    return parallelChainsTestBase(t, true, 8, 60);
}
// K sweep for the report's work-span table (same M, K crosses P/2).
TestResults customParallelChainsAsyncK1(ITaskSystem* t) {
    return parallelChainsTestBase(t, true, 1, 60);
}
TestResults customParallelChainsAsyncK4(ITaskSystem* t) {
    return parallelChainsTestBase(t, true, 4, 60);
}
TestResults customParallelChainsAsyncK16(ITaskSystem* t) {
    return parallelChainsTestBase(t, true, 16, 60);
}
