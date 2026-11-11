# Pandemic Simulation

A C++17 pandemic simulation project developed for the Object-Oriented Programming and Design (OOPD) assignment.

## Project Overview

The project simulates the spread of an epidemic across a population using a grid-based model. It explores sequential and parallel execution, asynchronous operations, and different simulation parameters.

## Implementation

- Sequential simulation.
- Parallel simulation using multiple threads and different partitioning strategies.
- Asynchronous snapshot generation.
- Asynchronous parameter sweeps.
- Performance experiments covering scaling, workload distribution, and I/O overhead.
- Epidemic experiments examining transmission, vaccination, and interventions.

## Source Files

- `main.cpp` – Main simulation implementation.
- `Person.h` – Person-related definitions.
- `Simulation.h` – Simulation-related definitions.
- `main_part_a.cpp` – Sequential implementation.
- `plot_*.py` – Scripts for generating experiment plots.
- `run_d1.sh` – Script for the D1 performance experiment.

## Build

Requires a C++17-compatible compiler.

```bash
g++ -std=c++17 -pthread main.cpp -o pandemic
