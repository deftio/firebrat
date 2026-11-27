/* Firebrat site: shared behaviour for every page.
 *
 * - bw.actions powers every bw_act_* button (the theme toggle is handled in
 *   thermal.js, shared with the camera's own UI).
 * - On the home page: replays frames recorded from a real Firebrat through the
 *   same painter the camera uses (window.Firebrat.paint), with palette and
 *   interpolation chips, and paints the comparison figures.
 */
(function () {
  'use strict';
  bw.actions.enable();

  var cv = document.getElementById('demo-canvas');
  var figures = document.querySelectorAll('canvas[data-demo]');
  if (!cv && !figures.length) return;

  var still = window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches;
  var state = { pal: 'iron', interp: 'bicubic', i: 0, frames: null, w: 32, h: 24, visible: true };

  function frameData(k, pal, interp) {
    var f = state.frames[k % state.frames.length];
    return { w: state.w, h: state.h, lo: f.lo, hi: f.hi, t: f.t, pal: pal, interp: interp };
  }

  function draw() {
    if (!cv || !state.frames) return;
    var d = frameData(state.i, state.pal, state.interp);
    Firebrat.paint(cv, d);
    var mx = -1e9, mn = 1e9;
    for (var j = 0; j < d.t.length; j++) { if (d.t[j] > mx) mx = d.t[j]; if (d.t[j] < mn) mn = d.t[j]; }
    bw.patch('demo-max', mx.toFixed(1));
    bw.patch('demo-min', mn.toFixed(1));
  }

  function paintFigures() {
    var k = Math.floor(state.frames.length / 2);
    for (var i = 0; i < figures.length; i++) {
      var c = figures[i], kind = c.getAttribute('data-demo'), v = c.getAttribute('data-value');
      Firebrat.paint(c, frameData(k, kind === 'pal' ? v : 'iron', kind === 'interp' ? v : 'bicubic'), 10);
    }
  }

  function choose(group, value) {
    state[group] = value;
    var prefix = group === 'pal' ? 'bw_act_demo-pal-' : 'bw_act_demo-interp-';
    var chips = document.querySelectorAll('[class*="' + prefix + '"]');
    for (var i = 0; i < chips.length; i++) {
      var on = chips[i].classList.contains(prefix + value);
      chips[i].classList.toggle('fb_on', on);
      chips[i].setAttribute('aria-pressed', on ? 'true' : 'false');
    }
    if (group === 'pal') bw.patch('demo-bar', { style: 'background:' + Firebrat.gradient(value) });
    draw();
  }

  Object.keys(Firebrat.PALETTES).forEach(function (p) { bw.sub('act:demo-pal-' + p, function () { choose('pal', p); }); });
  Firebrat.INTERP.forEach(function (m) { bw.sub('act:demo-interp-' + m, function () { choose('interp', m); }); });

  fetch('demo-frames.json').then(function (r) { return r.json(); }).then(function (data) {
    state.w = data.w; state.h = data.h;
    state.frames = data.frames.map(function (f) { return { lo: f.lo, hi: f.hi, t: Firebrat.decode(f.px, data.w * data.h) }; });
    bw.patch('demo-bar', { style: 'background:' + Firebrat.gradient(state.pal) });
    draw();
    paintFigures();
    if (still || !cv) return;
    if ('IntersectionObserver' in window) {
      new IntersectionObserver(function (es) { state.visible = es[0].isIntersecting; }).observe(cv);
    }
    setInterval(function () {
      if (!state.visible || document.hidden) return;
      state.i = (state.i + 1) % state.frames.length;
      draw();
    }, 1000 / (data.fps || 4));
  }).catch(function () { /* offline or file://: the static fallback stays */ });
})();
