"""Tests for tools/firebrat.py (python3 -m unittest discover -s tests/py).

pyserial is stubbed, so these run anywhere with the standard library only.
"""
import base64
import json
import os
import struct
import sys
import tempfile
import types
import unittest
import zlib

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))
serial_stub = types.ModuleType("serial")
serial_stub.tools = types.ModuleType("serial.tools")
serial_stub.tools.list_ports = types.SimpleNamespace(comports=lambda: [])
sys.modules.setdefault("serial", serial_stub)
sys.modules.setdefault("serial.tools", serial_stub.tools)
sys.modules.setdefault("serial.tools.list_ports", serial_stub.tools.list_ports)

import firebrat  # noqa: E402

W, H, N = 32, 24, 768


def text(rel):
    with open(os.path.join(ROOT, rel)) as f:
        return f.read()


def read_png(path):
    with open(path, "rb") as f:
        data = f.read()
    assert data[:8] == b"\x89PNG\r\n\x1a\n"
    i, idat, size = 8, b"", None
    while i < len(data):
        n, tag = struct.unpack(">I", data[i:i + 4])[0], data[i + 4:i + 8]
        body = data[i + 8:i + 8 + n]
        crc = struct.unpack(">I", data[i + 8 + n:i + 12 + n])[0]
        assert crc == zlib.crc32(tag + body) & 0xFFFFFFFF, "bad CRC on %r" % tag
        if tag == b"IHDR":
            size = struct.unpack(">II", body[:8])
        if tag == b"IDAT":
            idat += body
        i += 12 + n
    w, h = size
    raw = zlib.decompress(idat)
    stride = w * 3 + 1
    return w, h, [raw[y * stride + 1:(y + 1) * stride] for y in range(h)]


class Render(unittest.TestCase):
    def test_nearest_shows_real_pixels(self):
        t = [20.0 if (i % W) < 16 else 30.0 for i in range(N)]
        w, h, rows = firebrat.render(t, W, H, 20, 30, "iron", "nearest", 10)
        self.assertEqual((w, h), (320, 240))
        self.assertEqual(rows[5][15:18], bytes([0x00, 0x00, 0x10]))        # coldest iron stop
        self.assertEqual(rows[235][315 * 3:315 * 3 + 3], bytes([255, 255, 255]))

    def test_flat_scene_stays_flat_for_every_interpolation(self):
        for interp in firebrat.INTERP:
            _, _, rows = firebrat.render([25.0] * N, W, H, 20, 30, "gray", interp, 4)
            self.assertEqual(len(set(rows)), 1, interp)
            self.assertLessEqual(abs(rows[0][0] - 127), 1)

    def test_lut_ends_match_palette_stops(self):
        for name, stops in firebrat.PALETTES.items():
            lut = firebrat.lut(name)
            first, last = stops[0], stops[-1]
            self.assertEqual(lut[0], ((first >> 16) & 255, (first >> 8) & 255, first & 255), name)
            self.assertEqual(lut[255], ((last >> 16) & 255, (last >> 8) & 255, last & 255), name)


class Files(unittest.TestCase):
    def test_png_is_valid(self):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "x.png")
            w, h, rows = firebrat.render([22 + (i % 7) for i in range(N)], W, H, 22, 29, "hot", "bicubic", 3)
            firebrat.write_png(path, w, h, rows)
            pw, ph, back = read_png(path)
            self.assertEqual((pw, ph), (96, 72))
            self.assertEqual(back, rows)

    def test_decode_full_and_compact_frames(self):
        vals = [-12.5 + i * 0.05 for i in range(N)]
        px = base64.b64encode(struct.pack("<%dh" % N, *[round(v * 100) for v in vals])).decode()
        for a, b in zip(firebrat.decode_frame({"px": px}, N), vals):
            self.assertAlmostEqual(a, b, places=2)
        qlo, qhi = min(vals), max(vals)
        q = base64.b64encode(bytes(round((v - qlo) / (qhi - qlo) * 255) for v in vals)).decode()
        step = (qhi - qlo) / 255
        for a, b in zip(firebrat.decode_frame({"q": q, "qlo": qlo, "qhi": qhi}, N), vals):
            self.assertLessEqual(abs(a - b), step / 2 + 1e-9)


class Protocol(unittest.TestCase):
    def test_record_regex_reads_real_device_frames(self):
        lines = [l[3:] for l in text("tools/fixtures/ui-capture.txt").splitlines() if l.startswith("UI:")]
        frames = [m for m in (firebrat.FRAME_RE.search(l) for l in lines) if m]
        self.assertTrue(frames, "no frame in the capture")
        w, h, seq, pal, interp, lo, hi, px = frames[0].groups()
        self.assertEqual((int(w), int(h)), (W, H))
        self.assertIn(interp, firebrat.INTERP)
        self.assertIn(pal, firebrat.PALETTES)
        t = firebrat.decode_frame({"px": px}, N)
        self.assertTrue(all(-40 < v < 300 for v in t))

    def test_record_regex_reads_frames_with_and_without_a_unit(self):
        # v0.1.8 added 'unit' (how the page shows temperatures; values stay C). Older firmware has none.
        for extra in ("", "'unit':'F',", "'unit':'C',"):
            ln = "r{'v':1,'type':'call','name':'thermal','args':[{'w':32,'h':24,'seq':5,'pal':'iron'," \
                 "'interp':'bicubic','lo':20.00,'hi':30.00,%s'px':'AAAA'}]}" % extra
            m = firebrat.FRAME_RE.search(ln)
            self.assertTrue(m, extra)
            self.assertEqual(m.groups()[7], "AAAA")

    def test_snap_line_shape(self):
        """The fields `snap` prints (src/cli.cpp) are the ones cmd_snap reads."""
        cli = text("src/cli.cpp")
        for key in ("w", "h", "pal", "interp", "lo", "hi", "min", "max", "center", "t"):
            self.assertIn('\\"%s\\":' % key, cli, key)


class RecordingFormat(unittest.TestCase):
    def test_demo_frames_render(self):
        rec = json.loads(text("docs/demo-frames.json"))
        self.assertEqual((rec["w"], rec["h"]), (W, H))
        with tempfile.TemporaryDirectory() as d:
            firebrat.render_dir({**rec, "frames": rec["frames"][:2]}, d, scale=2)
            self.assertEqual(sorted(os.listdir(d)), ["frame-00000.png", "frame-00001.png"])


if __name__ == "__main__":
    unittest.main()
