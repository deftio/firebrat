// Everything AGENTS.md says to "keep in step" across C++, JavaScript, Python
// and the docs. A change made in one place and not the others fails here.
import test from 'node:test';
import assert from 'node:assert/strict';
import { read, loadPainter } from './helpers.mjs';

const hexList = (s) => [...s.matchAll(/0x([0-9a-fA-F]{6})/g)].map((m) => m[1].toLowerCase());

function cppPalettes() {
  const src = read('src/imaging.cpp');
  const arrays = Object.fromEntries([...src.matchAll(/static const uint32_t (P_\w+)\[\] = \{([^}]+)\}/g)].map((m) => [m[1], hexList(m[2])]));
  return Object.fromEntries([...src.matchAll(/\{"(\w+)", (P_\w+), \d+\}/g)].map((m) => [m[1], arrays[m[2]]]));
}
function pyPalettes() {
  const src = read('tools/firebrat.py');
  const block = src.slice(src.indexOf('PALETTES = {'), src.indexOf('}', src.indexOf('PALETTES = {')));
  return Object.fromEntries([...block.matchAll(/"(\w+)": \[([^\]]+)\]/g)].map((m) => [m[1], hexList(m[2])]));
}
const jsPalettes = () => Object.fromEntries(Object.entries(loadPainter().Firebrat.PALETTES)
  .map(([k, v]) => [k, v.map((c) => c.toString(16).padStart(6, '0'))]));

test('palettes are identical in firmware, browser painter and host tool', () => {
  const c = cppPalettes();
  assert.equal(Object.keys(c).length, 5);
  assert.deepEqual(jsPalettes(), c);
  assert.deepEqual(pyPalettes(), c);
});

test('interpolation and median names match', () => {
  const cpp = read('src/imaging.cpp');
  const names = (re) => [...(cpp.match(re) || ['', ''])[1].matchAll(/"([\w]+)"/g)].map((m) => m[1]);
  assert.deepEqual(names(/INTERP_NAMES\[3\] = \{([^}]+)\}/), loadPainter().Firebrat.INTERP);
  assert.match(read('tools/firebrat.py'), /INTERP = \("nearest", "bilinear", "bicubic"\)/);
  assert.deepEqual(names(/MEDIAN_NAMES\[3\] = \{([^}]+)\}/), ['off', 'cross', '3x3']);
});

test('Bluetooth UUIDs used by the web pages exist on the device', () => {
  const ble = read('src/ble.cpp');
  const defined = new Set([...ble.matchAll(/"(8f3c000\d-5a1e-4c2b-9d7e-6a7b48e1c0de)"/g)].map((m) => m[1]));
  for (const f of ['docs/setup.js', 'docs/camera.js']) {
    const js = read(f);
    assert.match(js, /'8f3c000' \+ n \+ '-5a1e-4c2b-9d7e-6a7b48e1c0de'/, `${f} uses the same base UUID`);
    for (const m of js.matchAll(/U\((\d)\)/g)) assert.ok(defined.has(`8f3c000${m[1]}-5a1e-4c2b-9d7e-6a7b48e1c0de`), `${f} U(${m[1]})`);
  }
});

test('element ids the painter touches are mounted by the device', () => {
  const net = read('src/net.cpp'), js = read('docs/thermal.js');
  const used = new Set([...js.matchAll(/(?:getElementById|bw\.patch)\('(fb-[\w-]+)'/g)].map((m) => m[1]));
  for (const id of used) assert.ok(net.includes(`'${id}'`) || net.includes(`"${id}"`), `${id} not in src/net.cpp`);
});

test('the version is the same everywhere', () => {
  const v = read('VERSION').trim();   // the one source (tools/version.py writes the rest)
  for (const f of ['docs/index.html', 'docs/camera.html', 'docs/setup.html', 'docs/how-it-works.html', 'docs/docs.html', 'docs/404.html'])
    assert.ok(read(f).includes(`v${v}`), `${f} shows v${v}`);
  assert.ok(read('README.md').includes(`version-${v}-`), 'README badge');
  assert.match(read('CHANGELOG.md'), new RegExp(`## v${v.replace(/\./g, '\\.')}`));
});

test('theme seeds match between the camera page and the website', () => {
  const seeds = (s) => s.slice(s.indexOf('bw.loadStyles('), s.indexOf(');', s.indexOf('bw.loadStyles('))).replace(/\s+/g, '');
  assert.equal(seeds(read('web/index.html')), seeds(read('docs/site.js')));
});

test('llms.txt is the same in the repo and on the site', () => {
  assert.equal(read('llms.txt'), read('docs/llms.txt'));
});

test('the LCD boot logo was generated from the current logo.svg', async () => {
  const { createHash } = await import('node:crypto');
  const { readFileSync } = await import('node:fs');
  const { join } = await import('node:path');
  const svg = readFileSync(join(import.meta.dirname, '..', '..', 'docs/img/logo.svg'));
  const want = createHash('sha256').update(svg).digest('hex');
  assert.match(read('include/logo_lcd.h'), new RegExp(`logo\\.svg sha256: ${want}`),
    'docs/img/logo.svg changed: run python3 tools/make_lcd_logo.py');
});
