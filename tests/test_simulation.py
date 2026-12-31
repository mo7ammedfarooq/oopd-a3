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
        self.simulate(*args, "--mode", "frontier")
        self.assertEqual(self.rows(), expected)
        for mode, partition, chunks in itertools.product(
                ["thread", "pool"], ["strips", "blocks", "interleaved"], ["6", "17"]):
            with self.subTest(mode=mode, partition=partition, chunks=chunks):
                self.simulate(*args, "--mode", mode, "--threads", "3",
                              "--partition", partition, "--chunks", chunks,
                              "--output", "parallel.csv")
                self.assertEqual(self.rows("parallel.csv"), expected)

    def test_required_matrix(self):
        self.simulate(sequential=True)
        expected = (self.folder / "results.csv").read_bytes()
        for workers, partition, mode in itertools.product(
                (1, 2, 3, 4, 7, 8, 16), ("strips", "blocks", "interleaved"),
                ("thread", "pool")):
            with self.subTest(workers=workers, partition=partition, mode=mode):
                self.simulate("--mode", mode, "--threads", str(workers),
                              "--chunks", str(workers), "--partition", partition,
                              "--output", "parallel.csv")
                self.assertEqual((self.folder / "parallel.csv").read_bytes(), expected)

    def test_initial_conditions(self):
        for sequential in (True, False):
            self.simulate("--I0", "0", sequential=sequential)
            self.assertEqual(len(self.rows()), 1)
            self.simulate("--days", "1", sequential=sequential)
            self.assertAlmostEqual(float(self.rows()[1]["beta_eff"]), 0.024)

    def test_large_grid_against_frontier(self):
        args = ["--N", "139", "--days", "45"]
        self.simulate(*args, "--mode", "frontier")
        expected = self.rows()
        self.simulate(*args, sequential=True)
        self.assertEqual(self.rows(), expected)
        for part in ("strips", "blocks", "interleaved"):
            self.simulate(*args, "--mode", "pool", "--threads", "3",
                          "--chunks", "6", "--partition", part)
            self.assertEqual(self.rows(), expected)

    def test_benchmark(self):
        for options in ([], ["--batch-workers", "2"]):
            result = subprocess.check_output(
                [ROOT / "pandemic", "--N", "12", "--days", "3",
                 "--benchmark", "--fixed-days", *options],
                cwd=self.folder, timeout=15)
            self.assertGreater(float(result), 0)
            self.assertFalse((self.folder / "results.csv").exists())

    def test_snapshots(self):
        def frames(mode, sequential=False):
            extra = [] if sequential else ["--max-pending", "1"]
            self.simulate("--snapshot-mode", mode, "--snapshot-every", "4",
                          *extra, "--fixed-days", sequential=sequential)
            files = sorted(self.folder.glob("*.ppm"))
            self.assertEqual(len(files), 3)
            images = [p.read_bytes() for p in files]
            for path in files:
                path.unlink()
            return images
        reference = frames("blocking", sequential=True)
        self.assertEqual(frames("async"), reference)
        self.assertEqual(frames("blocking"), reference)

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
