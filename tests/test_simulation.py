import csv
import itertools
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class SimulationTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)

    def simulate(self, *args, sequential=False, fail=False):
        binary = ROOT / ("pandemic_sequential" if sequential else "pandemic")
        result = subprocess.run(
            [binary, "--N", "13", "--days", "12", "--seed", "19", *args],
            cwd=self.folder, capture_output=True, text=True, timeout=15)
        self.assertEqual(result.returncode, int(fail), result.stderr)

    def rows(self, name="results.csv"):
        with (self.folder / name).open() as data:
            return list(csv.DictReader(data))

    def test_parallel_matches_reference(self):
        args = ["--v", "0.25", "--d", "4", "--mu", "0.2", "--fixed-days"]
        self.simulate(*args, sequential=True)
        expected = self.rows()
        self.assertEqual(len(expected), 13)
        for row in expected:
            self.assertEqual(sum(int(row[k]) for k in "SIRVD"), 169)
        for mode, partition, chunks in itertools.product(
                ["thread", "pool"], ["strips", "blocks", "interleaved"], ["6", "17"]):
            with self.subTest(mode=mode, partition=partition, chunks=chunks):
                self.simulate(*args, "--mode", mode, "--threads", "3",
                              "--partition", partition, "--chunks", chunks,
                              "--output", "parallel.csv")
                self.assertEqual(self.rows("parallel.csv"), expected)

    def test_snapshots(self):
        def frames(mode):
            self.simulate("--snapshot-mode", mode, "--snapshot-every", "4",
                          "--max-pending", "1", "--fixed-days")
            files = sorted(self.folder.glob("*.ppm"))
            self.assertEqual(len(files), 3)
            images = [p.read_bytes() for p in files]
            for path in files:
                path.unlink()
            return images
        self.assertEqual(frames("async"), frames("blocking"))

    def test_sweep(self):
        def sweep(workers):
            self.simulate("--sweep", "--sweep-workers", workers)
            rows = self.rows("sweep_results.csv")
            self.assertEqual({int(r["run_id"]) for r in rows}, set(range(1, 19)))
            return sorted(rows, key=lambda r: r["run_id"])
        self.assertEqual(sweep("1"), sweep("4"))

    def test_errors(self):
        for args in [("--N", "3x"), ("--seed", "-1"), ("--sweep-beta", "nan"),
                     ("--sweep-v", "0,"), ("--sweep", "--sweep-v", "1")]:
            with self.subTest(args=args):
                self.simulate(*args, fail=True)
        (self.folder / "snapshot_day_0001.ppm").mkdir()
        self.simulate("--snapshot-mode", "async", "--snapshot-every", "1", fail=True)


if __name__ == "__main__":
    unittest.main()
