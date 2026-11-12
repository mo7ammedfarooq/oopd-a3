**OOPD Assignment 3 – Experimental Results and Discussion**

**Experimental Setup**

This project has been coded in C++17 and ran on a Mac with 8 physical and logical cores. Unless stated otherwise, the parallel programs were run using the re-usable thread pool. The timings reported in this report are those produced by these experimental runs and could vary depending on what machine it was run on and the load of the system.

For vrification, the seuential implementation was used as my baseline. This was compared to the parallel programs. I ran 1, 2, 3, 4, 7, 8 and 16 threads along with stip, square block and interleave row partitioning. All combinations gave the same results or checksums.

**C.2 Asynchronous Parameter Sweep**
The parameter sweep will run multiple independent simulations. For each simulation the data will be stored relating to:
Run ID.
Transmission probability (β).
Fraction vaccinated.
Seed.
Maximum infection level.
Day of maximum infection.
Total number of infections.
Number of deaths.
Length of the simulation.

The default parameter sweep was set up to run 18 simulations with the following parameters:

β = 0.04, 0.08, 0.12.
Fraction vaccinated = 0, 0.2.
Seed = 1, 2, 3.
Three workers were used and all 18 simulations ran correctly. These results were stored in a CSV file called sweep_results.csv. The results are not in order of submission of the simulations but in order of completion. This is expected as some simulations will take longer than others.

The time limit was also tested. A population of 300, simulation length of 200 days, initial infections of 10, two workers and a time limit of 1 second. 10 simulations were completed within the time limit. The remaining simulations (11-18) did not start. Any simulations that had been started were allowed to finish. Any remaining simulations were not started and reported as missing. 

**D - Performance Experiments**
**D.1: Strong scaling**
This experiment used a problem size of N=4000 with the simulation run for 200 days. Parameters were set with seed = 42, initial infections = 10, strips, thread pool, no snapshots. Three runs were performed for each number of threads and the average runtime calculated.

**Threads Avg Runtime (s) Speedup Efficiency**
1 47.573 1.000 100.0%
2 27.957 1.702 85.1%
4 20.953 2.270 56.8%
8 18.287 2.602 32.5%
16 18.453 2.578 16.1%
It can be seen that increasing the number of threads up to 8 gives an improvement in performance. After this point, the average runtime does not improve and using 16 threads gives a slight increase in the simulation time. This suggests that increasing the number of threads will not always improve the performance of the program and can cause problems when the CPU has a lot of work to do.

Karp Flatt effective serial fraction was calculated:

**Threads Karp-Flatt Fraction**
2       0.1753
4       0.2539
8       0.2964
16      0.3471
As the number of threads increases so does the effective serial fraction. This is due to additional overhead and contention on the system resources in addition to any serial computations.

Using the 2 thread value of 0.1753, Amdahl’s law would predict a speedup of approximately 1.702, 2.621, 3.592 and 4.408 for 2, 4, 8 and 16 threads respectively. The actual results show less of a speedup. This can be attributed to memory bandwidth, cache effects, scheduling and oversubscription.

_plots/d1_speedup.png
plots/d1_efficiency.png_

**D.2 Weak Scaling**
When increasing the number of threads, I increased the size of the grid to maintain around one million cells of work per thread. The simulations were run using 200 days, seed 42, strips, thread pool and without taking any snapshots.

**Threads	Grid N	Approx Cells	Runtime (s)	Weak Scaling Efficiency**
1	1000	1.00M	3.02	100.00%
2	1414	2.00M	3.80	79.47%
4	2000	4.00M	5.07	59.57%
8	2828	8.00M	8.63	35.00%
16	4000	16.00M	16.47	18.34%
The idea of weak scaling is to maintain a near constant runtime by increasing the grid size with the number of threads. My results show the runtime increasing from 3.02 seconds on one thread to 16.47 seconds on 16 threads. This is also shown by the decrease in efficiency as the problem increases.

A likely cause for this is the increase in memory accesses as the grid gets larger. Increasing the number of threads doesn’t increase the memory bandwidth and cache size as much which causes larger workloads to not be able to maintain ideal weak scaling.

_plots/d2_weak_scaling.png_

**D.3.3 Serial, threads per day and thread pool**
The following averages were measured over multiple runs of 200 days with a seed value of 42 and 10 initial infections.

Grid N Serial (s) Threads per day (8 threads) Thread pool (8 threads)
100 0.020 0.200 0.030
200 0.090 0.262 0.070
500 0.616 0.388 0.268
1000 2.358 1.140 0.996
The smaller grids do not have a sufficient amount of work meaning that the overhead cannot be overcome. The threads per day implementation is very slow due to constant creation and joining of threads. The thread pool removes most of this overhead.

The thread pool was slower than the serial implementation for N = 100 but slightly faster for N = 200. For N = 500 and 1000 it was clearly faster. We can see that there is a crossover somewhere between N = 100 and N = 500. However, the results for N = 200 are very similar meaning that we can consider an approximate crossover.

For grid size N = 50 the serial implementation had a run time less than the precision of the timer (0.00 seconds). The thread pool however had an average run time of approximately 0.022 seconds. Again this shows how parallelism does not help for very small amounts of work.

Plot: plots/d3_sequential_pool.png

**D.4 Parallel Simulations vs Parallel Simulation**
This experiment ran 32 simulations and had a constant total worker thread budget of 8. The number of workers was varied so that different numbers of simulations can run in parallel.

**Concurrent Simulations | Workers/ Simulation | Total Time (s) | Throughput (sim/s)**
1 | 8 | 76.13 | 0.420
2 | 4 | 42.13 | 0.760
4 | 2 | 26.98 | 1.186
8 | 1 | 21.50 | 1.488
This resulted in the best throughput with 8 simulations running at once with only one worker per simulation. As each simulation is independent, it is possible to run several simulations at the same time avoiding some overhead in splitting one simulation into multiple workers.

This will depend on the workload and the machine used. If a different grid size is used or different simulation lengths then the optimal distribution may change.

_ plots/d4_throughput.png_

**D.5 Minimising the impact of snapshot I/O**
For this experiment N was set to 1000, 200 days were simulated, there were 8 workers in the thread pool, and there were 128 chunks. The default value of K was 10 resulting in 20 snapshots. Unless otherwise stated, an artificial delay of 200ms was added.

**Mode K Q Latency (ms) Time (s)**
No snapshots — — — 1.28
Blocking 10 — 200 5.86
Async 10 1 200 4.73
Async 10 2 200 2.51
Async 10 4 200 1.46
Async 5 4 200 2.49
Async 20 4 200 1.65
Async 10 4 0 1.16
The blocking mode took 5.86 seconds to complete. However, using async mode with a queue size of 2, the simulation only took 2.51 seconds to run reducing the time by roughly 57.2%. The queue size of 4 reduced the time even further to 1.46 seconds which is almost identical to the no snapshots time. The queue size of 1 meant that the simulation would wait more often for the first write to complete.

Increasing the frequency of snapshots (K=5) increased the amount of writing and increased the time. Increasing the queue size hides more of the I/O delay but increases the number of grids that have to be copied. Having zero latency in async mode meant the simulation ran a little quicker than when no snapshots were taken. This is likely to be due to the variance in measurements.

Overall the async mode was useful as it allowed for output to the files whilst the simulation was running. However if the writer cannot keep up the queue will fill up.

_plots/d5_io.png_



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

The Karp-Flatt metric also indicates increasing parallel overhead as the thread count increases. Overall, the experiment shows that parallelisation improves performance, but the improvement is limited by serial work and hardware resources.

_plots/d1_speedup.png_

_plots/d1_efficiency.png_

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

_plots/d2_weak_scaling.png_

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

_plots/d3_chunks.png_

### D3.2 Partitioning Strategy

Three partitioning strategies were compared using N=4000, 8 threads and chunk size 128.

| Partitioning strategy | Execution time (s) |
|---|---:|
| Strips | 16.81 |
| Blocks | 16.84 |
| Interleaved | 16.99 |

The three strategies produced very similar execution times. Strips performed slightly better, followed closely by blocks. Interleaved partitioning was marginally slower.

The differences are small, so these results do not establish a significant performance advantage for one partitioning strategy. The measurements suggest that partitioning choice has a limited effect for this particular configuration.

_plots/d3_partitions.png_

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

_plots/d3_sequential_pool.png_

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

_plots/d4_throughput.png_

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

_plots/d5_io.png_

**Epidemiological Experiments:**

Default Epidemic
I ran the default model with 10 different seeds. For this experiment I used a grid of size N=500 (250000 cells). β was set to 0.08, infectious period was set to 7 days and mortality probability was set to 0.01. The lockdown factor was set to 0.3, with lockdown being activated once the percentage of infected individuals reached above 0.02. Lockdown would be deactivated if the percentage of infected individuals fell below 0.005. There was no mask reduction.

Metric Mean (± sample SD)
Max number of infected 5238.4(±64.4) people
Day of max infection 245.6(±80.2) days
Length of epidemic 796.1(±136.2) days
Total deaths 2373.9(±51.8) people
As the lockdown was active, the effective transmission rate changed from 0.08 to 0.024. This can be seen by multiplying the original transmission rate by the lockdown factor (0.08 0.3 = 0.024).

An important aspect of this model is that it takes the form of a grid. Each individual can only become infected from the 8 surrounding cells (including diagonals). It does not assume that every individual can interact with every other individual.

_plots/e1_grid_and_sir.png_

**E.2 Varying Transmission Probability**
Three different transmission probabilities were used with 10 seeds. A grid size of N=500 was used with a maximum run time of 2000 days. Any simulations with still infected individuals at day 2000 were considered incomplete.

β Mean±SD Time until completion Completed
0.02 41.40±21.08 10/10
0.03 115.10±43.17 10/10
0.04 1881.00±261.30 2/10
All simulations completed for β=0.02 and β=0.03. For β=0.04 only 2 simulations completed with 8 remaining open at day 2000.

This shows that for this grid size, initial conditions and interventions there is a large difference between β=0.03 and β=0.04. This means that this is a range of possible values for this set up, rather than a critical value for all epidemic models.

**E.3 Vaccination**
A range of vaccination fractions were tested, 0-0.8. Ten seeds were used with a grid size of N=500 and β=0.08.

**Fraction Vaccinated Mean Peak Infected (%) Mean Day Peak Completed Mean Total Infected (Recovered + Dead)**
0 2.0954 245.6 10/10 236,463.5
0.2 1.2850 254.8 10/10 189,073.9
0.4 0.0404 50.5 10/10 1,301.1
0.6 0.0119 6.9 10/10 69.9
0.8 0.0072 5.4 10/10 22.7
There was a decrease in the peak number of infected individuals as well as a decrease in the total number of infected throughout the simulations. There was a large difference between the fractions of 0.2 and 0.4. With a vaccinate fraction of about 40%, there was a strong suppression effect.

This is an estimate for this setup. It is not an accurate value for a herd immunity threshold as it is dependant on the grid, local infections, lockdown and random seeds.

_plots/e3_vaccination.png_

**E.4 Masks vs Lockdown**
Four different scenarios were tested with 10 seeds. These included the base model, masks only, lockdown only and masks + lockdown. A grid size of N=500 and β=0.08 were used.

Scenario Mean Peak Infected (%) ± SD Mean Day Peak ± SD Mean Final Deaths ± SD Completed
Base 2.49±0.19 175.30±36.33 2486.70±39.09 10/10
Masks 0.22±0.05 389.40±140.95 648.90±189.40 2/10
Lockdown 2.01±0.01 115.20±12.02 469.60±67.76 10/10
Both 0.22±0.05 389.40±140.95 648.90±189.40 2/10
There was a large reduction in the peak number of infected individuals from the masks. There was no difference in masks only and masks + lockdown. The peak never exceeded 2% which is the cut off for activating lockdown within the model. Therefore the lock down will never be activated automatically.

For the lockdown only scenario there was a reduction in the average number of deaths. However the average day of peak was earlier than the base model (115 compared to 175). This suggests that there is no delay in the peak caused by lockdown.

It is also important to note that only 2/10 masks and 2/10 masks + lockdown scenarios completed by day 2000. This means the number of deaths are the numbers recorded at the maximum simulation time.

_plots/e4_interventions.png_

**E.5 Grid Model vs Standard SIR Model**
A standard SIR model was also used, with a separate death category. This was solved using an explicit method with Δt=0.1. The following parameters were used:

Population: N=250,000
Initial infected = I(0)=10
Initial susceptible = S(0)=249,990
Transmission rate (homogeneous mixing) = β_SIR=0.64 ≈ 80.08
Removal rate = γ=1/7 per day
Mortality rate = μ=0.01 of removables
The SIR model had a peak of 111,042 infected individuals (approx. 44.4% of population) at day 24. By day 146 the values were S=2,863, I≈0, R=244,666 and D=2,471.

The grid model had an average peak of 5,238 individuals (approx. 2.10% of population) at day 245.6. An average of 2,373.9 deaths occurred and the average time until completion was 796.1 days.

Therefore there was a much quicker and larger peak in the SIR model. However this is not a fair comparison as the SIR model makes different assumptions to the grid model. The SIR model assumes homogeneous mixing whereas the grid model assumes only neighbour cells can become infected. The grid model has an effective transmission probability that varies depending on whether lockdown is activated (0.08 to 0.024). Whereas the SIR model uses a constant transmission rate.

The restrictions placed on the model due to the spatial nature, local clustering and lockdown mean the graphs are very different. The β_SIR value was an approximation to relate the contact rate to the grid model. It does not make the models equal.

_plots/e1_grid_and_sir.png_
