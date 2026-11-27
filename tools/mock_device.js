#!/usr/bin/env node
/* Serve the web UI on your computer, replaying messages captured from a real
 * device, so the page can be worked on without the hardware.
 *
 *   1. at the device console:  ui      (copy the UI: lines into a file)
 *      or: pio device monitor | grep '^UI:' > capture.txt
 *   2. node tools/mock_device.js capture.txt [port]
 *      (tools/fixtures/ui-capture.txt is a capture from a real camera)
 *   3. open http://localhost:8080/
 *
 * Lines are sent in order on connect; the last frame line (a batch carrying a
 * 'thermal' call) then repeats with the image slowly shifting, at 4 fps.
 * POSTed bw_act_* actions are printed. Node standard library only.
 */
'use strict';
const http = require('http');
const fs = require('fs');
const path = require('path');

const root = path.resolve(__dirname, '..');
const capture = process.argv[2];
const port = +(process.argv[3] || 8080);
if (!capture) { console.error('usage: node tools/mock_device.js capture.txt [port]'); process.exit(1); }

const lines = fs.readFileSync(capture, 'utf8').split(/\r?\n/)
  .filter(l => l.startsWith('UI:')).map(l => l.slice(3));
const frame = lines.filter(l => l.includes("'name':'thermal'")).pop();

function shifted(msg, n) {
  // Rotate the base64 pixel payload by whole rows so something visibly moves.
  return msg.replace(/'px':'([^']*)'/, (m, b64) => {
    const buf = Buffer.from(b64, 'base64'), row = 64, k = (n % 24) * row;
    return "'px':'" + Buffer.concat([buf.subarray(k), buf.subarray(0, k)]).toString('base64') + "'";
  });
}

const files = {
  '/index.html': ['web/index.html', 'text/html'],
  '/thermal.js': ['docs/thermal.js', 'application/javascript'],
  '/img/logo.svg': ['docs/img/logo.svg', 'image/svg+xml'],
  '/bitwrench.js': ['docs/vendor/bitwrench.umd.min.js', 'application/javascript'],
};

http.createServer((req, res) => {
  const url = req.url.split('?')[0];
  if (url === '/') { res.writeHead(302, { Location: '/index.html' }); return res.end(); }
  if (url === '/bw/events' && req.method === 'GET') {
    res.writeHead(200, { 'Content-Type': 'text/event-stream', 'Cache-Control': 'no-cache' });
    lines.forEach(l => res.write('data: ' + l + '\n\n'));
    let n = 0;
    const t = setInterval(() => frame && res.write('data: ' + shifted(frame, ++n) + '\n\n'), 250);
    req.on('close', () => clearInterval(t));
    return;
  }
  if (url === '/bw/events' && req.method === 'POST') {
    let body = '';
    req.on('data', d => body += d);
    req.on('end', () => { console.log('action:', body); res.writeHead(204); res.end(); });
    return;
  }
  const f = files[url];
  if (!f) { res.writeHead(404); return res.end('not found'); }
  res.writeHead(200, { 'Content-Type': f[1] });
  res.end(fs.readFileSync(path.join(root, f[0])));
}).listen(port, () => console.log('mock Firebrat on http://localhost:' + port + '/'));
