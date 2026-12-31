import { Flow } from "./Studies";
import { useEffect, useRef, useState } from "react";
import { Cpu, Play } from "lucide-react";
type Config = {
  n: number;
  seed: number;
  beta: number;
  v: number;
  mask: number;
  lock: boolean;
};
const palette = [
  "#00a88b",
  "#467cea",
  "#ff8655",
  "#9558da",
  "#db467a",
  "#d69812",
  "#267587",
  "#708649",
];
const modes = ["Sequential", "Worker per day", "Worker pool"];
const patterns = ["Row strips", "Blocks", "Interleaved rows"];
function divide(n: number, t: number, c: number, kind: number) {
  const edge = (i: number, d: number) => Math.floor((n * i) / d);
  let rows = Math.floor(Math.sqrt(c));
  while (c % rows) rows--;
  const cols = c / rows;
  const jobs = Array.from({ length: t }, () => [] as number[][]);
  for (let i = 0; i < c; i++) {
    const r = Math.floor(i / cols),
      x = i % cols;
    jobs[i % t].push(
      kind === 0
        ? [edge(i, c), edge(i + 1, c), 0, n, 1]
        : kind === 1
          ? [
              edge(r, rows),
              edge(r + 1, rows),
              edge(x, cols),
              edge(x + 1, cols),
              1,
            ]
          : [i, n, 0, n, c],
    );
  }
  return jobs;
}
function hash(grid: Uint8Array) {
  let h = 2166136261;
  for (const b of grid) h = Math.imul(h ^ b, 16777619);
  return (h >>> 0).toString(16).padStart(8, "0");
}
type Result = { mode: number; ms: number; sum: string; peak: number };
export function Lab({
  module,
  config,
}: {
  module: WebAssembly.Module;
  config: Config;
}) {
  const [mode, M] = useState(2),
    [workers, T] = useState(4),
    [multiple, C] = useState(1),
    [kind, K] = useState(1),
    [size, N] = useState(200),
    [days, D] = useState(20);
  const [results, R] = useState<Result[]>([]),
    [busy, B] = useState(false),
    [status, S] = useState("Ready to measure"),
    [frame, F] = useState<Uint8Array>();
  const map = useRef<HTMLCanvasElement>(null),
    abort = useRef<AbortController | null>(null);
  useEffect(() => () => abort.current?.abort(), []);
  const t = mode ? workers : 1,
    c = mode === 2 ? t * multiple : t;
  const jobs = divide(size, t, c, kind);
  useEffect(() => {
    const ctx = map.current!.getContext("2d")!;
    const scale = 4;
    ctx.fillStyle = "#102039";
    ctx.fillRect(0, 0, size * scale, size * scale);
    jobs.forEach((parts, w) => {
      ctx.fillStyle = palette[w];
      for (const [a, b, x, z, s] of parts)
        for (let y = a; y < b; y += s) {
          ctx.fillRect(x * scale, y * scale, (z - x) * scale - 1, scale - 0.5);
        }
    });
    frame?.forEach((v, i) => {
      if (v === 1 || v >= 5) {
        ctx.fillStyle = "white";
        ctx.fillRect(
          (i % size) * scale,
          Math.floor(i / size) * scale,
          scale,
          scale,
        );
      }
    });
  }, [frame, mode, kind, t, c, size]);
  function clear() {
    R([]);
    F(undefined);
    S("Ready to measure");
  }
  async function run() {
    clear();
    B(true);
    const controller = new AbortController();
    abort.current = controller;
    const reference: Uint8Array[] = [];
    const { seed, beta, v, mask, lock } = config;
    const p = (beta / 100) * (1 - mask / 100);
    try {
      for (const m of [0, 1, 2]) {
        const engine = new WebAssembly.Instance(module).exports as any;
        const gridAt = (ptr: number) =>
          new Uint8Array(engine.memory.buffer, ptr, size * size);
        const initial = gridAt(engine.start(size, seed, v / 100));
        const groups = divide(
          size,
          workers,
          m === 1 ? workers : workers * multiple,
          kind,
        );
        const allocate = () =>
          crossOriginIsolated
            ? new Uint8Array(new SharedArrayBuffer(size * size))
            : new Uint8Array(size * size);
        let current: Uint8Array = allocate(),
          next: Uint8Array = allocate();
        current.set(initial);
        let infected = 10,
          locked = false,
          peak = 10,
          ms = 0;
        const pool: Worker[] = [];
        function stop() {
          pool.splice(0).forEach((w) => w.terminate());
        }
        try {
          for (let d = 1; d <= days; d++) {
            controller.signal.throwIfAborted();
            const start = performance.now();
            if (!m) {
              current = gridAt(engine.step(p, +lock));
              infected = 0;
              for (const value of current)
                if (value === 1 || value >= 5) infected++;
            } else {
              if (infected > 0.02 * size * size) locked = true;
              if (infected < 0.005 * size * size) locked = false;
              const counts = await Promise.all(
                groups.map(
                  (parts, i) =>
                    new Promise<number>((resolve, reject) => {
                      const fresh = !pool[i];
                      const worker = (pool[i] ??= new Worker(
                        new URL("./worker.ts", import.meta.url),
                        { type: "module" },
                      ));
                      worker.onerror = () =>
                        reject(Error("Worker failed to load"));
                      worker.onmessage = ({ data }) => {
                        if (data.out)
                          for (const [a, b, x, z, s] of parts)
                            for (let y = a; y < b; y += s) {
                              const offset = y * size + x;
                              next.set(
                                data.out.subarray(offset, y * size + z),
                                offset,
                              );
                            }
                        resolve(data.count);
                      };
                      worker.postMessage({
                        module: fresh ? module : null,
                        n: size,
                        grid: current,
                        shared: crossOriginIsolated ? next : null,
                        seed,
                        day: d,
                        beta: lock && locked ? p * 0.3 : p,
                        parts,
                      });
                    }),
                ),
              );
              infected = counts.reduce((a, b) => a + b, 0);
              [current, next] = [next, current];
              if (m === 1) stop();
            }
            ms += performance.now() - start;
            if (!m) reference.push(current.slice());
            else if (!current.every((x, i) => x === reference[d - 1][i]))
              throw Error("Grid mismatch on day " + d);
            peak = Math.max(peak, infected);
            S(modes[m] + " · Day " + d + " / " + days);
            if (m === mode) F(current.slice());
            if (!m && d % 5 === 0) await new Promise((r) => setTimeout(r, 0));
          }
        } finally {
          stop();
        }
        R((prev) => [...prev, { mode: m, ms, sum: hash(current), peak }]);
      }
      S("Verified · All " + days + " daily grids match");
    } catch (e) {
      S(controller.signal.aborted ? "Stopped" : String(e));
    } finally {
      B(false);
    }
  }
  function select(
    label: string,
    options: (string | number)[],
    index: number,
    set: (x: number) => void,
  ) {
    return (
      <label>
        {label}
        <select
          disabled={busy}
          value={index}
          onChange={(e) => {
            if (set === M) F(undefined);
            else clear();
            set(+e.target.value);
          }}
        >
          {options.map((o, i) => (
            <option value={i} key={o}>
              {o}
            </option>
          ))}
        </select>
      </label>
    );
  }
  return (
    <div className="layout lab">
      <aside>
        <h2>
          <Cpu />
          Execution settings
        </h2>
        {select("Visualize mode", modes, mode, M)}
        {select("Partition", patterns, kind, K)}
        {select("Parallel workers", [1, 2, 4, 8], Math.log2(workers), (i) =>
          T(2 ** i),
        )}
        {select(
          "Pool chunks",
          [1, 2, 4, 8].map((x) => x * workers),
          Math.log2(multiple),
          (i) => C(2 ** i),
        )}
        {select(
          "Grid width",
          [120, 200, 500],
          [120, 200, 500].indexOf(size),
          (i) => N([120, 200, 500][i]),
        )}
        {select(
          "Simulation days",
          [10, 20, 50],
          [10, 20, 50].indexOf(days),
          (i) => D([10, 20, 50][i]),
        )}
        <button
          className="primary"
          style={{ width: "100%" }}
          onClick={() => (busy ? abort.current?.abort() : run())}
        >
          <Play />
          {busy ? "Stop" : "Compare all modes"}
        </button>
      </aside>
      <section>
        <h2>
          {modes[mode]} · {t} {t === 1 ? "worker" : "workers"} · {c}{" "}
          {c === 1 ? "chunk" : "chunks"}
        </h2>
        <div className="views dual">
          <div>
            <canvas ref={map} width={size * 4} height={size * 4} />
            <div className="legend">
              {jobs.map((_, i) => (
                <span key={i}>
                  <i style={{ background: palette[i] }} />W{i + 1}
                </span>
              ))}
            </div>
          </div>
          <div>
            <h2 aria-live="polite">{status}</h2>
            <p>
              {mode
                ? [
                    "Horizontal bands of consecutive rows.",
                    "Rectangular tiles split across workers.",
                    "Every worker takes alternating rows at a fixed stride.",
                  ][kind]
                : "One execution lane owns every cell."}{" "}
              White cells show active infections during the selected run.
            </p>
            <hr />
            <strong>Measured on this device</strong>
            <p>
              Seed {config.seed} · {size} × {size} · {days} days
              <br />
              {crossOriginIsolated ? "Shared buffers" : "Message passing"} ·
              WebAssembly
            </p>
            <p>
              Transmission, vaccination, masks and lockdown follow the
              Simulation tab. Each run starts at day zero.
            </p>
          </div>
        </div>
        <div style={{ overflowX: "auto" }}>
          <table>
            <thead>
              <tr>
                {["Mode", "Time", "Speedup", "Efficiency", "Checksum"].map(
                  (x) => (
                    <th key={x}>{x}</th>
                  ),
                )}
              </tr>
            </thead>
            <tbody>
              {modes.map((name, i) => {
                const row = results[i],
                  ratio = row ? results[0].ms / row.ms : 0;
                return (
                  <tr key={name}>
                    <td>{name}</td>
                    <td>{row ? row.ms.toFixed(2) + " ms" : "—"}</td>
                    <td>{row ? ratio.toFixed(2) + "×" : "—"}</td>
                    <td>
                      {row
                        ? ((100 * ratio) / (i ? workers : 1)).toFixed(1) + "%"
                        : "—"}
                    </td>
                    <td>{row?.sum || "—"}</td>
                  </tr>
                );
              })}
            </tbody>
          </table>
        </div>
        <p>
          Single run per mode. Includes worker startup and communication.
          Excludes initialization, rendering and verification. Small grids often
          favor sequential execution.
        </p>
      </section>
    </div>
  );
}
export function Architecture() {
  return (
    <section>
      <Flow />
      {[
        [
          "01 · Initialize",
          "The seed and cell coordinates determine vaccination and initial infections. The browser and native builds share C++ random functions.",
        ],
        [
          "02 · Partition",
          "Sequential execution uses one WebAssembly instance. Worker per day starts one Web Worker per chunk each day. The pool keeps workers alive and assigns chunks round-robin.",
        ],
        [
          "03 · Synchronize",
          "Workers read a snapshot and update disjoint regions. The coordinator waits for every count before swapping grids. Isolated browsers use shared buffers. Other browsers copy messages.",
        ],
        [
          "04 · Verify",
          "The lab compares every cell including infection age to the sequential reference each day. The displayed checksum is FNV-1a over the final grid. Speedup divides serial time by elapsed time. Efficiency divides speedup by worker count.",
        ],
        [
          "05 · Native engine",
          "The Benchmarks tab reports recorded C++ experiments. The native CLI also supports bounded asynchronous PPM writes and concurrent sweeps. The browser lab measures computation and worker overhead only.",
        ],
      ].map(([title, text]) => (
        <div key={title}>
          <h2>{title}</h2>
          <p>{text}</p>
          <hr />
        </div>
      ))}
    </section>
  );
}
