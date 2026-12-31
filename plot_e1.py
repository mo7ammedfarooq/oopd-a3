import csv, glob, os
import matplotlib.pyplot as plt
from collections import defaultdict

files = sorted(glob.glob("e1_seed_*.csv"))
if len(files) != 10:
    raise SystemExit(f"Expected 10 E1 seed files, found {len(files)}")

runs = []
for file in files:
    with open(file) as f:
        runs.append({int(r["day"]): r for r in csv.DictReader(f)})

max_day = max(max(run) for run in runs)
series = {key: [] for key in ["S", "I", "R", "D"]}

for run in runs:
    last = None
    for day in range(max_day + 1):
        if day in run:
            last = run[day]
        for key in series:
            series[key].append((day, float(last[key])) if last else (day, 0))

means = {}
for key in series:
    by_day = defaultdict(list)
    for day, value in series[key]:
        by_day[day].append(value)
    means[key] = [sum(by_day[d]) / len(by_day[d]) for d in range(max_day + 1)]

sir = {}
with open("e5_sir.csv") as f:
    for r in csv.DictReader(f):
        sir[int(r["day"])] = {k: float(r[k]) for k in ["S", "I", "R", "D"]}

fig, axes = plt.subplots(2, 1, figsize=(11, 8), sharex=True)
for key in ["S", "I", "R", "D"]:
    axes[0].plot(range(max_day + 1), means[key], label=f"Grid mean {key}")
axes[0].set_title("Grid simulation: mean population over 10 seeds")
axes[0].set_ylabel("People")
axes[0].legend()
axes[0].grid(True, alpha=0.3)

sir_days = sorted(sir)
axes[1].plot(sir_days, [sir[d]["I"] for d in sir_days], label="Standard SIR infected")
axes[1].plot(range(max_day + 1), means["I"], label="Grid mean infected")
axes[1].set_title("Infected population: grid vs standard SIR")
axes[1].set_xlabel("Day")
axes[1].set_ylabel("Infected people")
axes[1].legend()
axes[1].grid(True, alpha=0.3)

plt.tight_layout()
os.makedirs("plots", exist_ok=True)
plt.savefig("plots/e1_grid_and_sir.png", dpi=180)
print("Saved plots/e1_grid_and_sir.png")
print(f"Used {len(files)} seeds; grid duration range: 0–{max_day} days")
