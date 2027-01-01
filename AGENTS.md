# AGENTS.md

Guidance for AI coding agents (and humans) working on Firebrat. Read README.md first for what the
product does; this file covers how the code fits together and the rules for changing it.

## What this is

ESP32-S3 firmware (Arduino, PlatformIO) for an MLX90640 thermal camera, plus:
- a web UI served from flash and driven from the device with bitwrench.js (bwserve protocol)
- a GitHub Pages site in `docs/`: plain HTML + bitwrench.js, no build step

## Build, run, check

```sh
make test                                # host tests: C++ native (Unity), JS (node:test), Python (unittest)
make test-hw                             # smoke test against a camera on USB
make build                               # all three firmware targets
pio run -e t-display-s3                  # also: t-display-s3-headless, esp32s3-headless
pio run -e t-display-s3 -t upload        # flash (add --upload-port /dev/cu.usbmodemXXXX if needed)
make site-images                         # the website Flash page's image (docs/firmware/), after a version bump
pio device monitor                       # console at 115200; `help`, `status`, `frame`, `ui`
node tools/mock_device.js capture.txt    # web UI without hardware (capture = `ui` output lines)
node tools/render_images.js              # regenerate docs/img/*.png (needs Playwright installed)
```

Before finishing a change: `make test` and `make build` pass, and the pages in `docs/` load without console
errors (`make serve`). With a camera attached, run `make test-hw`. A bug fix comes with a test that fails without it.
CI (`.github/workflows/ci.yml`) is deliberately minimal: one job running `make test` on pushes to main and PRs, plus the
dependency snapshot on main. Firmware builds are not in CI; run `make build` yourself.

## Map

| Path | Role |
|------|------|
| `VERSION` | **The only place the version is set.** `tools/version.py` generates `include/version.h` (`FB_VERSION`) before each firmware build and writes the README, website pages, `llms.txt` and the bug template (`make version`); the Makefile reads it directly. A test fails if any copy is stale |
| `src/config.h` | Pins, build variants (`FB_DISPLAY`, `FB_GENERIC_S3`), name |
| `src/imaging.*` | **Pure core, no Arduino**: palettes, names and rate lookups, upscaler taps, chess fix, temporal filter, median, base64, `frameCall()` encoder. Unit-tested natively; put new pure logic here |
| `src/thermal.*` | MLX90640 task (core 1): reads frames, runs the imaging pipeline, shared frame + colour range, live noise figures, I2C probe + bus recovery |
| `src/display.*` | LCD (LovyanGFX), 4-tap separable upscaler; stubs when `FB_DISPLAY=0` |
| `src/net.*` | WiFi, mDNS, HTTP, SSE, **UI composition** (`pageTaco`, `controlsTaco`), frame/status messages, `UiFeed` |
| `src/ble.cpp` | BLE: WiFi provisioning (setup window) and the live UI stream (UUIDs shared with `docs/setup.js`, `docs/camera.js`); the Bluetooth console (Nordic UART) |
| `src/cli.*` | Console on [xelp](https://github.com/deftio/xelp): one command table, two instances (USB serial and Bluetooth NUS); `stream on`, `act <json>` |
| `src/settings.*` | NVS-backed settings |
| `web/` | `index.html`, the camera's bootstrap page. Embedded by `tools/embed_web.py` with `docs/thermal.js` and `docs/img/logo.svg` |
| `docs/docs.html` | Docs page: renders `README.md` (fetched from `main`) with vendored quikdown.js and builds a TOC from its `##` headings |
| `docs/how-it-works.html` | Hand-written deep dive: every connection (screen, WiFi, USB, Bluetooth), setup and the setup window, how the UI and consoles are served over each, the protocol. **Keep it true** when a route, characteristic, command or behaviour it describes changes |
| `docs/` | The website, no build step: hand-written `*.html`; `site.js` (theme, styles as `bw.css` data, demo); `thermal.js` (the frame painter, shared with the firmware); `camera.js`, `setup.js`; `img/`; `vendor/` (bitwrench) |
| `docs/flash.html`, `docs/flash.js`, `docs/firmware/` | The Flash page: installs or updates the firmware over Web Serial with vendored esptool-js 0.7.1 and pako 2.1.0 (`docs/vendor/`, as published on npm; `atob-lite.js` is a two-line shim). Keeping settings (the default) never writes NVS (`0x9000`-`0xdfff`). `tools/site_images.py` writes `docs/firmware/` (the release's `-full.bin` for each board in `TESTED`, plus `manifest.json` with SHA-256); `make test` checks it. Adapted from Pixelbrat's |
| `tools/firebrat.py` | Host CLI: `snap`, `record`, `render`, `cmd` over USB; renders PNGs with the camera's palettes/interpolation (keep in step) |
| `test/test_imaging/` | Native C++ unit tests for `src/imaging.cpp` (`pio test -e native`) |
| `tests/js/` | node:test suites: painter, protocol (against `tools/fixtures/ui-capture.txt`), `bitwrench-verify` on every UI the device mounts (vendored in `tests/js/vendor/`), website, cross-file consistency |
| `tests/py/`, `tests/hw/` | Python host-tool tests; hardware smoke test (skips without a camera) |
| `lib/` | Vendored: bitwrench embedded headers, Adafruit MLX90640 (trimmed manifest) |
| `case/` | Printable case (OpenSCAD, parametric): T-Display-S3 + MLX90640 + LiPo. Draft: see `case/README.md` |
| `LICENSE`, `THIRD_PARTY_NOTICES.md`, `tools/notices.py` | Firebrat is BSD-2-Clause; every bundled component and its licence is listed in `tools/notices.py` (and, for people, `THIRD_PARTY_NOTICES.md`). `make release-images` attaches the full licence texts. A test fails if a dependency has no entry |
| `tools/deps_snapshot.py` | Lists the dependencies for GitHub's dependency graph (CI job `deps`, pushes to main). Versions are read from the vendored files and `platformio.ini` |

## Rules

- **Read bitwrench's own agent docs before touching UI code** (`src/net.cpp` UI composition, `web/`, `docs/*.js`):
  [llms.txt](https://github.com/deftio/bitwrench/blob/v2.1.16/llms.txt) and
  [agents.md](https://github.com/deftio/bitwrench/blob/v2.1.16/agents.md), plus
  [theming.md](https://github.com/deftio/bitwrench/blob/v2.1.16/docs/theming.md) for styles. Links are pinned to the
  vendored version (2.1.16); read the tag that matches `lib/bitwrench` after an upgrade. Note that the website's styles
  (`docs/site.js`) use their own light/dark tokens keyed on `bw_theme_alt` (theming.md's "Your own tokens" route) next to
  the generated theme for components. Change that as a whole, not piecemeal (see deftio/bitwrench#144).
- **Console commands** live in one table, `XELP_CMD_TABLE(kCommands, XELP_CMD(handler, name, help), ...)` (`src/cli.cpp`), shared by both xelp consoles
  (`XelpArduino`, each bound to its own `Stream`: `Serial`, or the Bluetooth NUS queue in `ble.cpp`, which starts a
  fresh console for each connection with `restart()`). Terminal behaviour (echo, Enter, line endings, help layout) is xelp's
  [terminal contract](https://github.com/deftio/xelp/blob/v0.4.5/docs/terminal.md); read it before changing console I/O. Handlers
  take `XelpArduino&`, which is an Arduino `Print`: write to the console that ran the command. `help` is built into
  xelp. Over Bluetooth, anything that can lock the owner out (WiFi, name, pins, setup window, reboot) goes through
  `locked()`. xelp's one setting is `-DXELP_CMDBUFSZ=256` in `platformio.ini`; `act {json}` lines bypass argv
  parsing via the unknown-command hook (`onUnknown`).
- **The device owns the UI.** Pages are thin bootstraps. Compose UI in C++ with `bitwrench.h`/`bwserve.h`
  (`bw::nest`, `bw::array`, `bwserve::mount/patch/batch`) and push it as messages. Only code that cannot cross
  the wire lives in the page, exposed with `bw.registerRemote` and invoked by a `call` message.
- **Styles are data.** Write CSS as JS objects through `bw.css()` / `bw.injectCSS()`
  (`docs/site.js`, the style block in `docs/thermal.js`). No hand-written stylesheets.
- **Dark is the default theme** (`bw_theme_alt` on `<html>`, light is the toggle). Theme seeds live in
  `docs/site.js` and are mirrored in `web/index.html`.
- **Keep in step:** palettes and interpolation (`src/thermal.cpp` ↔ `docs/thermal.js` ↔ `tools/firebrat.py`); BLE UUIDs
  (`src/ble.cpp` ↔ `docs/setup.js`, `docs/camera.js`); element ids `fb-*` (`src/net.cpp` ↔ `docs/thermal.js`); interpolation
  names (`src/settings.cpp` ↔ `docs/thermal.js`); `llms.txt` ↔ `docs/llms.txt` (identical); `docs/img/logo.svg` ↔ `include/logo_lcd.h` (the LCD boot logo; regenerate with `python3 tools/make_lcd_logo.py`, needs Chrome; a test checks the SVG's hash); the header/footer markup shared by
  the seven `docs/*.html` pages (a test in `tests/js/site.test.mjs` checks the tabs and footer links); the Flash page's image and the
  `VERSION` (`make site-images` after a release, or the test fails).
- **Relaxed JSON from firmware:** messages use the `r{'...'}` form. Escape any user-supplied string with
  `bw::escape()` before it goes into a message.
- **Three transports, one message set:** anything sent over SSE must also work over USB and Bluetooth (`netFeed`/`UiFeed`;
  Bluetooth uses `compact` 8-bit frames). Never print to Serial in a way that breaks a `UI:` line while `stream on` is active.
- **Sliders are patched, not re-mounted** (`tuneRev`/`tuneMessage`), so a drag is never interrupted; slider values are saved
  with `settingsSaveSoon()` (debounced flash writes).
- **Page counter:** the seven `docs/*.html` pages load GoatCounter (`count.v5.js` with its `sha384` integrity hash);
  `web/index.html` (the camera's own UI) never loads it. PRIVACY.md describes what it collects.
- **Website SEO:** every page has a unique title, description, canonical URL, Open Graph/Twitter tags and
  JSON-LD in its `<head>`; page text is written in the HTML, not added by script.
- **Dependencies are pinned.** Check publisher, source repo and release history before adding or bumping one.
  Prefer vendoring a released artifact with its licence. A new dependency goes in `tools/deps_snapshot.py`,
  `tools/notices.py` and `THIRD_PARTY_NOTICES.md`.
- **Wording:** describe the UI as "built with bitwrench.js". Do not call the project a test-bed or dogfood.
- **Project files:** SECURITY.md (threat model: no auth or TLS on the local web app and Bluetooth view; WiFi
  changes gated by the setup window) and PRIVACY.md (no telemetry, nothing leaves the network) must stay true.
  If a change affects either, update the file in the same change.
- **Git:** do not commit, push or tag unless the maintainer asks. No AI attribution trailers in commits;
  AI help is credited in `CHANGELOG.md` (Contributors). Never commit `.claude/` or `notes/`.

## Tasks and cores

| Task | Core | Job |
|------|------|-----|
| `mlx` (prio 3) | 1 | Read the sensor, run the imaging pipeline |
| `lcd` (prio 2) | 1 | Render and push the LCD |
| `usbui` (prio 1) | 1 | USB live stream (`stream on`) |
| Arduino `loop()` | 1 | Consoles (xelp), WiFi/BLE bookkeeping, buttons, debounced saves |
| `web` (prio 2) | 0 | SSE stream to browsers |
| `bletx` (prio 1) | 0 | Bluetooth UI stream and console output |

Each stream has its own task, so a slow Bluetooth link cannot make USB or WiFi skip frames (that was a real
bug: a stale Bluetooth viewer halved the USB rate when both were pumped from `loop()`). Settings are changed
from `loop()` and the HTTP handler only.

## Gotchas

- Auto range (`autoRange()` in `src/imaging.cpp`) is half contrast, half absolute: the scene's range is averaged
  with a fixed 15–42 °C scale (constants in `imaging.h`), then stretched to keep the whole scene in view. Cold
  should look dark and hot bright in every palette; change it there, with its tests. Its input ignores a few
  outlier pixels (`robustSpan()`), and its output moves with a dead band and a time constant (`followRange()`),
  so the colours never jump with sensor noise.
- The MLX90640 refresh setting is the sub-page rate; full frames are half of it (`rateHz(idx) / 2`).
- 8 and 16 fps need 1 MHz I2C (`setClockFor`); keep sensor wires short. 16 fps (32 Hz refresh) is the ceiling:
  64 Hz was tried and half-frames cannot be read in time (about 20% read errors).
- `status` prints frame timing, read errors and LCD render/push times; use it to check performance changes.
- Denoise tuning (`tuningFor` in `src/thermal.cpp`) is per frame rate; re-measure if you change rates.
- The vendored Melexis driver has one local change: `MLX90640_GetFrameData` yields 1 ms between data-ready polls.
- The LCD upscaler's row buffer lives in PSRAM; headless generic builds have no PSRAM and no LCD code.
- **Release images:** build them with `make release-images`, never by hand. A merged image flashed at `0x0`
  overwrites NVS (`0x9000`, saved WiFi and settings), because `merge_bin` pads gaps with `0xFF`. Only the `-full`
  image (new boards) is merged; upgrades use `-upgrade.bin` (the app) at `0x10000`.
  Then `make site-images`, so the website's Flash page offers the same `-full.bin` (same SHA-256). The Flash page
  writes that merged image in parts and skips NVS, so it is safe for upgrades there; never change `parts()` in
  `docs/flash.js` to write it whole unless the user chose a clean install.
- BLE notifications can be cut to the MTU, so the setup page re-reads the status characteristic on every notify.
