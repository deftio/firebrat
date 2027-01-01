// Every TACO the camera sends (mount, append, replace) passes bitwrench-verify
// in wire mode: the same check a firmware build can run on generated UI.
// tests/js/vendor/bitwrench-verify.mjs is bitwrench 2.1.16's published
// dist/bitwrench-verify.esm.js, renamed to .mjs so Node loads it as a module.
import test from 'node:test';
import assert from 'node:assert/strict';
import { verify } from './vendor/bitwrench-verify.mjs';
import { read, loadBw } from './helpers.mjs';

const bw = loadBw();
const msgs = read('tools/fixtures/ui-capture.txt').split('\n')
  .filter((l) => l.startsWith('UI:')).map((l) => bw.parseJSONFlex(l.slice(3)));
const ops = msgs.flatMap((m) => (m.type === 'batch' ? m.ops : [m]));
const tacos = ops.filter((o) => o.taco !== undefined).map((o) => [o.type + ' ' + o.ref, o.taco]);

test('the capture mounts the page, controls, quality and stats (their labels carry the unit)', () => {
  assert.deepEqual(tacos.map(([w]) => w).sort(),
    ['mount #app', 'mount #fb-controls-slot', 'mount #fb-quality-slot', 'mount #fb-stats-slot']);
});

test('every TACO from the camera passes bitwrench-verify (wire mode, warnings fail too)', () => {
  for (const [where, taco] of tacos) {
    assert.doesNotThrow(() => verify.assert(taco, { mode: 'wire', strict: true }), where);
  }
});

test('verify catches what a firmware bug would produce', () => {
  // So a clean run above means something: these are mistakes C++ composition could make.
  const codes = (t) => verify(t, { mode: 'wire' }).map((f) => f.code);
  assert.ok(codes({ tag: 'div', c: 'x' }).length, 'wrong key for the tag');
  assert.ok(codes({ t: 'button', a: { onclick: 'go()' }, c: 'x' }).length, 'string handler over the wire');
  assert.ok(codes({ t: 'span', a: { style: 7 } }).length, 'style that is neither string nor object');
});
