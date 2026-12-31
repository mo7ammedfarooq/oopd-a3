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

## Part D · Reproduce the performance study

Use Python 3.9+ and Matplotlib. The commands below reproduce the three-core configuration used for [the report](answers.md). Replace the two counts with the physical and logical cores on your machine. Run on an otherwise idle machine. The full study takes several minutes and replaces the measurement CSVs and graphs.

```sh
python3 measure.py 3 3
python3 plot_performance.py
```

For a single section use `python3 measure.py 3 3 --only D3`, or `bash run_d1.sh 3 3` for D1. Render the graphs after collecting all five sections on the same machine. The [raw data](measurements) record the parameters and all five repetitions. In D5 the setting encodes mode, delay in milliseconds, interval K and queue limit Q.

Both binaries accept `--benchmark --fixed-days` to print elapsed loop seconds without daily output. The parallel binary also accepts `--batch-workers R` to time 32 fixed-length runs using R pools of `--threads T` workers. All 32 grids are prepared before that timer starts. Use a modest grid size as in the D4 script.

## Part E · Reproduce the epidemic study

```sh
python3 epidemiology.py
python3 sir.py
python3 plot_epidemics.py
```

The first command runs 110 simulations to extinction and writes per-seed summaries, [statistics](epidemics.md) and daily CSVs in `build/epidemics`. It rejects incomplete runs. The optional serial `--mode frontier` visits only cells that may change, which speeds up long outbreaks. The SIR comparison uses Euler steps of 0.1 day and stops at a daily infected count below 0.01. The final command plots the grid, well-mixed comparison and intervention results. For headless systems set `MPLBACKEND=Agg`.

The original scripts `plot_e1.py` and `plot_e3_e4.py` accept the older CSV naming convention. The current pipeline uses `plot_epidemics.py` for all Part E plots.
