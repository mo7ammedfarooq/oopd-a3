# OOPD Assignment 3 — Experimental results

## Experimental setup

The original experiments used C++17 on a Mac with eight physical and eight logical cores. Unless specified, parallel runs used the thread pool. The reported times predate the initialization optimization. The figures in Part D use the original means, since the raw repetitions were unavailable.

The original checks compared the sequential implementation against strips, blocks and interleaved rows using 1, 2, 3, 4, 7, 8 and 16 threads. The checksums matched. The automated suite in `tests/test_simulation.py` provides a separate check of every daily CSV field on a small grid.

## C.2 Asynchronous parameter sweep

The sweep combines three transmission probabilities (0.04, 0.08, 0.12), two vaccination fractions (0, 0.2) and three seeds (1, 2, 3). Three workers completed all 18 runs. Each row in `sweep_results.csv` records the run ID, parameters, peak infected fraction and day, cumulative infections, deaths and days simulated. Compare runs by ID because completion order varies.

In the original one-second test with two workers, 200 days and ten initial infections, ten runs finished. Runs 11–18 never started. The deadline prevents new starts and allows active runs to finish, so elapsed time can exceed the limit.

# Part D – Performance and Parallelisation Experiments

## D1. Strong Scaling

Strong scaling was tested using a fixed workload of N=4000 and 200 simulation days. The number of threads was varied from 1 to 16. Each configuration was executed three times, and the average execution time was calculated.

| Threads | Mean execution time (s) | Speedup | Efficiency |
|---:|---:|---:|---:|
| 1 | 47.573 | 1.000 | 100% |
| 2 | 27.957 | 1.702 | 85.1% |
| 4 | 20.953 | 2.270 | 56.8% |
| 8 | 18.287 | 2.602 | 32.5% |
| 16 | 18.453 | 2.578 | 16.1% |

The execution time decreased as the number of threads increased up to 8 threads. However, increasing the number of threads to 16 did not improve performance. In fact, the execution time increased slightly.

The best measured speedup was approximately 2.60 using 8 threads. This is lower than the ideal linear speedup because some parts of the simulation cannot be parallelised. Memory access, cache contention and thread scheduling overhead also affect performance.

The machine has 8 physical and 8 logical cores. Therefore, using more than 8 threads does not provide additional processing resources and can introduce further overhead.

For speedup S and thread count T, the Karp–Flatt fraction is (1/S − 1/T)/(1 − 1/T). Using the mean times above gives 0.175, 0.254, 0.296 and 0.347 at 2, 4, 8 and 16 threads. Holding the two-thread fraction constant in Amdahl’s law predicts about 4.4× at 16 threads, compared with 2.58× measured. The widening gap is consistent with overhead that grows with thread count. Overall, the experiment shows that parallelisation improves performance, but the improvement is limited by serial work and hardware resources.

![d1 speedup](plots/d1_speedup.png)

![d1 efficiency](plots/d1_efficiency.png)

## D2. Weak Scaling

Weak scaling was tested by increasing the grid size along with the number of threads. The workload per thread was kept approximately constant. Each simulation ran for 200 days.

| Threads | Grid size N | Execution time (s) | Weak scaling efficiency |
|---:|---:|---:|---:|
| 1 | 1000 | 3.02 | 100% |
| 2 | 1414 | 3.80 | 79.47% |
| 4 | 2000 | 5.07 | 59.57% |
| 8 | 2828 | 8.63 | 35.00% |
| 16 | 4000 | 16.47 | 18.34% |

Ideally, execution time should remain approximately constant when the workload per thread is kept constant. However, the execution time increased as the number of threads and grid size increased.

This indicates that the simulation does not achieve ideal weak scaling. The larger grids increase memory requirements and memory-access costs. Communication and scheduling overhead also become more significant as the number of threads increases.

The results show that maintaining constant work per thread does not guarantee constant execution time, particularly for a memory-intensive simulation.

![d2 weak scaling](plots/d2_weak_scaling.png)

## D3. Chunk Size, Partitioning and Parallelisation Overhead

### D3.1 Chunk Size

The chunk size was varied while keeping the grid size at N=4000 and the number of threads at 8.

| Chunk size | Execution time (s) |
|---:|---:|
| 8 | 17.35 |
| 16 | 17.22 |
| 32 | 16.85 |
| 64 | 16.96 |
| 128 | 16.81 |
| 256 | 16.82 |
| 512 | 19.25 |

The best measured result was obtained with a chunk size of 128. A chunk size of 256 gave almost the same performance. However, a chunk size of 512 increased execution time.

Smaller chunks can increase scheduling overhead because more tasks need to be distributed. Larger chunks reduce scheduling overhead but may reduce load balancing. Therefore, an appropriate chunk size provides a balance between these two factors.

![d3 chunks](plots/d3_chunks.png)

### D3.2 Partitioning Strategy

Three partitioning strategies were compared using N=4000, 8 threads and chunk size 128.

| Partitioning strategy | Execution time (s) |
|---|---:|
| Strips | 16.81 |
| Blocks | 16.84 |
| Interleaved | 16.99 |

The three strategies produced very similar execution times. Strips performed slightly better, followed closely by blocks. Interleaved partitioning was marginally slower.

The differences are small, so these results do not establish a significant performance advantage for one partitioning strategy. The measurements suggest that partitioning choice has a limited effect for this particular configuration.

![d3 partitions](plots/d3_partitions.png)

### D3.3 Sequential, Thread-per-day and Thread Pool

The sequential implementation, thread-per-day implementation and thread-pool implementation were compared for different grid sizes.

| Grid size N | Sequential (s) | Thread-per-day, 8 threads (s) | Thread pool, 8 threads (s) |
|---:|---:|---:|---:|
| 50 | Below timer resolution | Not measured | 0.022 |
| 100 | 0.020 | 0.200 | 0.030 |
| 200 | 0.090 | 0.262 | 0.070 |
| 500 | 0.616 | 0.388 | 0.268 |
| 1000 | 2.358 | 1.140 | 0.996 |

For smaller grid sizes, the sequential implementation performed better because parallelisation overhead was larger than the computational work.

The thread-per-day implementation creates and joins threads repeatedly. This introduces considerable overhead, particularly for smaller simulations.

The thread-pool implementation performed better than thread-per-day because it reuses worker threads rather than repeatedly creating new ones. For larger grids, parallel execution became beneficial.

The results indicate that the thread pool is more efficient than creating threads for every simulation day. The crossover between sequential and parallel execution depends on the workload size.

![d3 sequential pool](plots/d3_sequential_pool.png)

## D4. Parallel Independent Simulations

This experiment compared different ways of distributing 32 independent simulation runs across 8 workers. Each configuration used the same total number of workers.

| Configuration | Execution time (s) | Throughput (runs/s) |
|---|---:|---:|
| 1 × 8 | 76.13 | 0.420 |
| 2 × 4 | 42.13 | 0.760 |
| 4 × 2 | 26.98 | 1.186 |
| 8 × 1 | 21.50 | 1.488 |

The first number represents the number of simulations running concurrently, while the second represents the workers assigned to each simulation.

The 8 × 1 configuration performed best, completing all 32 runs in 21.50 seconds with a throughput of approximately 1.488 runs per second.

This suggests that distributing workers across independent simulations is more effective than assigning most workers to a single simulation for this workload. Running independent simulations concurrently also reduces the need for coordination within each individual simulation.

All 32 runs completed successfully in every configuration.

![d4 throughput](plots/d4_throughput.png)

## D5. Blocking vs Asynchronous Snapshot I/O

This experiment investigated the effect of writing simulation snapshots synchronously and asynchronously. The simulation used N=1000, 200 days, 8 threads and a snapshot interval of K=10 for the baseline snapshot configurations.

Artificial write latency was introduced to observe the effect of slow I/O.

| Configuration | Execution time (s) |
|---|---:|
| No snapshots | 1.28 |
| Blocking, K=10, 200 ms latency | 5.86 |
| Async, K=10, Q=2, 200 ms latency | 2.51 |
| Async, K=10, Q=1, 200 ms latency | 4.73 |
| Async, K=10, Q=4, 200 ms latency | 1.46 |
| Async, K=5, Q=4, 200 ms latency | 2.49 |
| Async, K=20, Q=4, 200 ms latency | 1.65 |
| Async, K=10, Q=4, zero latency | 1.16 |

Here, K represents the number of days between snapshots, and Q represents the maximum number of pending asynchronous writes.

Blocking snapshot writing was significantly slower because the simulation had to wait for each snapshot write to finish. Asynchronous writing allowed the simulation to continue while snapshot data was written in the background.

With Q=2, asynchronous writing reduced execution time from 5.86 seconds to 2.51 seconds, a reduction of approximately 57.2%. The best result was obtained with Q=4, which completed in 1.46 seconds.

With Q=1, the queue filled more easily, causing the simulation to wait for pending writes. Increasing the queue size allowed more I/O operations to overlap with simulation computation, although it also required more memory for copied grids.

Increasing snapshot frequency to K=5 increased the amount of writing and execution time. Increasing the interval to K=20 reduced the number of snapshots and the associated overhead.

The zero-latency asynchronous result was slightly faster than the no-snapshot result. This small difference is likely due to measurement variation rather than a real performance improvement.

Overall, asynchronous snapshot writing improved performance when I/O latency was significant. However, if the writer cannot keep up with the simulation, the queue fills and the simulation must wait.

![d5 io](plots/d5_io.png)

# Part E — Epidemiological experiments

## E.1 Default epidemic

I ran the default model with 10 different seeds. For this experiment I used a grid of size N=500 (250000 cells). β was set to 0.08, infectious period was set to 7 days and mortality probability was set to 0.01. The lockdown factor was set to 0.3, with lockdown being activated once the percentage of infected individuals reached above 0.02. Lockdown would be deactivated if the percentage of infected individuals fell below 0.005. There was no mask reduction.

| Metric | Mean ± sample SD |
|---|---:|
| Peak infections | 5,238.4 ± 64.4 |
| Peak day | 245.6 ± 80.2 |
| Duration (days) | 796.1 ± 136.2 |
| Deaths | 2,373.9 ± 51.8 |

As the lockdown was active, the effective transmission rate changed from 0.08 to 0.024. This can be seen by multiplying the original transmission rate by the lockdown factor (0.08 × 0.3 = 0.024).

An important aspect of this model is that it takes the form of a grid. Each individual can only become infected from the 8 surrounding cells (including diagonals). It does not assume that every individual can interact with every other individual.

## E.2 Varying Transmission Probability

Three different transmission probabilities were used with 10 seeds. A grid size of N=500 was used with a maximum run time of 2000 days. Any simulations with still infected individuals at day 2000 were considered incomplete.

|β|Observed days (mean ± SD)|Completed|
|---|---|---|
|0.02|41.40±21.08|10/10|
|0.03|115.10±43.17|10/10|
|0.04|1881.00±261.30|2/10|

The 2,000-day cap censors unfinished runs. The mean observed duration therefore understates the time to extinction for β=0.04.

All simulations completed for β=0.02 and β=0.03. For β=0.04 only 2 simulations completed with 8 remaining open at day 2000.

This shows that for this grid size, initial conditions and interventions there is a large difference between β=0.03 and β=0.04. This means that this is a range of possible values for this set up, rather than a critical value for all epidemic models.

## E.3 Vaccination

A range of vaccination fractions were tested, 0-0.8. Ten seeds were used with a grid size of N=500 and β=0.08.

|Vaccinated fraction|Mean peak (%)|Mean peak day|Completed|Mean recovered + dead|
|---|---|---|---|---|
|0|2.0954|245.6|10/10|236,463.5|
|0.2|1.2850|254.8|10/10|189,073.9|
|0.4|0.0404|50.5|10/10|1,301.1|
|0.6|0.0119|6.9|10/10|69.9|
|0.8|0.0072|5.4|10/10|22.7|

There was a decrease in the peak number of infected individuals as well as a decrease in the total number of infected throughout the simulations. There was a large difference between the fractions of 0.2 and 0.4. With a vaccinated fraction of about 40%, there was a strong suppression effect.

This is an estimate for this setup. It is not an accurate value for a herd immunity threshold as it is dependent on the grid, local infections, lockdown and random seeds.

## E.4 Masks vs Lockdown

Four different scenarios were tested with 10 seeds. These included the base model, masks only, lockdown only and masks + lockdown. A grid size of N=500 and β=0.08 were used.

|Scenario|Peak (%) ± SD|Peak day ± SD|Deaths ± SD|Completed|
|---|---|---|---|---|
|Base|2.49±0.19|175.30±36.33|2486.70±39.09|10/10|
|Masks|0.22±0.05|389.40±140.95|648.90±189.40|2/10|
|Lockdown|2.01±0.01|115.20±12.02|469.60±67.76|10/10|
|Both|0.22±0.05|389.40±140.95|648.90±189.40|2/10|

There was a large reduction in the peak number of infected individuals from the masks. There was no difference in masks only and masks + lockdown. The peak never exceeded 2% which is the cut off for activating lockdown within the model. Therefore the lock down will never be activated automatically.

For the lockdown only scenario there was a reduction in the average number of deaths. However the average day of peak was earlier than the base model (115 compared to 175). This suggests that there is no delay in the peak caused by lockdown.

It is also important to note that only 2/10 masks and 2/10 masks + lockdown scenarios completed by day 2000. This means the number of deaths are the numbers recorded at the maximum simulation time.

## E.5 Grid Model vs Standard SIR Model

A standard SIR model was also used, with a separate death category. This was solved using an explicit method with Δt=0.1. The following parameters were used:

Population: N=250,000
Initial infected = I(0)=10
Initial susceptible = S(0)=249,990
Transmission rate (homogeneous mixing) = β_SIR=0.64 ≈ 8 × 0.08
Removal rate = γ=1/7 per day
Mortality rate = μ=0.01 of removables
The SIR model had a peak of 111,042 infected individuals (approx. 44.4% of population) at day 24. By day 146 the values were S=2,863, I≈0, R=244,666 and D=2,471.

The grid model had an average peak of 5,238 individuals (approx. 2.10% of population) at day 245.6. An average of 2,373.9 deaths occurred and the average time until completion was 796.1 days.

Therefore there was a much quicker and larger peak in the SIR model. However this is not a fair comparison as the SIR model makes different assumptions to the grid model. The SIR model assumes homogeneous mixing whereas the grid model assumes only neighbour cells can become infected. The grid model has an effective transmission probability that varies depending on whether lockdown is activated (0.08 to 0.024). Whereas the SIR model uses a constant transmission rate.

The restrictions placed on the model due to the spatial nature, local clustering and lockdown mean the graphs are very different. The β_SIR value was an approximation to relate the contact rate to the grid model. It does not make the models equal.
