# Pandemic simulation · OOPD Assignment 3

A C++17 grid model with susceptible, infected, recovered, vaccinated and dead states. The sequential and parallel programs use the same seed and cell coordinates to generate random decisions. Every update reads the previous grid and writes to a separate grid, so task scheduling should leave the daily checksums unchanged.

## Build and verify

Use a C++17 compiler with POSIX threads, Make and Python 3. Run from the repository root.

```sh
make -j2
make test
./pandemic --help
```

The [GitHub Actions workflow](.github/workflows/ci.yml) runs the tests with GCC and Clang on pushes and pull requests. Tests use temporary directories and small grids. They check daily population counts, checksums, snapshot contents, sweep results and failure handling.

## Compare Parts A and B

```sh
./pandemic_sequential --N 100 --days 30 --seed 42 --output reference.csv
./pandemic --N 100 --days 30 --seed 42 --mode pool --threads 4 --chunks 16 --partition blocks --output parallel.csv
diff reference.csv parallel.csv
```

A matching run produces no diff. The CSV contains day zero, five population counts, effective transmission probability and a grid checksum. Runs stop at extinction unless you pass `--fixed-days`.

In `thread` mode each chunk gets a new thread every day. In `pool` mode a fixed number of workers share the chunks. Choose `strips`, `blocks` or `interleaved` to change which cells each task updates.

## Part C · Snapshots and independent runs

```sh
./pandemic --N 100 --days 30 --snapshot-mode async --snapshot-every 5 --max-pending 2
./pandemic --N 100 --days 30 --sweep --sweep-workers 3 --sweep-output sweep_results.csv
```

Snapshots are binary PPM files named by day. Each pending write owns a copy of the grid. The sweep uses one sequential simulation per worker. Sort by run ID when comparing results. A time limit in seconds stops new starts while active runs finish.

## Parts D and E · Experiments

See [results and limitations](answers.md). Plotting requires Matplotlib. Run `python3 plot_performance.py` to render the historical data. D1 uses local `d1_results.csv` when present. To collect new D1 timings, run `bash run_d1.sh` on a machine with /usr/bin/time. This launches 15 large runs of 4000 × 4000 cells for 200 days.

To generate a fresh E1 grid comparison with the E5 model, run in a clean results directory with the scripts and executable available.

```sh
for seed in $(seq 1 10); do
  ./pandemic --N 500 --days 2000 --seed "$seed" --mode pool --threads 4 --chunks 16 --output "e1_seed_$seed.csv"
done
python3 sir.py
python3 plot_e1.py
```

The SIR calculation uses Euler steps of 0.1 day and stops at a daily infected count below 0.01. For E3 and E4, `python3 plot_e3_e4.py` expects 500 × 500 grid files named like `e3_v0.2_s1.csv` and `e4_baseline_1.csv` with at least two seeds per group. E4 groups are baseline, masks, lockdown and both. The original per-seed CSV files are absent from Git.
