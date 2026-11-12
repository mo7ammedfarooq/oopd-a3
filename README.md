# Pandemic Simulation

A C++17 pandemic simulation project developed for the Object-Oriented Programming and Design (OOPD) assignment.

## Project Overview

The project simulates the spread of an epidemic across a two-dimensional grid. It explores sequential execution, multithreading, thread pools, asynchronous operations, performance scaling and epidemiological interventions.

## Implementation – Parts A to E

- **Part A:** Sequential pandemic simulation.
- **Part B:** Parallel simulation using multithreading and different work partitioning strategies.
- **Part C:** Thread-pool implementation, asynchronous snapshot writing and parameter sweeps.
- **Part D:** Performance experiments covering strong scaling, weak scaling, chunk sizes, partitioning, independent simulations and snapshot I/O.
- **Part E:** Epidemiological experiments covering transmission probability, vaccination, masks, lockdown and comparison with a standard SIR model.

## Source Files

- `main.cpp` – Main simulation implementation.
- `main_part_a.cpp` – Sequential implementation.
- `Person.h` – Person-related definitions.
- `Simulation.h` – Simulation-related definitions.
- `Makefile` – Build and execution commands.
- `answers.md` – Experiment results and analysis.
- `plot_*.py` – Scripts for generating experiment plots.
- `run_d1.sh` – D1 performance experiment script.

## Requirements

- C++17-compatible compiler
- POSIX threads support
- Make

## Build

Compile the project using:

```bash
make
```

Alternatively:

```bash
g++ -std=c++17 -pthread -Wall -Wextra -O2 main.cpp -o pandemic
```

## Run

Run the simulation using:

```bash
make run
```

Display available command-line options:

```bash
./pandemic --help
```

Example with a thread pool:

```bash
./pandemic --N 100 --days 30 --mode pool --threads 4 --chunks 16
```

## Clean

Remove compiled executables:

```bash
make clean
```

## Experiment Results

Experiment descriptions, measurements, tables and analysis are provided in `answers.md`. Generated CSV data, snapshots and plots are maintained separately for the assignment submission.
