/* Copied from web/thermal.js by tools/build_site.js. Edit that file. */
/* Firebrat page-side painter.
 *
 * The device owns the UI: it mounts the page over SSE (or over USB serial on
 * the GitHub Pages camera page) and patches it. Code never crosses the wire,
 * so the one thing a page has to know is how to paint a 32x24 frame. The
 * device asks for that with a bwserve `call`:
 *
 *   {v:1, type:'call', name:'thermal', args:[{w,h,pal,interp,lo,hi,px}]}
 *
 * px is the frame as little-endian int16 centi-degrees C, base64.
 *
 * window.Firebrat.paint() is also used by the website's live demo.
 * Buttons that only make sense in the browser (pause, save PNG/CSV, theme)
 * are bw_act_* buttons the device mounted; bw.actions publishes them locally
 * as act:<name>, handled here. The device ignores them.
 *
 * docs/thermal.js is a copy made by tools/build_site.js. Edit web/thermal.js.
 */
(function () {
  'use strict';

  // Keep in step with PALETTES in src/thermal.cpp.
  var PALETTES = {
    iron:    [0x000010, 0x2c0a6b, 0x7a0f8a, 0xc22a5a, 0xec5f1f, 0xfba40a, 0xfde16b, 0xffffff],
    rainbow: [0x200060, 0x0000ff, 0x00a0ff, 0x00ff80, 0xa0ff00, 0xffd000, 0xff4000, 0xff0000],
    gray:    [0x000000, 0xffffff],
    hot:     [0x000000, 0x800000, 0xff0000, 0xff8000, 0xffff00, 0xffffff],
    arctic:  [0x000020, 0x0030a0, 0x00a0e0, 0xa0f0ff, 0xffffff, 0xffe080, 0xff8000, 0xc00000]
  };
  var luts = {};
  function lut(name) {
    if (luts[name]) return luts[name];
    var s = PALETTES[name] || PALETTES.iron, out = new Uint8Array(768);
    for (var i = 0; i < 256; i++) {
      var pos = i / 255 * (s.length - 1), a = Math.min(Math.floor(pos), s.length - 2), f = pos - a;
      for (var k = 0; k < 3; k++) {
        var sh = 16 - 8 * k;
        out[i * 3 + k] = ((s[a] >> sh) & 255) * (1 - f) + ((s[a + 1] >> sh) & 255) * f;
      }
    }
    return (luts[name] = out);
  }
  function gradient(name) {
    return 'linear-gradient(90deg,' + (PALETTES[name] || PALETTES.iron).map(function (c) {
      return '#' + ('00000' + c.toString(16)).slice(-6);
    }).join(',') + ')';
  }

  // Compact frames (Bluetooth): 8-bit steps between qlo and qhi.
  function decodeQ(b64, n, qlo, qhi) {
    var bin = atob(b64), t = new Float32Array(n), k = (qhi - qlo) / 255;
    for (var j = 0; j < n; j++) t[j] = qlo + bin.charCodeAt(j) * k;
    return t;
  }

  function decode(b64, n) {
    var bin = atob(b64), t = new Float32Array(n);
    for (var j = 0; j < n; j++) {
      var v = bin.charCodeAt(j * 2) | (bin.charCodeAt(j * 2 + 1) << 8);
      t[j] = (v > 32767 ? v - 65536 : v) / 100;
    }
    return t;
  }

  // Upscaling, matching the LCD: separable, 4 taps per axis. Nearest and
  // bilinear leave some taps at zero; bicubic is Catmull-Rom.
  var taps = {};
  function axis(outN, srcN, scale, mode) {
    var t = [];
    for (var o = 0; o < outN; o++) {
      var f = (o + 0.5) / scale - 0.5, base = Math.floor(f), u = f - base, w;
      if (mode === 'nearest') w = u < 0.5 ? [0, 1, 0, 0] : [0, 0, 1, 0];
      else if (mode === 'bilinear') w = [0, 1 - u, u, 0];
      else {
        var u2 = u * u, u3 = u2 * u;
        w = [(-u3 + 2 * u2 - u) / 2, (3 * u3 - 5 * u2 + 2) / 2, (-3 * u3 + 4 * u2 + u) / 2, (u3 - u2) / 2];
      }
      var idx = [];
      for (var k = 0; k < 4; k++) idx.push(Math.max(0, Math.min(srcN - 1, base - 1 + k)));
      t.push({ i: idx, w: w });
    }
    return t;
  }
  function tapsFor(mode, w, h, scale) {
    var key = mode + w + 'x' + h + '@' + scale;
    return taps[key] || (taps[key] = { x: axis(w * scale, w, scale, mode), y: axis(h * scale, h, scale, mode) });
  }

  /* Paint one frame into a canvas. d = {w, h, pal, interp, lo, hi, px | t}.
   * Returns the temperatures (Float32Array, degrees C). */
  function paint(cv, d, scale) {
    scale = scale || 10;
    var n = d.w * d.h, t = d.t || (d.q ? decodeQ(d.q, n, d.qlo, d.qhi) : decode(d.px, n)), W = d.w * scale, H = d.h * scale, i, x, y;
    if (cv.width !== W) { cv.width = W; cv.height = H; }
    var k = 255 / Math.max(0.5, d.hi - d.lo), q = new Float32Array(n);
    for (i = 0; i < n; i++) q[i] = (t[i] - d.lo) * k;
    var T = tapsFor(d.interp || 'bicubic', d.w, d.h, scale), rows = new Float32Array(d.h * W);
    for (y = 0; y < d.h; y++) {
      for (x = 0; x < W; x++) {
        var a = T.x[x], r = y * d.w;
        rows[y * W + x] = q[r + a.i[0]] * a.w[0] + q[r + a.i[1]] * a.w[1] + q[r + a.i[2]] * a.w[2] + q[r + a.i[3]] * a.w[3];
      }
    }
    var ctx = cv.getContext('2d'), img = ctx.createImageData(W, H), L = lut(d.pal), px = img.data;
    for (y = 0; y < H; y++) {
      var b = T.y[y], r0 = b.i[0] * W, r1 = b.i[1] * W, r2 = b.i[2] * W, r3 = b.i[3] * W;
      for (x = 0; x < W; x++) {
        var v = rows[r0 + x] * b.w[0] + rows[r1 + x] * b.w[1] + rows[r2 + x] * b.w[2] + rows[r3 + x] * b.w[3];
        var c = (v <= 0 ? 0 : v >= 255 ? 255 : v | 0) * 3, p = (y * W + x) * 4;
        px[p] = L[c]; px[p + 1] = L[c + 1]; px[p + 2] = L[c + 2]; px[p + 3] = 255;
      }
    }
    ctx.putImageData(img, 0, 0);
    cv.style.imageRendering = d.interp === 'nearest' ? 'pixelated' : 'auto';
    return t;
  }

  window.Firebrat = { PALETTES: PALETTES, INTERP: ['nearest', 'bilinear', 'bicubic'], paint: paint, decode: decode, gradient: gradient };

  // ---------------- styles, as data ----------------
  var white = 'linear-gradient(#fff,#fff)';
  bw.injectCSS(bw.css({
    '.fb_topbar': { background: '#0b0c10', borderBottom: '1px solid rgba(255,255,255,.08)', padding: '10px 0' },
    '.fb_topbar .fb_brand': { display: 'inline-flex', alignItems: 'center', gap: '10px', fontWeight: 800, fontSize: '20px',
      color: '#fff', textDecoration: 'none', letterSpacing: '-.01em' },
    '.fb_topbar .fb_brand:hover': { color: '#fff', textDecoration: 'none' },
    '.fb_brand img': { width: '30px', height: '30px' },
    '.fb_stage': { position: 'relative', width: '100%', aspectRatio: '4/3', background: '#000',
      borderRadius: '10px', overflow: 'hidden', cursor: 'crosshair', boxShadow: '0 0 0 1px rgba(255,255,255,.06)' },
    '.fb_stage canvas': { width: '100%', height: '100%', display: 'block' },
    '.fb_cross': { position: 'absolute', left: '50%', top: '50%', width: '22px', height: '22px',
      margin: '-11px 0 0 -11px', pointerEvents: 'none', opacity: 0.7,
      background: white + ' center/2px 100% no-repeat, ' + white + ' center/100% 2px no-repeat' },
    '.fb_tip': { position: 'absolute', padding: '2px 6px', borderRadius: '4px', background: 'rgba(0,0,0,.75)',
      color: '#fff', font: '12px/1.4 ui-monospace, monospace', pointerEvents: 'none', display: 'none', whiteSpace: 'nowrap' },
    '.fb_bar': { height: '10px', borderRadius: '5px', marginTop: '10px' },
    '.fb_scale': { display: 'flex', justifyContent: 'space-between', fontSize: '12px', opacity: 0.75,
      fontVariantNumeric: 'tabular-nums' },
    '.fb_tools': { display: 'flex', gap: '8px', flexWrap: 'wrap', marginTop: '12px' },
    '.fb_head': { display: 'flex', justifyContent: 'space-between', alignItems: 'center', gap: '8px', margin: '14px 0' },
    '.fb_head_right': { display: 'flex', alignItems: 'center', gap: '8px' },
    '.fb_stats': { display: 'grid', gridTemplateColumns: '1fr 1fr', gap: '10px', marginBottom: '14px' },
    '.fb_stats .bw_stat_value': { fontVariantNumeric: 'tabular-nums' },
    '.fb_group': { marginBottom: '12px' },
    '.fb_group_title': { fontSize: '12px', textTransform: 'uppercase', letterSpacing: '.06em', opacity: 0.7, marginBottom: '4px' },
    '.fb_group .bw_bccl_btn_group': { flexWrap: 'wrap' },
    '.fb_info_row': { display: 'flex', justifyContent: 'space-between', gap: '12px', padding: '4px 0',
      borderBottom: '1px solid rgba(128,128,128,.15)', fontSize: '14px' },
    '.fb_info_row span:last-child': { textAlign: 'right', wordBreak: 'break-all' },
    '.fb_side .bw_bccl_card': { marginBottom: '14px' },
    '.fb_slider_row': { display: 'grid', gridTemplateColumns: '64px 1fr 64px', alignItems: 'center', gap: '10px', margin: '6px 0 10px' },
    '.fb_slider_label': { fontSize: '12px', textTransform: 'uppercase', letterSpacing: '.06em', opacity: 0.7 },
    '.fb_slider': { width: '100%', accentColor: '#ff7a1a' },
    '.fb_slider_value': { fontSize: '13px', textAlign: 'right', fontVariantNumeric: 'tabular-nums' },
    '.fb_noise': { display: 'grid', gridTemplateColumns: 'auto 1fr auto 1fr', gap: '4px 10px', fontSize: '13px',
      marginTop: '6px', paddingTop: '8px', borderTop: '1px solid rgba(128,128,128,.2)', fontVariantNumeric: 'tabular-nums' }
  }, { minify: true }));

  // ---------------- the device's `thermal` remote ----------------
  var frame = null, paused = false;

  bw.registerRemote('thermal', function (d) {
    var cv = document.getElementById('fb-canvas');
    if (paused || !cv) return;
    frame = { w: d.w, h: d.h, t: paint(cv, d) };
  });

  // Hover read-out. Delegated, because the stage is mounted (and re-mounted) by the device.
  document.addEventListener('mousemove', function (e) {
    var stage = e.target.closest && e.target.closest('.fb_stage');
    var tip = document.getElementById('fb-tip');
    if (!tip) return;
    if (!stage || !frame) { tip.style.display = 'none'; return; }
    var r = stage.getBoundingClientRect();
    var x = Math.floor((e.clientX - r.left) / r.width * frame.w);
    var y = Math.floor((e.clientY - r.top) / r.height * frame.h);
    if (x < 0 || y < 0 || x >= frame.w || y >= frame.h) return;
    tip.textContent = frame.t[y * frame.w + x].toFixed(1) + ' °C';
    tip.style.display = 'block';
    tip.style.left = Math.min(e.clientX - r.left + 12, r.width - 70) + 'px';
    tip.style.top = (e.clientY - r.top + 12) + 'px';
  });

  function stamp() { return new Date().toISOString().replace(/[:.]/g, '-').slice(0, 19); }
  function save(name, href) {
    var a = document.createElement('a');
    a.href = href; a.download = name; document.body.appendChild(a); a.click(); a.remove();
  }

  bw.sub('act:pause', function () {
    paused = !paused;
    bw.patch('fb-pause', paused ? 'Resume' : 'Pause');
  });
  bw.sub('act:save-png', function () {
    var src = document.getElementById('fb-canvas');
    if (!src) return;
    var out = document.createElement('canvas');
    out.width = 640; out.height = 480;
    var c = out.getContext('2d');
    c.imageSmoothingEnabled = src.style.imageRendering !== 'pixelated';
    c.drawImage(src, 0, 0, 640, 480);
    save('firebrat-' + stamp() + '.png', out.toDataURL('image/png'));
  });
  bw.sub('act:save-csv', function () {
    if (!frame) return;
    var rows = [];
    for (var y = 0; y < frame.h; y++) {
      rows.push(Array.prototype.slice.call(frame.t, y * frame.w, (y + 1) * frame.w)
        .map(function (v) { return v.toFixed(2); }).join(','));
    }
    save('firebrat-' + stamp() + '.csv', 'data:text/csv;charset=utf-8,' + encodeURIComponent(rows.join('\n') + '\n'));
  });

  // Dark is the default (it is a heat camera); the choice is remembered per browser.
  bw.sub('act:theme', function () {
    var dark = !document.documentElement.classList.contains('bw_theme_alt');
    bw.setThemeMode(dark ? 'alternate' : 'primary');
    try { localStorage.setItem('fb-theme', dark ? 'dark' : 'light'); } catch (e) {}
  });

  // Connection badge, from bitwrench's own diagnostics topic. 'connected'
  // arrives before the device's first mount, so the badge may not exist yet;
  // the device mounts it already reading "live".
  bw.sub('bw:diag', function (d) {
    if (d.code !== 'remote_status' || !document.getElementById('fb-conn')) return;
    var ok = d.status === 'connected';
    bw.patch('fb-conn', ok ? 'live' : d.status);
    bw.patch('fb-conn', { class: 'bw_bccl_badge ' + (ok ? 'bw_success' : 'bw_secondary') });
  });
})();
