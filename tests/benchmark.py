"""Run the handout's grid. Save every observation and the group medians."""
import argparse
import csv
import os
import platform
import statistics
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument("--repeats", type=int, default=3)
parser.add_argument("--out", type=Path, default=ROOT / "results")
args = parser.parse_args()
if args.repeats < 1:
    parser.error("repeats must be positive")
args.out.mkdir(exist_ok=True, parents=True)
def command(*cmd):
    return subprocess.check_output(cmd, cwd=ROOT, text=True, timeout=300)
cpus = command("./bench", "cpus").strip()
available = int(cpus.split()[1].split("=")[1])
env = [platform.platform(), command("gcc", "--version").splitlines()[0], cpus,
       "seed=42 repetitions=" + str(args.repeats),
       "worker counts: unique supported values from 1,2,4,N"]
(args.out / "environment.txt").write_text("\n".join(env) + "\n")
summary = []
with (args.out / "raw.csv").open("w", newline="") as f:
    raw = csv.writer(f)
    raw.writerow(["task","size","requested_workers","repeat","mode","actual_workers","seconds","verification"])
    for task, n in [("matrix", 200), ("matrix", 400), ("matrix", 800), ("sort", 5000000)]:
        for w in sorted({v for v in (1,2,4,available) if v <= min(available,n)}):
            times = {m: [] for m in ("serial","process","thread")}
            for rep in range(1, args.repeats+1):
                out = command("./bench", task, "--size" if task=="matrix" else "--count",
                              str(n), "--workers", str(w), "--mode", "all")
                rows = [dict(x.split("=") for x in line.split()[1:]) for line in out.splitlines() if line.startswith("result ")]
                if [r["verification"] for r in rows] != ["reference","pass","pass"]:
                    raise RuntimeError(out)
                for r in rows:
                    times[r["mode"]].append(float(r["seconds"]))
                    raw.writerow([task,n,w,rep,r["mode"],r["workers"],r["seconds"],r["verification"]])
            med = {m: statistics.median(t) for m,t in times.items()}
            summary.append([task,n,w,*[f"{med[m]:.9f}" for m in times],
                            f"{med['serial']/med['process']:.4f}",f"{med['serial']/med['thread']:.4f}"])
            f.flush()
            print(task,n,w,"verified",flush=True)
with (args.out / "summary.csv").open("w", newline="") as f:
    writer = csv.writer(f)
    writer.writerow(["task","size","workers","serial_s","process_s","thread_s","process_speedup","thread_speedup"])
    writer.writerows(summary)
