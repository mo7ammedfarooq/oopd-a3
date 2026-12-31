import matplotlib.pyplot as plt
import csv, statistics, glob, os

os.makedirs("plots", exist_ok=True)

# D1: Strong scaling, average of 3 repetitions
# Use the original report's means when raw repetitions are unavailable.
if os.path.exists("d1_results.csv"):
    d1 = {}
    with open("d1_results.csv") as f:
        for r in csv.DictReader(f):
            d1.setdefault(int(r["threads"]), []).append(float(r["seconds"]))
    if 1 not in d1:
        raise SystemExit("D1 requires a one-thread baseline")
    threads = sorted(d1)
    times = [statistics.mean(d1[t]) for t in threads]
else:
    print("D1 uses historical mean runtimes from answers.md")
    threads = [1, 2, 4, 8, 16]
    times = [47.573, 27.957, 20.953, 18.287, 18.453]
speedup = [times[0] / x for x in times]
efficiency = [s / t * 100 for s, t in zip(speedup, threads)]

plt.figure()
plt.plot(threads, speedup, "o-", label="Measured speedup")
plt.plot(threads, threads, "--", label="Ideal speedup")
plt.xlabel("Threads")
plt.ylabel("Speedup")
plt.title("D1: Strong scaling")
plt.legend()
plt.grid(True)
plt.savefig("plots/d1_speedup.png", dpi=180, bbox_inches="tight")
plt.close()

plt.figure()
plt.plot(threads, efficiency, "o-")
plt.xlabel("Threads")
plt.ylabel("Efficiency (%)")
plt.title("D1: Parallel efficiency")
plt.grid(True)
plt.savefig("plots/d1_efficiency.png", dpi=180, bbox_inches="tight")
plt.close()

# D2: Weak scaling
t = [1, 2, 4, 8, 16]
weak_eff = [100, 79.47, 59.57, 35.00, 18.34]
plt.figure()
plt.plot(t, weak_eff, "o-")
plt.xlabel("Threads")
plt.ylabel("Weak scaling efficiency (%)")
plt.title("D2: Weak scaling")
plt.grid(True)
plt.savefig("plots/d2_weak_scaling.png", dpi=180, bbox_inches="tight")
plt.close()

# D3.1: Chunk count
chunks = [8, 16, 32, 64, 128, 256, 512]
chunk_times = [17.35, 17.22, 16.85, 16.96, 16.81, 16.82, 19.25]
plt.figure()
plt.plot(chunks, chunk_times, "o-")
plt.xlabel("Number of chunks")
plt.ylabel("Runtime (seconds)")
plt.title("D3: Chunk count")
plt.grid(True)
plt.savefig("plots/d3_chunks.png", dpi=180, bbox_inches="tight")
plt.close()

# D3.2: Partition comparison
plt.figure()
plt.bar(["Strips", "Blocks", "Interleaved"], [16.81, 16.84, 16.99])
plt.ylabel("Runtime (seconds)")
plt.title("D3: Partition comparison")
plt.savefig("plots/d3_partitions.png", dpi=180, bbox_inches="tight")
plt.close()

# D3.3: Sequential vs parallel pool
sizes = [100, 200, 500, 1000]
seq = [0.02, 0.09, 0.616, 2.358]
pool = [0.03, 0.07, 0.268, 0.996]
plt.figure()
plt.plot(sizes, seq, "o-", label="Sequential")
plt.plot(sizes, pool, "o-", label="Thread pool (8)")
plt.xlabel("Grid size N")
plt.ylabel("Runtime (seconds)")
plt.title("D3: Sequential vs thread pool")
plt.legend()
plt.grid(True)
plt.savefig("plots/d3_sequential_pool.png", dpi=180, bbox_inches="tight")
plt.close()

# D4: Across-run vs within-run parallelism
labels = ["1×8", "2×4", "4×2", "8×1"]
d4times = [76.13, 42.13, 26.98, 21.50]
throughput = [32/x for x in d4times]
plt.figure()
plt.bar(labels, throughput)
plt.xlabel("Concurrent runs × threads per run")
plt.ylabel("Completed runs per second")
plt.title("D4: Throughput")
plt.savefig("plots/d4_throughput.png", dpi=180, bbox_inches="tight")
plt.close()

# D5: I/O hiding
labels = ["None", "Blocking", "Async Q1", "Async Q2", "Async Q4"]
d5times = [1.28, 5.86, 4.73, 2.51, 1.46]
plt.figure()
plt.bar(labels, d5times)
plt.ylabel("Runtime (seconds)")
plt.title("D5: Snapshot I/O strategies")
plt.xticks(rotation=20)
plt.tight_layout()
plt.savefig("plots/d5_io.png", dpi=180)
plt.close()

print("Generated D1-D5 performance plots.")
print("D1 mean runtimes:", {t: round(seconds, 3) for t, seconds in zip(threads, times)})
print("D1 speedups:", {t: round(s, 3) for t, s in zip(threads, speedup)})
print("D1 efficiencies (%):", {t: round(e, 1) for t, e in zip(threads, efficiency)})
print("All plots saved in plots/")
