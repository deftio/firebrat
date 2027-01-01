/* Firebrat website: theme, styles and the home-page demo. No build step:
 * this file is loaded in each page's <head>, right after bitwrench.js, and
 * does three things.
 *
 *  1. Theme. bitwrench derives the palettes from two seeds; dark is the
 *     default (pages carry class="bw_theme_alt" on <html>), and a saved light
 *     choice is restored before first paint. The camera's own page
 *     (web/index.html) uses the same seeds.
 *  2. Styles, as data: one bw.css() rules object, injected once.
 *  3. The home-page demo (frames recorded from a real Firebrat, replayed with
 *     the camera's painter from thermal.js) and the comparison figures.
 */
(function () {
  'use strict';

  bw.loadStyles({
    primary: '#e8590c',
    secondary: '#7a0f8a',
    alternate: { primary: '#ff7a1a', secondary: '#c77dff', background: '#0b0c10', surface: '#15171d' }
  });
  try { if (localStorage.getItem('fb-theme') === 'light') bw.setThemeMode('primary'); } catch (e) {}

  // ---------------- styles ----------------
  // Layout follows the deftio project sites (bitwrench, quikdown): thin top
  // bar with tab links, compact gradient hero, an install strip, then content
  // in cards with a tinted header. Tokens cover dark and light.
  var MAX = '1180px';
  var column = { maxWidth: MAX, margin: '0 auto', padding: '0 24px', boxSizing: 'border-box' };
  var mono = 'ui-monospace, SFMono-Regular, Menlo, Consolas, monospace';

  var dark = {
    '--fb-bg': '#0d0e12', '--fb-surface': '#15171d', '--fb-surface-2': '#1c1f27', '--fb-head': '#191c23',
    '--fb-text': '#e7e5e4', '--fb-muted': '#9d9aa1', '--fb-border': 'rgba(255,255,255,.08)',
    '--fb-accent': '#ff7a1a', '--fb-accent-soft': 'rgba(255,122,26,.14)', '--fb-code': '#0f1116'
  };
  var light = {
    '--fb-bg': '#f6f4f1', '--fb-surface': '#ffffff', '--fb-surface-2': '#f1ede8', '--fb-head': '#f8f1ea',
    '--fb-text': '#1f1c1a', '--fb-muted': '#625c58', '--fb-border': 'rgba(0,0,0,.09)',
    '--fb-accent': '#d4500a', '--fb-accent-soft': 'rgba(212,80,10,.10)', '--fb-code': '#f3efe9'
  };

  var RULES = {
    ':root': light,
    'html.bw_theme_alt': dark,
    body: { margin: 0, background: 'var(--fb-bg)', color: 'var(--fb-text)',
      font: '15px/1.6 system-ui, -apple-system, "Segoe UI", Roboto, sans-serif', WebkitFontSmoothing: 'antialiased' },
    '::selection': { background: 'var(--fb-accent)', color: '#000' },
    'h1, h2, h3': { lineHeight: 1.2, letterSpacing: '-.01em' },
    'main a, footer a': { color: 'var(--fb-accent)' },
    ':focus-visible': { outline: '2px solid var(--fb-accent)', outlineOffset: '2px' },
    '.fb_muted': { color: 'var(--fb-muted)' },
    '.fb_small': { fontSize: '13px' },
    '@media (prefers-reduced-motion: reduce)': { '*': { transition: 'none !important', animation: 'none !important' } },

    // ---- top bar: thin and always dark, like the other deftio sites ----
    '.fb_topnav': { position: 'sticky', top: 0, zIndex: 20, background: '#111216', borderBottom: '1px solid rgba(255,255,255,.07)' },
    '.fb_topnav_in': { ...column, height: '52px', display: 'flex', alignItems: 'center', gap: '18px' },
    '.fb_topnav a.fb_logo': { display: 'inline-flex', alignItems: 'center', gap: '8px', color: '#f2f0ee', textDecoration: 'none',
      fontWeight: 700, fontSize: '17px', letterSpacing: '-.01em', marginRight: '6px' },
    '.fb_topnav a.fb_logo:hover': { color: '#fff', textDecoration: 'none' },
    '.fb_ver': { fontSize: '12px', fontWeight: 500, color: '#8e8b92', fontFamily: mono },
    '.fb_tabs': { display: 'flex', gap: '2px', alignItems: 'center', overflowX: 'auto', scrollbarWidth: 'none' },
    '.fb_topnav a.fb_tab': { color: '#b9b6bd', textDecoration: 'none', padding: '6px 11px', borderRadius: '6px', fontSize: '14px',
      fontWeight: 500, whiteSpace: 'nowrap' },
    '.fb_topnav a.fb_tab:hover': { color: '#fff', background: 'rgba(255,255,255,.06)', textDecoration: 'none' },
    '.fb_topnav a.fb_tab.fb_active': { color: '#fff', background: '#c2410c' },
    '.fb_topnav_right': { marginLeft: 'auto', display: 'flex', gap: '8px', alignItems: 'center' },
    '.fb_topnav .fb_icon_btn, .fb_topnav a.fb_icon_btn': { width: '32px', height: '32px', display: 'inline-flex', alignItems: 'center', justifyContent: 'center',
      borderRadius: '6px', border: '1px solid rgba(255,255,255,.14)', background: 'transparent', color: '#d8d5d9', cursor: 'pointer',
      textDecoration: 'none' },
    '.fb_topnav .fb_icon_btn:hover, .fb_topnav a.fb_icon_btn:hover': { background: 'rgba(255,255,255,.07)', color: '#fff' },

    // ---- hero: compact gradient band, iron-palette colours ----
    '.fb_hero': { position: 'relative', overflow: 'hidden', color: '#fff',
      background: 'linear-gradient(120deg, #1b0a2a 0%, #4a0f5c 35%, #9a1d4a 65%, #c2410c 100%)' },
    '.fb_hero::after': { content: '""', position: 'absolute', inset: 0, pointerEvents: 'none',
      background: 'radial-gradient(40% 80% at 92% 10%, rgba(251,164,10,.35), transparent 70%)' },
    '.fb_hero_in': { ...column, position: 'relative', zIndex: 1, padding: '26px 24px 24px', display: 'grid',
      gridTemplateColumns: 'minmax(0, 1fr) 360px', gap: '32px', alignItems: 'center' },
    '.fb_hero_brand': { display: 'flex', alignItems: 'center', gap: '12px', marginBottom: '10px' },
    '.fb_hero_brand b': { fontSize: '40px', fontWeight: 800, letterSpacing: '-.025em' },
    '.fb_hero_brand .fb_ver': { color: 'rgba(255,255,255,.6)', alignSelf: 'flex-end', marginBottom: '9px' },
    '.fb_hero h1': { fontSize: '24px', fontWeight: 700, margin: '0 0 8px' },
    '.fb_hero p': { margin: '0 0 12px', maxWidth: '640px', color: 'rgba(255,255,255,.86)' },
    '.fb_pills': { display: 'flex', flexWrap: 'wrap', gap: '4px 0', listStyle: 'none', padding: 0, margin: '0 0 16px',
      fontSize: '13px', color: 'rgba(255,255,255,.78)' },
    '.fb_pills li + li::before': { content: '"·"', margin: '0 10px', opacity: 0.6 },
    '.fb_actions': { display: 'flex', gap: '10px', flexWrap: 'wrap' },
    '.fb_btn': { display: 'inline-flex', alignItems: 'center', gap: '6px', padding: '8px 18px', borderRadius: '6px', fontWeight: 600,
      fontSize: '14px', textDecoration: 'none', border: '1px solid transparent', cursor: 'pointer', fontFamily: 'inherit', lineHeight: 1.4 },
    'a.fb_btn_light': { background: '#fff', color: '#7c2d12' },
    'a.fb_btn_light:hover': { background: '#fff3ea', textDecoration: 'none' },
    'a.fb_btn_ghost': { color: '#fff', borderColor: 'rgba(255,255,255,.45)' },
    'a.fb_btn_ghost:hover': { background: 'rgba(255,255,255,.1)', textDecoration: 'none' },

    // demo, in the hero
    '.fb_demo': { margin: 0, padding: '10px', borderRadius: '10px', background: 'rgba(10,10,14,.55)', border: '1px solid rgba(255,255,255,.12)' },
    '.fb_viewfinder': { position: 'relative', borderRadius: '6px', overflow: 'hidden', background: '#000', aspectRatio: '4/3' },
    '.fb_viewfinder canvas, .fb_viewfinder img': { width: '100%', height: '100%', display: 'block' },
    '.fb_vf_tag': { position: 'absolute', top: '8px', left: '8px', display: 'flex', alignItems: 'center', gap: '6px', padding: '2px 8px',
      borderRadius: '4px', background: 'rgba(0,0,0,.6)', color: '#fff', font: '600 11px/1.6 ' + mono },
    '.fb_dot': { width: '7px', height: '7px', borderRadius: '50%', background: '#ff3b30', animation: 'fb-blink 1.6s infinite' },
    '@keyframes fb-blink': { '50%': { opacity: 0.25 } },
    '.fb_vf_read': { position: 'absolute', right: '8px', bottom: '8px', padding: '2px 8px', borderRadius: '4px', background: 'rgba(0,0,0,.6)',
      color: '#fff', font: '11px/1.6 ' + mono, fontVariantNumeric: 'tabular-nums' },
    '.fb_bar': { height: '6px', borderRadius: '3px', margin: '8px 0' },
    '.fb_chips': { display: 'flex', gap: '4px', flexWrap: 'wrap', marginTop: '6px' },
    '.fb_chip': { padding: '2px 9px', borderRadius: '4px', border: '1px solid rgba(255,255,255,.18)', background: 'transparent',
      color: 'rgba(255,255,255,.8)', fontFamily: 'inherit', fontSize: '12px', cursor: 'pointer' },
    '.fb_chip:hover': { borderColor: '#ffb27a', color: '#fff' },
    '.fb_chip.fb_on': { background: '#ff7a1a', borderColor: '#ff7a1a', color: '#1a0b02', fontWeight: 600 },

    // ---- install strip ----
    '.fb_strip': { background: 'var(--fb-surface)', borderBottom: '1px solid var(--fb-border)' },
    '.fb_strip_in': { ...column, minHeight: '50px', display: 'flex', alignItems: 'center', gap: '14px', flexWrap: 'wrap', padding: '8px 24px' },
    '.fb_strip_label': { fontSize: '12px', fontWeight: 700, letterSpacing: '.12em', textTransform: 'uppercase', color: 'var(--fb-muted)' },
    '.fb_strip code': { fontFamily: mono, fontSize: '13px', padding: '4px 10px', borderRadius: '5px', background: 'var(--fb-code)',
      border: '1px solid var(--fb-border)' },
    '.fb_strip_right': { marginLeft: 'auto', display: 'flex', gap: '8px' },
    'a.fb_btn_dark': { background: 'var(--fb-surface-2)', color: 'var(--fb-text)', border: '1px solid var(--fb-border)', padding: '5px 12px', fontSize: '13px' },
    'a.fb_btn_dark:hover': { borderColor: 'var(--fb-accent)', textDecoration: 'none' },

    // ---- content cards ----
    '.fb_main': { ...column, padding: '20px 24px 8px' },
    '.fb_narrow': { maxWidth: '760px' },
    '.fb_card': { background: 'var(--fb-surface)', border: '1px solid var(--fb-border)', borderRadius: '8px', margin: '0 0 18px', overflow: 'hidden' },
    '.fb_card_head': { background: 'var(--fb-head)', borderBottom: '1px solid var(--fb-border)', borderLeft: '4px solid var(--fb-accent)',
      padding: '10px 18px' },
    '.fb_card_head h2': { fontSize: '17px', fontWeight: 650, margin: 0 },
    '.fb_card_body': { padding: '16px 18px' },
    '.fb_card_body > p:first-child': { marginTop: 0 },
    '.fb_card_body > :last-child': { marginBottom: 0 },
    '.fb_grid3': { display: 'grid', gridTemplateColumns: 'repeat(3, 1fr)', gap: '12px' },
    '.fb_grid2': { display: 'grid', gridTemplateColumns: '1fr 1fr', gap: '18px' },
    '.fb_feature': { padding: '12px 14px', borderRadius: '6px', background: 'var(--fb-surface-2)', border: '1px solid var(--fb-border)' },
    '.fb_feature h3': { display: 'flex', alignItems: 'center', gap: '8px', fontSize: '15px', margin: '0 0 4px' },
    '.fb_feature p': { margin: 0, color: 'var(--fb-muted)', fontSize: '14px' },
    '.fb_feature svg': { color: 'var(--fb-accent)', flex: 'none' },
    '.fb_compare': { display: 'grid', gridTemplateColumns: 'repeat(auto-fit, minmax(96px, 1fr))', gap: '10px' },
    '.fb_compare figure': { margin: 0 },
    '.fb_compare canvas': { width: '100%', height: 'auto', aspectRatio: '4/3', display: 'block', borderRadius: '5px', background: '#000' },
    '.fb_compare figcaption': { textAlign: 'center', fontSize: '12px', color: 'var(--fb-muted)', marginTop: '4px', fontFamily: mono },
    '.fb_main table': { width: '100%', borderCollapse: 'collapse', fontSize: '14px' },
    '.fb_main th, .fb_main td': { textAlign: 'left', padding: '7px 10px', borderBottom: '1px solid var(--fb-border)', verticalAlign: 'top' },
    '.fb_main th': { fontSize: '12px', textTransform: 'uppercase', letterSpacing: '.06em', color: 'var(--fb-muted)', fontWeight: 600 },
    '.fb_main pre': { overflow: 'auto', padding: '10px 14px', borderRadius: '6px', background: 'var(--fb-code)', border: '1px solid var(--fb-border)',
      fontSize: '13px', lineHeight: 1.55, margin: '8px 0' },
    '.fb_main code': { fontFamily: mono, fontSize: '.92em' },
    '.fb_steps': { margin: 0, paddingLeft: '20px' },
    '.fb_steps > li': { margin: '0 0 10px' },
    '.fb_steps > li::marker': { color: 'var(--fb-accent)', fontWeight: 700 },
    '.fb_diagram': { width: '100%', height: 'auto', display: 'block', margin: '0 0 8px' },
    '.fb_faq': { borderBottom: '1px solid var(--fb-border)', padding: '9px 0' },
    '.fb_faq:last-child': { borderBottom: 0 },
    '.fb_faq summary': { cursor: 'pointer', fontWeight: 600 },
    '.fb_faq p': { color: 'var(--fb-muted)', margin: '6px 0 2px' },
    '.fb_note': { padding: '10px 14px', borderRadius: '6px', background: 'var(--fb-accent-soft)', border: '1px solid var(--fb-border)', margin: '0 0 14px' },

    // ---- page heads and controls (camera, setup) ----
    '.fb_pagehead': { background: 'var(--fb-surface)', borderBottom: '1px solid var(--fb-border)' },
    '.fb_pagehead_in': { ...column, padding: '18px 24px 16px' },
    '.fb_pagehead h1': { fontSize: '24px', margin: '0 0 4px', fontWeight: 750 },
    '.fb_pagehead p': { margin: 0, color: 'var(--fb-muted)', maxWidth: '760px' },
    '.fb_connect': { display: 'flex', gap: '8px', flexWrap: 'wrap', alignItems: 'center', margin: '0 0 14px' },
    'button.fb_btn_primary': { background: 'var(--fb-accent)', color: '#160800', border: '1px solid var(--fb-accent)' },
    'button.fb_btn_primary:hover': { filter: 'brightness(1.08)' },
    'button.fb_btn_outline': { background: 'transparent', color: 'var(--fb-text)', border: '1px solid var(--fb-border)' },
    'button.fb_btn_outline:hover': { borderColor: 'var(--fb-accent)' },
    'button.fb_btn:disabled': { opacity: 0.45, cursor: 'not-allowed' },
    '.fb_btn[hidden]': { display: 'none' },   // .fb_btn's inline-flex would otherwise override the hidden attribute
    '.fb_cam .fb_topbar': { display: 'none' },
    '.fb_placeholder': { display: 'flex', flexDirection: 'column', alignItems: 'flex-start', gap: '6px',
      padding: '44px 20px', borderRadius: '8px', border: '1px dashed var(--fb-border)', background: 'var(--fb-surface)', color: 'var(--fb-muted)' },
    '.fb_field': { display: 'block', margin: '10px 0' },
    '.fb_field span': { display: 'block', fontSize: '13px', color: 'var(--fb-muted)', marginBottom: '4px' },
    '.fb_field input': { width: '100%', boxSizing: 'border-box' },
    '.fb_nets': { display: 'flex', flexDirection: 'column', gap: '4px', margin: '6px 0', maxHeight: '240px', overflow: 'auto' },
    '.fb_nets button': { display: 'flex', justifyContent: 'space-between', textAlign: 'left' },
    '.fb_status': { fontFamily: mono, fontSize: '13px', whiteSpace: 'pre-wrap', color: 'var(--fb-muted)' },
    '.fb_go': { fontSize: '16px', fontWeight: 600 },
    // ---- Flash page ----
    '.fb_field select': { width: '100%', boxSizing: 'border-box' },
    '.fb_check': { display: 'flex', alignItems: 'center', gap: '8px', margin: '4px 0' },
    '.fb_progress': { height: '6px', borderRadius: '3px', background: 'var(--fb-surface)', border: '1px solid var(--fb-border)', overflow: 'hidden', margin: '12px 0 8px' },
    '.fb_progress_bar': { height: '100%', width: '0%', background: 'var(--fb-accent)', transition: 'width .2s' },
    '.fb_log': { height: '200px', overflow: 'auto', whiteSpace: 'pre-wrap', overflowWrap: 'anywhere', fontFamily: mono, fontSize: '12px',
      padding: '8px 10px', margin: '10px 0 0', borderRadius: '6px', background: 'var(--fb-surface)', border: '1px solid var(--fb-border)' },
    '#fl-info': { overflowWrap: 'anywhere' },
    '.fb_404': { padding: '48px 24px' },

    // ---- docs page (README rendered by quikdown) ----
    '.fb_docs': { display: 'grid', gridTemplateColumns: '200px minmax(0, 1fr)', gap: '28px', alignItems: 'start' },
    '.fb_toc': { position: 'sticky', top: '68px', fontSize: '13px' },
    '.fb_toc > div': { display: 'flex', flexDirection: 'column', gap: '2px' },
    '.fb_toc_title': { fontSize: '11px', fontWeight: 700, letterSpacing: '.1em', textTransform: 'uppercase', color: 'var(--fb-muted)', margin: '2px 0 6px' },
    '.fb_toc a': { color: 'var(--fb-muted)', textDecoration: 'none', padding: '3px 8px', borderLeft: '2px solid var(--fb-border)' },
    '.fb_toc a:hover': { color: 'var(--fb-text)', borderLeftColor: 'var(--fb-accent)' },
    '.fb_doc': { minWidth: 0, maxWidth: '860px', overflowWrap: 'anywhere' },
    '.fb_doc h2': { fontSize: '21px', margin: '30px 0 10px', paddingBottom: '6px', borderBottom: '1px solid var(--fb-border)', scrollMarginTop: '64px' },
    '.fb_doc h3': { fontSize: '17px', margin: '22px 0 8px', scrollMarginTop: '64px' },
    '.fb_doc img': { maxWidth: '100%', height: 'auto', borderRadius: '8px' },
    '.fb_doc table': { display: 'block', overflowX: 'auto' },
    '.fb_doc pre': { whiteSpace: 'pre' },
    '.fb_doc blockquote': { margin: '10px 0', padding: '6px 14px', borderLeft: '3px solid var(--fb-accent)', color: 'var(--fb-muted)' },
    '@media (max-width: 860px)': { '.fb_docs': { gridTemplateColumns: 'minmax(0, 1fr)' }, '.fb_toc': { position: 'static' } },

    // ---- footer ----
    '.fb_footer': { borderTop: '1px solid var(--fb-border)', marginTop: '18px' },
    '.fb_footer_in': { ...column, padding: '16px 24px 22px', display: 'flex', gap: '10px 22px', flexWrap: 'wrap', alignItems: 'center',
      fontSize: '13px', color: 'var(--fb-muted)' },
    '.fb_footer_in img': { verticalAlign: 'middle' },
    '.fb_footer a': { color: 'var(--fb-muted)', textDecoration: 'none' },
    '.fb_footer a:hover': { color: 'var(--fb-text)' },
    '.fb_footer_links': { marginLeft: 'auto', display: 'flex', gap: '16px', flexWrap: 'wrap' },

    // ---- responsive ----
    '@media (max-width: 920px)': {
      '.fb_hero_in': { gridTemplateColumns: '1fr', gap: '18px' },
      '.fb_grid3': { gridTemplateColumns: '1fr 1fr' },
      '.fb_grid2': { gridTemplateColumns: '1fr' }
    },
    // Narrow screens: logo and icons on the first row, the five tabs on their own full-width
    // row below, so every tab is visible instead of hidden in a sideways scroll.
    '@media (max-width: 760px)': {
      '.fb_topnav_in': { gap: '4px 8px', padding: '6px 12px 4px', height: 'auto', flexWrap: 'wrap' },
      '.fb_tabs': { order: 3, width: '100%', justifyContent: 'space-between' },
      '.fb_doc h2, .fb_doc h3': { scrollMarginTop: '92px' },   // the two-row bar is taller
      '.fb_topnav a.fb_tab': { padding: '6px 6px', fontSize: '13px' }
    },
    '@media (max-width: 400px)': { '.fb_topnav a.fb_tab': { padding: '5px 3px', fontSize: '12px', letterSpacing: '-.01em' } },
    '@media (max-width: 340px)': { '.fb_topnav a.fb_tab': { padding: '5px 2px', fontSize: '11px' } },
    '@media (max-width: 600px)': {
      '.fb_ver': { display: 'none' },
      '.fb_grid3': { gridTemplateColumns: '1fr' },
      '.fb_hero_brand b': { fontSize: '32px' },
      '.fb_strip_right': { marginLeft: 0 }
    }
  };

  // At-rules last, so media queries win over the base rules they adjust.
  var ordered = {};
  Object.keys(RULES).filter(function (k) { return k[0] !== '@'; })
    .concat(Object.keys(RULES).filter(function (k) { return k[0] === '@'; }))
    .forEach(function (k) { ordered[k] = RULES[k]; });
  bw.injectCSS(bw.css(ordered, { minify: true }));
})();

/* Shared behaviour for every page, once the document is parsed.
 *
 * - bw.actions powers every bw_act_* button (the theme toggle is handled in
 *   thermal.js, shared with the camera's own UI).
 * - On the home page: replays frames recorded from a real Firebrat through the
 *   same painter the camera uses (window.Firebrat.paint), with palette and
 *   interpolation chips, and paints the comparison figures.
 */
document.addEventListener('DOMContentLoaded', function () {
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
});
