#!/usr/bin/env python3
"""firebrat.py: snapshots, recordings and commands for a Firebrat over USB.

  python3 tools/firebrat.py snap                        # firebrat-<time>.png (+ .json)
  python3 tools/firebrat.py snap -o hand.png --csv hand.csv --palette rainbow
  python3 tools/firebrat.py record --seconds 10         # firebrat-<time>.json (raw frames)
  python3 tools/firebrat.py record --seconds 5 --png-dir frames/
  python3 tools/firebrat.py render rec.json --png-dir frames/   # PNGs from a recording
  python3 tools/firebrat.py cmd "rate 8"                # any console command, prints the reply
  python3 tools/firebrat.py ports                       # list candidate serial ports

The camera does the measuring; this script renders on the computer with the
same palettes and interpolation as the camera (docs/thermal.js), so a PNG made
here matches the screen. Recordings use the same JSON format as the web app's
"Record data" button and the website demo.

Needs pyserial (PlatformIO ships it: ~/.platformio/penv/bin/python, or
`pip install pyserial`). Everything else is the Python standard library.
Close any serial monitor first: only one program can hold the port.
"""
import argparse
import base64
import json
import math
import os
import re
import struct
import sys
import time
import zlib

try:
    import serial
    from serial.tools import list_ports
except ImportError:  # pragma: no cover
    sys.exit("firebrat.py needs pyserial: pip install pyserial (or use PlatformIO's python)")

ESPRESSIF_VID = 0x303A

# Keep in step with PALETTES in src/thermal.cpp and docs/thermal.js.
PALETTES = {
    "iron": [0x000010, 0x2C0A6B, 0x7A0F8A, 0xC22A5A, 0xEC5F1F, 0xFBA40A, 0xFDE16B, 0xFFFFFF],
    "rainbow": [0x200060, 0x0000FF, 0x00A0FF, 0x00FF80, 0xA0FF00, 0xFFD000, 0xFF4000, 0xFF0000],
    "gray": [0x000000, 0xFFFFFF],
    "hot": [0x000000, 0x800000, 0xFF0000, 0xFF8000, 0xFFFF00, 0xFFFFFF],
    "arctic": [0x000020, 0x0030A0, 0x00A0E0, 0xA0F0FF, 0xFFFFFF, 0xFFE080, 0xFF8000, 0xC00000],
}
INTERP = ("nearest", "bilinear", "bicubic")


# ---------------------------------------------------------------- serial
def find_port():
    ports = [p for p in list_ports.comports() if p.vid == ESPRESSIF_VID]
    if not ports:
        sys.exit("No Firebrat found on USB (looking for vendor id 0x303A). Use --port.")
    return ports[0].device


class Camera:
    def __init__(self, port):
        self.s = serial.Serial(port or find_port(), 115200, timeout=0.1)
        self.s.reset_input_buffer()
        self.buf = b""

    def send(self, line):
        self.s.write(("\r" + line + "\r").encode())

    def lines(self, seconds):
        """Yield complete lines for up to `seconds`."""
        end = time.time() + seconds
        while time.time() < end:
            self.buf += self.s.read(65536)
            *done, self.buf = self.buf.split(b"\n")
            for ln in done:
                yield ln.decode(errors="replace").rstrip("\r")

    def close(self):
        self.s.close()


# ---------------------------------------------------------------- rendering
def lut(name):
    stops = PALETTES.get(name, PALETTES["iron"])
    out = []
    for i in range(256):
        pos = i / 255 * (len(stops) - 1)
        a = min(int(pos), len(stops) - 2)
        f = pos - a
        out.append(tuple(int(((stops[a] >> sh) & 255) * (1 - f) + ((stops[a + 1] >> sh) & 255) * f) for sh in (16, 8, 0)))
    return out


def axis(out_n, src_n, scale, mode):
    taps = []
    for o in range(out_n):
        f = (o + 0.5) / scale - 0.5
        base = math.floor(f)
        u = f - base
        if mode == "nearest":
            w = (0, 1, 0, 0) if u < 0.5 else (0, 0, 1, 0)
        elif mode == "bilinear":
            w = (0, 1 - u, u, 0)
        else:  # Catmull-Rom
            u2, u3 = u * u, u * u * u
            w = ((-u3 + 2 * u2 - u) / 2, (3 * u3 - 5 * u2 + 2) / 2, (-3 * u3 + 4 * u2 + u) / 2, (u3 - u2) / 2)
        idx = [min(src_n - 1, max(0, base - 1 + k)) for k in range(4)]
        taps.append((idx, w))
    return taps


def render(t, w, h, lo, hi, palette="iron", interp="bicubic", scale=10):
    """Temperatures (row-major, w*h) -> RGB rows, upscaled like the camera does."""
    k = 255 / max(0.5, hi - lo)
    q = [(v - lo) * k for v in t]
    W, H = w * scale, h * scale
    tx, ty = axis(W, w, scale, interp), axis(H, h, scale, interp)
    rows = [[sum(q[y * w + i] * wt for i, wt in zip(*tx[x])) for x in range(W)] for y in range(h)]
    L = lut(palette)
    out = []
    for y in range(H):
        idx, wt = ty[y]
        r0, r1, r2, r3 = (rows[i] for i in idx)
        line = bytearray()
        for x in range(W):
            v = r0[x] * wt[0] + r1[x] * wt[1] + r2[x] * wt[2] + r3[x] * wt[3]
            line += bytes(L[0 if v <= 0 else 255 if v >= 255 else int(v)])
        out.append(bytes(line))
    return W, H, out


def write_png(path, W, H, rows):
    raw = b"".join(b"\x00" + r for r in rows)
    chunk = lambda tag, data: struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def decode_frame(f, n):
    """A recorded frame (px = int16 centi-degrees, or q/qlo/qhi = 8-bit) -> temperatures."""
    if "px" in f:
        return [v / 100 for v in struct.unpack("<%dh" % n, base64.b64decode(f["px"]))]
    k = (f["qhi"] - f["qlo"]) / 255
    return [f["qlo"] + b * k for b in base64.b64decode(f["q"])]


def stamp():
    return time.strftime("%Y-%m-%dT%H-%M-%S")


# ---------------------------------------------------------------- commands
def cmd_snap(a):
    cam = Camera(a.port)
    try:
        cam.send("snap")
        snap = None
        for ln in cam.lines(3):
            if ln.startswith("SNAP:"):
                snap = json.loads(ln[5:])
                break
    finally:
        cam.close()
    if not snap or "t" not in snap:
        sys.exit("No snapshot received%s." % (": " + snap["error"] if snap and "error" in snap else ""))
    base = os.path.splitext(a.output)[0] if a.output else "firebrat-" + stamp()
    pal, interp = a.palette or snap["pal"], a.interp or snap["interp"]
    W, H, rows = render(snap["t"], snap["w"], snap["h"], snap["lo"], snap["hi"], pal, interp, a.scale)
    write_png(base + ".png", W, H, rows)
    print("%s.png  %dx%d  %s/%s  max %.1f C  min %.1f C  center %.1f C" % (base, W, H, pal, interp, snap["max"], snap["min"], snap["center"]))
    if not a.no_json:
        with open(base + ".json", "w") as f:
            json.dump(snap, f)
        print("%s.json (all values and settings)" % base)
    if a.csv:
        with open(a.csv, "w") as f:
            for y in range(snap["h"]):
                f.write(",".join("%.2f" % v for v in snap["t"][y * snap["w"]:(y + 1) * snap["w"]]) + "\n")
        print(a.csv)


FRAME_RE = re.compile(r"'name':'thermal','args':\[\{'w':(\d+),'h':(\d+),'seq':(\d+),'pal':'(\w+)','interp':'(\w+)',"
                      r"'lo':([-\d.]+),'hi':([-\d.]+),(?:'unit':'[CF]',)?'px':'([^']+)'")   # unit: v0.1.8 on


def cmd_record(a):
    cam = Camera(a.port)
    frames, info, t0 = [], None, None
    try:
        cam.send("stream on")
        print("recording %g s ..." % a.seconds, file=sys.stderr)
        for ln in cam.lines(a.seconds):
            m = FRAME_RE.search(ln)
            if not m:
                continue
            now = time.time()
            t0 = t0 or now
            w, h, seq, pal, interp, lo, hi, px = m.groups()
            info = info or {"w": int(w), "h": int(h), "pal": pal, "interp": interp}
            frames.append({"ms": int((now - t0) * 1000), "seq": int(seq), "lo": float(lo), "hi": float(hi), "px": px})
    finally:
        cam.send("stream off")
        cam.close()
    if not frames:
        sys.exit("No frames received.")
    span = (frames[-1]["ms"] - frames[0]["ms"]) / 1000 or 1
    out = {"format": "firebrat-frames", "version": 1, "w": info["w"], "h": info["h"], "pal": info["pal"],
           "interp": info["interp"], "started": time.strftime("%Y-%m-%dT%H:%M:%S"),
           "fps": round((len(frames) - 1) / span, 2), "frames": frames}
    path = a.output or "firebrat-" + stamp() + ".json"
    with open(path, "w") as f:
        json.dump(out, f)
    print("%s  %d frames  %.1f fps" % (path, len(frames), out["fps"]))
    if a.png_dir:
        render_dir(out, a.png_dir, a.palette, a.interp, a.scale)


def render_dir(rec, png_dir, palette=None, interp=None, scale=10):
    os.makedirs(png_dir, exist_ok=True)
    n = rec["w"] * rec["h"]
    for i, f in enumerate(rec["frames"]):
        W, H, rows = render(decode_frame(f, n), rec["w"], rec["h"], f["lo"], f["hi"],
                            palette or rec.get("pal", "iron"), interp or rec.get("interp", "bicubic"), scale)
        write_png(os.path.join(png_dir, "frame-%05d.png" % i), W, H, rows)
    print("%s/frame-*.png  %d images" % (png_dir.rstrip("/"), len(rec["frames"])))


def cmd_render(a):
    with open(a.recording) as f:
        render_dir(json.load(f), a.png_dir, a.palette, a.interp, a.scale)


def cmd_cmd(a):
    cam = Camera(a.port)
    try:
        cam.send(a.command)
        for ln in cam.lines(a.wait):
            ln = re.sub(r"^(firebrat)?> ?", "", ln.strip())
            if ln and ln != a.command and not ln.startswith("UI:"):
                print(ln)
    finally:
        cam.close()


def cmd_ports(_):
    for p in list_ports.comports():
        print("%-28s %s%s" % (p.device, p.description, "   <- Firebrat?" if p.vid == ESPRESSIF_VID else ""))


def main():
    ap = argparse.ArgumentParser(description="Snapshots, recordings and commands for a Firebrat over USB.")
    ap.add_argument("--port", help="serial port (default: first Espressif USB device)")
    sub = ap.add_subparsers(dest="what", required=True)

    def look(p):
        p.add_argument("--palette", choices=sorted(PALETTES), help="override the camera's palette")
        p.add_argument("--interp", choices=INTERP, help="override the camera's interpolation")
        p.add_argument("--scale", type=int, default=10, help="upscale factor (default 10: 320x240)")

    p = sub.add_parser("snap", help="save one snapshot as PNG (+ JSON, optional CSV)")
    p.add_argument("-o", "--output", help="file name (default firebrat-<time>.png)")
    p.add_argument("--csv", help="also write the 32x24 temperatures as CSV")
    p.add_argument("--no-json", action="store_true", help="skip the JSON with all values")
    look(p)
    p.set_defaults(fn=cmd_snap)

    p = sub.add_parser("record", help="record raw frames to JSON (and optionally PNGs)")
    p.add_argument("--seconds", type=float, default=10)
    p.add_argument("-o", "--output", help="file name (default firebrat-<time>.json)")
    p.add_argument("--png-dir", help="also render every frame as PNG into this folder")
    look(p)
    p.set_defaults(fn=cmd_record)

    p = sub.add_parser("render", help="render a recording (JSON) to PNG frames")
    p.add_argument("recording")
    p.add_argument("--png-dir", required=True)
    look(p)
    p.set_defaults(fn=cmd_render)

    p = sub.add_parser("cmd", help="send one console command and print the reply")
    p.add_argument("command")
    p.add_argument("--wait", type=float, default=1.5, help="seconds to collect the reply")
    p.set_defaults(fn=cmd_cmd)

    p = sub.add_parser("ports", help="list serial ports")
    p.set_defaults(fn=cmd_ports)

    a = ap.parse_args()
    a.fn(a)


if __name__ == "__main__":
    main()
