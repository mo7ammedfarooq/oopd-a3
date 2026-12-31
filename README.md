# Parallel Pandemic Simulation

OOPD Assignment 3

A C++17 grid model with susceptible, infected, recovered, vaccinated and dead states. The sequential and parallel programs use the same seed and cell coordinates to generate random decisions. Every update reads the previous grid and writes to a separate grid, so task scheduling should leave the daily checksums unchanged.

[Assignment report](answers.md) · [Performance tables](results/timings.md) · [Epidemic statistics](results/epidemics.md)

Use `main` for the complete assignment. Each milestone branch follows the pattern `part-<letter>-<topic>` and preserves the original work for that stage.

- [`part-a-sequential-simulation`](https://github.com/mo7ammedfarooq/oopd-a3/tree/part-a-sequential-simulation)
- [`part-b-multithreading`](https://github.com/mo7ammedfarooq/oopd-a3/tree/part-b-multithreading)
- [`part-c-asynchronous-programming`](https://github.com/mo7ammedfarooq/oopd-a3/tree/part-c-asynchronous-programming)
- [`part-d-performance-analysis`](https://github.com/mo7ammedfarooq/oopd-a3/tree/part-d-performance-analysis)
- [`part-e-epidemiology`](https://github.com/mo7ammedfarooq/oopd-a3/tree/part-e-epidemiology)

| Directory | Contents |
| --- | --- |
| [src](src) | C++ simulators, cell representation and snapshot writer |
| [tests](tests) | Automated correctness checks |
| [scripts](scripts) | Performance experiments, epidemic studies and plots |
| [results](results) | Data, figures and tables cited in the report |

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

## Part D · Performance

The experiment scripts use Python 3.9 or newer. Plotting requires Matplotlib. The scripts write to `build/`, keeping the submitted [measurements](results/measurements) and [figures](results/plots) intact.

To redraw the graphs and calculate the timing tables from the submitted data, run

```sh
python3 scripts/plot_performance.py --published
```

To repeat the benchmarks, replace the two numbers below with your machine's physical and logical core counts. Run the suite on an otherwise idle machine. Each configuration runs five times.

```sh
python3 scripts/measure.py 3 3
python3 scripts/plot_performance.py
```

Add `--only D1` through `--only D5` to the measurement command to run one section. Plotting local results requires all five sections. In D5 the labels give the mode, delay in milliseconds, interval K and queue limit Q.

Both binaries accept `--benchmark --fixed-days` to print elapsed loop seconds without daily output. The parallel binary also accepts `--batch-workers R` to time 32 fixed-length runs using R pools of `--threads T` workers. All 32 grids are prepared before that timer starts. Use a modest grid size as in the D4 script.

## Part E · Epidemiology

```sh
python3 scripts/epidemiology.py
python3 scripts/plot_epidemics.py
```

The first command runs 110 simulations to extinction and rejects incomplete runs. It writes per-seed records, statistics and daily trajectories under `build/`. The optional serial `--mode frontier` visits only cells that may change, which speeds up long outbreaks.

The second command plots the grid, interventions and well-mixed SIR comparison. The SIR model uses Euler steps of 0.1 day and stops when the daily infected count falls below 0.01. To export the numerical solution separately, run `python3 scripts/sir.py`. For headless systems set `MPLBACKEND=Agg`.
