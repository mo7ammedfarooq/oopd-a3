import { useEffect, useRef, useState } from "react";
type Props = { module: WebAssembly.Module };
function save(blob: Blob, name: string) {
  const link = document.createElement("a");
  link.href = URL.createObjectURL(blob);
  link.download = name;
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 1000);
}
export function Sweep({ module }: Props) {
  const [rate, B] = useState(8),
    [v, V] = useState(20),
    [workers, W] = useState(2),
    [limit, L] = useState(0);
  const [rows, R] = useState<number[][]>([]),
    [busy, run] = useState(false),
    [msg, S] = useState("Ready");
  const cancel = useRef(false),
    pool = useRef<Worker[]>([]);
  useEffect(
    () => () => {
      cancel.current = true;
      pool.current.forEach((w) => w.terminate());
    },
    [],
  );
  const header = [
    "ID",
    "β %",
    "Vax %",
    "Seed",
    "Peak",
    "Peak day",
    "Cases",
    "Deaths",
    "Days",
    "Active",
  ];
  function start() {
    cancel.current = false;
    R([]);
    run(true);
    S("Running");
    const queue = Array.from({ length: 18 }, (_, i) => ({
      id: i + 1,
      beta: rate + (Math.floor(i / 6) - 1) * 2,
      v: i % 6 < 3 ? 0 : v,
      seed: (i % 3) + 1,
    }));
    const deadline = limit ? performance.now() + limit * 1000 : Infinity;
    let live = workers;
    function assign(w: Worker) {
      if (cancel.current || performance.now() >= deadline || !queue.length) {
        w.terminate();
        if (!--live) {
          run(false);
          S(
            queue.length
              ? "Unstarted IDs · " + queue.map((q) => q.id).join(", ")
              : "Complete",
          );
        }
        return;
      }
      w.postMessage({ module, ...queue.shift() });
    }
    pool.current = Array.from({ length: workers }, () => {
      const w = new Worker(new URL("./sweep.ts", import.meta.url), {
        type: "module",
      });
      w.onmessage = (e) => {
        R((old) => [...old, e.data]);
        assign(w);
      };
      w.onerror = () => {
        pool.current.forEach((x) => x.terminate());
        S("Worker failed. Retry the experiment.");
        run(false);
      };
      assign(w);
      return w;
    });
  }
  return (
    <div className="layout experiments">
      <aside>
        <h2>Parameter sweep</h2>
        <label>
          Transmission · {rate - 2}, {rate}, {rate + 2}%
          <input
            disabled={busy}
            type="range"
            min="3"
            max="30"
            value={rate}
            onChange={(e) => B(+e.target.value)}
          />
        </label>
        <label>
          Vaccination · 0 and {v}%
          <input
            disabled={busy}
            type="range"
            min="5"
            max="90"
            value={v}
            onChange={(e) => V(+e.target.value)}
          />
        </label>
        <label>
          Workers
          <select
            disabled={busy}
            value={workers}
            onChange={(e) => W(+e.target.value)}
          >
            {[1, 2, 4].map((n) => (
              <option key={n}>{n}</option>
            ))}
          </select>
        </label>
        <label>
          Time limit
          <select
            disabled={busy}
            value={limit}
            onChange={(e) => L(+e.target.value)}
          >
            {[0, 1, 2, 5].map((n) => (
              <option key={n} value={n}>
                {n ? n + " s" : "Unlimited"}
              </option>
            ))}
          </select>
        </label>
        <button
          className="primary"
          onClick={() =>
            busy
              ? ((cancel.current = true), S("Finishing active runs"))
              : start()
          }
        >
          {busy ? "Cancel pending" : "Run 18 simulations"}
        </button>
      </aside>
      <section>
        <div className="row">
          <h2>{rows.length} / 18 complete</h2>
          <button
            disabled={!rows.length}
            onClick={() =>
              save(new Blob([[header, ...rows].join("\n")]), "sweep.csv")
            }
          >
            Export CSV
          </button>
        </div>
        <progress max="18" value={rows.length} />
        <p role="status">{msg}</p>
        <p>
          120 × 120 · Three seeds · No masks or lockdown. Runs stop at
          extinction or day 180. Active shows infections remaining. Results
          appear in completion order.
        </p>
        <div className="scroll">
          <table>
            <thead>
              <tr>
                {header.map((h) => (
                  <th key={h}>{h}</th>
                ))}
              </tr>
            </thead>
            <tbody>
              {rows.map((row) => (
                <tr key={row[0]}>
                  {row.map((v, j) => (
                    <td key={j}>{v}</td>
                  ))}
                </tr>
              ))}
            </tbody>
          </table>
        </div>
      </section>
    </div>
  );
}
const delay = (ms: number) =>
  new Promise<void>((resolve) => setTimeout(resolve, ms));
function database() {
  return new Promise<IDBDatabase>((resolve, reject) => {
    const req = indexedDB.open("epidemic-snapshots", 1);
    req.onupgradeneeded = () => req.result.createObjectStore("frames");
    req.onsuccess = () => resolve(req.result);
    req.onerror = () => reject(req.error);
  });
}
async function write(db: IDBDatabase, key: string, blob: Blob, ms: number) {
  await delay(ms);
  await new Promise<void>((resolve, reject) => {
    const tx = db.transaction("frames", "readwrite");
    tx.oncomplete = () => resolve();
    tx.onabort = () => reject(tx.error);
    tx.objectStore("frames").put(blob, key);
  });
}
function ppm(grid: Uint8Array) {
  const rgb = [
    [64, 87, 116],
    [255, 104, 92],
    [36, 212, 179],
    [147, 144, 255],
    [255, 190, 98],
  ];
  const pixels = new Uint8Array(grid.length * 3);
  grid.forEach((x, i) => pixels.set(rgb[x >= 5 ? 1 : x], 3 * i));
  return new Blob(["P6\n120 120\n255\n", pixels], {
    type: "image/x-portable-pixmap",
  });
}
export function AsyncLab({ module }: Props) {
  const [q, Q] = useState(3),
    [k, K] = useState(5),
    [ms, M] = useState(100),
    [busy, B] = useState(false),
    [msg, S] = useState("Ready"),
    [times, T] = useState<number[]>([]),
    [depth, P] = useState(0),
    [frame, F] = useState<Blob>();
  const stop = useRef(false);
  useEffect(
    () => () => {
      stop.current = true;
    },
    [],
  );
  async function start() {
    stop.current = false;
    B(true);
    T([]);
    F(undefined);
    let db: IDBDatabase | undefined;
    try {
      db = await database();
      for (const [index, name] of [
        "No writes",
        "Blocking",
        "Async",
      ].entries()) {
        const m = new WebAssembly.Instance(module).exports as any;
        m.start(120, 42, 0);
        let failed = false,
          latest: Blob | undefined;
        const pending: Promise<void>[] = [];
        const launch = performance.now();
        for (let day = 1; day <= 60 && !stop.current; day++) {
          const ptr = m.step(0.12, 0);
          if (index && day % k === 0) {
            if (pending.length === (index === 1 ? 1 : q)) await pending.shift();
            latest = ppm(new Uint8Array(m.memory.buffer, ptr, 14400));
            P((x) => x + 1);
            pending.push(
              write(db, name + day, latest, ms)
                .catch(() => {
                  failed = true;
                })
                .finally(() => P((x) => x - 1)),
            );
            S(name + " · Day " + day + " / 60");
            if (index === 1) await pending.shift();
          }
        }
        await Promise.all(pending);
        if (stop.current) return;
        if (failed) throw Error("Snapshot write failed");
        const elapsed = performance.now() - launch;
        T((old) => [...old, elapsed]);
        F(latest);
      }
      S("All writes completed");
    } catch (e) {
      S(String(e));
    } finally {
      db?.close();
      B(false);
      P(0);
    }
  }
  return (
    <div className="layout experiments">
      <aside>
        <h2>Snapshot settings</h2>
        {(
          [
            ["Queue limit", q, Q, 1, 8, 1],
            ["Interval (days)", k, K, 1, 10, 1],
            ["Latency (ms)", ms, M, 0, 300, 10],
          ] as const
        ).map(([label, value, set, min, max, step]) => (
          <label key={label}>
            {label} · {value}
            <input
              disabled={busy}
              type="range"
              {...{ min, max, step, value }}
              onChange={(e) => {
                set(+e.target.value);
                T([]);
                F(undefined);
                S("Ready");
              }}
            />
          </label>
        ))}
        <button className="primary" disabled={busy} onClick={start}>
          {busy ? "Measuring…" : "Compare writes"}
        </button>
      </aside>
      <section>
        <div className="row">
          <h2>Pending writes</h2>
          <span className="pill">
            {depth} / {q}
          </span>
        </div>
        <div className="slots">
          {Array.from({ length: q }, (_, i) => (
            <i
              key={i}
              style={{ background: i < depth ? "#008779" : "#dce6ec" }}
            />
          ))}
        </div>
        <p role="status">{msg}</p>
        <hr />
        <h2>Elapsed time · milliseconds</h2>
        {["No writes", "Blocking", "Async"].map((name, i) => (
          <div className="bar" key={name}>
            {name}
            <div
              style={{
                width: ((times[i] || 0) * 50) / Math.max(1, ...times) + "%",
              }}
            />
            {times[i]?.toFixed(1) || "—"}
          </div>
        ))}
        {times.length === 3 && (
          <strong>
            Async took {Math.abs(100 * (1 - times[2] / times[1])).toFixed(1)}%{" "}
            {times[2] < times[1] ? "less" : "more"} time than blocking.
          </strong>
        )}
        <p>
          60 days · 120 × 120 · Seed 42. Each write stores a PPM snapshot in
          this browser’s IndexedDB after the selected simulated delay. Blocking
          waits after every write. Async waits for the oldest at capacity and
          drains the queue before stopping the clock.
        </p>
        {frame && !busy && (
          <button onClick={() => save(frame, "snapshot.ppm")}>
            Download last PPM
          </button>
        )}
      </section>
    </div>
  );
}
