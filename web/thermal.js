/* HeatWrench page-side renderer.
 *
 * The device owns the UI: it mounts the whole page over SSE and patches it.
 * Code never crosses the wire, so the one thing the page has to know how to
 * do is paint a 32x24 frame. The device asks for that with a bwserve `call`:
 *
 *   {v:1, type:'call', name:'thermal', args:[{w,h,pal,lo,hi,px}]}
 *
 * The buttons that only make sense in the browser (pause, save PNG/CSV,
 * smoothing) are ordinary bw_act_* buttons the device mounted; bw.actions
 * publishes them locally as act:<name>, handled here. The device ignores them.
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

  // Frame pixels are int16 centi-degrees C, little-endian, base64.
  function decode(b64, n) {
    var bin = atob(b64), t = new Float32Array(n);
    for (var j = 0; j < n; j++) {
      var v = bin.charCodeAt(j * 2) | (bin.charCodeAt(j * 2 + 1) << 8);
      t[j] = (v > 32767 ? v - 65536 : v) / 100;
    }
    return t;
  }

  bw.injectCSS([
    '.hw_stage{position:relative;width:100%;aspect-ratio:4/3;background:#000;border-radius:6px;overflow:hidden;cursor:crosshair}',
    '.hw_stage canvas{width:100%;height:100%;display:block}',
    '.hw_stage.hw_pixelated canvas{image-rendering:pixelated}',
    '.hw_cross{position:absolute;left:50%;top:50%;width:22px;height:22px;margin:-11px 0 0 -11px;pointer-events:none;opacity:.7;',
    'background:linear-gradient(#fff,#fff) center/2px 100% no-repeat,linear-gradient(#fff,#fff) center/100% 2px no-repeat}',
    '.hw_tip{position:absolute;padding:2px 6px;border-radius:4px;background:rgba(0,0,0,.75);color:#fff;font:12px/1.4 monospace;pointer-events:none;display:none;white-space:nowrap}',
    '.hw_bar{height:10px;border-radius:3px;margin-top:8px}',
    '.hw_scale{display:flex;justify-content:space-between;font-size:12px;opacity:.75}',
    '.hw_tools{display:flex;gap:8px;flex-wrap:wrap;margin-top:10px}',
    '.hw_head{display:flex;justify-content:space-between;align-items:center;margin:12px 0}',
    '.hw_stats{display:grid;grid-template-columns:1fr 1fr;gap:10px;margin-bottom:14px}',
    '.hw_group{margin-bottom:12px}',
    '.hw_group_title{font-size:12px;text-transform:uppercase;letter-spacing:.05em;opacity:.7;margin-bottom:4px}',
    '.hw_group .bw_bccl_btn_group{flex-wrap:wrap}',
    '.hw_info_row{display:flex;justify-content:space-between;gap:12px;padding:3px 0;border-bottom:1px solid rgba(128,128,128,.15);font-size:14px}',
    '.hw_info_row span:last-child{text-align:right;word-break:break-all}',
    '.hw_side .bw_bccl_card{margin-bottom:14px}'
  ].join('\n'));

  var frame = null, paused = false, smooth = true;

  bw.registerRemote('thermal', function (d) {
    var cv = document.getElementById('hw-canvas');
    if (paused || !cv) return;
    var n = d.w * d.h, t = decode(d.px, n);
    frame = { w: d.w, h: d.h, t: t };
    var ctx = cv.getContext('2d'), img = ctx.createImageData(d.w, d.h);
    var L = lut(d.pal), k = 255 / Math.max(0.5, d.hi - d.lo);
    for (var i = 0; i < n; i++) {
      var q = Math.max(0, Math.min(255, (t[i] - d.lo) * k)) | 0, p = i * 4;
      img.data[p] = L[q * 3]; img.data[p + 1] = L[q * 3 + 1]; img.data[p + 2] = L[q * 3 + 2]; img.data[p + 3] = 255;
    }
    ctx.putImageData(img, 0, 0);
  });

  // Hover read-out. Delegated, because the stage is mounted (and re-mounted) by the device.
  document.addEventListener('mousemove', function (e) {
    var stage = e.target.closest && e.target.closest('.hw_stage');
    var tip = document.getElementById('hw-tip');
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
    bw.patch('hw-pause', paused ? 'Resume' : 'Pause');
  });
  bw.sub('act:smooth', function () {
    smooth = !smooth;
    var s = document.querySelector('.hw_stage');
    if (s) s.classList.toggle('hw_pixelated', !smooth);
    bw.patch('hw-smooth', smooth ? 'Smooth: on' : 'Smooth: off');
  });
  bw.sub('act:save-png', function () {
    var src = document.getElementById('hw-canvas');
    if (!src) return;
    var out = document.createElement('canvas');
    out.width = 640; out.height = 480;
    var c = out.getContext('2d');
    c.imageSmoothingEnabled = smooth;
    c.drawImage(src, 0, 0, 640, 480);
    save('heatwrench-' + stamp() + '.png', out.toDataURL('image/png'));
  });
  bw.sub('act:save-csv', function () {
    if (!frame) return;
    var rows = [];
    for (var y = 0; y < frame.h; y++) {
      rows.push(Array.prototype.slice.call(frame.t, y * frame.w, (y + 1) * frame.w)
        .map(function (v) { return v.toFixed(2); }).join(','));
    }
    save('heatwrench-' + stamp() + '.csv', 'data:text/csv;charset=utf-8,' + encodeURIComponent(rows.join('\n') + '\n'));
  });

  // Connection badge, from bitwrench's own diagnostics topic. 'connected'
  // arrives before the device's first mount, so the badge may not exist yet;
  // the device mounts it already reading "live".
  bw.sub('bw:diag', function (d) {
    if (d.code !== 'remote_status' || !document.getElementById('hw-conn')) return;
    var ok = d.status === 'connected';
    bw.patch('hw-conn', ok ? 'live' : d.status);
    bw.patch('hw-conn', { class: 'bw_bccl_badge ' + (ok ? 'bw_success' : 'bw_secondary') });
  });
})();
