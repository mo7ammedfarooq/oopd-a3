import { readFileSync, mkdtempSync, rmSync } from "node:fs";
import { execFileSync } from "node:child_process";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import assert from "node:assert/strict";
const { instance } = await WebAssembly.instantiate(
  readFileSync("public/model.wasm"),
);
const m = instance.exports;
const tmp = mkdtempSync(join(tmpdir(), "epi-"));
try {
  for (const [n, v, b, lock] of [
    [120, 0, 0.12, false],
    [120, 0, 0.12, true],
    [60, 0.4, 0.08, true],
    [200, 0.1, 0.06, false],
  ]) {
    execFileSync(
      resolve("pandemic"),
      [
        "--N",
        n,
        "--v",
        v,
        "--beta",
        b,
        "--lambda",
        lock ? 0.3 : 1,
        "--days",
        80,
        "--fixed-days",
      ].map(String),
      { cwd: tmp },
    );
    const rows = readFileSync(join(tmp, "results.csv"), "utf8")
      .trim()
      .split("\n")
      .slice(1);
    assert.equal(rows.length, 81);
    rows.forEach((line, i) => {
      const ptr = i ? m.step(b, +lock) : m.start(n, 42, v);
      const counts = [0, 0, 0, 0, 0];
      for (const x of new Uint8Array(m.memory.buffer, ptr, n * n))
        counts[x >= 5 ? 1 : x]++;
      assert.deepEqual(counts, line.split(",").slice(1, 6).map(Number));
    });
  }
} finally {
  rmSync(tmp, { recursive: true });
}
