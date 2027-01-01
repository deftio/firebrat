#!/usr/bin/env python3
"""Firmware images for the website's Flash page: docs/firmware/ and its manifest.json.

Only boards Firebrat has been run on are published (TESTED below); other ESP32-S3 boards build from
source (esp32s3-headless). For each, a full image (bootloader at 0x0, partition table at 0x8000, otadata
at 0xe000, app at 0x10000), merged exactly as `make release-images` merges the release's -full.bin, so
the two have the same SHA-256. The Flash page writes only the parts it needs (it skips NVS at 0x9000
unless asked for a clean install), so the same file both installs and updates.

    python3 tools/site_images.py            # after building the current VERSION: images and manifest
    python3 tools/site_images.py --check    # the manifest matches the files (make test runs this)

Images of an older version are removed: the site carries one version, the one in the manifest.
Adapted from Pixelbrat's tools/site_images.py (deftio/pixelbrat).
"""
import hashlib
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "docs", "firmware")
MANIFEST = os.path.join(OUT, "manifest.json")
BOOT_APP0 = os.path.expanduser("~/.platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin")

# board build -> (label in the page, what it has been run on, flash size). Add a board only after running it.
TESTED = {
    "t-display-s3": ("LilyGO T-Display-S3 (16 MB flash)", "a LilyGO T-Display-S3 (N16R8) with an MLX90640", "16MB"),
}


def version():
    with open(os.path.join(ROOT, "VERSION")) as f:
        return f.read().strip()


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 16), b""):
            h.update(chunk)
    return h.hexdigest()


def build_images():
    v = version()
    with open(os.path.join(ROOT, "include", "version.h")) as f:
        if '"%s"' % v not in f.read():
            raise SystemExit("include/version.h is not %s: build first (pio run -e t-display-s3)" % v)
    os.makedirs(OUT, exist_ok=True)
    images = []
    for env, (label, tested, size) in TESTED.items():
        b = os.path.join(ROOT, ".pio", "build", env)
        name = "firebrat-v%s-%s-full.bin" % (v, env)
        subprocess.run(["pio", "pkg", "exec", "--package", "tool-esptoolpy", "--", "esptool.py", "--chip", "esp32s3",
                        "merge_bin", "-o", os.path.join(OUT, name), "--flash_mode", "dio", "--flash_freq", "80m",
                        "--flash_size", size, "0x0", os.path.join(b, "bootloader.bin"),
                        "0x8000", os.path.join(b, "partitions.bin"), "0xe000", BOOT_APP0,
                        "0x10000", os.path.join(b, "firmware.bin")], check=True, stdout=subprocess.DEVNULL)
        p = os.path.join(OUT, name)
        images.append({"board": env, "label": label, "tested": tested, "file": name,
                       "size": os.path.getsize(p), "sha256": sha256(p)})
    for f in os.listdir(OUT):   # one version on the site
        if f.endswith(".bin") and f not in {i["file"] for i in images}:
            os.remove(os.path.join(OUT, f))
    with open(MANIFEST, "w") as f:
        json.dump({"version": v, "images": images}, f, indent=2)
        f.write("\n")
    for i in images:
        print("%s  %s" % (i["sha256"], i["file"]))


def check():
    """Problems with docs/firmware: [] when the manifest and the files agree."""
    with open(MANIFEST) as f:
        m = json.load(f)
    errs = []
    v = m.get("version", "")
    if not re.fullmatch(r"\d+\.\d+\.\d+", v):
        errs.append("manifest version %r" % v)
    listed = set()
    for i in m.get("images", []):
        p = os.path.join(OUT, i["file"])
        listed.add(i["file"])
        if i["board"] not in TESTED:
            errs.append("%s: %s is not a tested board" % (i["file"], i["board"]))
        if i["file"] != "firebrat-v%s-%s-full.bin" % (v, i["board"]):
            errs.append("%s: name does not match version and board" % i["file"])
        if not os.path.exists(p):
            errs.append("%s: missing" % i["file"])
            continue
        with open(p, "rb") as f:
            head = f.read(0x8002)
        if head[:1] != b"\xe9" or head[0x8000:0x8002] != b"\xaa\x50":
            errs.append("%s: not a full image (bootloader, partition table)" % i["file"])
        if os.path.getsize(p) != i["size"] or sha256(p) != i["sha256"]:
            errs.append("%s: size or SHA-256 differs from the manifest" % i["file"])
    for f in os.listdir(OUT):
        if f.endswith(".bin") and f not in listed:
            errs.append("%s: not in the manifest" % f)
    return errs


if __name__ == "__main__":
    if "--check" in sys.argv:
        problems = check()
        for e in problems:
            print("docs/firmware:", e)
        sys.exit(1 if problems else 0)
    build_images()
