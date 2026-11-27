"""Hardware smoke test: a real Firebrat on USB (make test-hw).

Skipped unless a camera is found (Espressif USB id) or FIREBRAT_PORT is set.
Needs pyserial. Changes a few settings and puts them back.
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
        names = [l.split("\t")[0] for l in run("help") if "\t" in l]
        for cmd in ("status", "wifi", "snap", "stream", "median", "denoise", "rate", "reboot"):
            self.assertIn(cmd, names)
        self.assertGreaterEqual(len(names), 21)

    def test_sensor_runs_without_read_errors(self):
        out = "\n".join(run("status"))
        self.assertIn("sensor:  running", out)
        m = re.search(r"read errors (\d+) of (\d+)", out)
        self.assertTrue(m and int(m.group(1)) == 0, out)

    def test_snap_is_a_plausible_frame(self):
        line = next(l for l in run("snap", 3) if l.startswith("SNAP:"))
        s = json.loads(line[5:])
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
