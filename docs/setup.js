/* Firebrat WiFi setup over Web Bluetooth.
 * The camera is always discoverable, but accepts WiFi changes (save, scan,
 * forget) only during its setup window: no WiFi saved, WiFi down, the first
 * 5 minutes after boot, or 5 minutes after a long press on the KEY button
 * (or `ble on` at the USB console). Its status says whether the window is
 * open (`setup`), and `refused` when it dropped a write because it was not.
 * Keep the UUIDs in step with src/ble.cpp. */
(function () {
  'use strict';
  var U = function (n) { return '8f3c000' + n + '-5a1e-4c2b-9d7e-6a7b48e1c0de'; };
  var SVC = U(1), CH = { ssid: U(2), pass: U(3), cmd: U(4), status: U(5), nets: U(6) };
  var enc = new TextEncoder(), dec = new TextDecoder();
  var dev = null, chars = {}, scanTimer = null, last = null;
  var CLOSED = 'The camera is not accepting WiFi changes right now (its setup window is closed). ' +
    'Long-press KEY on the camera, or type ble on at its USB console, then try again within 5 minutes.';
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

  // Read the status characteristic (notifications can be cut to the MTU, so
  // they only prompt a full read). Returns the parsed status, or null.
  async function readStatus() {
    if (!chars.status) return null;
    var s;
    try { s = JSON.parse(dec.decode(await chars.status.readValue())); } catch (e) { return null; }
    last = s;
    say(dev.name + '\nWiFi: ' + s.state + (s.ssid ? ' (' + s.ssid + ')' : ' (none saved)') + (s.ip ? '\nAddress: ' + s.ip : '') +
      (s.setup === false ? '\nSetup window: closed. Long-press KEY on the camera to change WiFi.' : s.setup ? '\nSetup window: open' : '') +
      (s.refused ? '\n' + CLOSED : ''));
    if (s.ssid && !$('su-ssid').value) $('su-ssid').value = s.ssid;
    if (s.state === 'connected' && s.ip) {
      var url = 'http://' + s.ip + '/';
      bw.mount('#su-go', bw.makeAlert({ variant: 'success', content: [
        { t: 'div', a: { class: 'fb_go' }, c: ['On WiFi. Open ', { t: 'a', a: { href: url, target: '_blank', rel: 'noopener' }, c: url }] },
        { t: 'div', c: 'or http://' + s.host + '.local/ on networks with mDNS. Stay on the same WiFi as the camera.' }
      ] }));
    } else bw.clear('#su-go');
    if (s.scanning === undefined && scanTimer) { clearTimeout(scanTimer); scanTimer = null; showNets(); }
    return s;
  }

  // Before a WiFi change: connected, and the setup window open (read fresh,
  // since it can close while the page sits open). Says why not, and returns false.
  async function canChange() {
    if (!chars.cmd) { say('Connect over Bluetooth first.'); return false; }
    var s = await readStatus();
    if (s && s.setup === false) { say(dev.name + '\n' + CLOSED); return false; }
    return true;
  }

  async function write(ch, text) { await chars[ch].writeValueWithResponse(enc.encode(text)); }

  async function scan() {
    if (!(await canChange())) return;
    bw.patch('su-scan-state', 'scanning…');
    try { await write('cmd', 'scan'); } catch (e) { bw.patch('su-scan-state', ''); return say('Write failed: ' + e.message); }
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
    var ssid = $('su-ssid').value, pass = $('su-pass').value;
    if (!ssid) return say('Enter a network name.');
    if (!(await canChange())) return;
    try {
      await write('ssid', ssid);
      await write('pass', pass);
      await write('cmd', 'connect');
      $('su-pass').value = '';
      say('Sent. Waiting for the camera to join "' + ssid + '"…');
    } catch (e) { say('Write failed: ' + e.message + '. Is the setup window still open? Long-press KEY on the camera.'); }
  }

  async function forget() {
    if (!(await canChange())) return;
    var ssid = last && last.ssid;
    if (!ssid) return say(dev.name + '\nNo WiFi is saved, so there is nothing to forget.');
    if (!confirm('Forget "' + ssid + '"? The camera leaves that network and stops serving its web app until you set WiFi again.')) return;
    try {
      await write('cmd', 'forget');
      say('Forgetting "' + ssid + '"…');
      setTimeout(readStatus, 1500);   // the notification normally arrives first; this is the fallback
    } catch (e) { say('Write failed: ' + e.message); }
  }

  $('su-connect').addEventListener('click', connect);
  $('su-disconnect').addEventListener('click', disconnect);
  $('su-scan').addEventListener('click', scan);
  $('su-save').addEventListener('click', save);
  $('su-forget').addEventListener('click', forget);
})();
