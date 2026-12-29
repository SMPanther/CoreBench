"""Run the process-specific checks. Uses only the Module A and shared C files."""
import os
from pathlib import Path
import resource
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]

class ProcessChecks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.exe = Path(cls.tmp.name) / "process-check"
        subprocess.run(["gcc", "-D_GNU_SOURCE", "-DWORKER=process_run", "-std=c11",
                        "-Wall", "-Wextra", "-Werror", "-O2", "-pthread", "-Isrc",
                        "tests/worker_check.c", "src/common.c", "src/kernels.c",
                        "src/process.c", "-o", str(cls.exe)], cwd=ROOT, check=True)

    def test_uneven_rows_and_distinct_children(self):
        out = subprocess.check_output([self.exe,"matrix","7"], text=True, timeout=30)
        rows = [dict(pair.split("=") for pair in line.split()) for line in
                out.splitlines() if line.startswith("worker=")]
        self.assertEqual(len({r["pid"] for r in rows}), min(3,len(os.sched_getaffinity(0))))
        self.assertTrue(all(r["pid"] == r["tid"] for r in rows))
        self.assertIn("children_left=no", out)

    def test_large_pipe_transfers(self):
        out = subprocess.check_output([self.exe,"matrix","400"], text=True, timeout=30)
        self.assertIn("PASS",out)

    @unittest.skipUnless(len(os.sched_getaffinity(0)) >= 2, "requires two CPUs")
    def test_partial_launch_cleanup(self):
        def few_fds():
            resource.setrlimit(resource.RLIMIT_NOFILE,(5,5))
        result = subprocess.run([self.exe,"matrix","40"], preexec_fn=few_fds,
                                capture_output=True, text=True, timeout=30)
        self.assertEqual(result.returncode,1)
        self.assertIn("pipe", result.stderr)
        self.assertIn("children_left=no", result.stdout)

    def test_sorted_chunks_with_duplicates(self):
        for count in (1, 17, 100, 257):
            with self.subTest(count=count):
                out = subprocess.check_output([self.exe,"sort",str(count)],text=True,timeout=30)
                self.assertIn("PASS",out)

if __name__ == "__main__":
    unittest.main(verbosity=2)
