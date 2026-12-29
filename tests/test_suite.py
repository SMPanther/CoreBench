"""Functional/integration checks. Every subprocess has a timeout."""
import os
import resource
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CPUS = sorted(os.sched_getaffinity(0))
W = min(3, len(CPUS))

def run(*args, ok=True, preexec=None, exe="./bench"):
    p = subprocess.run([exe,*map(str,args)],cwd=ROOT,text=True,capture_output=True,
                       preexec_fn=preexec,timeout=180)
    if (p.returncode == 0) != ok:
        raise AssertionError(f"{args} returned {p.returncode}\n{p.stdout}\n{p.stderr}")
    return p.stdout if ok else p.stderr

def values(out):
    return list(map(int,next(l for l in out.splitlines() if l.startswith("values ")).split()[1:]))

def generated(seed):
    while True:
        seed = (1664525*seed + 1013904223) & 0xffffffff
        yield seed >> 8

class Integration(unittest.TestCase):
    def test_01_known_product(self):
        out = run("matrix","--example","--workers",min(2,len(CPUS)),"--dump")
        self.assertEqual(values(out),[19,22,43,50])
        self.assertEqual(out.count("verification=pass"),2)

    def test_02_uneven_matrix_against_independent_product(self):
        n=7
        gen=generated(13)
        a,b=[],[]
        for _ in range(n*n):
            a.append(next(gen)%19-9)
            b.append(next(gen)%19-9)
        expected=[sum(a[i*n+k]*b[k*n+j] for k in range(n)) for i in range(n) for j in range(n)]
        out=run("matrix","--size",n,"--seed",13,"--workers",W,"--dump")
        self.assertEqual(values(out),expected)
        self.assertEqual(out.count("verification=pass"),2)

    def test_03_sort_against_python(self):
        gen=generated(21)
        expected=sorted(next(gen)%200001-100000 for _ in range(101))
        for mode in ["serial","process","thread"]:
            self.assertEqual(values(run("sort","--count",101,"--seed",21,
                                        "--workers",W,"--mode",mode,"--dump")),expected)

    def test_04_invalid_input(self):
        for args in [("matrix","--size",0),("sort","--count","xyz"),("sort","--workers",0),
                     ("matrix","--workers",len(CPUS)+1),("sort","--count","-1"),
                     ("matrix","--mode","unknown"),("matrix","--size"),("sort","--count",10000001)]:
            with self.subTest(args=args):
                self.assertTrue(run(*args,ok=False))

    def test_05_singleton_and_minimum(self):
        for task,flag in [("matrix","--size"),("sort","--count")]:
            self.assertEqual(run(task,flag,1).count("verification=pass"),2)

    def test_06_cpu_affinity_and_trace(self):
        subset=CPUS[-min(2,len(CPUS)):]
        out=run("matrix","--size",11,"--trace",preexec=lambda:os.sched_setaffinity(0,subset))
        for mode in ["process","thread"]:
            records=[dict(item.split("=") for item in l.split()[1:]) for l in out.splitlines()
                     if l.startswith("worker mode="+mode+" ")]
            self.assertEqual([int(r["cpu"]) for r in records],subset)
            self.assertEqual(len({r["tid"] for r in records}),len(subset))
            self.assertEqual(len({r["pid"] for r in records}),len(subset) if mode=="process" else 1)
        self.assertIn("progress completed=11 total=11",out)

    def test_07_large_pipe_and_matrix_stress(self):
        out=run("matrix","--size",800,"--workers",W)
        self.assertEqual(out.count("verification=pass"),2)

    def test_08_five_million_sort(self):
        out=run("sort","--count",5000000,"--workers",W)
        self.assertEqual(out.count("verification=pass"),2)

    def test_09_progress_lost_update(self):
        out=run(exe="./sync_demo")
        self.assertIn("mutex=off expected=2 observed=1",out)
        self.assertIn("mutex=on expected=2 observed=2",out)

    @unittest.skipUnless(len(CPUS)>=2,"partial process launch needs two CPUs")
    def test_10_partial_process_launch_cleanup(self):
        def few_fds():
            resource.setrlimit(resource.RLIMIT_NOFILE,(5,5))
        # With stdio open, the first pipe succeeds; the second fails.
        err=run("matrix","--size",200,"--workers",2,"--mode","process",ok=False,preexec=few_fds)
        self.assertIn("pipe",err)

if __name__=="__main__":
    unittest.main(verbosity=2)
