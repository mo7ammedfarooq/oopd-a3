"""Verify equivalent trajectories before timing single- and multi-worker pools."""
from pathlib import Path
from statistics import median
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
ARGS = ['--N', '1000', '--days', '50', '--seed', '42', '--fixed-days']


def benchmark(folder):
    commands = {'serial': [ROOT / 'pandemic_sequential', *ARGS]}
    for t in (1, 2, 4):
        commands[t] = [ROOT / 'pandemic', *ARGS, '--mode', 'pool',
                       '--threads', str(t), '--chunks', '32']
    for key, cmd in commands.items():
        path = folder / f'{key}.csv'
        subprocess.run([*cmd, '--output', path], cwd=folder, check=True,
                       stdout=subprocess.DEVNULL)
        if path.read_bytes() != (folder / 'serial.csv').read_bytes():
            raise SystemExit(f'CSV mismatch for {key} workers')
    print('Verified identical daily counts and checksums against the serial reference.')
    del commands['serial']
    samples = {t: [] for t in commands}
    for repeat in range(5):
        for t in (reversed(commands) if repeat % 2 else commands):
            seconds = subprocess.check_output([*commands[t], '--benchmark'], cwd=folder)
            samples[t].append(float(seconds))
    print('Workers   Median       Range (seconds)   Speedup')
    for t, times in samples.items():
        print(f'{t:7}   {median(times):.4f} s    {min(times):.4f}–{max(times):.4f}     '
              f'{median(samples[1])/median(times):.2f}x')


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as tmp:
        benchmark(Path(tmp))
