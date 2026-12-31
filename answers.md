# Parallel and asynchronous simulation of pandemic spread

## A and B · Correctness and synchronization

A day's update reads a single, immutable grid. A task writes only the corresponding positions in the second grid. Adjacent strips, blocks and interleaved rows may read the same neighbours, but their output cells never overlap. Each task owns its counts. The coordinator joins all threads or retrieves every future before combining counts, swapping buffers and deciding the next day's lockdown status. This ordering also makes the decision from day zero effective on day one.

The hash input includes the seed, day, cell index and decision stream. Stream 0 governs infection, 1 governs death, 2 selects vaccinations and 3 ranks initially susceptible candidates. A different worker schedule therefore leaves each decision unchanged. The checksum incorporates both state and infection age.

An interior run of 64 susceptible cells can skip individual updates when its entire one-cell border is also susceptible. No infection can reach it today. Since no state ever changes back to susceptible, both buffers already contain the right values. We still count all 64 cells. For the longer Part E runs the serial frontier mode instead visits infected cells and their susceptible neighbours, keeps one copy of each candidate and updates the checksum by removing old and adding new cell hashes. It uses the same cell rule. This mode is excluded from performance comparisons.

The automated matrix compares all CSV bytes against Part A for T = 1, 2, 3, 4, 7, 8 and 16, three partitions and two threading modes. C equals T for these 42 cases. Separate cases check C greater than T, uneven divisions, empty regions, the frontier and population conservation. A thread per chunk makes interleaving use stride C. A pool schedules these same logical chunks on T workers.

## C1 · Snapshot ownership and backpressure

The blocking writer finishes before the next update. An asynchronous writer owns a copy because the simulator will reuse the old grid as a writable buffer after the next swap. A reference could expose a mixture of days or cause a data race. When Q futures are pending, the coordinator retrieves the oldest before taking another copy. The final drain checks every future and reports failures by filename. A pending grid costs approximately N² × sizeof(Person) bytes, excluding task and file buffers.

## C2 · Independent runs

The default sweep contains 18 combinations of three transmission probabilities, two vaccination fractions and three seeds. Each worker runs an independent simulation and publishes a summary. The coordinator writes each completed result immediately. Waiting in submission order would hold back fast runs behind a slow earlier run, delaying progress and CSV output. Run IDs allow deterministic comparison after sorting.

Grid updates require no locks. The reusable pool uses a mutex to protect queue operations and shutdown state, and a condition variable to sleep while idle. The sweep uses a separate mutex and condition variable to coordinate work claims, deadlines, active counts and completed summaries. This avoids busy waiting and makes a deadline decision and a work claim mutually exclusive. A deadline stops new starts. Active simulations finish and the program lists unstarted IDs. A time limit therefore does not impose a hard limit on elapsed time.

## D · Measurement method

The cloud machine exposed an Intel Xeon Platinum 8573C with three reported cores and three logical CPUs, subject to a two-CPU scheduling quota. The host's full physical topology was unavailable. Linux reported 96 KiB L1 data, 64 KiB L1 instruction, 4 MiB L2 and 260 MiB L3 in aggregate. The container memory limit was 8 GiB. The build used Debian 13, GCC 14.2.0, C++17, pthreads and -O2.

Each setting uses five repetitions on this machine. The [timing tables](results/timings.md) give the median and minimum–maximum range. Raw rows appear in [measurements](results/measurements). Fixed-day loop timers exclude grid construction, ordinary CSV output, checksums and console output. D5 includes snapshot work and draining. D4 times the batch after constructing all grids and pools. Thread creation within the thread-per-day loop is included. Absolute timings can vary on shared hardware.

### D1 and D2 · Scaling

![Speedup and efficiency](results/plots/scaling.png)

For 4,000 × 4,000 cells and 200 days, two workers gave the best median, 8.54 s against 11.23 s for one. Speedup declined to 1.14× at six workers. Fitting Amdahl's law to the two-worker result predicts 1.67× at six. The Karp–Flatt fraction (T/S − 1)/(T − 1) rose from 0.521 to 0.855, consistent with growing overhead. Above three exposed cores scheduling cannot add physical resources, and the quota can constrain execution even sooner.

Weak scaling used roughly 514² cells per worker for 30 days, 10 initial infections per worker and widths rounded to a multiple of 64 plus the two edges. Efficiency T₁/Tₚ fell from 60.3% at two workers to 32.6% at six. Gustafson's scaled speedup p − f(p − 1) approaches p for a small fixed serial fraction. Here the CPU quota, task scheduling and larger working sets limit that gain. Larger grids also increase pressure on caches and shared memory bandwidth. These timings alone cannot separate those effects.

An [exploratory series](results/measurements/unaligned.csv) used N = round(500√T) and ten initial infections overall. It gave 192% at T = 2. The number of cells left outside full 64-cell strips and the infection density changed with T, making those timings a poor comparison. The aligned series controls both effects approximately.

### D3 · Work division

![Chunks, partitions and execution strategies](results/plots/work_units.png)

With three workers, six chunks gave the best median (73.3 ms) on a 750 × 750 grid. Small differences between nearby settings should be interpreted against their ranges. More chunks can spread uneven work but also require more tasks and futures. With 48 chunks, interleaving and strips took 80 and 82 ms. Blocks took 399 ms. Narrow blocks interrupt continuous row traversal and prevent many 64-cell skips, so this comparison includes the interaction with that optimization.

The first tested grid where pooling beat sequential execution was N = 200. Creating threads every day first won at N = 500. At N = 50 the fixed costs of dispatching and joining workers dominated.

### D4 and D5 · Concurrent runs and snapshots

![Throughput and snapshot timing](results/plots/throughput_io.png)

For 32 runs of 200 × 200 cells and 20 days, one three-worker run at a time took 0.408 s (78.5 runs/s). Three concurrent one-worker runs took 0.264 s (121.3 runs/s). Smaller pools reduced daily synchronization. Static assignment gives one lane fewer runs here. With variable extinction times, dynamic assignment could better balance long outbreaks. Preparing all 32 pairs of grids uses about 19.5 MiB for cells alone and avoids timing initialization.

On a 300 × 300 grid over 30 days, K = 5 and 20 ms latency raised median time from 36.5 ms without snapshots to 164.5 ms blocking. Q = 1, 2 and 4 took 151.8, 92.2 and 69.4 ms. Q = 4 hid about 74% of the extra cost, computed as (blocking − asynchronous)/(blocking − no snapshots). Four copies use about 2.75 MiB versus 0.69 MiB for one. When the queue fills faster than writes complete, waiting for the oldest write limits throughput. Increasing K to 10 reduced blocking time to 100.7 ms and the Q = 4 time to 62.1 ms. With zero added latency at K = 5, Q = 4 still cost 56.4 ms because copying and writing remain.

## E · Epidemic outcomes

All 110 runs reached zero infections. Each setting uses seeds 1–10, a 500 × 500 grid and ten initial infections. The [summary](results/epidemics.md) gives means and sample standard deviations for every setting. The [per-seed data](results/epidemics.csv) include all final case and death counts. Cumulative cases at extinction equal recovered plus dead.

### E1 and E5 · Default grid and well-mixed comparison

![Mean daily population counts and infectious population compared with SIR](results/plots/e1_grid_and_sir.png)

The default grid uses β = 0.08, d = 7 days and mortality 0.01. Lockdown reduces transmission to 0.024 above 2% infected and lifts below 0.5%. The mean of the ten individual peaks was 5,238.4 ± 64.4 people on day 245.6 ± 80.2. Extinction took 796.1 ± 136.2 days. The graph holds extinct populations constant when averaging runs of unequal length. The peak of that average curve can differ from the mean of individual peaks.

The well-mixed comparison starts at S = 249,990 and I = 10. At each Euler step of 0.1 day, new infections are 0.64 SI/N per day and removals are I/7 per day. Of those removed, 99% recover and 1% die. The daily peak was 111,042 on day 24. Multiplying 0.08 by eight approximates the contact rate early in the outbreak. It cannot account for repeated contact with the same neighbours, local depletion, fixed infection duration or lockdown. Those differences help explain the much earlier and higher well-mixed peak.

### E2–E4 · Transmission, vaccination and interventions

![Outbreak duration, vaccination, peak height and peak timing](results/plots/interventions.png)

At β = 0.02 and 0.03, mean extinction times were 41.4 and 115.1 days. At 0.04, duration rose to 2,540.8 ± 868.0 days. The transition from short to sustained outbreaks lies between 0.03 and 0.04 on this tested grid. Ending at 2,000 days would have censored several long outbreaks.

Increasing vaccination from 20% to 40% reduced mean cumulative cases from 189,074 to 1,301. At 60% only 70 people were infected on average, including the initial ten. Around 40% is the first tested level that strongly suppresses large outbreaks. A precise herd-immunity threshold would require a finer sweep and a specified outbreak criterion.

The baseline disables lockdown with λ = 1. Masks halve transmission. Lockdown alone uses the default thresholds and λ = 0.3. With neither intervention the peak averaged 6,219 people on day 175.3. Lockdown alone lowered it to 5,238 and delayed it to day 245.6. Masks reduced it to 542 and delayed it to day 389.4. Masked runs never crossed the 5,000-person activation threshold, so adding lockdown left these trajectories unchanged. The lower masked peak came with a longer epidemic.
