#!/usr/bin/env node
/* Render the website's PNG images with a headless browser:
 *   docs/img/web-ui.png          the camera's web UI (from tools/fixtures/ui-capture.txt)
 *   docs/img/og.png              1200x630 link-preview card
 *   docs/img/apple-touch-icon.png
 *
 *   node tools/render_images.js
 *
 * Needs Playwright with Chromium (npm i -D playwright && npx playwright install chromium,
 * or NODE_PATH pointing at an existing install). Run tools/build_site.js afterwards
 * is not needed: the pages reference these files by name.
 */
'use strict';
const { chromium } = require('playwright');
const { spawn } = require('child_process');
const fs = require('fs');
const path = require('path');

const ROOT = path.resolve(__dirname, '..');
const IMG = path.join(ROOT, 'docs/img');
const PORT = 18432;
const logo = 'data:image/svg+xml;base64,' + fs.readFileSync(path.join(ROOT, 'site/brand/logo.svg')).toString('base64');

(async () => {
  const mock = spawn(process.execPath, [path.join(__dirname, 'mock_device.js'),
    path.join(__dirname, 'fixtures/ui-capture.txt'), String(PORT)], { stdio: 'ignore' });
  await new Promise((r) => setTimeout(r, 600));
  const browser = await chromium.launch();
  try {
    // 1. The camera's own UI, dark theme, as served by the device.
    const ui = await browser.newPage({ viewport: { width: 1200, height: 800 } });
    await ui.goto(`http://localhost:${PORT}/`);
    await ui.waitForSelector('#fb-canvas');
    await ui.waitForTimeout(1200);
    await ui.screenshot({ path: path.join(IMG, 'web-ui.png') });

    // 2. Link-preview card.
    const og = await browser.newPage({ viewport: { width: 1200, height: 630 } });
    await og.setContent(`<!doctype html><html><body style="margin:0;width:1200px;height:630px;overflow:hidden;
      font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif;color:#ecebea;
      background:radial-gradient(60% 90% at 90% 10%,rgba(255,106,19,.30),transparent 70%),radial-gradient(60% 70% at 0% 100%,rgba(122,15,138,.35),transparent 70%),#0b0c10">
      <div style="position:absolute;left:72px;top:96px;width:520px">
        <img src="${logo}" width="132" height="132">
        <div style="font-size:88px;font-weight:850;letter-spacing:-.03em;margin-top:18px">Firebrat</div>
        <div style="font-size:34px;line-height:1.25;margin-top:10px;color:#cfccd0">Open-source thermal camera.<br>See heat on a screen, over WiFi or USB.</div>
        <div style="margin-top:26px;font-size:22px;color:#a3a1a6">MLX90640 · ESP32-S3 · LilyGO T-Display-S3</div>
      </div>
      <div style="position:absolute;right:64px;top:95px;width:520px;height:440px;padding:14px;border-radius:24px;background:#14161c;
        box-shadow:0 30px 90px -20px rgba(236,95,31,.55);border:1px solid rgba(255,255,255,.10)">
        <canvas id="c" width="320" height="240" style="width:520px;height:390px;border-radius:14px;display:block"></canvas>
        <div style="height:10px;margin-top:12px;border-radius:5px;background:linear-gradient(90deg,#000010,#2c0a6b,#7a0f8a,#c22a5a,#ec5f1f,#fba40a,#fde16b,#fff)"></div>
      </div></body></html>`);
    await og.addScriptTag({ path: path.join(ROOT, 'docs/vendor/bitwrench.umd.min.js') });
    await og.addScriptTag({ path: path.join(ROOT, 'web/thermal.js') });
    const demo = JSON.parse(fs.readFileSync(path.join(ROOT, 'site/demo-frames.json'), 'utf8'));
    const f = demo.frames[Math.floor(demo.frames.length / 2)];
    await og.evaluate(([w, h, fr]) => Firebrat.paint(document.getElementById('c'),
      { w, h, lo: fr.lo, hi: fr.hi, px: fr.px, pal: 'iron', interp: 'bicubic' }), [demo.w, demo.h, f]);
    await og.waitForTimeout(200);
    await og.screenshot({ path: path.join(IMG, 'og.png') });

    // 3. Apple touch icon.
    const icon = await browser.newPage({ viewport: { width: 180, height: 180 } });
    await icon.setContent(`<body style="margin:0;background:#15171d;display:flex;align-items:center;justify-content:center;height:180px">
      <img src="${logo}" width="150" height="150"></body>`);
    await icon.screenshot({ path: path.join(IMG, 'apple-touch-icon.png') });
    console.log('render_images: docs/img/web-ui.png, og.png, apple-touch-icon.png');
  } finally {
    await browser.close();
    mock.kill();
  }
})();
