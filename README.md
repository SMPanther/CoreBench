# CoreBench

**Matrix multiplication and merge sort across Linux CPU cores**  
University of Central Punjab · CSCS3551 Operating Systems Lab · Project 5

CoreBench runs the same input three ways: on one thread, in child processes, and on worker threads. It times each run and checks every parallel result against the serial answer.

![Completed 8 by 8 matrix. Eight color-coded workers each own a row, and all 64 cells pass verification.](docs/screenshots/matrix-8x8.png)

*An 8 × 8 run on eight workers. Match a row’s color to its worker on the right. The last line confirms the result passed.*

[Project report (PDF)](report/CoreBench_Project_Documentation.pdf) · [Set up](#set-up) · [First run](#first-run) · [Animations](#animations) · [Troubleshooting](#troubleshooting) · [Benchmark results](#benchmark-results)

## Set up

Open the instructions for the environment where you want CoreBench to run.

<details>
<summary><strong>Windows laptop · VS Code + Debian (WSL 2)</strong></summary>

**1. Install Debian once.** In **PowerShell as administrator**, run:

```powershell
wsl --install -d Debian
```

Restart Windows if prompted. When Debian asks for a UNIX username and password, create them. The password stays hidden while you type. If Debian already appears as version 2 in `wsl -l -v`, continue to step 2.

**2. Open the project in VS Code.** If you need the editor, install it with `winget install --id Microsoft.VisualStudioCode -e`. Open your CoreBench folder and choose **Terminal → New Terminal**. At the Windows `PS ...>` prompt, run:

```powershell
wsl -d Debian
```

**3. Install the build tools.** At the Debian **`$` prompt**, run:

```bash
sudo apt update && sudo apt install -y build-essential python3 git
```

**4. Open your existing project folder.** For a Windows checkout at `C:\VS Code\CoreBench`, use:

```bash
cd "/mnt/c/VS Code/CoreBench"
```

For a fresh checkout, run `git clone https://github.com/SMPanther/CoreBench.git` and then `cd CoreBench` instead. Continue to **First run** below.

*For a VS Code window that opens Linux terminals automatically, install Microsoft’s WSL extension and choose **WSL: Reopen Folder in WSL** from the command palette.* [VS Code WSL guide](https://code.visualstudio.com/docs/remote/wsl)

</details>

<details>
<summary><strong>Linux laptop or desktop · Debian, Ubuntu or Fedora</strong></summary>

**1. Install GCC, Make, Python 3 and Git.** Choose the command for your distribution.

Debian or Ubuntu:

```bash
sudo apt update && sudo apt install -y build-essential python3 git
```

Fedora:

```bash
sudo dnf install -y gcc make git python3
```

**2. Open the repository.** For a new checkout:

```bash
git clone https://github.com/SMPanther/CoreBench.git
cd CoreBench
```

If you already have a clone, open a terminal in its CoreBench folder. Continue to **First run** below.

</details>

<details>
<summary><strong>GitHub Codespaces · run in the cloud</strong></summary>

**1. Open a codespace.** On the GitHub repository, choose **Code → Codespaces**. Open your existing codespace or create one on `main`. To use desktop VS Code, install the **GitHub Codespaces** extension and choose **Codespaces: Connect to Codespace**.

**2. Open Terminal → New Terminal.** An existing codespace has its own copy of the repo. From a clean checkout, bring it up to date:

```bash
cd /workspaces/CoreBench
git switch main && git pull --ff-only origin main
```

The terminal needs GCC, Make and Python 3. If a command is missing in a Debian or Ubuntu codespace, run `sudo apt update && sudo apt install -y build-essential python3 git`. Continue to **First run** below.

</details>

## First run

From the **Linux, Debian/WSL or Codespaces terminal**, in the folder containing `Makefile`:

```bash
make && ./bench cpus
./bench matrix --example --mode all --trace --dump
```

**What success looks like:** the process and thread results both say `verification=pass`, and the final line reads `values 19 22 43 50`. With `--trace`, you can see a separate process ID for each child. Threads share a process ID and have distinct thread IDs.

## Animations

**Start small.** This matrix fits a terminal with 10 rows and 51 columns. The screenshot shows three available workers, each computing one row. CoreBench chooses the worker count for your machine.

```bash
./bench matrix --size 3 --mode thread --animate
```

![Compact 3 by 3 terminal demo. Three workers complete nine cells and verification passes.](docs/screenshots/matrix-3x3.webp)

**Compare processes and threads.** Enlarge the terminal to at least **15 rows × 51 columns**, then run these one at a time. Both modes compute the same matrix. The order in which the colored row blocks appear can vary.

```bash
./bench matrix --size 8 --mode process --animate
./bench matrix --size 8 --mode thread --animate
```

**Follow a merge sort.** Each worker first sorts its chunk of the 12-number example. The coordinator then merges neighboring chunks until one sorted array remains.

```bash
./bench sort --example --mode thread --animate
```

Expected final array: `2 3 7 7 14 16 19 24 29 31 38 42`. For performance measurements, run without `--animate`. [Animation guide](docs/animation.md)

## Troubleshooting

| What you see | What to do |
| --- | --- |
| **“WSL has no installed distributions”** | In Windows PowerShell, run `wsl --install -d Debian`. Finish the UNIX account setup. On later runs, open Debian with `wsl -d Debian`. |
| **“The requested operation requires elevation”** | For Windows setup commands, open **Start → PowerShell → Run as administrator**. Resume the build in your regular Debian terminal afterward. |
| **`HCS_E_HYPERV_NOT_INSTALLED`** | Follow the Windows virtualization checks directly below this table. |
| **`make: ... no makefile found`**, followed by **`./bench: No such file or directory`** | Run `pwd` and `ls Makefile`. Open the project root. If your clean `main` checkout is old, run `git pull --ff-only origin main` in **that terminal**, then `make`. |
| **`make` or `gcc` says “command not found”** | Check that the prompt is Linux `$`. Install the build tools for your distribution under **Set up**, then run `make` again. |
| **`block mode=...` and `verification=pass`, but no moving colors** | Run `stty size` directly in the interactive terminal. It prints **rows first**. A result of `10 118` fits the 3 × 3 demo. For 8 × 8, drag the terminal’s top edge upward until the first number reaches 15. |
| **Four workers requested on a two-CPU codespace** | Run `./bench cpus`. Omit `--workers` to let CoreBench choose, or use `--workers 2` when two CPUs and at least two work items are available. |

<details>
<summary><strong>Windows virtualization checks for HCS_E_HYPERV_NOT_INSTALLED</strong></summary>

1. Open **Task Manager → Performance → CPU**. If **Virtualization** says **Disabled**, enable virtualization in your laptop’s BIOS/UEFI using the manufacturer’s instructions.
2. In **PowerShell as administrator**, check the Windows feature:

   ```powershell
   (Get-WindowsOptionalFeature -Online -FeatureName VirtualMachinePlatform).State
   ```

   If disabled, run `dism.exe /online /enable-feature /featurename:VirtualMachinePlatform /all /norestart`. Save your work and **restart Windows**.
3. If both settings are enabled and the error persists after a restart, check the boot setting in **administrator PowerShell**:

   ```powershell
   bcdedit /enum '{current}' | findstr /i hypervisorlaunchtype
   ```

   On the project laptop this returned **Off**. If yours also says **Off**, run `bcdedit /set '{current}' hypervisorlaunchtype Auto`, **restart Windows**, then retry `wsl --install -d Debian`. For any other result, use [Microsoft’s WSL troubleshooting guide](https://learn.microsoft.com/windows/wsl/troubleshooting).

</details>

## How the workers share the work

| Mode | Matrix multiplication | Merge sort |
| --- | --- | --- |
| Serial | One worker computes every row using a transposed second matrix. | One worker sorts the full array to produce the reference answer. |
| Processes | Each child returns completed rows to the parent through a pipe. | Children send sorted chunks to the parent for merging. |
| Threads | Threads write separate rows into shared memory. A mutex protects the progress count. | Threads sort separate chunks in shared buffers. The coordinator synchronizes the workers and merges the chunks. |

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

The benchmark covers the distinct supported worker counts among 1, 2, 4 and the available CPU count. The [raw timings](results/raw.csv), [median timings and speedups](results/summary.csv), and [12-page project report](report/CoreBench_Project_Documentation.pdf) document the run. Pages 11–12 of the report show how workers return their results and graph the measured speedups.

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
