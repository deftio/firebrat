// docs/thermal.js: the frame painter shared by the camera's page, the live
// camera page and the website demo.
import test from 'node:test';
import assert from 'node:assert/strict';
import { loadPainter, fakeCanvas, int16b64 } from './helpers.mjs';

const { Firebrat, bw } = loadPainter();
const W = 32, H = 24, N = W * H;
const hex = (c) => [(c >> 16) & 255, (c >> 8) & 255, c & 255];

test('exposes the painter and registers the thermal remote', () => {
  assert.deepEqual(Object.keys(Firebrat.PALETTES), ['iron', 'rainbow', 'gray', 'hot', 'arctic']);
  assert.deepEqual(Firebrat.INTERP, ['nearest', 'bilinear', 'bicubic']);
  assert.equal(typeof bw._clientRemotes.thermal, 'function');
});

test('decodes int16 centi-degrees, including below zero', () => {
  const vals = Array.from({ length: N }, (_, i) => -20 + i * 0.37);
  const t = Firebrat.decode(int16b64(vals), N);
  vals.forEach((v, i) => assert.ok(Math.abs(t[i] - v) < 0.006, `pixel ${i}`));
});

test('nearest paints real pixels: 10x blocks, palette ends at range ends', () => {
  const t = new Float32Array(N).map((_, i) => (i % W < 16 ? 20 : 30));
  const cv = fakeCanvas();
  Firebrat.paint(cv, { w: W, h: H, t, pal: 'iron', interp: 'nearest', lo: 20, hi: 30 });
  assert.equal(cv.width, 320);
  assert.equal(cv.height, 240);
  assert.equal(cv.style.imageRendering, 'pixelated');
  assert.deepEqual(cv.pixel(5, 5), hex(Firebrat.PALETTES.iron[0]));     // left half: coldest colour
  assert.deepEqual(cv.pixel(315, 235), hex(0xffffff));                    // right half: hottest
  assert.deepEqual(cv.pixel(159, 100), cv.pixel(150, 100));               // within one source pixel
});

test('every interpolation keeps a flat scene flat', () => {
  for (const interp of Firebrat.INTERP) {
    const cv = fakeCanvas();
    Firebrat.paint(cv, { w: W, h: H, t: new Float32Array(N).fill(25), pal: 'gray', interp, lo: 20, hi: 30 });
    const ref = cv.pixel(0, 0);
    for (const [x, y] of [[100, 50], [319, 239], [160, 120]]) assert.deepEqual(cv.pixel(x, y), ref, interp);
    assert.ok(Math.abs(ref[0] - 127) <= 1, 'gray at mid-range is mid-gray');
  }
});

test('compact (Bluetooth) frames decode within one 8-bit step', () => {
  const vals = Array.from({ length: N }, (_, i) => 21 + (i * 13) % 140 / 10);
  const qlo = Math.min(...vals), qhi = Math.max(...vals), step = (qhi - qlo) / 255;
  const q = Buffer.from(vals.map((v) => Math.round((v - qlo) / step))).toString('base64');
  const cv = fakeCanvas();
  const t = Firebrat.paint(cv, { w: W, h: H, q, qlo, qhi, pal: 'hot', interp: 'bicubic', lo: qlo, hi: qhi });
  vals.forEach((v, i) => assert.ok(Math.abs(t[i] - v) <= step / 2 + 1e-6, `pixel ${i}`));
});

test('gradient() lists every palette stop', () => {
  const g = Firebrat.gradient('hot');
  assert.equal((g.match(/#[0-9a-f]{6}/g) || []).length, Firebrat.PALETTES.hot.length);
});

test('units: frames are degrees C; the read-outs follow the frame\'s unit', () => {
  assert.equal(Firebrat.inUnit(100, { unit: 'F' }), 212);
  assert.equal(Firebrat.inUnit(-40, { unit: 'F' }), -40);
  assert.equal(Firebrat.inUnit(36.6, { unit: 'C' }), 36.6);
  assert.equal(Firebrat.inUnit(36.6, {}), 36.6);             // older firmware sends no unit: C
  assert.equal(Firebrat.unitLabel({ unit: 'F' }), '°F');
  assert.equal(Firebrat.unitLabel({}), '°C');
});
