"""Draw the Part E comparisons from completed trajectories and per-seed records."""
import csv
from pathlib import Path
from statistics import mean, stdev
import matplotlib.pyplot as plt
from sir import trajectory

Path('build/plots').mkdir(parents=True, exist_ok=True)
with open('build/epidemics.csv') as source:
    rows = list(csv.DictReader(source))
runs = []
for seed in range(1, 11):
    with open(f'build/epidemics/default_{seed}.csv') as source:
        runs.append(list(csv.DictReader(source)))
days = range(max(map(len, runs)))
fig, (ax, lower) = plt.subplots(2, 1, figsize=(9, 7), constrained_layout=True)
for key, label in zip('SIRD', ['Susceptible', 'Infected', 'Recovered', 'Dead']):
    # After extinction, the last configuration remains unchanged.
    values = [mean(int(run[min(day, len(run)-1)][key]) for run in runs) for day in days]
    ax.plot(days, values, label=label)
    if key == 'I':
        lower.plot(days, values, label='Grid mean')
sir = list(trajectory())
lower.plot([r[0] for r in sir], [r[2] for r in sir], label='SIR with deaths')
for panel, title in [(ax, 'Default grid · 10 seeds'), (lower, 'Infectious population')]:
    panel.set(title=title, xlabel='Day', ylabel='People')
    panel.legend()
    panel.grid(alpha=.2)
fig.savefig('build/plots/e1_grid_and_sir.png', dpi=150)
plt.close(fig)


def compare(ax, settings, labels, metric, title):
    samples = [[int(r[metric]) for r in rows if r['setting'] == s] for s in settings]
    ax.bar(labels, list(map(mean, samples)), yerr=list(map(stdev, samples)),
           color='#137573', capsize=4)
    ax.set_title(title)
    ax.grid(axis='y', alpha=.2)


fig, axes = plt.subplots(2, 2, figsize=(10, 7), constrained_layout=True)
compare(axes[0, 0], ['beta0.02', 'beta0.03', 'beta0.04'], ['0.02', '0.03', '0.04'],
        'days', 'Days to extinction by transmission probability')
compare(axes[0, 1], ['default', 'v0.2', 'v0.4', 'v0.6', 'v0.8'],
        ['0%', '20%', '40%', '60%', '80%'], 'cases', 'Total cases by vaccination level')
for ax, field, title in zip(axes[1], ['peak', 'peak_day'], ['Peak infections', 'Peak day']):
    compare(ax, ['baseline', 'masks', 'default', 'both'],
            ['Neither', 'Masks', 'Lockdown', 'Both'], field, title)
fig.suptitle('Interventions and transmission · mean ± one sample SD')
fig.savefig('build/plots/interventions.png', dpi=150)
