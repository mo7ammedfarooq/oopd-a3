"""Render paired runs of the C++ simulator as a GitHub-friendly animation."""
import csv
from pathlib import Path
import subprocess
import tempfile

from PIL import Image, ImageColor, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
DAYS = 160
INK, LIGHT, MUTED = '#0c1829', '#f3f7ff', '#abc0d9'
COLORS = ['#223955', '#ff8465', '#46cbb3', '#fff0cc']
STATES = [(220, 220, 220), (230, 40, 40), (40, 170, 70), (20, 20, 20)]
PALETTE = dict(zip(STATES, map(ImageColor.getrgb, COLORS)))


def run(folder, factor):
    folder.mkdir()
    subprocess.run([ROOT / 'pandemic', '--mode', 'pool', '--threads', '2',
                    '--chunks', '8', '--N', '120', '--seed', '42', '--beta', '0.12',
                    '--lambda', factor, '--days', str(DAYS), '--fixed-days',
                    '--snapshot-mode', 'async', '--snapshot-every', '2'],
                   cwd=folder, check=True, stdout=subprocess.DEVNULL)
    with (folder / 'results.csv').open() as source:
        return [int(row['I']) for row in csv.DictReader(source)]


def render(temporary):
    runs = [(temporary / label, run(temporary / label, factor))
            for label, factor in [('No lockdown', '1'), ('Adaptive lockdown', '0.3')]]
    ceiling = max(max(values) for _, values in runs)
    title = ImageFont.truetype('DejaVuSans-Bold.ttf', 22)
    body = ImageFont.truetype('DejaVuSans.ttf', 17)
    frames = []
    for day in range(2, DAYS + 1, 2):
        frame = Image.new('RGB', (820, 620), INK)
        draw = ImageDraw.Draw(frame)
        draw.text((32, 18), 'DAY  %03d' % day, LIGHT, title)
        for x, color, name in zip((240, 422, 550, 705), COLORS,
                                  ('Susceptible', 'Infected', 'Recovered', 'Dead')):
            draw.rectangle((x, 26, x+12, 38), color)
            draw.text((x+20, 21), name, LIGHT, body)
        for x, (folder, values) in zip((32, 428), runs):
            draw.text((x, 65), folder.name, LIGHT, title)
            with Image.open(folder / f'snapshot_day_{day:04}.ppm') as grid:
                counts = dict((rgb, n) for n, rgb in grid.getcolors())
                if counts.get(STATES[1], 0) != values[day]:
                    raise ValueError('Snapshot and CSV disagree')
                cells = Image.new('RGB', grid.size)
                cells.putdata([PALETTE[rgb] for rgb in (grid.get_flattened_data() if hasattr(grid, "get_flattened_data") else grid.getdata())])
                frame.paste(cells.resize((360, 360), Image.Resampling.NEAREST), (x, 105))
            draw.text((x, 480), f'{values[day]:,} infected', COLORS[1], title)
            draw.text((x+360, 486), f'Peak so far  {max(values[:day+1]):,}', MUTED, body, anchor='rt')
            draw.line((x, 590, x+360, 590), COLORS[0], 2)
            draw.line([(x+360*i/DAYS, 590-66*v/ceiling)
                       for i, v in enumerate(values[:day+1])], COLORS[1], 3)
        frames.append(frame)
    target = ROOT / 'build' / 'comparison.gif'
    target.parent.mkdir(exist_ok=True)
    frames[0].save(target, save_all=True, append_images=frames[1:],
                   duration=[120]*(len(frames)-1)+[2000], loop=0)
    print(target)


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as tmp:
        render(Path(tmp))
