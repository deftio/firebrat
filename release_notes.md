# Release notes

## 0.1.0 (unreleased)

First version.

- Live MLX90640 view on the T-Display-S3 LCD (7x upscale, 5 palettes, auto or held range,
  max / center / min readouts), at up to 16 full frames/s (default 16; screen and browsers update only on
  complete frames). Measured on the board: 15.7 fps, 0 read errors; USB stream 15.8 fps, no skipped frames.
- Interpolation modes nearest, bilinear and bicubic (Catmull-Rom, default), on the LCD and in the browser.
- Denoise (on by default): removes the MLX90640 chess-pattern offset and applies a motion-adaptive temporal
  filter, tuned per frame rate. Measured at 16 fps: speckle 0.87 -> 0.42 C, frame-to-frame 0.87 -> 0.27 C.
- `status` reports frame timing, read errors and LCD render/push times.
- Image quality card in the web UI: temporal denoise (auto-tuned per frame rate, or manual Blend and Motion sliders),
  chess-pattern fix, spatial median (off / cross / 3x3, default cross), live Change/frame and Speckle readouts.
  At 16 fps on a still scene: speckle 0.87 -> 0.16 C with the defaults.
- Bluetooth live view: the camera streams its UI over BLE notifications (compact 8-bit frames, up to about 15 fps,
  ~17 KB/s); docs/camera.html connects over USB or Bluetooth. The camera is always discoverable; WiFi
  credential writes stay limited to the setup window.
- Console rebuilt on xelp 0.3.5 (github.com/deftio/xelp): one command table, two instances, USB serial and
  Bluetooth (Nordic UART Service, works with any BLE terminal app). Line editing, history, generated help, quoted
  arguments. Over Bluetooth, commands that could lock the owner out need the setup window.
- Docs page (docs/docs.html) renders README.md with quikdown.js 1.3.3 (vendored), so the README is the single
  source of truth for the documentation.
- Test suite: native C++ unit tests (Unity) for the new pure imaging core `src/imaging.cpp`; node:test suites
  for the painter, the protocol (real device capture), the website and cross-file consistency; Python tests
  for `tools/firebrat.py`; a hardware smoke test (`make test-hw`). CI runs host tests and all three builds.
- Streams run in their own tasks (USB on core 1, Bluetooth on core 0): a Bluetooth viewer no longer makes the
  USB stream skip frames. Measured with both at once: USB 15.2 fps (0 skipped), Bluetooth 15.1 fps.
- Project files: SECURITY.md, PRIVACY.md, CONTRIBUTING.md, CODE_OF_CONDUCT.md, issue and PR templates,
  Dependabot for GitHub Actions.
- Snapshots and recordings: web app Snapshot (composed PNG with scale and readouts), CSV, Record video
  (WebM/MP4 via MediaRecorder) and Record data (raw frames, `firebrat-frames` JSON). Console `snap` prints
  a SNAP:{json} line. Host CLI `tools/firebrat.py` (snap, record, render, cmd): PNG/CSV/JSON on the computer,
  recording at 15.9 fps over USB with no dropped frames.
- Website restyled to match the other deftio project sites (thin top bar, compact hero, install strip, cards),
  dark by default; .nojekyll so GitHub Pages serves the files as they are.
- I2C bus recovery and retries at boot, so the sensor is found after a reset in the middle of a transfer.
- Firebrat brand: logo, dark theme by default (light is one click), on the device UI and the website.
- Three builds: `t-display-s3` (screen), `t-display-s3-headless`, and `esp32s3-headless` (any ESP32-S3).
- USB camera: `stream on` sends the web UI over the serial port; `docs/camera.html` shows it with
  Web Serial, so no WiFi is needed.
- GitHub Pages site in `docs/`, no build step: hand-written HTML with the text in the markup, bitwrench.js for
  theme, styles (`bw.css` data) and the live parts; a
  live demo replaying real frames, interpolation and palette comparisons, SEO metadata (description,
  canonical, Open Graph, Twitter, JSON-LD), sitemap, web manifest, 404 page and llms.txt.
- AGENTS.md for coding agents; llms.txt summary.
- Web UI served from flash and driven entirely from the device over bitwrench's bwserve protocol (SSE).
  Includes PNG and CSV snapshot, hover temperatures, and palette, rate and flip controls synced with the LCD.
- USB serial console for WiFi, palette, rate, range, I2C pins and diagnostics (`help`).
- BLE WiFi provisioning, used by `docs/setup.html` (Web Bluetooth, GitHub Pages), open only during a setup window.
- Auto-detects which connector the sensor is on (18/17, 43/44, or 8/9 on generic boards).
- `tools/mock_device.js` replays captured device messages to work on the web UI without hardware.
- Vendored: bitwrench 2.1.16 embedded headers and browser bundle; Adafruit MLX90640 1.1.1, with its
  manifest trimmed to depend on Adafruit BusIO only.

Contributors: written with Claude (Anthropic) as a coding assistant: firmware, web UI, GitHub Pages site and docs.
