export {};
let engine: any;
self.onmessage = ({ data: { module, id, beta, v, seed } }) => {
  engine ??= new WebAssembly.Instance(module).exports;
  engine.start(120, seed, v / 100);
  let peak = 10,
    peakDay = 0,
    days = 0,
    deaths = 0,
    active = 10,
    cases = 10;
  while (active && days < 180) {
    const ptr = engine.step(beta / 100, 0);
    days++;
    active = deaths = cases = 0;
    for (const x of new Uint8Array(engine.memory.buffer, ptr, 14400)) {
      if (x === 1 || x >= 5) active++;
      if (x === 4) deaths++;
      if (x !== 0 && x !== 3) cases++;
    }
    if (active > peak) {
      peak = active;
      peakDay = days;
    }
  }
  self.postMessage([
    id,
    beta,
    v,
    seed,
    peak,
    peakDay,
    cases,
    deaths,
    days,
    active,
  ]);
};
