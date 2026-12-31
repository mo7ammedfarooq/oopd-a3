export {};
let wasm: any;
self.onmessage = ({ data }) => {
  const { module, grid, n, seed, day, beta, parts, shared } = data;
  wasm ??= new WebAssembly.Instance(module).exports;
  new Uint8Array(wasm.memory.buffer, wasm.buffer(0), n * n).set(grid);
  const result = new Uint8Array(wasm.memory.buffer, wasm.buffer(1), n * n);
  const out: Uint8Array = shared || new Uint8Array(n * n);
  let count = 0;
  for (const [top, end, left, right, stride] of parts) {
    count += wasm.region(n, seed, day, beta, top, end, left, right, stride, 0);
    for (let y = top; y < end; y += stride) {
      const i = y * n + left;
      out.set(result.subarray(i, y * n + right), i);
    }
  }
  self.postMessage(
    { count, out: shared ? null : out },
    { transfer: shared ? [] : [out.buffer] },
  );
};
