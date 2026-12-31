import { AsyncLab, Sweep } from "./Experiments";
import { Scaling, Sir } from "./Studies";
import { Timer, FlaskConical, ChartLine } from "lucide-react";
import { Lab, Architecture } from "./Lab";
import { Cpu, Workflow } from "lucide-react";
import { useEffect, useRef, useState } from "react";
import { createRoot } from "react-dom/client";
import {
  Activity,
  ChartNoAxesColumn,
  Columns2,
  Download,
  ExternalLink,
  Grid2X2,
  Pause,
  Play,
  RotateCcw,
  SlidersHorizontal,
  StepForward,
  Users,
  Shuffle,
} from "lucide-react";
import "@fontsource-variable/inter";
import "./style.css";
const repo = "https://github.com/mo7ammedfarooq/parallel-pandemic-simulation";
const colors = ["#405774", "#ff685c", "#24d4b3", "#9390ff", "#ffbe62"];
const labels = ["Susceptible", "Infected", "Recovered", "Vaccinated", "Dead"];
const defaults = { n: 120, beta: 12, v: 0, mask: 0, lock: false, seed: 42 };
type Config = typeof defaults;
type Engine = {
  memory: WebAssembly.Memory;
  start: (n: number, key: number, v: number) => number;
  step: (p: number, l: number) => number;
};
let model: WebAssembly.Module;
class Run {
  engine = new WebAssembly.Instance(model).exports as unknown as Engine;
  history: number[][] = [];
  grid!: Uint8Array;
  config: Config;
  constructor(c: Config, day: number) {
    this.config = c;
    this.read(this.engine.start(c.n, c.seed, c.v / 100));
    for (let i = 0; i < day; i++) this.advance();
  }
  read(ptr: number) {
    this.grid = new Uint8Array(
      this.engine.memory.buffer,
      ptr,
      this.config.n ** 2,
    );
    const row = [0, 0, 0, 0, 0];
    for (const x of this.grid) row[x >= 5 ? 1 : x]++;
    this.history.push(row);
  }
  advance() {
    const { beta, mask, lock } = this.config;
    this.read(this.engine.step((beta / 100) * (1 - mask / 100), +lock));
  }
  get counts() {
    return this.history[this.history.length - 1];
  }
}
function MapView({ run }: { run: Run }) {
  const ref = useRef<HTMLCanvasElement>(null);
  const { n } = run.config;
  useEffect(() => {
    const ctx = ref.current!.getContext("2d")!;
    const cell = 1000 / n;
    ctx.fillStyle = "#101e32";
    ctx.fillRect(0, 0, 1000, 1000);
    run.grid.forEach((x, i) => {
      ctx.fillStyle = colors[x >= 5 ? 1 : x];
      ctx.fillRect(
        (i % n) * cell,
        Math.floor(i / n) * cell,
        cell * 0.84,
        cell * 0.84,
      );
    });
  }, [run, run.grid, n]);
  return (
    <canvas
      ref={ref}
      width="1000"
      height="1000"
      aria-label="Population grid, one square per person"
    />
  );
}
const fmt = (n: number) => n.toLocaleString("en-US");
function Trend({ run }: { run: Run }) {
  const values = run.history.map((r) => r[1]);
  const peak = Math.max(...values);
  const path = values
    .map(
      (v, i) =>
        (i ? "L" : "M") +
        (i * 300) / Math.max(1, values.length - 1) +
        "," +
        (95 - (90 * v) / Math.max(1, peak)),
    )
    .join(" ");
  return (
    <>
      <div className="row">
        <strong>Active infections</strong>
        <b style={{ color: "#d64840" }}>{fmt(run.counts[1])}</b>
      </div>
      <svg
        viewBox="0 0 300 100"
        width="100%"
        aria-label="Active infections over time"
      >
        {[5, 35, 65, 95].map((y) => (
          <path
            key={y}
            d={"M0 " + y + "h300"}
            stroke="#dee5ee"
            strokeDasharray="4 4"
          />
        ))}
        <path d={path + " L300,95 L0,95 Z"} fill="#ff685c22" />
        <path d={path} stroke="#fa6358" fill="none" strokeWidth="2.5" />
      </svg>
      <div className="row muted">
        Day 0
        <span>
          Peak {fmt(peak)} · Day {values.indexOf(peak)}
        </span>
      </div>
    </>
  );
}
function App() {
  const [tab, page] = useState(0),
    [c, set] = useState(defaults),
    [day, time] = useState(40),
    [playing, play] = useState(false),
    [speed, rate] = useState(1);
  const [runs, replace] = useState(() => [
    new Run(defaults, 40),
    new Run({ ...defaults, lock: true }, 40),
  ]);
  const a = runs[0],
    done =
      day >= 365 || !runs.slice(0, tab === 1 ? 2 : 1).some((r) => r.counts[1]);
  function reset(cfg = c, d = 0) {
    play(false);
    set(cfg);
    time(d);
    replace([new Run(cfg, d), new Run({ ...cfg, lock: !cfg.lock }, d)]);
  }
  function step() {
    if (done) return;
    runs.forEach((r) => r.advance());
    time(day + 1);
  }
  useEffect(() => {
    if (!playing || done) {
      play(false);
      return;
    }
    const id = setTimeout(step, 220 / speed);
    return () => clearTimeout(id);
  }, [playing, day, speed, done]);
  function download() {
    const data = [
      "scenario,day,S,I,R,V,D,seed,N,beta_percent,vaccination_percent,mask_percent,lockdown",
    ];
    runs
      .slice(0, tab === 1 ? 2 : 1)
      .forEach((r, i) =>
        r.history.forEach((v, d) =>
          data.push(
            [
              i + 1,
              d,
              ...v,
              c.seed,
              c.n,
              c.beta,
              c.v,
              c.mask,
              r.config.lock,
            ].join(","),
          ),
        ),
      );
    const el = document.createElement("a");
    el.href = URL.createObjectURL(
      new Blob([data.join("\n")], { type: "text/csv" }),
    );
    el.download = "epidemic-day-" + day + ".csv";
    el.click();
    setTimeout(() => URL.revokeObjectURL(el.href), 500);
  }
  function slider(name: string, key: "beta" | "mask" | "v", max: number) {
    return (
      <label>
        <span className="row">
          {name}
          <b>{c[key]}%</b>
        </span>
        <input
          type="range"
          min="0"
          max={max}
          value={c[key]}
          style={{
            background:
              "linear-gradient(to right,#008979 " +
              (c[key] * 100) / max +
              "%,#e4eaf0 0)",
          }}
          onChange={(e) => reset({ ...c, [key]: +e.target.value })}
        />
      </label>
    );
  }
  const titles = [
    "Simulation",
    "Compare",
    "Parallel Lab",
    "Benchmarks",
    "Architecture",
    "Async Lab",
    "Experiments",
    "SIR",
  ];
  return (
    <>
      <header>
        <div className="wrap">
          <strong className="brand">
            <Activity />
            Epidemic<span>Lab</span>
          </strong>
          <nav>
            {[
              Grid2X2,
              Columns2,
              Cpu,
              ChartNoAxesColumn,
              Workflow,
              Timer,
              FlaskConical,
              ChartLine,
            ].map((Icon, i) => (
              <button
                key={i}
                className={i === tab ? "active" : ""}
                onClick={() => {
                  page(i);
                  play(false);
                }}
              >
                <Icon />
                {titles[i]}
              </button>
            ))}
          </nav>
          <a href={repo}>
            GitHub <ExternalLink />
          </a>
        </div>
      </header>
      <main className="wrap">
        <div className="row intro">
          <div>
            <h1>
              {
                [
                  "Simulation studio",
                  "Compare scenarios",
                  "Parallel Lab",
                  "Engine benchmarks",
                  "Architecture",
                  "Async Lab",
                  "Experiment Lab",
                  "SIR comparison",
                ][tab]
              }
            </h1>
            <p>
              {
                [
                  "Explore how an outbreak spreads through a population.",
                  "Same seed and parameters, with opposite lockdown policies.",
                  "Divide the grid, run real Web Workers and verify each day against sequential execution.",
                  "Native C++17 results · Median of five runs on a two-CPU quota.",
                  "From a seeded population to a verified parallel result.",
                  "Measure the cost of saving snapshots during a simulation.",
                  "Explore transmission and vaccination across multiple seeds.",
                  "Compare local spread with a well-mixed population.",
                ][tab]
              }
            </p>
          </div>
          {tab < 2 && (
            <button onClick={download}>
              <Download />
              Export CSV
            </button>
          )}
        </div>
        {tab === 5 ? (
          <AsyncLab module={model} />
        ) : tab === 6 ? (
          <Sweep module={model} />
        ) : tab === 7 ? (
          <Comparison config={c} />
        ) : tab === 2 ? (
          <Lab module={model} config={c} />
        ) : tab === 4 ? (
          <Architecture />
        ) : tab === 3 ? (
          <Bench />
        ) : (
          <div className="layout">
            <aside>
              <h2>
                <SlidersHorizontal />
                Parameters
              </h2>
              <label>
                Population grid
                <select
                  value={c.n}
                  onChange={(e) => reset({ ...c, n: +e.target.value })}
                >
                  {[60, 120, 200, 500].map((n) => (
                    <option value={n} key={n}>
                      {n} × {n} · {fmt(n * n)} people
                    </option>
                  ))}
                </select>
              </label>
              {slider("Transmission rate", "beta", 50)}
              <hr />
              <small>INTERVENTIONS</small>
              {slider("Vaccination coverage", "v", 90)}
              {slider("Mask effectiveness", "mask", 100)}
              <button
                className="row switch"
                role="switch"
                aria-checked={c.lock}
                onClick={() => reset({ ...c, lock: !c.lock })}
              >
                Adaptive lockdown
                <i />
              </button>
              <p>
                Reduce transmission by 70% above 2% infected. Lift below 0.5%.
              </p>
              <hr />
              <div className="row">
                Seed {c.seed}
                <button
                  title="Randomize seed"
                  onClick={() =>
                    reset({ ...c, seed: Math.floor(Math.random() * 100000) })
                  }
                >
                  <Shuffle />
                </button>
              </div>
              <button className="defaults" onClick={() => reset(defaults)}>
                Restore defaults
              </button>
            </aside>
            <section>
              <div className="row">
                <h2>
                  <Grid2X2 />
                  Population grid
                </h2>
                <span className="pill">
                  {done ? "Finished" : playing ? "Running" : "Paused"}
                </span>
              </div>
              <div className={"views " + (tab ? "dual" : "")}>
                {tab ? (
                  runs.map((r, i) => (
                    <div key={i}>
                      <h3>
                        {r.config.lock ? "Adaptive lockdown" : "No lockdown"}
                      </h3>
                      <MapView run={r} />
                      <Trend run={r} />
                    </div>
                  ))
                ) : (
                  <>
                    <MapView run={a} />
                    <div className="stats">
                      <h2>
                        <Users />
                        Population
                      </h2>
                      <div className="total">{fmt(c.n * c.n)}</div>
                      {labels.map((name, i) => (
                        <div className="stat" key={name}>
                          <i style={{ background: colors[i] }} />
                          {name}
                          <strong>{fmt(a.counts[i])}</strong>
                        </div>
                      ))}
                      <hr />
                      <Trend run={a} />
                    </div>
                  </>
                )}
              </div>
              {tab === 1 && (
                <div className="legend">
                  {labels.map((l, i) => (
                    <span key={l}>
                      <i style={{ background: colors[i] }} />
                      {l}
                    </span>
                  ))}
                </div>
              )}
              <div className="controls">
                <button
                  className="primary"
                  onClick={() => {
                    if (done) reset();
                    play(!playing);
                  }}
                >
                  {playing ? <Pause /> : <Play />}
                  {playing ? "Pause" : done ? "Replay" : "Play"}
                </button>
                <button
                  title="Advance one day"
                  disabled={done || playing}
                  onClick={step}
                >
                  <StepForward />
                </button>
                <button title="Reset to day zero" onClick={() => reset()}>
                  <RotateCcw />
                </button>
                <strong>Day {day}</strong>
                <progress value={day} max="365" />
                <select
                  aria-label="Playback speed"
                  value={speed}
                  onChange={(e) => rate(+e.target.value)}
                >
                  {[0.5, 1, 2, 4].map((s) => (
                    <option key={s} value={s}>
                      {s}×
                    </option>
                  ))}
                </select>
              </div>
            </section>
          </div>
        )}
        <footer>
          Educational model · 7 infectious days · 1% mortality at removal ·
          Changes restart at day zero{" "}
          <a href={repo + "/blob/main/answers.md"}>
            Model notes <ExternalLink />
          </a>
        </footer>
      </main>
    </>
  );
}
function Comparison({ config }: { config: Config }) {
  const [trajectory] = useState(() => new Run(config, 180).history);
  return (
    <Sir
      history={trajectory}
      beta={(config.beta / 100) * (1 - config.mask / 100)}
      lock={config.lock}
    />
  );
}
function Bench() {
  return (
    <section>
      <Scaling />
      <h2>Strong scaling · 16 million cells × 200 days</h2>
      <p>Pool workers · Loop time · Speedup over one worker</p>
      {[11.235, 8.543, 9.554, 9.881].map((v, i) => (
        <div key={v} className="bar">
          {[1, 2, 4, 6][i]}
          <div style={{ width: v * 5 + "%" }} />
          {v} s · {(11.235 / v).toFixed(2)}×
        </div>
      ))}
      <hr />
      <h2>Snapshot I/O</h2>
      <p>
        Six writes with 20 ms simulated latency each. Four asynchronous writes
        in flight reduced elapsed time from 164.5 ms to 69.4 ms.
      </p>
      <a href={repo + "/blob/main/results/timings.md"}>
        All measurements <ExternalLink />
      </a>
    </section>
  );
}
WebAssembly.compileStreaming(fetch("/model.wasm"))
  .then((module) => {
    model = module;
    createRoot(document.getElementById("root")!).render(<App />);
  })
  .catch(
    () =>
      (document.body.textContent =
        "The simulation engine could not load. Refresh to retry."),
  );
