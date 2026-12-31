"""Reproduce Part E with ten paired seeds and a verified extinction endpoint."""
import csv
from pathlib import Path
import statistics as st
import subprocess
from concurrent.futures import ThreadPoolExecutor

settings = {
    'default': [], 'baseline': ['--lambda', '1'],
    'masks': ['--lambda', '1', '--mask', '0.5'],
    'both': ['--mask', '0.5'],
    **{f'beta{x}': ['--beta', str(x)] for x in (.02, .03, .04)},
    **{f'v{x}': ['--v', str(x)] for x in (.2, .4, .6, .8)},
}
folder = Path('build/epidemics')
folder.mkdir(parents=True, exist_ok=True)


def run(pair):
    setting, seed = pair
    path = folder / f'{setting}_{seed}.csv'
    subprocess.run(['./pandemic', '--mode', 'frontier', '--N', '500', '--days',
                    '100000', '--seed', str(seed), '--output', path, *settings[setting]],
                   stdout=subprocess.DEVNULL, check=True)
    with path.open() as source:
        rows = list(csv.DictReader(source))
    last = rows[-1]
    if int(last['I']):
        raise RuntimeError(f'{path} still has infections at the safety cap')
    peak = max(rows, key=lambda r: int(r['I']))
    return [setting, seed, int(last['day']), int(peak['I']), int(peak['day']),
            int(last['R']) + int(last['D']), int(last['D'])]


with ThreadPoolExecutor(2) as pool:
    data = list(pool.map(run, [(s, i) for s in settings for i in range(1, 11)]))
metrics = ['days', 'peak', 'peak_day', 'cases', 'deaths']
with open('build/epidemics.csv', 'w') as output:
    writer = csv.writer(output, lineterminator='\n')
    writer.writerow(['setting', 'seed', *metrics])
    writer.writerows(data)
with open('build/epidemics.md', 'w') as report:
    print('# Part E · Ten seeds per setting\n', file=report)
    print('Mean ± sample standard deviation. Peak and cases count people.\n', file=report)
    print('|Setting|Days|Peak|Peak day|Cases|Deaths|', file=report)
    print('|---|---:|---:|---:|---:|---:|', file=report)
    for setting in settings:
        cols = list(zip(*(r[2:] for r in data if r[0] == setting)))
        print('|' + setting + '|' + '|'.join(
            f'{st.mean(x):.2f} ± {st.stdev(x):.2f}' for x in cols) + '|', file=report)
