"""Check the terminal display, event coverage and ordinary benchmark output."""
import errno
import os
from pathlib import Path
import pty
import re
import subprocess
import unittest

BENCH = str(Path(__file__).resolve().parents[1] / "bench")
WORKERS = min(3, len(os.sched_getaffinity(0)))

def run(*args):
    return subprocess.run([BENCH, *args], capture_output=True, text=True, timeout=10)

class AnimationTests(unittest.TestCase):
    def test_real_blocks_cover_uneven_rows_once_in_all_modes(self):
        result = run("matrix","--size","7","--workers",str(WORKERS),"--animate")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertNotIn("seconds=",result.stdout)
        self.assertNotIn("\x1b",result.stdout)
        for mode,w in [("serial",1),("process",WORKERS),("thread",WORKERS)]:
            got = re.findall(rf"block mode={mode} worker=(\d+) rows=(\d+)-(\d+) done",result.stdout)
            base, extra = divmod(7,w)
            start = 1
            expected = []
            for i in range(w):
                end = start + base + (i < extra) - 1
                expected.append((i+1,start,end))
                start = end+1
            self.assertEqual(sorted(tuple(map(int,row)) for row in got), expected)
        self.assertEqual(result.stdout.count("verification=pass"),2)

    def test_normal_timing_and_animated_output_match(self):
        args = ["matrix","--example","--dump"]
        normal, animated = run(*args), run(*args,"--animate")
        for r in (normal,animated):
            self.assertEqual(r.returncode,0,r.stderr)
            self.assertIn("values 19 22 43 50",r.stdout)
        self.assertEqual(normal.stdout.count("seconds="),3)
        self.assertNotIn("block mode=", normal.stdout)
        self.assertNotIn("seconds=", animated.stdout)

    def test_demo_size_limits(self):
        for args in [("sort","--count","17"),("matrix","--size","17")]:
            self.assertNotEqual(run(*args,"--animate").returncode,0)
        result=run("matrix","--animate","--mode","serial")
        self.assertIn("8x8",result.stdout)

    def test_sort_animation_local_and_coordinator_runs(self):
        original = [38,7,24,16,3,42,31,7,19,29,2,14]
        for mode in ("thread", "process", "serial"):
            w = 1 if mode == "serial" else WORKERS
            res = run("sort","--example","--workers",str(w),"--mode",mode,"--animate","--dump")
            self.assertEqual(res.returncode,0,res.stderr)
            stage_counts = {"local":0, "chunk":0, "merge":0}
            for kind,lo,mid,hi,values in re.findall(
                    r"sort-event=(\w+) owner=\d+ lo=(\d+) mid=(\d+) hi=(\d+) values=([^\n]+)",res.stdout):
                lo,mid,hi=map(int,(lo,mid,hi))
                self.assertEqual(list(map(int,values.split(","))),sorted(original[lo:hi]))
                stage_counts[kind]+=1
            self.assertEqual(stage_counts,{"local":12-w,"chunk":w,"merge":w-1})
            self.assertIn("sorted "+" ".join(map(str,sorted(original))), res.stdout)
            self.assertNotIn("seconds=",res.stdout)

    def test_sort_handles_uneven_and_singleton_chunks(self):
        for n in (1,2,7,16):
            w=min(n,WORKERS)
            res=run("sort","--count",str(n),"--workers",str(w),"--animate","--mode","process","--dump")
            self.assertEqual(res.returncode,0,res.stderr)
            shown=next(line.split()[1:] for line in res.stdout.splitlines() if line.startswith("sorted "))
            actual=next(line.split()[1:] for line in res.stdout.splitlines() if line.startswith("values "))
            self.assertEqual(shown,actual)
            self.assertEqual(res.stdout.count("sort-event=merge "),w-1)

    def test_terminal_grid_redraws_in_color(self):
        for mode in ("serial","thread","process"):
            with self.subTest(mode=mode):
                master, slave = pty.openpty()
                try:
                    with subprocess.Popen([BENCH,"matrix","--example","--mode",mode,"--animate"],
                                          stdout=slave, stderr=subprocess.PIPE,
                                          env={**os.environ,"TERM":"xterm-256color"}) as p:
                        os.close(slave)
                        slave = -1
                        data = bytearray()
                        while True:
                            try:
                                block = os.read(master, 8192)
                            except OSError as e:
                                if e.errno != errno.EIO: raise
                                break
                            if not block: break
                            data.extend(block)
                        self.assertEqual(p.wait(timeout=10),0,p.stderr.read())
                finally:
                    os.close(master)
                    if slave>=0: os.close(slave)
                self.assertIn(b"\x1b[8A",data)
                self.assertIn(b"\x1b[48;5;",data)
                last = data.split(b"\x1b[8A")[-1]
                plain = re.sub(rb"\x1b\[[0-9;]*[A-Za-z]",b"",last).decode()
                self.assertRegex(plain,r"01 ▏\s+19\s+22")
                self.assertRegex(plain,r"02 ▏\s+43\s+50")
                self.assertIn("4/4 cells",plain)
                self.assertIn("verification="+("reference" if mode=="serial" else "pass"),plain)

if __name__ == "__main__":
    unittest.main(verbosity=2)
