# Contributing to Firebrat

Thanks for helping. Bug reports, hardware reports ("it works on board X"), fixes and features are all welcome.

## Getting set up

| You need | For |
|----------|-----|
| [PlatformIO](https://platformio.org/) (CLI or VS Code) | Building, flashing, the native C++ tests |
| Node.js 22+ | JavaScript tests (built-in `node:test`, no npm install) |
| Python 3.9+ (+ `pyserial` for hardware) | Python tests, `tools/firebrat.py` |
| A LilyGO T-Display-S3 + MLX90640 (optional) | Hardware tests |

```sh
git clone https://github.com/deftio/firebrat
cd firebrat
make test          # everything that needs no hardware
make build         # all three firmware targets
make flash         # T-Display-S3
make test-hw       # with a camera on USB
make serve         # preview the website from docs/
```

## Where things are

[AGENTS.md](AGENTS.md) has the map of the code, the rules and the gotchas. It is written for AI coding agents
but is just as useful for people. The short version:

- **Firmware** in `src/`. Pure image code (palettes, upscaling, filters, frame encoding) is in
  `src/imaging.cpp`, which has no hardware dependencies and is unit-tested natively.
- **The camera's UI** is composed on the device in C++ with [bitwrench](https://github.com/deftio/bitwrench)
  and sent as JSON messages; the only page code is the frame painter, `docs/thermal.js`.
- **The website** is plain HTML in `docs/` with no build step.

## Tests

| Command | Covers |
|---------|--------|
| `make test-native` | `src/imaging.cpp`: palettes, interpolation, chess fix, temporal filter, median, frame encoding (Unity) |
| `make test-js` | The painter, the protocol (real device capture), the website (SEO, links, sitemap), cross-file consistency |
| `make test-py` | `tools/firebrat.py`: rendering, PNG writing, frame decoding |
| `make test-hw` | A real camera: console, sensor, snapshot, 16 fps over USB with no skipped frames, button actions |

A bug fix should come with a test that fails without the fix. If your change touches something listed under
"Keep in step" in AGENTS.md (palettes, Bluetooth UUIDs, element ids, the version), the consistency tests will
tell you if one copy was missed.

## Pull requests

- One topic per PR. Describe what changed and why.
- `make test` and `make build` pass. For firmware changes, say which board you tested on.
- Add a line to `CHANGELOG.md` under the unreleased version.
- The version is set only in `VERSION`. To change it, edit that file, run `make version`, and add a
  `## v<version>` section to `CHANGELOG.md`.
- Keep dependencies pinned. A new or updated dependency needs a reason, and a look at its publisher, source
  repository and release history.
- Styles are written as data (`bw.css()` objects), not stylesheets. The device owns the UI: pages stay thin.

## Licence

Firebrat is BSD-2-Clause. By contributing you agree that your contribution is released under the same licence.

## Conduct

Be kind. See the [Code of Conduct](CODE_OF_CONDUCT.md).
