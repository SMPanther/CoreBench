# CoreBench

**Parallel matrix multiplication and merge sort in C on Linux**  
University of Central Punjab · CSCS3551 Operating Systems Lab · Project 5

How much faster can four workers multiply two matrices or sort five million integers? CoreBench runs the same input in three modes: a single serial worker, forked processes and POSIX threads. It reports elapsed time and checks every parallel output element against the serial result.

## Build and run

CoreBench uses Linux processes, pipes, POSIX threads and CPU affinity. Choose your environment below, then run the [first example](#first-run).

### Windows with desktop VS Code and WSL 2

This runs CoreBench on your laptop. VS Code opens the same Windows project folder, and Debian supplies the Linux compiler and runtime.

1. **Windows PowerShell — install the tools once.** If you already use VS Code, skip its install command. Run the WSL install command in **PowerShell as administrator**. If `wsl -l -v` already lists Debian or Ubuntu with version 2, use that distribution and skip its installation.

   ```powershell
   winget install --id Microsoft.VisualStudioCode -e
   wsl --install -d Debian
   ```

   Restart Windows if prompted. Launch Debian with `wsl -d Debian` and create a Linux username and password when asked. If installation reports `HCS_E_HYPERV_NOT_INSTALLED`, check **Task Manager → Performance → CPU → Virtualization** and enable **Virtual Machine Platform** in Windows Features. Restart after enabling it. If both are enabled and the error persists after a restart, run `bcdedit /enum '{current}' | findstr /i hypervisorlaunchtype` in administrator PowerShell. If it reports `Off`, use `bcdedit /set '{current}' hypervisorlaunchtype Auto` and restart. For other results, follow [Microsoft’s WSL troubleshooting guide](https://learn.microsoft.com/windows/wsl/troubleshooting).

2. **VS Code — open the project in WSL.** Install the Microsoft **WSL** extension from Extensions, or run `code --install-extension ms-vscode-remote.remote-wsl` in Windows PowerShell. Open your existing folder (for example, `C:\VS Code\CoreBench`), press **Ctrl+Shift+P**, select **WSL: Reopen Folder in WSL**, then choose **Terminal → New Terminal**. The lower-left corner should show WSL and your distribution. [VS Code WSL guide](https://code.visualstudio.com/docs/remote/wsl)

3. **WSL terminal — install the project dependencies.** Run:

   ```bash
   sudo apt update && sudo apt install -y build-essential python3 git
   ```

   If you opened Debian directly from PowerShell, switch to the project with `cd "/mnt/c/VS Code/CoreBench"`. If you are starting with a fresh clone, run the two clone commands in the Linux section instead. Continue to [First run](#first-run).

   After the initial build, you can also launch a demo from the regular VS Code **PowerShell** terminal:

   ```powershell
   cd "C:\VS Code\CoreBench"
   wsl -d Debian ./bench matrix --size 8 --mode thread --animate
   ```

   Substitute `Ubuntu` if that is the distribution you installed.

### Linux

Install GCC, GNU Make, Git and Python 3 using your distribution’s package manager. On **Debian or Ubuntu**:

```bash
sudo apt update && sudo apt install -y build-essential python3 git
```

On **Fedora**:

```bash
sudo dnf install -y gcc make git python3
```

For a fresh checkout:

```bash
git clone https://github.com/SMPanther/CoreBench.git
cd CoreBench
```

For an existing clone, open a terminal in the repository root. Continue to [First run](#first-run).

### GitHub Codespaces

Open the GitHub repository, select **Code → Codespaces**, and open your existing codespace or create one on `main`. A browser and a GitHub account are enough. To use desktop VS Code, install the **GitHub Codespaces** extension, sign in and select **Codespaces: Connect to Codespace** from the command palette. [GitHub’s desktop setup guide](https://docs.github.com/en/codespaces/developing-in-a-codespace/using-github-codespaces-in-visual-studio-code)

In the **Codespace terminal**, check the tools and the project directory:

```bash
cd /workspaces/CoreBench
gcc --version
make --version
python3 --version
```

If a tool is missing in the Debian/Ubuntu image, use the `apt` command in the Linux section. A codespace has its own checkout. To update an existing clean checkout, run `git switch main && git pull --ff-only origin main` here, even if you already pulled on your laptop.

### First run

From the Linux, WSL or Codespace terminal, in the directory containing the `Makefile`:

```bash
make && ./bench cpus
./bench matrix --example --mode all --trace --dump
```

The built-in 2 × 2 example produces `values 19 22 43 50`. Look for `verification=pass` in both parallel modes. With `--trace`, process workers show distinct process IDs. Thread workers share a process ID and have distinct thread IDs. To run the test suites, see [Tests](#tests).

If `make` reports **no makefile found**, run `pwd` and `git status -sb`. Open the CoreBench repository root and update a clean `main` checkout with `git pull --ff-only origin main`. A successful build creates `./bench`.

## How the three modes work

| Mode | Matrix multiplication | Merge sort |
| --- | --- | --- |
| `serial` | One worker computes all output rows using a transposed second matrix. | One worker sorts the array and supplies the reference result. |
| `process` | Each child computes a block of rows and sends the values back to the parent through its pipe. | Children return sorted chunks through pipes. The parent merges neighboring chunks in rounds. |
| `thread` | Each thread writes to its own output rows. A mutex protects the shared progress counter. | Threads sort disjoint chunks in shared memory. The coordinator synchronizes the workers and merges the completed chunks. |

Workers are pinned to CPUs from the affinity mask available to the program. Use `./bench cpus` to see that list. Omit `--workers` to let CoreBench choose a count that fits the workload and the available CPUs.

## Watch the workers

Run the animations directly in an interactive terminal. `stty size` prints **rows then columns**. The 8 × 8 matrix needs at least **15 rows and 51 columns**. If you see `block mode=...` lines, enlarge the terminal. For a 10-row terminal, try `./bench matrix --size 3 --mode thread --animate`. The sort view also needs vertical space for its workers. Use a taller terminal or set `--workers 2` when two CPUs are available.

**Matrix multiplication.** Run both commands to compare an 8 × 8 output grid. Each color identifies a worker’s rows. When a block finishes, a diagonal sweep reveals its values. The order can change between runs.

```bash
./bench matrix --size 8 --mode process --animate
./bench matrix --size 8 --mode thread --animate
```

**Merge sort.** In the 12-number example, each available worker sorts its chunk. On a two-CPU codespace, each worker gets six numbers. Follow the coordinator as it merges neighboring chunks into one sorted array.

```bash
./bench sort --example --mode thread --animate
```

Example output with two workers:

```text
sorted 2 3 7 7 14 16 19 24 29 31 38 42
result mode=thread workers=2 verification=pass
```

The animations replay completed work at a readable pace. Run without `--animate` to measure performance.

## Benchmark results

Four-worker results from the included Linux run, using GCC 14.2, nine available CPUs and seed 42. Times are medians of three runs. Each speedup uses the serial median for the same workload.

| Workload | Serial | Processes | Threads | Process speedup | Thread speedup |
| --- | ---: | ---: | ---: | ---: | ---: |
| 200 × 200 matrix | 3.47 ms | 3.42 ms | 4.32 ms | 1.01× | 0.80× |
| 400 × 400 matrix | 36.44 ms | 34.43 ms | 79.43 ms | 1.06× | 0.46× |
| 800 × 800 matrix | 242.09 ms | 137.55 ms | 111.34 ms | 1.76× | 2.17× |
| Sort 5,000,000 integers | 877.92 ms | 480.24 ms | 333.27 ms | 1.83× | 2.63× |

To repeat the benchmark on your machine and keep the original measurements:

```bash
python3 tests/benchmark.py --out my-results --repeats 3
```

The benchmark covers the distinct supported worker counts among 1, 2, 4 and the available CPU count. The [raw timings](results/raw.csv), [median timings and speedups](results/summary.csv), and [lab report](report/Project_5_Report.pdf) document the run.

## Tests

```bash
make test
python3 tests/test_process.py
```

The Make target runs 10 integration tests and 6 animation tests. The Python command runs 4 additional process checks. They cover numerical correctness, uneven work splits, CPU affinity, child cleanup, synchronization and the final values shown by the animations. To see why the progress counter needs a mutex, run `make sync_demo && ./sync_demo`. The demo forces two workers to read the same counter value and shows how one increment is lost when locking is disabled.

## Team

| Member | Module | Responsibility |
| --- | --- | --- |
| Arslan | A · Processes and IPC | Child workers, pipe transfers, matrix row assembly, process sorting and cleanup |
| Aliyan | B · Threads and synchronization | POSIX-thread workers, shared buffers, mutex-protected progress and semaphore coordination |
| Umer Iqbal | C · Benchmarking and integration | Serial reference, CPU affinity, command-line interface, tests, benchmark analysis and optional terminal animations |
