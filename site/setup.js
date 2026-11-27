/* Firebrat WiFi setup over Web Bluetooth.
 * The device advertises the service below only during its setup window:
 * no WiFi saved, WiFi down, the first 5 minutes after boot, or after a long
 * press on the KEY button (or `ble on` at the USB console).
 * Keep the UUIDs in step with src/ble.cpp. */
(function () {
  'use strict';
  var U = function (n) { return '8f3c000' + n + '-5a1e-4c2b-9d7e-6a7b48e1c0de'; };
  var SVC = U(1), CH = { ssid: U(2), pass: U(3), cmd: U(4), status: U(5), nets: U(6) };
  var enc = new TextEncoder(), dec = new TextDecoder();
  var dev = null, chars = {}, scanTimer = null;
  var $ = function (id) { return document.getElementById(id); };
  function say(t) { bw.patch('su-status', t); }

  if (!(navigator.bluetooth && navigator.bluetooth.requestDevice)) {
    $('su-unsupported').hidden = false;
    $('su-connect').disabled = true;
  }

  async function connect() {
    try {
      dev = await navigator.bluetooth.requestDevice({ filters: [{ services: [SVC] }, { namePrefix: 'Firebrat' }], optionalServices: [SVC] });
      dev.addEventListener('gattserverdisconnected', function () { say('Disconnected.'); chars = {}; });
      say('Connecting to ' + dev.name + '…');
      var gatt = await dev.gatt.connect();
      var svc = await gatt.getPrimaryService(SVC);
      for (var k in CH) chars[k] = await svc.getCharacteristic(CH[k]);
      // A notification can be cut to the BLE MTU, so treat it as a nudge and read the full value.
      await chars.status.startNotifications();
      chars.status.addEventListener('characteristicvaluechanged', readStatus);
      await readStatus();
    } catch (e) { say('Bluetooth: ' + e.message); }
  }

  function disconnect() { if (dev && dev.gatt.connected) dev.gatt.disconnect(); }

  async function readStatus() {
    if (!chars.status) return;
    var s;
    try { s = JSON.parse(dec.decode(await chars.status.readValue())); } catch (e) { return; }
    say(dev.name + '\nWiFi: ' + s.state + (s.ssid ? ' (' + s.ssid + ')' : '') + (s.ip ? '\nAddress: ' + s.ip : ''));
    if (s.ssid && !$('su-ssid').value) $('su-ssid').value = s.ssid;
    if (s.state === 'connected' && s.ip) {
      var url = 'http://' + s.ip + '/';
      bw.mount('#su-go', bw.makeAlert({ variant: 'success', content: [
        { t: 'div', a: { class: 'fb_go' }, c: ['On WiFi. Open ', { t: 'a', a: { href: url, target: '_blank', rel: 'noopener' }, c: url }] },
        { t: 'div', c: 'or http://' + s.host + '.local/ on networks with mDNS. Stay on the same WiFi as the camera.' }
      ] }));
    } else bw.clear('#su-go');
    if (s.scanning === undefined && scanTimer) { clearTimeout(scanTimer); scanTimer = null; showNets(); }
  }

  async function write(ch, text) { await chars[ch].writeValueWithResponse(enc.encode(text)); }

  async function scan() {
    if (!chars.cmd) return say('Connect over Bluetooth first.');
    bw.patch('su-scan-state', 'scanning…');
    await write('cmd', 'scan');
    scanTimer = setTimeout(showNets, 8000);   // fallback if the notification is missed
  }

  async function showNets() {
    scanTimer = null;
    bw.patch('su-scan-state', '');
    var list = [];
    try { list = JSON.parse(dec.decode(await chars.nets.readValue())); } catch (e) {}
    bw.mount('#su-nets', list.length ? list.map(function (n) {
      return bw.makeButton({ text: [{ t: 'span', c: n[0] }, { t: 'span', a: { class: 'bw_text_muted' }, c: (n[2] ? '🔒 ' : '') + n[1] + ' dBm' }],
        variant: 'outline-secondary', onclick: function () { $('su-ssid').value = n[0]; $('su-pass').focus(); } });
    }) : { t: 'span', a: { class: 'bw_text_muted' }, c: 'No networks found.' });
  }

  async function save() {
    if (!chars.cmd) return say('Connect over Bluetooth first.');
    var ssid = $('su-ssid').value, pass = $('su-pass').value;
    if (!ssid) return say('Enter a network name.');
    try {
      await write('ssid', ssid);
      await write('pass', pass);
      await write('cmd', 'connect');
      $('su-pass').value = '';
      say('Sent. Waiting for the camera to join "' + ssid + '"…');
    } catch (e) { say('Write failed: ' + e.message + '. Is the setup window still open? Long-press KEY on the camera.'); }
  }

  async function forget() {
    if (!chars.cmd) return say('Connect over Bluetooth first.');
    await write('cmd', 'forget');
  }

  $('su-connect').addEventListener('click', connect);
  $('su-disconnect').addEventListener('click', disconnect);
  $('su-scan').addEventListener('click', scan);
  $('su-save').addEventListener('click', save);
  $('su-forget').addEventListener('click', forget);
})();
