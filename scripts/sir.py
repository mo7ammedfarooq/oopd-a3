"""Part E.5 homogeneous mixing model, with deaths tracked separately."""
import csv
from pathlib import Path


def trajectory(days=2000):
    population = 250_000
    s, i, r, d = population - 10, 10, 0, 0
    yield 0, s, i, r, d
    for day in range(1, days + 1):
        for _ in range(10):  # Forward Euler, dt = 0.1 day
            infections = 0.1 * 0.64 * s * i / population
            removals = 0.1 * i / 7
            s -= infections
            i += infections - removals
            r += 0.99 * removals
            d += 0.01 * removals
        yield day, s, i, r, d
        if i < 0.01:
            break


if __name__ == "__main__":
    Path("build").mkdir(exist_ok=True)
    with open("build/e5_sir.csv", "w", newline="") as output:
        writer = csv.writer(output)
        writer.writerow(["day", "S", "I", "R", "D"])
        writer.writerows(trajectory())
