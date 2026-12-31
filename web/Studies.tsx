import { useState, useEffect } from "react";
import strong from "../results/measurements/D1.csv?raw";
import weak from "../results/measurements/D2.csv?raw";

const ink = ["#008779", "#eb694c", "#7366ce"];
function Chart({
  lines,
  x,
  title,
  unit = "",
}: {
  lines: [string, number[]][];
  x: number[];
  title: string;
  unit?: string;
}) {
  const [cursor, set] = useState(0);
  const i = Math.min(cursor, x.length - 1);
  const max = Math.max(0.01, ...lines.flatMap((l) => l[1])) * 1.05;
  const px = (j: number) => 55 + (520 * (x[j] - x[0])) / (x.at(-1)! - x[0]);
  const py = (v: number) => 220 - (v / max) * 190;
  return (
    <div className="plot">
      <h2>{title}</h2>
      <svg viewBox="0 0 610 253" width="100%" role="img" aria-label={title}>
        {[0, 1, 2, 3, 4].map((k) => (
          <g key={k}>
            <path d={"M55 " + py((max * k) / 4) + "h520"} stroke="#dce3ed" />
            <text x="48" y={py((max * k) / 4) + 5} textAnchor="end">
              {+((max * k) / 4).toFixed(2)}
            </text>
          </g>
        ))}
        {x.map((v, j) =>
          j % Math.ceil(x.length / 6) === 0 || j === x.length - 1 ? (
            <text key={v} x={px(j)} y="244" textAnchor="middle">
              {v}
            </text>
          ) : null,
        )}
        <path
          d={"M" + px(i) + " 25v195"}
          stroke="#9baec0"
          strokeDasharray="5 3"
        />
        {lines.map(([name, data], j) => (
          <g key={name}>
            <polyline
              points={data.map((v, k) => px(k) + "," + py(v)).join(" ")}
              stroke={ink[j]}
              strokeWidth="3"
              fill="none"
            />
            <circle cx={px(i)} cy={py(data[i])} r="5" fill={ink[j]} />
          </g>
        ))}
      </svg>
      <label>
        Inspect {x.length > 6 ? "day" : "workers"} · {x[i]}
        <input
          type="range"
          min={0}
          max={x.length - 1}
          value={i}
          onChange={(e) => set(+e.target.value)}
        />
      </label>
      <div className="legend">
        {lines.map(([name, data], j) => (
          <span key={name}>
            <i style={{ background: ink[j] }} />
            {name}{" "}
            <b>
              {+data[i].toFixed(3)}
              {unit}
            </b>
          </span>
        ))}
      </div>
    </div>
  );
}
function medians(raw: string) {
  const groups: Record<number, number[]> = {};
  for (const row of raw.trim().split("\n").slice(1)) {
    const cols = row.split(",");
    (groups[+cols[1]] ??= []).push(+cols[7]);
  }
  return Object.values(groups).map((g) => g.sort((a, b) => a - b)[2]);
}
const a = medians(strong),
  b = medians(weak),
  threads = [1, 2, 4, 6],
  speed = a.map((t) => a[0] / t);
export function Scaling() {
  const [serial, set] = useState(52);
  const f = serial / 100;
  return (
    <>
      <label>
        Assumed serial fraction · {serial}%
        <input
          type="range"
          value={serial}
          onChange={(e) => set(+e.target.value)}
        />
      </label>
      <p>
        Move the slider to change the predictions. Recorded medians stay fixed.
        Strong scaling fixes total work. Weak scaling keeps roughly the same
        number of cells per worker.
      </p>
      <div className="plots">
        <Chart
          title="Strong scaling · speedup"
          x={threads}
          unit="×"
          lines={[
            ["Measured", speed],
            ["Amdahl", threads.map((t) => 1 / (f + (1 - f) / t))],
          ]}
        />
        <Chart
          title="Weak scaling · scaled speedup"
          x={threads}
          unit="×"
          lines={[
            ["Estimated", threads.map((t, i) => (t * b[0]) / b[i])],
            ["Gustafson", threads.map((t) => t - f * (t - 1))],
          ]}
        />
        <Chart
          title="Parallel efficiency"
          unit="%"
          x={threads}
          lines={[
            ["Strong", speed.map((s, i) => (100 * s) / threads[i])],
            ["Weak", b.map((t) => (100 * b[0]) / t)],
          ]}
        />
        <Chart
          title="Karp–Flatt · effective serial fraction"
          x={threads.slice(1)}
          lines={[
            [
              "Measured",
              threads.slice(1).map((t, i) => (t / speed[i + 1] - 1) / (t - 1)),
            ],
          ]}
        />
      </div>
      <p>
        Weak scaled speedup assumes work grows in proportion to workers.
        Karp–Flatt includes coordination overhead and is undefined for one
        worker. The two laws use different definitions of serial fraction. The
        slider illustrates both assumptions.
      </p>
      <hr />
    </>
  );
}
export function Sir({
  history,
  beta,
  lock,
}: {
  history: number[][];
  beta: number;
  lock: boolean;
}) {
  const [duration, set] = useState(100);
  let [s, i, r, , d] = history[0];
  const n = history[0].reduce((x, y) => x + y);
  let locked = false;
  const curve = [i];
  for (let day = 1; day <= duration; day++) {
    if (i / n > 0.02) locked = true;
    if (i / n < 0.005) locked = false;
    for (let k = 0; k < 10; k++) {
      const infections =
          (0.1 * 8 * beta * (lock && locked ? 0.3 : 1) * s * i) / n,
        removed = (0.1 * i) / 7;
      s -= infections;
      i += infections - removed;
      r += removed * 0.99;
      d += removed * 0.01;
    }
    curve.push(i);
  }
  const grid = history.slice(0, duration + 1).map((row) => row[1]);
  const peak = (v: number[]) =>
    Math.round(Math.max(...v)).toLocaleString() +
    " on day " +
    v.indexOf(Math.max(...v));
  return (
    <div className="layout">
      <aside>
        <h2>Model comparison</h2>
        <label>
          Days · {duration}
          <input
            type="range"
            min="30"
            max="180"
            value={duration}
            onChange={(e) => set(+e.target.value)}
          />
        </label>
        <p>
          Uses the Simulation settings from day zero. Change those settings to
          explore a different scenario.
        </p>
        <hr />
        Grid peak<p>{peak(grid)}</p>
        <hr />
        SIR peak<p>{peak(curve)}</p>
      </aside>
      <section>
        <Chart
          title="Active infections · people"
          x={curve.map((_, j) => j)}
          lines={[
            ["Grid", grid],
            ["SIR", curve],
          ]}
        />
        <p>
          The grid limits contacts to eight neighbors. The well-mixed model uses
          eight times the masked transmission probability and removes one
          seventh of infections per day. Both start with the same population and
          apply the selected lockdown rule independently. SIR uses 0.1-day Euler
          steps and assigns 1% of removals to deaths.
        </p>
      </section>
    </div>
  );
}
export function Flow() {
  const [step, set] = useState(0),
    [play, toggle] = useState(true);
  useEffect(() => {
    if (play) {
      const id = setInterval(() => set((s) => (s + 1) % 12), 900);
      return () => clearInterval(id);
    }
  }, [play]);
  const phase = step % 6,
    src = step < 6 ? "A" : "B",
    dst = src === "A" ? "B" : "A";
  return (
    <>
      <div className="row">
        <h2>
          Double buffering ·{" "}
          {phase === 0
            ? "Read"
            : phase < 5
              ? "Compute"
              : "Synchronize and swap"}
        </h2>
        <button onClick={() => toggle(!play)}>{play ? "Pause" : "Play"}</button>
      </div>
      <div className="flow">
        {["Read " + src, "Workers", "Write " + dst].map((label, i) => (
          <div key={label}>
            {label}
            {ink.concat("#3178c1").map((color, j) => (
              <div
                key={j}
                style={{ background: i === 0 || phase > j ? color : "#42516a" }}
              >
                {i === 1 ? "W" + (j + 1) : "Strip " + (j + 1)}{" "}
                {i !== 0 && phase > j ? "✓" : ""}
              </div>
            ))}
          </div>
        ))}
      </div>
      <p>
        Illustrative sequence. Workers can finish in any order. The buffers swap
        only after all four strips are ready.
      </p>
      <hr />
    </>
  );
}
