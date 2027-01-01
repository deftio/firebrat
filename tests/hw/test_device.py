"""Hardware smoke test: a real Firebrat on USB (make test-hw).

Skipped unless a camera is found (Espressif USB id) or FIREBRAT_PORT is set.
Needs pyserial; the Bluetooth tests also need bleak (FIREBRAT_BLE=0 skips them).
Changes a few settings and puts them back. Never sends WiFi credentials or `forget`.
Close any serial monitor first.
"""
import json
import os
import re
import sys
import time
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))

try:
    import serial  # noqa: F401
    import firebrat
    PORT = os.environ.get("FIREBRAT_PORT") or next(
        (p.device for p in firebrat.list_ports.comports() if p.vid == firebrat.ESPRESSIF_VID), None)
except ImportError:
    PORT = None


def run(cmd, wait=1.5):
    cam = firebrat.Camera(PORT)
    try:
        cam.send(cmd)
        return [l for l in cam.lines(wait)]
    finally:
        cam.close()


@unittest.skipUnless(PORT, "no Firebrat on USB (set FIREBRAT_PORT to force)")
class Device(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        out = "\n".join(run("status"))
        cls.rate = re.search(r"rate=(\d+) fps", out).group(1)
        cls.palette = re.search(r"palette=(\w+)", out).group(1)

    @classmethod
    def tearDownClass(cls):
        run("rate %s; palette %s" % (cls.rate, cls.palette))

    def test_console_lists_every_command(self):
        # xelp's help: name, two or more spaces, description (terminal contract TIO-20)
        names = [re.split(r" {2,}", l)[0] for l in run("help") if re.search(r"^\S+ {2,}\S", l)]
        for cmd in ("status", "wifi", "snap", "stream", "median", "denoise", "rate", "reboot"):
            self.assertIn(cmd, names)
        self.assertGreaterEqual(len(names), 21)

    def test_console_ends_every_line_with_crlf(self):
        # xelp's own lines (help, Enter) end in LF and Arduino's println in CR LF; crlf(true) makes them agree
        cam = firebrat.Camera(PORT)
        try:
            cam.send("help")
            end, raw = time.time() + 1.5, b""
            while time.time() < end:
                raw += cam.s.read(65536)
        finally:
            cam.close()
        self.assertIn(b"status", raw)
        self.assertNotRegex(raw, rb"[^\r]\n", "a line ended in a bare LF")

    def test_units_are_saved_across_a_reboot(self):
        self.assertIn("units: F", "\n".join(run("units f")))
        try:
            run("reboot", wait=0.5)
            time.sleep(8)   # boot, USB re-enumerates
            self.assertIn("units: F", "\n".join(run("units")))
            self.assertIn("Max \u00b0F", "\n".join(run("ui", wait=3)))
        finally:
            run("units c")

    def test_sensor_runs_without_read_errors(self):
        out = "\n".join(run("status"))
        self.assertIn("sensor:  running", out)
        m = re.search(r"read errors (\d+) of (\d+)", out)
        self.assertTrue(m and int(m.group(1)) == 0, out)

    def test_snap_is_a_plausible_frame(self):
        lines = run("snap", 3)
        snaps = [l for l in lines if l.startswith("SNAP:")]
        # Report what came back instead of a bare StopIteration (see also the stream-off test above).
        self.assertTrue(snaps, "no SNAP: line; got %r" % [l[:100] for l in lines][:8])
        try:
            s = json.loads(snaps[0][5:])
        except ValueError as e:
            self.fail("SNAP line is not JSON (%s): %r ... %r" % (e, snaps[0][:100], snaps[0][-60:]))
        self.assertEqual(len(s["t"]), 768)
        self.assertTrue(-20 < s["min"] <= s["max"] < 150)
        self.assertLessEqual(s["lo"], s["hi"])

    def test_sixteen_fps_over_usb_without_gaps(self):
        run("rate 16")
        time.sleep(1.0)
        cam = firebrat.Camera(PORT)
        seqs = []
        try:
            cam.send("stream on")
            t0 = time.time()
            for ln in cam.lines(5):
                m = firebrat.FRAME_RE.search(ln)
                # The first second includes the ~7 KB page mount; the feed sends the newest
                # frame rather than queueing, so a frame or two is skipped there by design.
                if m and time.time() - t0 > 1.0:
                    seqs.append(int(m.group(3)))
        finally:
            cam.send("stream off")
            cam.close()
        self.assertGreater(len(seqs), 55, "frames received in 4 s")
        self.assertEqual(seqs[-1] - seqs[0] + 1, len(seqs), "skipped frames")

    def test_console_output_right_after_stream_off_is_whole(self):
        # Regression: `stream off` cleared a flag while the stream task was still printing a batch of
        # UI: lines, so the next console output (a SNAP: line) was cut in half by them.
        bad = []
        cam = firebrat.Camera(PORT)
        try:
            for i in range(8):
                cam.send("stream on")
                list(cam.lines(0.6))
                cam.send("stream off; snap")
                snaps = [l for l in cam.lines(2) if l.startswith("SNAP:")]
                try:
                    json.loads(snaps[0][5:])
                except (IndexError, ValueError):
                    bad.append(snaps[0][:90] if snaps else "(no SNAP line)")
        finally:
            cam.send("stream off")
            cam.close()
        self.assertEqual(bad, [], "SNAP lines broken right after stream off")

    def test_button_action_over_usb(self):
        cam = firebrat.Camera(PORT)
        try:
            cam.send("stream on")
            list(cam.lines(0.5))
            cam.send('act {"v":1,"type":"event","action":"pal-hot","value":null}')
            got = any("'pal':'hot'" in l for l in cam.lines(1.5))
        finally:
            cam.send("stream off")
            cam.close()
        self.assertTrue(got, "palette change did not reach the frames")


if __name__ == "__main__":
    unittest.main()


try:
    import asyncio
    from bleak import BleakClient, BleakScanner
    HAVE_BLEAK = os.environ.get("FIREBRAT_BLE", "1") != "0"
except ImportError:
    HAVE_BLEAK = False

SVC = "8f3c0001-5a1e-4c2b-9d7e-6a7b48e1c0de"
CH_CMD = "8f3c0004-5a1e-4c2b-9d7e-6a7b48e1c0de"
CH_STATUS = "8f3c0005-5a1e-4c2b-9d7e-6a7b48e1c0de"
NUS_RX = "6e400002-b5a3-f393-e0a9-e50e24dcca9e"   # the Bluetooth console (src/ble.cpp)
NUS_TX = "6e400003-b5a3-f393-e0a9-e50e24dcca9e"


def ble(job):
    """Connect to the camera over Bluetooth, run job(client), return its result."""
    async def go():
        dev = await BleakScanner.find_device_by_filter(lambda d, a: SVC in a.service_uuids, timeout=10)
        if dev is None:
            raise unittest.SkipTest("camera not seen over Bluetooth (is a setup page still connected?)")
        async with BleakClient(dev) as client:
            return await job(client)
    return asyncio.run(go())


def setup_window_open():
    return "wifi setup open" in "\n".join(run("status"))


@unittest.skipUnless(PORT and HAVE_BLEAK, "needs a camera on USB and bleak (pip install bleak); FIREBRAT_BLE=0 skips")
class Bluetooth(unittest.TestCase):
    """The setup service, as docs/setup.js uses it. Never sends `forget` or credentials."""

    def test_status_says_whether_the_setup_window_is_open(self):
        async def job(c):
            return json.loads((await c.read_gatt_char(CH_STATUS)).decode())
        st = ble(job)
        self.assertIsInstance(st.get("setup"), bool, st)
        self.assertEqual(st["setup"], setup_window_open())

    def test_console_reports_a_connected_central(self):
        async def job(c):
            return "\n".join(run("status"))
        self.assertRegex(ble(job), r"ble:\s+connected")

    def test_units_can_be_set_from_the_bluetooth_console(self):
        # The Nordic UART console shares the USB console's commands; units is not locked (it cannot lock anyone out).
        async def job(c):
            out = bytearray()
            await c.start_notify(NUS_TX, lambda _, d: out.extend(d))
            await asyncio.sleep(0.5)
            await c.write_gatt_char(NUS_RX, b"units f\r", response=True)
            await asyncio.sleep(1.5)
            return out.decode("utf-8", "replace")
        try:
            self.assertIn("units: F", ble(job))
            self.assertIn("units: F", "\n".join(run("units")))   # the same, saved setting
        finally:
            run("units c")

    def test_a_write_outside_the_setup_window_is_refused_not_ignored(self):
        # Regression: "Forget saved WiFi" did nothing when the window was closed, with no
        # message. A harmless gated command (scan) must now come back as refused.
        if setup_window_open():
            self.skipTest("setup window is open (first 5 min after boot, or WiFi down); run again later")

        async def job(c):
            await c.write_gatt_char(CH_CMD, b"scan", response=True)
            await asyncio.sleep(0.8)
            return json.loads((await c.read_gatt_char(CH_STATUS)).decode())
        st = ble(job)
        self.assertIs(st.get("refused"), True, st)
        self.assertIs(st.get("setup"), False, st)
