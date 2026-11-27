// The bwserve messages a real camera sends (captured with the `ui` console
// command into tools/fixtures/ui-capture.txt) parse with bitwrench, carry
// valid frames, and every button they mount has a handler.
import test from 'node:test';
import assert from 'node:assert/strict';
import { read, loadBw } from './helpers.mjs';

const bw = loadBw();
const lines = read('tools/fixtures/ui-capture.txt').split('\n').filter((l) => l.startsWith('UI:')).map((l) => l.slice(3));
const msgs = lines.map((l) => bw.parseJSONFlex(l));
const ops = msgs.flatMap((m) => (m.type === 'batch' ? m.ops : [m]));
const TYPES = new Set(['mount', 'patch', 'append', 'replace', 'remove', 'update', 'call', 'message', 'batch']);

test('the capture has a page mount, a frame and a status update', () => {
  assert.ok(lines.length >= 4);
  assert.ok(ops.some((o) => o.type === 'mount' && o.ref === '#app'));
  assert.ok(ops.some((o) => o.type === 'call' && o.name === 'thermal'));
  assert.ok(ops.some((o) => o.type === 'patch' && o.ref === 'fb-heap'));
});

test('every message is protocol v1 with a known type', () => {
  for (const m of msgs) assert.ok(m.type === 'batch' || m.v === 1);
  for (const o of ops) { assert.equal(o.v, 1); assert.ok(TYPES.has(o.type), o.type); }
});

test('frames decode to 32x24 plausible temperatures', () => {
  for (const o of ops.filter((x) => x.type === 'call')) {
    const a = o.args[0];
    assert.equal(a.w * a.h, 768);
    const b = Buffer.from(a.px, 'base64');
    assert.equal(b.length, 1536);
    for (let i = 0; i < 768; i++) { const t = b.readInt16LE(2 * i) / 100; assert.ok(t > -40 && t < 300, `t=${t}`); }
    assert.ok(a.lo < a.hi);
    assert.ok(['nearest', 'bilinear', 'bicubic'].includes(a.interp));
  }
});

test('every bw_act_* button mounted by the device has a handler', () => {
  const mount = JSON.stringify(ops.filter((o) => o.type === 'mount'));
  const actions = [...new Set([...mount.matchAll(/bw_act_([\w-]+)/g)].map((m) => m[1]))];
  assert.ok(actions.length > 20, `found ${actions.length} actions`);
  const net = read('src/net.cpp'), painter = read('docs/thermal.js');
  const exact = new Set([...net.matchAll(/strcmp\(a, "([\w-]+)"\) == 0/g)].map((m) => m[1]));
  const prefixes = [...net.matchAll(/strncmp\(a, "([\w-]+)", \d+\) == 0/g)].map((m) => m[1]);
  const local = new Set([...painter.matchAll(/bw\.sub\('act:([\w-]+)'/g)].map((m) => m[1]));
  for (const a of actions) {
    const ok = exact.has(a) || prefixes.some((p) => a.startsWith(p)) || local.has(a);
    assert.ok(ok, `no handler for action "${a}"`);
  }
});
