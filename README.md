# Parallel Pandemic Simulation

[Launch EpidemicLab](https://epidemic-lab-taupe.vercel.app) · [Technical report](answers.md)

A C++17 simulation engine for studying how thread scheduling, work partitioning and disk I/O affect performance. For a fixed seed, the serial and parallel implementations produce byte-identical daily CSVs across 42 tested configurations.

![Two simulations with the same seed over 160 days. The adaptive lockdown reduces the peak number infected.](results/plots/comparison.gif)

**One seed, two policies.** Both panels start with ten infections on a 120 × 120 grid. The right panel cuts transmission by 70% above 2% infected and restores it below 0.5%. The curves share a scale. Peak infections over 160 days were 1,757 and 351 in this illustrative run (seed 42, β = 0.12). This educational model is unsuitable for public health forecasting.

## EpidemicLab · Interactive simulator

Run `npm ci && npm run dev` with Node 24. The React and TypeScript dashboard opens on day 40 of a reproducible outbreak. Reset for day zero, adjust interventions, compare opposite lockdown policies with the same seed, or export daily counts as CSV. Playback stops at extinction or day 365. The benchmarks tab displays recorded native measurements.

Open **Parallel Lab** to compare sequential WebAssembly, one new Web Worker per chunk each day and a persistent worker pool. Choose strips, blocks or interleaved rows. Colors show actual worker assignments for the selected mode. All modes run on the same seeded grid and are checked cell by cell after every day. The lab reports single-run times including dispatch and worker startup. Compare multiple runs before drawing conclusions. Shared buffers are used when cross-origin isolation is available, with message passing elsewhere.

### Explore the labs

| View | What to try |
| --- | --- |
| Async Lab | Vary latency, interval and queue capacity. Compare 60 days with no output, blocking writes and bounded asynchronous writes to IndexedDB. Download the final PPM snapshot. |
| Experiments | Run 18 combinations across three transmission rates, two vaccination levels and three seeds. Cancel pending work or set a time limit. Export results in completion order. Active infections at day 180 indicate a capped run. |
| Benchmarks | Inspect measured strong and weak scaling from the native CSVs. Adjust the assumed serial fraction to explore Amdahl and Gustafson predictions and compare Karp–Flatt estimates. |
| SIR | Compare the grid with a well-mixed model starting from the same initial counts. Change parameters on Simulation and return to SIR to recompute. |
| Architecture | Pause the illustrative worker timeline to see how two buffers exchange roles after synchronization. |

The Simulation and Compare tabs use single-threaded WebAssembly. It shares the native random-number functions and uses no backend. Run `make pandemic && node tests/web.mjs` to check daily population counts against the native simulator. The checked-in `public/model.wasm` can be rebuilt with `make wasm` using Zig 0.13.0. Rebuild it after editing the browser model or shared random functions.

To deploy on Vercel, import this repository at its root with the Vite preset. The build command is `npm run build` and the output directory is `dist`. No environment variables are needed.

## Try the native engine locally

```sh
make -j2 test
make benchmark
```

The benchmark verifies every daily CSV field against the serial reference before measuring one, two and four workers. It fixes the workload at 1,000 × 1,000 cells, 50 days and 32 chunks. It reports medians and ranges over five runs relative to one pool worker. No Python packages are required for these two commands.

To regenerate the animation, install Pillow 9.1+ and the DejaVu Sans fonts, then run `make demo`. The renderer checks each snapshot against the daily infection count and writes `build/comparison.gif`.

## Engineering decisions

- **Determinism.** Hashing the seed, day, cell and decision type makes each random draw independent of thread scheduling. Workers read a shared grid, write disjoint regions of a second grid and return local counts.
- **Parallel execution.** A reusable worker pool and a thread-per-day implementation support row strips, rectangular blocks and interleaved rows. The coordinator waits before swapping buffers.
- **Bounded I/O.** Each asynchronous snapshot owns its grid copy. When the queue fills, the simulator waits for the oldest write to limit memory use.

## Measured performance

| Experiment | Median result over five runs |
| --- | --- |
| 16 million cells × 200 days | Two pool workers reduced loop time from 11.23 s to 8.54 s (1.31× speedup over one worker). |
| Six snapshots with 20 ms simulated latency per write | Four pending asynchronous writes reduced elapsed time from 164.5 ms blocking to 69.4 ms (58% lower). |
| 32 independent simulations | Three concurrent single-worker runs achieved 121 runs/s versus 79 runs/s for one three-worker run at a time. |

The benchmark host exposed three logical CPUs with a two-CPU quota. Four and six workers were slower than two on the largest grid. The [technical report](answers.md) covers the scaling limits, [raw measurements](results/measurements) and [110 epidemic runs](results/epidemics.md).

## Repository layout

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

The [GitHub Actions workflow](.github/workflows/ci.yml) runs the tests with GCC and Clang on pushes and pull requests. A separate Clang job runs AddressSanitizer and UndefinedBehaviorSanitizer. Tests use temporary directories and small grids. They check daily population counts, checksums, snapshot contents, sweep results and failure handling.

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

## Project history

Originally developed for OOPD Assignment 3. Use `main` for the complete assignment. Each milestone branch follows the pattern `part-<letter>-<topic>` and preserves the original work for that stage.

- [`part-a-sequential-simulation`](https://github.com/mo7ammedfarooq/parallel-pandemic-simulation/tree/part-a-sequential-simulation)
- [`part-b-multithreading`](https://github.com/mo7ammedfarooq/parallel-pandemic-simulation/tree/part-b-multithreading)
- [`part-c-asynchronous-programming`](https://github.com/mo7ammedfarooq/parallel-pandemic-simulation/tree/part-c-asynchronous-programming)
- [`part-d-performance-analysis`](https://github.com/mo7ammedfarooq/parallel-pandemic-simulation/tree/part-d-performance-analysis)
- [`part-e-epidemiology`](https://github.com/mo7ammedfarooq/parallel-pandemic-simulation/tree/part-e-epidemiology)
