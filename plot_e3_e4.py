import csv, glob, os, statistics
import matplotlib.pyplot as plt
from collections import defaultdict

def read_runs(pattern):
    result = []
    for path in glob.glob(pattern):
        with open(path) as f:
            rows = list(csv.DictReader(f))
        peak = max(rows, key=lambda r: int(r["I"]))
        result.append({
            "peak_pct": 100 * int(peak["I"]) / (500 * 500),
            "peak_day": int(peak["day"]),
            "deaths": int(rows[-1]["D"]),
            "ended": int(rows[-1]["I"]) == 0
        })
    return result

os.makedirs("plots", exist_ok=True)
# E3: vaccination
groups = defaultdict(list)
for path in glob.glob("e3_v*_s*.csv"):
    v = float(os.path.basename(path).split("_")[1][1:])
    groups[v].extend(read_runs(path))

levels = sorted(groups)
peak_means = [statistics.mean(x["peak_pct"] for x in groups[v]) for v in levels]
peak_sds = [statistics.stdev(x["peak_pct"] for x in groups[v]) for v in levels]

plt.figure(figsize=(8, 5))
plt.errorbar(levels, peak_means, yerr=peak_sds, marker="o", capsize=4)
plt.xlabel("Vaccinated fraction")
plt.ylabel("Peak infected (% of population)")
plt.title("E3: Effect of vaccination on peak infections")
plt.grid(True, alpha=0.3)
plt.tight_layout()
plt.savefig("plots/e3_vaccination.png", dpi=180)
plt.close()

# E4: masks and lockdown
settings = ["baseline", "masks", "lockdown", "both"]
means, sds = [], []
for setting in settings:
    runs = read_runs(f"e4_{setting}_*.csv")
    means.append(statistics.mean(x["peak_pct"] for x in runs))
    sds.append(statistics.stdev(x["peak_pct"] for x in runs))

plt.figure(figsize=(8, 5))
plt.bar(settings, means, yerr=sds, capsize=4)
plt.ylabel("Peak infected (% of population)")
plt.title("E4: Masks and lockdown effects")
plt.grid(True, axis="y", alpha=0.3)
plt.tight_layout()
plt.savefig("plots/e4_interventions.png", dpi=180)
plt.close()

print("Saved plots/e3_vaccination.png")
print("Saved plots/e4_interventions.png")
print("E3 runs:", sum(len(groups[v]) for v in levels))
print("E4 settings:", [(s, len(read_runs(f'e4_{s}_*.csv'))) for s in settings])
