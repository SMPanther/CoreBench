# CoreBench

**Project 5 · Parallel Matrix Multiplication Benchmark**  
University of Central Punjab · CSCS3551 Operating Systems Lab

CoreBench will compare serial, multi-process and POSIX-thread implementations of two workloads on Linux: square matrix multiplication and merge sort. Each parallel version will run on the same input as the serial version and check every output element against the serial result.

## Team responsibilities

| Member | Module | Work | Branch |
| --- | --- | --- | --- |
| Umer Iqbal | C · Benchmarking and affinity | Serial reference, CPU detection and pinning, command-line interface, timing and integration | `feature/benchmark` |
| Arslan | A · Processes and IPC | Split work among child processes, collect result blocks through pipes and reap each child | `feature/process` |
| Aliyan | B · Threads and synchronization | Split work among pthreads, protect the progress counter with a mutex and coordinate completion with semaphores | `feature/threads` |

## Starting from this commit

Fork the private repository, clone your fork and create the branch listed for your module. The shared declarations are in `src/bench.h`. Use `process_run()` for Module A and `thread_run()` for Module B. Both receive the same job, worker count and CPU information.

Open pull requests against the original repository’s `main` branch. Include the command and result used to check each change. Each member will make at least five meaningful commits under their own GitHub account. Use a merge commit when integrating pull requests to preserve individual commits.

## Planned benchmarks

- Multiply square matrices of sizes 200, 400 and 800.
- Sort 5,000,000 integers with merge sort.
- Compare 1, 2, 4 and N workers where supported. N is the number of CPUs available to the program.
- Report elapsed time and speed-up relative to the serial version.

This initial commit establishes the shared interface. The team will use a generated reference implementation while developing and testing its modules, then add verified build and run instructions after integration.

## Optional demo

Umer will add small terminal animations for matrix row blocks and merge sort. The performance measurements run without animation.
