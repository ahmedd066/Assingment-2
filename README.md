# Assignment 2: Building A Task Execution Library from the Ground Up

A C++ task execution library that runs application-provided tasks efficiently on a multi-core CPU using a thread pool, synchronization primitives (mutexes and condition variables), and a dependency-aware task scheduler for task graphs.

## Repository Structure

```
Assingment-2/
├── README.md                      # This file
├── common/
│   ├── ppm.cpp                    # PPM image writer (Mandelbrot output)
│   └── CycleTimer.h               # Monotonic wall-clock timer utility
├── figs/                          # Diagram assets (task graph, AWS setup screenshots)
├── part_a/                        # Part A: Synchronous bulk task launch
│   ├── Makefile                   # Builds part_a/runtasks
│   ├── itasksys.h                 # IRunnable / ITaskSystem interface
│   ├── tasksys.h                  # TaskSystem class declarations (Part A)
│   ├── tasksys.cpp                # TaskSystem implementations (Part A)
│   ├── bench.cpp                  # Benchmark helper
│   ├── runtasks*                  # Reference binaries (do not modify Makefile)
│   ├── part_a_harness.txt         # Reference performance results
│   └── benchmark.txt
├── part_b/                        # Part B: Task graphs (async + dependencies)
│   ├── Makefile                   # Builds part_b/runtasks
│   ├── itasksys.h                 # IRunnable / ITaskSystem interface
│   ├── tasksys.h                  # TaskSystem class declarations (Part B)
│   ├── tasksys.cpp                # TaskSystem implementations (Part B)
│   ├── runtasks*                  # Reference binaries (do not modify Makefile)
│   └── part_b_harness.txt         # Reference performance results
├── part_b_mutant/                 # Mutant variant of Part B (extra reference)
├── tests/
│   ├── main.cpp                   # Test harness main (38 tests, 4 task system impls)
│   ├── main_ref.cpp               # Reference main
│   ├── tests.h                    # All test definitions (TestResults, task classes)
│   ├── run_test_harness.py        # Python grading harness
│   └── README.md                  # Per-test workload descriptions
└── tutorial/
    ├── tutorial.cpp               # C++ sync primitives examples (threads, mutex, CV)
    ├── Makefile                   # Builds tutorial example
    └── README.md                  # Synchronization primer
```

## Overview

You implement a C++ library that executes tasks provided by an application as efficiently as possible on a multi-core CPU. The work is split into two parts:

**Part A — Synchronous Bulk Task Launch**
Implement `run(runnable, num_total_tasks)`, which launches `num_total_tasks` instances of a task and returns only when all tasks complete (synchronous w.r.t. the caller). Implementations live in `part_a/`:
* `TaskSystemSerial` — serial baseline (provided)
* `TaskSystemParallelSpawn` — spawn/join threads per launch
* `TaskSystemParallelThreadPoolSpinning` — thread pool with spinning workers
* `TaskSystemParallelThreadPoolSleeping` — thread pool with sleeping workers (condition variables)

**Part B — Task Graphs (Async Launch with Dependencies)**
Extend the sleeping thread pool to support `runAsyncWithDeps(runnable, num_total_tasks, deps)` and `sync()`. Tasks launch asynchronously; `sync()` blocks until all prior launches complete. Dependencies form a directed acyclic graph (DAG) of bulk task launches. Implementations live in `part_b/`:
* `TaskSystemSerial`, `TaskSystemParallelSpawn`, `TaskSystemParallelThreadPoolSpinning` — trivial/delegating stubs
* `TaskSystemParallelThreadPoolSleeping` — full async + dependency-ready-queue scheduler (required)

## Environment Setup

Grading is performed on an Amazon AWS `c7g.4xlarge` instance (ARM). Ensure your code compiles and runs correctly on that VM. Setup instructions for the VM are provided by the course staff (cloud_readme.md in the starter repo).

**Important:** Do NOT modify the provided `Makefile` in `part_a/` or `part_b/`. Doing so may break the grading script.

Starter code: https://github.com/stanford-cs149/asst2

## Prerequisites

* GNU Make
* `g++` with C++11 support (`-std=c++11`)
* pthreads (`-lpthread`)
* math library (`-lm`)
* Python 3 (for `tests/run_test_harness.py`)

## Build

From either `part_a/` or `part_b/`:

```bash
make
```

This compiles `tests/main.cpp` together with your `tasksys.cpp` and `common/ppm.cpp` into the `runtasks` executable in that directory.

Clean build artifacts:

```bash
make clean
```

The Makefile must not be modified.

## Running Tests

### Single test

```bash
cd part_a          # or part_b
./runtasks -n 16 mandelbrot_chunked
```

Options:
* `-n <INT>` — max number of worker threads (default 8). Use 16 on the AWS `c7g.4xlarge` instance (16 execution contexts).
* `-i <INT>` — number of timing iterations; the minimum runtime is reported (default 3).
* `<testname>` — one of the tests listed by `-h`.

List all tests:

```bash
./runtasks -h
```

### Debugging

For correctness debugging, use `simple_test_sync` (Part A) or `simple_test_async` (Part B). They are small enough to step through with print statements or a debugger.

### Full grading harness

```bash
python3 ../tests/run_test_harness.py
```

Options:
* `-n NUM_THREADS` — max threads (default 16)
* `-t TEST_NAMES [...]` — subset of tests to run
* `-a` — run async (Part B) tests

Example:

```bash
python3 ../tests/run_test_harness.py -t super_super_light super_light
```

The harness compares your implementation against the provided reference binary (`runtasks_ref_linux`) and prints a `PERF` ratio (student time / reference time). Values below 1 mean your implementation is faster than the reference.

## Tests

Test workloads are defined in `tests/tests.h`, registered in `tests/main.cpp`, and described in `tests/README.md`. There are 38 tests covering both synchronous (`run()`) and asynchronous (`runAsyncWithDeps()` + `sync()`) paths:

| Test | Description |
|------|-------------|
| `simple_test_sync` / `simple_test_async` | Tiny correctness tests, good for debugging |
| `ping_pong_equal` / `ping_pong_unequal` | Buffer copy with equal / unequal work per task |
| `super_light` / `super_super_light` | Very light per-task work, many launches (thread-creation overhead sensitive) |
| `recursive_fibonacci` | Compute-intensive recursive Fibonacci |
| `math_operations_in_tight_for_loop` | Expensive math (exp/log/mul/add) per task |
| `math_operations_in_tight_for_loop_fewer_tasks` | Same work, fewer, larger tasks |
| `math_operations_in_tight_for_loop_fan_in` | Compute phase followed by a single add-reduce |
| `math_operations_in_tight_for_loop_reduction_tree` | Binary-tree reduction of compute results |
| `spin_between_run_calls` | Mix of light and heavy launches |
| `mandelbrot_chunked` | Compute-intensive Mandelbrot fractal, one bulk launch of 128 chunk tasks |
| `simple_run_deps_test` | Simple dependency chain |
| `strict_diamond_deps_async` | Diamond-shaped dependency graph |
| `strict_graph_deps_small/med/large` | Larger DAGs |
| `custom_edge_cases` | Edge-case correctness |
| `custom_skewed_cost` / `custom_skewed_cost_periodic` | Uneven task costs |
| `custom_parallel_chains` / `custom_parallel_chains_async_k1/k4/k16` | Parallel dependency chains |

Async tests (suffix `_async`) exercise Part B's `runAsyncWithDeps()` and `sync()`.

## Implementation Details

### Interface (`itasksys.h`)

```cpp
typedef int TaskID;

class IRunnable {
public:
    virtual ~IRunnable();
    virtual void runTask(int task_id, int num_total_tasks) = 0;
};

class ITaskSystem {
public:
    ITaskSystem(int num_threads);
    virtual ~ITaskSystem();
    virtual const char* name() = 0;
    virtual void run(IRunnable* runnable, int num_total_tasks) = 0;                       // synchronous bulk launch
    virtual TaskID runAsyncWithDeps(IRunnable* runnable, int num_total_tasks,
                                    const std::vector<TaskID>& deps) = 0;                // async bulk launch w/ deps
    virtual void sync() = 0;                                                              // wait for all prior launches
};
```

* `runTask(task_id, num_total_tasks)` — `task_id` is in `[0, num_total_tasks)`.
* `run()` — synchronous; returns only after every task in the launch completes.
* `runAsyncWithDeps()` — asynchronous; returns a `TaskID` immediately. Tasks may not start until all launches in `deps` have finished.
* `sync()` — blocks until all prior launches complete.

### Part A: `part_a/tasksys.{h,cpp}`

Four implementations:

1. **`TaskSystemSerial`** — executes tasks one-by-one on the calling thread. Correct baseline, no parallelism.
2. **`TaskSystemParallelSpawn`** — spawns `num_threads - 1` worker threads at the start of each `run()`, joins them before returning. Uses an atomic counter for dynamic work stealing. Simple but pays thread creation/join overhead every launch.
3. **`TaskSystemParallelThreadPoolSpinning`** — creates worker threads once (constructor). Workers spin on an atomic state word claiming task indices (`fetch_add`), and the main thread spins on a `done_` counter until all tasks finish. No sleeping; burns CPU while waiting.
4. **`TaskSystemParallelThreadPoolSleeping`** — thread pool where workers sleep on `std::condition_variable` (`cv_work_`) until a launch arrives, and the caller sleeps on `cv_done_` until completion. Uses `state_` (generation + index) for dynamic work claiming. Optionally compiled with `STATIC_BLOCK` or `STATIC_ASSIGN` for static scheduling.

All Part A classes implement `runAsyncWithDeps()` by delegating to `run()` (synchronous) and `sync()` as a no-op, since Part A only requires `run()`.

### Part B: `part_b/tasksys.{h,cpp}`

Only `TaskSystemParallelThreadPoolSleeping` needs a full implementation; the others delegate `runAsyncWithDeps()` to `run()` and return incremental IDs.

Design:
* A `Launch` struct represents one bulk task launch: runnable, task count, atomic `next` index (dynamic claiming), atomic `remaining` counter, `pending_deps` count, `done` flag, and a list of dependent launches.
* `runAsyncWithDeps()` registers the launch, wires dependency edges (incrementing `pending_deps`), and enqueues the launch into a `std::deque<Launch*> ready_` when `pending_deps == 0`, notifying worker condition variables.
* Workers pop from `ready_`, claim tasks via `l->next.fetch_add(1)`, and when `remaining` hits zero, call `completeLaunch()` which decrements `outstanding_`, marks dependents ready (decrementing their `pending_deps`), and wakes workers / the `sync()` waiter.
* `sync()` waits on `done_cv_` until `outstanding_ == 0`, optionally pulling ready launches off the queue and running them on the calling thread to avoid idling.
* `run()` is implemented as `runAsyncWithDeps()` + `sync()`.

## Performance / Grading

**Part A (50 points)**
* `TaskSystemParallelSpawn::run()` — 5 correctness + 5 performance
* `TaskSystemParallelThreadPoolSpinning::run()` — 10 correctness + 10 performance
* `TaskSystemParallelThreadPoolSleeping::run()` — 10 correctness + 10 performance

**Part B (40 points)**
* `TaskSystemParallelThreadPoolSleeping::runAsyncWithDeps()`, `run()`, `sync()` — 30 correctness + 10 performance. Only `Parallel + Thread Pool + Sleep` is evaluated for Part B performance.

**Writeup (10 points)** — submitted separately to Gradescope.

Full performance credit for Part A: within 20% of the reference; Part B: within 50%. Performance points require correct results. Correctness is also checked on additional hidden workloads.

Reference results are recorded in `part_a/part_a_harness.txt` and `part_b/part_b_harness.txt`.

## Handin

Submit via Gradescope.

**Code handin** (`asst2.tar.gz` to Assignment 2 (Code)):

```
asst2_submission/
├── part_a/
│   ├── tasksys.cpp
│   └── tasksys.h
└── part_b/
    ├── tasksys.cpp
    └── tasksys.h
```

Create it with:

```bash
mkdir -p asst2_submission/part_a asst2_submission/part_b
cp part_a/tasksys.cpp part_a/tasksys.h asst2_submission/part_a/
cp part_b/tasksys.cpp part_b/tasksys.h asst2_submission/part_b/
tar -czvf asst2.tar.gz asst2_submission
```

Make sure the code compiles with `make` and runs without manual intervention when dropped into a clean starter tree.

**Writeup handin** (PDF to Assignment 2 (Write-up)) — address:
1. Your task system implementation (thread management, static vs dynamic assignment, Part B dependency tracking).
2. Why simpler implementations sometimes match or beat advanced ones on certain tests.
3. One test you implemented: what it checks and how you verified results.

## Tutorial

See `tutorial/README.md` and `tutorial/tutorial.cpp` for examples of C++ threads, `std::mutex`, `std::lock_guard`/`std::unique_lock`, `std::condition_variable`, and `std::atomic`.
