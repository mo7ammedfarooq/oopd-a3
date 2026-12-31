"""Run Parts D1–D5. Pass physical and logical core counts visible to this process."""
import argparse
import csv
import math
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('physical', type=int)
parser.add_argument('logical', type=int)
parser.add_argument('--only', choices=['D1', 'D2', 'D3', 'D4', 'D5'])
args = parser.parse_args()
p = args.physical
if not 1 <= p <= args.logical:
    parser.error('Expected 1 <= physical <= logical')
sizes = [2**k for k in range(int(math.log2(2 * args.logical)) + 1)]
if sizes[-1] != 2 * args.logical:
    sizes.append(2 * args.logical)


def cases():
    for t in sizes:
        yield 'D1', t, 4000, 200, t, 16*t, []
    for t in sizes:
        yield 'D2', t, 64*round(8*math.sqrt(t))+2, 30, t, 16*t, ['--I0', 10*t]
    for scale in (1, 2, 4, 8, 16, 32, 64):
        yield 'D3a', scale*p, 750, 30, p, scale*p, []
    for part in ('strips', 'blocks', 'interleaved'):
        yield 'D3b', part, 750, 30, p, 16*p, ['--partition', part]
    for n in (50, 100, 200, 500, 1000):
        for mode in ('serial', 'thread', 'pool'):
            yield 'D3c', mode, n, 30, p, p, []
    for r in range(1, min(p, 32)+1):
        if p % r == 0:
            yield 'D4', f'{r}x{p//r}', 200, 20, p//r, 4*(p//r), ['--batch-workers', r]
    yield 'D5', 'none', 300, 30, p, 4*p, []
    for latency, k in ((0, 5), (20, 5), (20, 10)):
        for mode, q in [('blocking', 1), ('async', 1), ('async', 2), ('async', 4)]:
            yield 'D5', f'{mode}-{latency}-{k}-{q}', 300, 30, p, 4*p, [
                '--snapshot-mode', mode, '--snapshot-every', k,
                '--io-latency', latency, '--max-pending', q]


Path('build/measurements').mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory() as tmp:
    for group in ('D1', 'D2', 'D3', 'D4', 'D5'):
        if args.only and group != args.only:
            continue
        with open(f'build/measurements/{group}.csv', 'w') as out:
            writer = csv.writer(out, lineterminator='\n')
            writer.writerow(['experiment', 'setting', 'N', 'days', 'threads', 'chunks',
                             'repeat', 'seconds'])
            for case, setting, n, days, threads, chunks, extra in cases():
                if not case.startswith(group):
                    continue
                serial = setting == 'serial'
                exe = Path('pandemic_sequential' if serial else 'pandemic').resolve()
                mode = [] if serial else ['--mode', 'thread' if setting == 'thread' else 'pool']
                cmd = [exe, '--benchmark', '--fixed-days', '--N', n, '--days', days,
                       '--threads', threads, '--chunks', chunks, *mode, *extra]
                for rep in range(1, 6):
                    seconds = float(subprocess.check_output(list(map(str, cmd)), cwd=tmp))
                    writer.writerow([case, setting, n, days, threads, chunks, rep, seconds])
                    out.flush()
                print(case, setting, n, flush=True)
