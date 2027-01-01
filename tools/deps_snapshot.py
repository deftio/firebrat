#!/usr/bin/env python3
"""Print Firebrat's dependencies as a GitHub dependency-submission snapshot (JSON).

GitHub's dependency graph cannot see them by itself: PlatformIO's platformio.ini is not a
supported manifest, and bitwrench, quikdown and the MLX90640 driver are vendored files.
CI posts this snapshot on every push to main (.github/workflows/ci.yml, job "deps").

Versions are read from the files themselves, so the graph cannot drift from what ships.
It fails if the vendored bitwrench copies disagree.

  python3 tools/deps_snapshot.py [sha] [ref]
"""
import json
import os
import re
import sys
import time

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8") as f:
        return f.read()


def grab(path, pattern):
    m = re.search(pattern, read(path))
    if not m:
        raise SystemExit("deps_snapshot: no version found in %s" % path)
    return m.group(1)


def versions():
    """{name: (version, purl, manifest)} for every dependency Firebrat ships or builds with."""
    bw = {p: grab(p, pat) for p, pat in (
        ("lib/bitwrench/bitwrench_embedded.h", r'BITWRENCH_EMBEDDED_VERSION "([^"]+)"'),
        ("docs/vendor/bitwrench.umd.min.js", r"bitwrench v(\d+\.\d+\.\d+)"),
        ("tests/js/vendor/bitwrench-verify.mjs", r"bitwrench-verify v(\d+\.\d+\.\d+)"),
    )}
    if len(set(bw.values())) != 1:
        raise SystemExit("deps_snapshot: vendored bitwrench copies disagree: %r" % bw)
    bwv = next(iter(bw.values()))
    qd = grab("docs/vendor/quikdown.umd.min.js", r"@version (\d+\.\d+\.\d+)")
    esptool = grab("docs/vendor/esptool-js-0.7.1/package.json", r'"version":\s*"([^"]+)"')
    pako = grab("docs/vendor/pako-2.1.0/pako.esm.mjs", r"pako (\d+\.\d+\.\d+)")
    mlx = grab("lib/Adafruit_MLX90640/library.json", r'"version":\s*"([^"]+)"')
    busio = grab("lib/Adafruit_MLX90640/library.json", r'"name":\s*"Adafruit BusIO",\s*"version":\s*"([^"]+)"')

    ini = read("platformio.ini")
    pio = dict(re.findall(r"^\s+([\w-]+/[\w-]+)@([\d.]+)\s*$", ini, re.M))
    github = {  # PlatformIO registry name -> GitHub repo (the purl names the source repo)
        "deftio/xelp": "deftio/xelp",
        "ESP32Async/AsyncTCP": "ESP32Async/AsyncTCP",
        "ESP32Async/ESPAsyncWebServer": "ESP32Async/ESPAsyncWebServer",
        "lovyan03/LovyanGFX": "lovyan03/LovyanGFX",
    }
    out = {
        "bitwrench": (bwv, "pkg:npm/bitwrench@%s" % bwv, "vendored"),
        "quikdown": (qd, "pkg:npm/quikdown@%s" % qd, "vendored"),
        "esptool-js": (esptool, "pkg:npm/esptool-js@%s" % esptool, "vendored"),
        "pako": (pako, "pkg:npm/pako@%s" % pako, "vendored"),
        "Adafruit_MLX90640": (mlx, "pkg:github/adafruit/Adafruit_MLX90640@%s" % mlx, "vendored"),
        # fetched at build time: the vendored MLX90640 manifest pins it
        "Adafruit_BusIO": (busio, "pkg:github/adafruit/Adafruit_BusIO@%s" % busio, "platformio.ini"),
    }
    for name, repo in github.items():
        if name not in pio:
            raise SystemExit("deps_snapshot: %s is not pinned in platformio.ini" % name)
        out[name.split("/")[1]] = (pio[name], "pkg:github/%s@%s" % (repo, pio[name]), "platformio.ini")
    return out


def snapshot(sha, ref):
    manifests = {
        "platformio.ini": {"name": "platformio.ini", "file": {"source_location": "platformio.ini"}, "resolved": {}},
        "vendored": {"name": "vendored (lib/, docs/vendor/, tests/js/vendor/)",
                     "file": {"source_location": "lib"}, "resolved": {}},
    }
    for name, (_, purl, where) in sorted(versions().items()):
        manifests[where]["resolved"][name] = {"package_url": purl, "relationship": "direct", "scope": "runtime"}
    return {
        "version": 0,
        "sha": sha,
        "ref": ref,
        "job": {"correlator": "firebrat-deps", "id": os.environ.get("GITHUB_RUN_ID", "local")},
        "detector": {"name": "firebrat tools/deps_snapshot.py", "version": "1",
                     "url": "https://github.com/deftio/firebrat/blob/main/tools/deps_snapshot.py"},
        "scanned": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "manifests": manifests,
    }


if __name__ == "__main__":
    sha = sys.argv[1] if len(sys.argv) > 1 else "0" * 40
    ref = sys.argv[2] if len(sys.argv) > 2 else "refs/heads/main"
    json.dump(snapshot(sha, ref), sys.stdout, indent=2)
    print()
