# AGENTS.md

Guidance for AI coding agents (and humans) working on Firebrat. Read README.md first for what the
product does; this file covers how the code fits together and the rules for changing it.

## What this is

ESP32-S3 firmware (Arduino, PlatformIO) for an MLX90640 thermal camera, plus:
- a web UI served from flash and driven from the device with bitwrench.js (bwserve protocol)
- a GitHub Pages site in `docs/`: plain HTML + bitwrench.js, no build step

## Build, run, check

```sh
pio run -e t-display-s3                  # also: t-display-s3-headless, esp32s3-headless
pio run -e t-display-s3 -t upload        # flash (add --upload-port /dev/cu.usbmodemXXXX if needed)
pio device monitor                       # console at 115200; `help`, `status`, `frame`, `ui`
node tools/mock_device.js capture.txt    # web UI without hardware (capture = `ui` output lines)
node tools/render_images.js              # regenerate docs/img/*.png (needs Playwright installed)
```

Before finishing a change: all three PlatformIO envs build, and the pages in `docs/` load without console errors
(serve them with `python3 -m http.server` from `docs/`). The website has no build step.

## Map

| Path | Role |
|------|------|
| `src/config.h` | Pins, build variants (`FB_DISPLAY`, `FB_GENERIC_S3`), name/version |
| `src/thermal.*` | MLX90640 task (core 1), denoise, shared frame + colour range, palettes, I2C probe + bus recovery |
| `src/display.*` | LCD (LovyanGFX), 4-tap separable upscaler; stubs when `FB_DISPLAY=0` |
| `src/net.*` | WiFi, mDNS, HTTP, SSE, **UI composition** (`pageTaco`, `controlsTaco`), frame/status messages, `UiFeed` |
| `src/ble.cpp` | BLE: WiFi provisioning (setup window) and the live UI stream (UUIDs shared with `docs/setup.js`, `docs/camera.js`); the Bluetooth console (Nordic UART) |
| `src/cli.*` | Console on [xelp](https://github.com/deftio/xelp): one command table, two instances (USB serial and Bluetooth NUS); `stream on`, `act <json>` |
| `src/settings.*` | NVS-backed settings |
| `web/` | `index.html`, the camera's bootstrap page. Embedded by `tools/embed_web.py` with `docs/thermal.js` and `docs/img/logo.svg` |
| `docs/docs.html` | Docs page: renders `README.md` (fetched from `main`) with vendored quikdown.js and builds a TOC from its `##` headings |
| `docs/` | The website, no build step: hand-written `*.html`; `site.js` (theme, styles as `bw.css` data, demo); `thermal.js` (the frame painter, shared with the firmware); `camera.js`, `setup.js`; `img/`; `vendor/` (bitwrench) |
| `tools/firebrat.py` | Host CLI: `snap`, `record`, `render`, `cmd` over USB; renders PNGs with the camera's palettes/interpolation (keep in step) |
| `lib/` | Vendored: bitwrench embedded headers, Adafruit MLX90640 (trimmed manifest) |

## Rules

- **Console commands** are registered once in `registerCommands()` (`src/cli.cpp`) and serve both xelp instances. Over
  Bluetooth, anything that can lock the owner out (WiFi, name, pins, setup window, reboot) goes through `locked()`.
  xelp settings live in `include/xelp_ovr.h` (256-byte command buffer); `act {json}` lines bypass argv parsing via the
  default handler.
- **The device owns the UI.** Pages are thin bootstraps. Compose UI in C++ with `bitwrench.h`/`bwserve.h`
  (`bw::nest`, `bw::array`, `bwserve::mount/patch/batch`) and push it as messages. Only code that cannot cross
  the wire lives in the page, exposed with `bw.registerRemote` and invoked by a `call` message.
- **Styles are data.** Write CSS as JS objects through `bw.css()` / `bw.injectCSS()`
  (`docs/site.js`, the style block in `docs/thermal.js`). No hand-written stylesheets.
- **Dark is the default theme** (`bw_theme_alt` on `<html>`, light is the toggle). Theme seeds live in
  `docs/site.js` and are mirrored in `web/index.html`.
- **Keep in step:** palettes and interpolation (`src/thermal.cpp` ↔ `docs/thermal.js` ↔ `tools/firebrat.py`); BLE UUIDs
  (`src/ble.cpp` ↔ `docs/setup.js`, `docs/camera.js`); element ids `fb-*` (`src/net.cpp` ↔ `docs/thermal.js`); interpolation
  names (`src/settings.cpp` ↔ `docs/thermal.js`); `llms.txt` ↔ `docs/llms.txt` (identical); the header/footer markup shared by
  the four `docs/*.html` pages.
- **Relaxed JSON from firmware:** messages use the `r{'...'}` form. Escape any user-supplied string with
  `bw::escape()` before it goes into a message.
- **Three transports, one message set:** anything sent over SSE must also work over USB and Bluetooth (`netFeed`/`UiFeed`;
  Bluetooth uses `compact` 8-bit frames). Never print to Serial in a way that breaks a `UI:` line while `stream on` is active.
- **Sliders are patched, not re-mounted** (`tuneRev`/`tuneMessage`), so a drag is never interrupted; slider values are saved
  with `settingsSaveSoon()` (debounced flash writes).
- **Website SEO:** every page has a unique title, description, canonical URL, Open Graph/Twitter tags and
  JSON-LD in its `<head>`; page text is written in the HTML, not added by script.
- **Dependencies are pinned.** Check publisher, source repo and release history before adding or bumping one.
  Prefer vendoring a released artifact with its licence.
- **Wording:** describe the UI as "built with bitwrench.js". Do not call the project a test-bed or dogfood.
- **Git:** do not commit, push or tag unless the maintainer asks. No AI attribution trailers in commits;
  AI help is credited in `release_notes.md`. Never commit `.claude/` or `notes/`.

## Gotchas

- The MLX90640 refresh setting is the sub-page rate; full frames are half of it (`rateHz(idx) / 2`).
- 8 and 16 fps need 1 MHz I2C (`setClockFor`); keep sensor wires short. 16 fps (32 Hz refresh) is the ceiling:
  64 Hz was tried and half-frames cannot be read in time (about 20% read errors).
- `status` prints frame timing, read errors and LCD render/push times; use it to check performance changes.
- Denoise tuning (`tuningFor` in `src/thermal.cpp`) is per frame rate; re-measure if you change rates.
- The vendored Melexis driver has one local change: `MLX90640_GetFrameData` yields 1 ms between data-ready polls.
- The LCD upscaler's row buffer lives in PSRAM; headless generic builds have no PSRAM and no LCD code.
- BLE notifications can be cut to the MTU, so the setup page re-reads the status characteristic on every notify.
