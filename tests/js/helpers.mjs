// Shared helpers for the Node tests (node --test tests/js). No npm packages:
// bitwrench is the vendored build in docs/vendor, loaded with require().
import { createRequire } from 'node:module';
import fs from 'node:fs';
import path from 'node:path';
import vm from 'node:vm';
import { fileURLToPath } from 'node:url';

export const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..');
export const read = (rel) => fs.readFileSync(path.join(ROOT, rel), 'utf8');
export const exists = (rel) => fs.existsSync(path.join(ROOT, rel));
const require = createRequire(import.meta.url);
export const loadBw = () => require(path.join(ROOT, 'docs/vendor/bitwrench.umd.min.js'));

// A canvas good enough for Firebrat.paint(): records the last ImageData.
export function fakeCanvas() {
  const cv = { width: 0, height: 0, style: {}, img: null };
  cv.getContext = () => ({
    createImageData: (w, h) => ({ width: w, height: h, data: new Uint8ClampedArray(w * h * 4) }),
    putImageData: (img) => { cv.img = img; }
  });
  cv.pixel = (x, y) => { const i = (y * cv.img.width + x) * 4; return Array.from(cv.img.data.slice(i, i + 3)); };
  return cv;
}

// Run docs/thermal.js the way a page does, with just enough of a browser.
export function loadPainter() {
  const bw = loadBw();
  const listeners = {};
  const ctx = {
    bw, console, atob: (s) => Buffer.from(s, 'base64').toString('binary'),
    document: { addEventListener: (t, f) => { listeners[t] = f; }, getElementById: () => null,
      documentElement: { classList: { contains: () => true } }, createElement: () => fakeCanvas(), body: {} },
    localStorage: { getItem: () => null, setItem() {} }, Date, Math, Float32Array, Uint8Array, Uint8ClampedArray
  };
  ctx.window = ctx;
  vm.createContext(ctx);
  vm.runInContext(read('docs/thermal.js'), ctx, { filename: 'docs/thermal.js' });
  // Plain copies of the data, so assertions do not trip over the VM's own realm.
  const data = JSON.parse(JSON.stringify({ PALETTES: ctx.Firebrat.PALETTES, INTERP: ctx.Firebrat.INTERP }));
  return { Firebrat: Object.assign({}, ctx.Firebrat, data), bw, listeners };
}

export const int16b64 = (vals) => {
  const b = Buffer.alloc(vals.length * 2);
  vals.forEach((v, i) => b.writeInt16LE(Math.round(v * 100), i * 2));
  return b.toString('base64');
};

export const htmlPages = () => fs.readdirSync(path.join(ROOT, 'docs')).filter((f) => f.endsWith('.html'));
