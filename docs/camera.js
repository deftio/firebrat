/* Firebrat live camera: the camera's own bitwrench UI over USB or Bluetooth.
 *
 * The firmware sends exactly the bwserve messages its web server sends over
 * SSE, one per line:
 *   USB (Web Serial)     `stream on` at the console; lines prefixed "UI:"
 *   Bluetooth            write `stream on` to the UI command characteristic;
 *                        lines arrive as notifications (compact 8-bit frames)
 * This page applies each line with bw.apply() and routes bw_act_* clicks back
 * as `act <json>`. Same protocol, three transports.
 */
(function () {
  'use strict';
  var U = function (n) { return '8f3c000' + n + '-5a1e-4c2b-9d7e-6a7b48e1c0de'; };   // keep in step with src/ble.cpp
  var enc = new TextEncoder();
  var link = null;   // { kind, send(line), close() }
  var $ = function (id) { return document.getElementById(id); };
  function say(t) { bw.patch('cam-status', t); }

  var hasSerial = 'serial' in navigator, hasBle = !!(navigator.bluetooth && navigator.bluetooth.requestDevice);
  $('cam-usb').disabled = !hasSerial;
  $('cam-ble').disabled = !hasBle;
  if (!hasSerial && !hasBle) $('cam-unsupported').hidden = false;

  // Split a byte stream into lines and apply the UI ones.
  function lineReader(prefix) {
    var buf = '', got = false;
    return function (text) {
      buf += text;
      var lines = buf.split('\n');
      buf = lines.pop();
      for (var i = 0; i < lines.length; i++) {
        var line = lines[i].replace(/\r$/, '');
        if (prefix) { if (line.indexOf(prefix) !== 0) continue; line = line.slice(prefix.length); }
        if (line.indexOf('r{') !== 0 && line.charAt(0) !== '{') continue;   // console chatter
        try { bw.apply(bw.parseJSONFlex(line)); } catch (e) {}
        if (!got) { got = true; say('Live over ' + link.kind + '.'); }
      }
    };
  }

  function attach(l) {
    link = l;
    bw.remote = { send: function (msg) { link && link.send('act ' + JSON.stringify(msg)); } };
  }

  function detached(why) {
    link = null;
    bw.remote = null;
    say(why || 'Not connected.');
    if ($('fb-conn')) {
      bw.patch('fb-conn', 'disconnected');
      bw.patch('fb-conn', { class: 'bw_bccl_badge bw_secondary' });
    }
  }

  // ---------------- USB (Web Serial) ----------------
  async function connectUsb() {
    if (link) await disconnect();
    var port;
    try {
      // 0x303a is Espressif's USB vendor id (the ESP32-S3's built-in USB).
      port = await navigator.serial.requestPort({ filters: [{ usbVendorId: 0x303a }] });
      await port.open({ baudRate: 115200 });
    } catch (e) {
      return say(e.name === 'NotFoundError' ? 'No port chosen.' : 'Could not open the port: ' + e.message);
    }
    var writer = port.writable.getWriter(), reader = null;
    attach({
      kind: 'USB',
      send: function (line) { return writer.write(enc.encode(line + '\r')); },
      close: async function () {
        try { await writer.write(enc.encode('stream off\r')); } catch (e) {}
        try { reader && await reader.cancel(); } catch (e) {}
        try { writer.releaseLock(); } catch (e) {}
        try { await port.close(); } catch (e) {}
      }
    });
    say('Connected over USB. Waiting for the camera…');
    await link.send('');          // clear any half-typed console line
    await link.send('stream on');
    var feed = lineReader('UI:');
    reader = port.readable.pipeThrough(new TextDecoderStream()).getReader();
    try {
      for (;;) {
        var r = await reader.read();
        if (r.done) break;
        feed(r.value);
      }
    } catch (e) { /* unplugged or closed */ }
    if (link && link.kind === 'USB') detached('USB disconnected.');
  }

  // ---------------- Bluetooth (Web Bluetooth) ----------------
  async function connectBle() {
    if (link) await disconnect();
    var dev, ui, cmd;
    try {
      dev = await navigator.bluetooth.requestDevice({ filters: [{ services: [U(1)] }, { namePrefix: 'Firebrat' }], optionalServices: [U(1)] });
      say('Connecting to ' + dev.name + '…');
      var svc = await (await dev.gatt.connect()).getPrimaryService(U(1));
      ui = await svc.getCharacteristic(U(7));
      cmd = await svc.getCharacteristic(U(8));
    } catch (e) {
      return say(e.name === 'NotFoundError' ? 'No camera chosen.' : 'Bluetooth: ' + e.message);
    }
    var dec = new TextDecoder(), feed = lineReader('');
    ui.addEventListener('characteristicvaluechanged', function (e) { feed(dec.decode(e.target.value, { stream: true })); });
    dev.addEventListener('gattserverdisconnected', function () { if (link && link.kind === 'Bluetooth') detached('Bluetooth disconnected.'); });
    var queue = Promise.resolve();   // GATT writes must not overlap
    attach({
      kind: 'Bluetooth',
      send: function (line) { queue = queue.then(function () { return cmd.writeValueWithResponse(enc.encode(line)); }).catch(function () {}); return queue; },
      close: async function () {
        try { await cmd.writeValueWithResponse(enc.encode('stream off')); } catch (e) {}
        try { dev.gatt.disconnect(); } catch (e) {}
      }
    });
    await ui.startNotifications();
    say('Connected over Bluetooth. Waiting for the camera…');
    await link.send('stream on');
  }

  async function disconnect() {
    if (!link) return;
    var l = link;
    detached();
    await l.close();
  }

  $('cam-usb').addEventListener('click', connectUsb);
  $('cam-ble').addEventListener('click', connectBle);
  $('cam-disconnect').addEventListener('click', disconnect);
})();
