"""Generate the Part D tables and figures from five raw loop times per point."""
import argparse
from collections import defaultdict
import csv
from pathlib import Path
from statistics import median
import matplotlib.pyplot as plt

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--published', action='store_true',
                    help='Read the submitted measurements instead of local runs')
source = Path('results' if parser.parse_args().published else 'build') / 'measurements'

groups = defaultdict(lambda: defaultdict(list))
for name in ('D1', 'D2', 'D3', 'D4', 'D5'):
    with open(source / f'{name}.csv') as data:
        for row in csv.DictReader(data):
            key = row['setting']
            if row['experiment'] == 'D3c':
                key = (int(row['N']), key)
            groups[row['experiment']][key].append(float(row['seconds']))
if len(groups) != 7 or any(len(x) != 5 for group in groups.values() for x in group.values()):
    raise ValueError('Run the complete measurement suite first')
Path('build/plots').mkdir(parents=True, exist_ok=True)
summary = ['# Loop timings', '', 'Five repetitions per row. Spread is the observed range.']
times = {}
for group, samples in groups.items():
    times[group] = {k: median(v) for k, v in samples.items()}
    summary.extend(['', f'## {group}', '', '|Setting|Median (s)|Min (s)|Max (s)|',
                    '|---|---:|---:|---:|'])
    for k, values in samples.items():
        label = f'{k[0]} {k[1]}' if isinstance(k, tuple) else k
        summary.append(f'|{label}|{median(values):.6f}|{min(values):.6f}|{max(values):.6f}|')

strong = times['D1']
weak = times['D2']
threads = list(map(int, strong))
speed = [strong['1']/x for x in strong.values()]
eff = [s/t for s, t in zip(speed, threads)]
weak_eff = [weak['1']/x for x in weak.values()]
f = 2/speed[1]-1
amdahl = [1/(f+(1-f)/t) for t in threads]
summary.extend(['', '## Scaling', '', '|T|Speedup|Efficiency|Karp–Flatt|Amdahl|Weak efficiency|',
                '|---:|---:|---:|---:|---:|---:|'])
for t, s, e, a, w in zip(threads, speed, eff, amdahl, weak_eff):
    fraction = f'{(t/s-1)/(t-1):.4f}' if t > 1 else '—'
    summary.append(f'|{t}|{s:.3f}|{e:.1%}|{fraction}|{a:.3f}|{w:.1%}|')
Path('build/timings.md').write_text('\n'.join(summary)+'\n')


def save(fig, filename):
    for ax in fig.axes:
        ax.grid(axis='y', alpha=.22)
    fig.savefig(f'build/plots/{filename}.png', dpi=150)
    plt.close(fig)


fig, (ax, bx) = plt.subplots(1, 2, figsize=(10, 4), constrained_layout=True)
ax.plot(threads, speed, 'o-', label='Measured')
ax.plot(threads, amdahl, 's--', label='Amdahl fit at T=2')
ax.set(xlabel='Threads', ylabel='Speedup', title='D1 · Fixed grid')
ax.legend()
bx.plot(threads, [e*100 for e in eff], 'o-', label='Strong')
bx.plot(threads, [e*100 for e in weak_eff], 's-', label='Weak')
bx.set(xlabel='Threads', ylabel='Efficiency (%)', title='D1 and D2 · Scaling')
bx.legend()
save(fig, 'scaling')

fig, axes = plt.subplots(1, 3, figsize=(13, 4), constrained_layout=True)
for ax, case, title in zip(axes, ['D3a', 'D3b'], ['Chunks', 'Partition']):
    ax.bar(list(times[case]), list(times[case].values()), color='#137573')
    ax.set(xlabel=title, ylabel='Median seconds')
for mode in ('serial', 'thread', 'pool'):
    ns = [n for n, m in times['D3c'] if m == mode]
    axes[2].plot(ns, [times['D3c'][n, mode] for n in ns], 'o-', label=mode)
axes[2].set(xlabel='Grid side N', ylabel='Median seconds', yscale='log')
axes[2].legend()
save(fig, 'work_units')

fig, (ax, bx) = plt.subplots(1, 2, figsize=(11, 4), constrained_layout=True)
ax.bar(list(times['D4']), [32/t for t in times['D4'].values()], color='#137573')
ax.set(xlabel='Concurrent runs × threads per run', ylabel='Runs per second', title='D4 · 32 runs')
for offset, spec in enumerate(('0-5', '20-5', '20-10')):
    keys = [f'blocking-{spec}-1'] + [f'async-{spec}-{q}' for q in (1, 2, 4)]
    bx.bar([i+.24*(offset-1) for i in range(4)], [times['D5'][k] for k in keys],
           width=.24, label=spec.replace('-', ' ms, K='))
bx.axhline(times['D5']['none'], ls='--', color='black', label='No snapshots')
bx.set_xticks(range(4), ['Blocking', 'Q=1', 'Q=2', 'Q=4'])
bx.set(ylabel='Median seconds', title='D5 · Snapshot cost')
bx.legend(fontsize=8)
save(fig, 'throughput_io')
