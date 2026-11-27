/* Firebrat USB camera: the device's bitwrench UI over Web Serial.
 *
 * The firmware's `stream on` console command sends exactly the bwserve
 * messages its web server sends over SSE, one per line, prefixed "UI:".
 * This page applies them with bw.apply(), and routes bw_act_* clicks back as
 * `act <json>` lines. Same protocol, different transport.
 */
(function () {
  'use strict';
  var port = null, reader = null, writer = null, enc = new TextEncoder();
  var $ = function (id) { return document.getElementById(id); };
  function say(t) { bw.patch('cam-status', t); }

  bw.actions.enable();

  if (!('serial' in navigator)) {
    $('cam-unsupported').hidden = false;
    $('cam-connect').disabled = true;
    return;
  }

  function send(line) { return writer ? writer.write(enc.encode(line + '\r')) : Promise.resolve(); }

  async function connect() {
    try {
      // 0x303a is Espressif's USB vendor id (the ESP32-S3's built-in USB).
      port = await navigator.serial.requestPort({ filters: [{ usbVendorId: 0x303a }] });
      await port.open({ baudRate: 115200 });
    } catch (e) {
      say(e.name === 'NotFoundError' ? 'No port chosen.' : 'Could not open the port: ' + e.message);
      return;
    }
    writer = port.writable.getWriter();
    bw.remote = { send: function (msg) { send('act ' + JSON.stringify(msg)); } };
    say('Connected. Waiting for the camera…');
    await send('');            // clear any half-typed console line
    await send('stream on');
    readLoop();
  }

  async function readLoop() {
    var buf = '', got = false;
    var stream = port.readable.pipeThrough(new TextDecoderStream());
    reader = stream.getReader();
    try {
      for (;;) {
        var r = await reader.read();
        if (r.done) break;
        buf += r.value;
        var lines = buf.split('\n');
        buf = lines.pop();
        for (var i = 0; i < lines.length; i++) {
          var line = lines[i].replace(/\r$/, '');
          if (line.indexOf('UI:') !== 0) continue;   // console chatter
          try { bw.apply(bw.parseJSONFlex(line.slice(3))); } catch (e) {}
          if (!got) { got = true; say('Live over USB.'); }
        }
      }
    } catch (e) {
      say('Disconnected (' + e.message + ').');
    } finally {
      cleanup();
    }
  }

  function cleanup() {
    try { reader && reader.releaseLock(); } catch (e) {}
    try { writer && writer.releaseLock(); } catch (e) {}
    reader = writer = null;
    bw.remote = null;
    if (document.getElementById('fb-conn')) {
      bw.patch('fb-conn', 'disconnected');
      bw.patch('fb-conn', { class: 'bw_bccl_badge bw_secondary' });
    }
  }

  async function disconnect() {
    if (!port) return;
    try { await send('stream off'); } catch (e) {}
    try { reader && await reader.cancel(); } catch (e) {}
    try { await port.close(); } catch (e) {}
    port = null;
    say('Not connected.');
  }

  $('cam-connect').addEventListener('click', connect);
  $('cam-disconnect').addEventListener('click', disconnect);
  navigator.serial.addEventListener('disconnect', function (e) {
    if (e.target === port) { port = null; say('Camera unplugged.'); }
  });
})();
