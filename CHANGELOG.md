# Changelog

All notable changes to Firebrat are listed here. Versions match git tags and
[GitHub releases](https://github.com/deftio/firebrat/releases); the firmware reports its version in `status`
and in the web UI.

## v0.1.8 (2027-01-01)

### Added
- **Flash page** ([flash.html](https://deftio.github.io/firebrat/flash.html)): install or update Firebrat from Chrome or
  Edge over USB, with nothing to install. Plug the camera in, pick the T-Display-S3 (the site's copy of the release's
  `-full.bin`, checked against its SHA-256) or a file of your own, and click *Connect and flash*. Saved WiFi and
  settings are kept by default: the page writes the bootloader, partition table and app, as `pio run -t upload` does,
  and skips NVS; a clean install erases the whole flash after asking. It uses Espressif's esptool-js 0.7.1 and pako
  2.1.0, vendored as published on npm. `tools/site_images.py` (`make site-images`) publishes the image; tests check
  the manifest, the vendored files and that an update never writes NVS. Adapted from Pixelbrat's Flash page.
- **°C / °F**: a *Units* switch in the web UI's controls (WiFi, USB and Bluetooth views alike), and `units c|f` at the
  console (USB or Bluetooth). It changes every temperature people read: max / center / min, the colour scale, noise
  figures, the motion slider, hover read-outs, snapshot and video captions, and the LCD. It is saved with the other
  settings. Data stays in
  °C (CSV, data recordings, `/api/frame`, `frame`, `snap`, `range`), and the painter's frames carry `'unit'`
  (`tools/firebrat.py record` reads frames with or without it). Hardware tests check that it survives a reboot and
  can be set from the Bluetooth console.

### Contributors
- M. A. Chatterjee (@deftio): the idea, from Pixelbrat's Flash page; the °F request.
- Claude (Anthropic), working in Claude Code: the Flash page port, the units switch, their tests and these notes.

## v0.1.7 (2026-12-13)

v0.1.6 was never released; its changes are here.

### Changed
- **xelp 0.4.5** (was 0.3.5). The console is rewritten for its new C++ API and its terminal contract
  ([docs/terminal.md](https://github.com/deftio/xelp/blob/v0.4.5/docs/terminal.md)):
  - each console is an `XelpArduino` bound to a `Stream` (USB serial itself, or the Bluetooth queue), and is itself
    an Arduino `Print`, so commands print straight to the console that ran them. The `CliPrint` adapter, the
    per-console output callbacks and every `raw()` call are gone (xelp#24);
  - the command table is one `XELP_CMD_TABLE` of `XELP_CMD(handler, name, help)` entries, in flash, with no size cap
    (xelp#23, #34). A handler with the wrong signature fails the build with a message listing the accepted forms;
  - `help` is built into xelp (xelp#22). Its descriptions are now aligned with spaces instead of a tab;
  - every line ends in CR LF, including xelp's own (help, Enter), which used to end in a bare LF (xelp#28; the
    default on Arduino since 0.4.5, xelp#36);
  - Ctrl+U clears the line, and masked input stays out of the display and history (xelp#29; Firebrat masks nothing);
  - the build has no xelp warnings (xelp#21);
  - each console's prompt is set with `setPrompt()` in the default build (xelp#32), so `include/xelp_ovr.h` is gone:
    the 256-byte command buffer is one build flag, `-DXELP_CMDBUFSZ=256`.

  A line longer than 256 characters is now dropped instead of run truncated.
- **Licence.** LICENSE names Firebrat as the BSD-2-Clause work. New `THIRD_PARTY_NOTICES.md` lists every bundled
  component and its licence, and each release attaches `firebrat-v<version>-LICENSES.txt` with the full texts
  (`tools/notices.py`), so passing on a firmware image carries the BSD, MIT, Apache-2.0 and LGPL notices with it.
  A test fails if a dependency has no licence entry.
- **Pixelbrat:** the README and the website's home page link to Firebrat's sibling project, firmware for ESP32-S3
  camera boards.

### Fixed
- **Bluetooth console: a fresh console for each connection.** The next client used to inherit the previous one's
  half-typed line and command history, and a quick reconnect could deliver the previous client's output to the new
  one. Each connection is now a session: input and output queues are cleared on connect and disconnect, output is
  tagged with its session, and the console starts a new session with xelp's `restart()` (TIO-06 and TIO-15).
- **Adafruit BusIO was missing** from the dependency graph and the README's licence list. The MLX90640 driver needs it
  (MIT, pinned to 1.17.0 by the vendored manifest).

### Contributors
- M. A. Chatterjee (@deftio): xelp 0.4.1 to 0.4.5 (the library changes Firebrat now uses) and the licence request.
- Claude (Anthropic), working in Claude Code: the console port, the Bluetooth console sessions, the licence notices
  and their tests, xelp issues #28, #29, #32, #34 and #36, and these notes.

## v0.1.5 (2026-11-30)

Everything below in v0.1.4, released together (v0.1.4 was never tagged), plus:

### Changed
- **CI is minimal:** one job runs the host tests (`make test`) on pushes to `main` and on pull requests; the
  dependency snapshot still runs on `main`. The three firmware builds moved out of CI: run `make build` locally.
- Docs brought up to date: auto range, project layout (`case/`, `VERSION`, new tools), CI.

## v0.1.4 (2026-11-30, not released separately)

### Added
- **Boot logo.** The T-Display-S3's screen shows the Firebrat logo while it starts. `tools/make_lcd_logo.py` renders
  `docs/img/logo.svg` (with headless Chrome) into `include/logo_lcd.h`; a test fails if the logo changes without it.
- **Printable case** (`case/`, OpenSCAD, parametric) for the T-Display-S3, the MLX90640 breakout and a small LiPo.
  It's a draft and hasn't been printed yet.
- **Dependency graph.** GitHub now lists Firebrat's libraries (bitwrench, xelp, quikdown and the rest). CI submits
  them on every push to `main` (`tools/deps_snapshot.py`), because GitHub can't read `platformio.ini` or vendored files.

### Fixed
- **Auto range: cold looks cold, hot looks hot.** Pointing at something cold made the screen bright. Auto range
  stretched the scene's own min to max across the whole palette, so whatever was in view filled the middle of it,
  and the middle is white in arctic and red in iron. Auto range is now half contrast, half absolute (`autoRange()`
  in `src/imaging.cpp`):
  - The scene's own range is averaged with a fixed 15–42 °C scale, so colour follows real temperature. Cool and
    cold things are at the dark end, skin and hot things at the bright end, and a room-temperature wall
    sits in the lower third.
  - The window then stretches just enough to keep every pixel in view, so a freezer or a soldering iron still
    shows detail.
  - A flat scene is widened to 8° first, so sensor noise isn't stretched across the palette.

  Contrast within a scene is roughly halved compared with before. `range <lo> <hi>` still gives a fixed range
  with full contrast. This applies to the LCD and every viewer, because they all use the range the camera sends.
- **Auto range no longer jumps or snaps.** The colour range chased every frame (30% a frame, faster at
  higher frame rates) and used the scene's exact min and max. A single noisy pixel (measured: one pixel 2–4 °C
  off for one frame, about once a second) could move the whole colour scale, and the colours could snap. Now:
  - the four coldest and four hottest pixels are ignored (`robustSpan()`);
  - the range moves only when the target is more than 0.5 °C away, then glides there with a 0.6 s time
    constant, the same at any frame rate (`followRange()`).

  On a still scene the range used to move on almost every frame (337 changes in 20 s); now it doesn't move.
- **Boot screen shows the version.**
- **USB: console output right after `stream off` could be cut in half.** `stream off` cleared a flag while the
  stream task was still printing a batch of `UI:` lines, so the next console output (for example a `snap`)
  could have UI lines in the middle of it. This was the intermittent hardware-test failure noted in v0.1.2. The
  stream task now prints each batch under a lock, and `stream off` waits for the batch to finish. A hardware
  test reproduces the race (it failed 1 in 8 tries before the fix).

### Changed
- **The version is set in one place: `VERSION`.** Before, it was written by hand in 20 places across 12 files.
  The firmware's `FB_VERSION` is generated from it at build time (`include/version.h`, by `tools/version.py`),
  and the Makefile reads it. `make version` writes it into the README, the website pages, `llms.txt` and the bug
  template. These have to stay static text, for search engines and GitHub. A test fails if any copy is stale.

### Contributors
- M. A. Chatterjee (@deftio): the case idea and parts list; the boot logo, version and auto-range reports; the
  cold-dark/hot-bright behaviour; one version source for the whole repository.
- Claude (Anthropic), working in Claude Code: the case design, the logo renderer, the auto-range fix and tests,
  the auto-range hysteresis and outlier handling, the USB stream race fix and its hardware test, the single version source, and the dependency snapshot.

## v0.1.3 (2026-11-28)

No firmware or website changes since v0.1.2; this release only bumps the version.

- **Which image to flash.** Each release has two firmware images:
  - `-upgrade.bin` goes at `0x10000` and keeps the camera's saved WiFi and settings.
  - `-full.bin` goes at `0x0` and is for new boards only.

  Don't upgrade a camera with the v0.1.0 or v0.1.1 images. They are full images, and they erase its saved WiFi and
  settings (see v0.1.2, Fixed).

### Contributors

- M. A. Chatterjee ([@deftio](https://github.com/deftio)): release.
- Claude (Anthropic), working in Claude Code: the version bump and these notes.

## v0.1.2 (2026-11-28)

### Fixed

- **"Forget saved WiFi" on the setup page did nothing** when the camera's Bluetooth setup window was closed: the camera
  dropped the write without a word, and the page showed nothing. The camera's Bluetooth status now says whether the
  window is open (`setup`) and reports a refused write (`refused`). The setup page checks the window before Save, Scan
  and Forget and explains how to open it (long-press KEY, or `ble on` at the USB console), asks before forgetting, and
  reports each result. The window rules themselves are unchanged. A hardware test covers the refused write.
- **The console said `ble: advertising` while a phone or computer was connected,** when the camera is not discoverable.
  It now says `ble: connected`. (A setup page left connected is why the camera can seem to vanish for other devices.)
- The website's top bar hid tabs in a sideways scroll on phones. Below 760 px the tabs now get their own row.
- **The v0.1.0 and v0.1.1 release images erase saved WiFi and settings.** They are merged images flashed at
  offset 0, and `esptool merge_bin` fills the gaps between partitions with `0xFF`, which overwrites NVS at `0x9000`.
  They are fine for a new board, but upgrading with them wipes the camera's WiFi credentials and settings. From
  v0.1.2 each release has two images: **`-upgrade.bin`** (the app only, flashed at `0x10000`; keeps WiFi and
  settings, verified on a camera) and **`-full.bin`** (for a new board). `make release-images` builds both, with
  SHA-256 sums.

### Changed

- README: the logo sits on the same line as the "Firebrat" title (it links to the website), which saves vertical space.
- README: "How it works" said "two transports" above a table of three.

### Added

- **How it works** page (`docs/how-it-works.html`), linked from every page: every way in (screen and buttons, WiFi
  web app and API, USB console, USB live view, host CLI, Bluetooth setup, live view and console), what happens at
  power-up, tasks and cores, first-time setup and the setup window, what each transport carries and how the UI and
  consoles are served over it, the protocol, settings and security, plus a connections diagram.
- Tests: every page has the same top navigation and footer links. The snapshot hardware test reports what came
  back if it fails.
- Tests: every UI the camera mounts (from the real device capture) is checked with `bitwrench-verify` in wire mode,
  with warnings treated as failures. A firmware change that produces a malformed TACO, a string event handler or a
  bad `style` now fails `make test`. `bitwrench-verify` is vendored for tests from the bitwrench 2.1.16 npm package
  (`tests/js/vendor/`, with its licence).
- AGENTS.md: read bitwrench's `llms.txt`, `agents.md` and `theming.md` (pinned to the vendored 2.1.16) before
  changing UI code.

### Contributors

- M. A. Chatterjee ([@deftio](https://github.com/deftio)): review and release.
- Claude (Anthropic), working in Claude Code: the Forget fix and Bluetooth status changes, the How it works page and
  diagram, the README header, the verify and navigation tests, the AGENTS.md guidance, and the bitwrench issues this
  work turned up (deftio/bitwrench#144 to #150).

## v0.1.1 (2026-11-27)

### Changed

- Docs page: heading ids now come from quikdown's own `heading_ids` option instead of a slug function on the
  page. The ids match GitHub's for every README heading, so links such as `#quick-start` work the same on
  GitHub and on the site. The page still leaves out the README's leading logo, because it has its own header.

### Added

- Website page views are counted with GoatCounter (no cookies). The script is pinned to `count.v5.js` with a
  Subresource Integrity hash, so a changed file is refused rather than run. The camera and its own web app
  have no counter. PRIVACY.md and SECURITY.md describe what it collects and why it is pinned.

### Contributors

- M. A. Chatterjee ([@deftio](https://github.com/deftio)): review and release.
- Claude (Anthropic), working in Claude Code: the Docs page change, the pinned GoatCounter setup and its privacy and
  security notes, the version bump, and the upstream issues this work turned up in bitwrench, xelp and quikdown.

## v0.1.0 (2026-11-27)

First release: a thermal camera built from a LilyGO T-Display-S3 and an MLX90640, viewable on its own screen,
in a browser over WiFi, or from the website over USB or Bluetooth, with no app to install. The code, tests and
docs were written with Claude Code; the design decisions, hardware testing, review and release are the
maintainer's.

### Camera

- Live MLX90640 view on the T-Display-S3 LCD: 7x upscale, five palettes (iron, rainbow, gray, hot, arctic),
  auto or held range, max / center / min readouts.
- Up to 16 full frames per second (the default). The screen and browsers update only on complete frames, never
  on half-frames. Measured on the board: 15.7 fps with 0 read errors; 8 and 16 fps run I2C at 1 MHz.
- Interpolation: nearest, bilinear and bicubic (Catmull-Rom, the default), the same on the LCD and in the
  browser.
- Denoise, on by default:
  - removes the MLX90640's chess-pattern offset
  - motion-adaptive temporal filter, tuned per frame rate
  - spatial median: off, cross (the default) or 3x3
  At 16 fps on a still scene, the defaults bring speckle from 0.87 to 0.16 °C.
- Auto-detects which connector the sensor is on (18/17, 43/44, or 8/9 on generic boards). Recovers the I2C bus
  and retries at boot, so the sensor is found after a reset in the middle of a transfer.
- Three builds: `t-display-s3` (screen), `t-display-s3-headless`, and `esp32s3-headless` (any ESP32-S3).
- `status` reports frame timing, read errors, LCD render and push times, and live noise figures.

### Web UI

- Served from flash and driven entirely from the camera over bitwrench.js's bwserve protocol (SSE). The page
  is a thin bootstrap; the camera composes the UI and pushes updates as JSON.
- Controls, synced with the LCD and buttons:
  - palette, interpolation, frame rate, range and flip
  - an Image quality card: temporal denoise (auto, or manual Blend and Motion sliders), chess fix and median,
    with live Change/frame and Speckle readouts
- Hover temperatures.
- Snapshots and recordings:
  - Snapshot: a PNG with the scale and readouts
  - CSV of one frame
  - Record video: WebM or MP4
  - Record data: raw frames as `firebrat-frames` JSON
- Dark by default (it's a heat camera); light is one click.

### Connections

- WiFi with mDNS (`firebrat.local`).
- USB: `stream on` sends the web UI over the serial port, and `docs/camera.html` shows it with Web Serial, so
  no WiFi is needed. 15.8 fps with no skipped frames.
- Bluetooth live view: the camera streams its UI over BLE notifications (compact 8-bit frames, up to about
  15 fps, ~17 KB/s). The camera is always discoverable.
- Bluetooth WiFi setup from `docs/setup.html` (Web Bluetooth on GitHub Pages). Credential writes are accepted
  only during a setup window.
- Each stream runs in its own task (USB on core 1, Bluetooth and WiFi on core 0), so a slow viewer on one
  link can't make another skip frames. With USB and Bluetooth at once: 15.2 and 15.1 fps.

### Console and host tools

- Console on [xelp](https://github.com/deftio/xelp) 0.3.5: one command table, two instances, USB serial and
  Bluetooth (Nordic UART Service; works with any BLE terminal app). Line editing, history, generated help,
  quoted arguments. Over Bluetooth, commands that could lock the owner out need the setup window.
- Commands for WiFi, name, palette, interpolation, denoise, rate, range, flip, I2C pins and diagnostics;
  `snap` prints a frame as `SNAP:{json}`.
- `tools/firebrat.py` (host CLI): `snap`, `record`, `render`, `cmd`, `ports`. Writes PNG, CSV and JSON on
  the computer with the camera's own palettes and interpolation; records at 15.9 fps over USB with no dropped
  frames.
- `tools/mock_device.js` replays captured device messages, so the web UI can be worked on without hardware.

### Website (GitHub Pages)

- `docs/`, no build step: hand-written HTML with the text in the markup, styled by bitwrench.js
  (CSS as JS data). Thin top bar and compact layout like the other deftio project sites; dark by default.
- Pages: home (with a live demo that replays real frames, plus interpolation and palette comparisons),
  camera (USB or Bluetooth), WiFi setup, docs, and a 404 page.
- The Docs page renders `README.md` with quikdown.js 1.3.3, so the README is the single source of truth.
- SEO on every page: description, canonical URL, Open Graph, Twitter and JSON-LD. Also a sitemap, web
  manifest, `llms.txt` and `.nojekyll`.
- Firebrat logo: a small cartoon firebrat in the heat palette. Its legs, antennae and tail are orange with a
  dark edge rather than a white outline, so it stays crisp as a 16 px favicon on light or dark backgrounds.

### Tests and project

- Native C++ unit tests (Unity) for the pure imaging core `src/imaging.cpp`.
- node:test suites (no npm packages) for:
  - the frame painter
  - the protocol, against a real device capture
  - the website's pages
  - cross-file consistency: palettes, names, Bluetooth UUIDs, element ids and the version
- Python tests for `tools/firebrat.py`, and a hardware smoke test (`make test-hw`) for a camera on USB.
- CI on GitHub Actions (pinned by SHA) runs the host tests and all three builds; Dependabot updates the Actions.
- SECURITY.md (threat model), PRIVACY.md, CONTRIBUTING.md, CODE_OF_CONDUCT.md, issue and PR templates,
  AGENTS.md and `llms.txt`.

### Dependencies

- Vendored: bitwrench 2.1.16 (embedded headers and browser bundle), quikdown 1.3.3, and Adafruit MLX90640
  1.1.1 with its manifest trimmed to depend on Adafruit BusIO only.
- Fetched by PlatformIO, pinned: LovyanGFX 1.2.7, ESPAsyncWebServer 3.7.7 and AsyncTCP 3.4.0 (both
  LGPL-3.0), xelp 0.3.5.

### Contributors

- M. A. Chatterjee ([@deftio](https://github.com/deftio)): design, hardware, testing, review and release.
- Claude (Anthropic), working in Claude Code: wrote most of the firmware, the web UI, the website, the tools,
  the tests and the docs, under the maintainer's direction.
