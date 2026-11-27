# Release notes

## 0.1.0 (unreleased)

First version.

- Live MLX90640 view on the T-Display-S3 LCD (bilinear 7x upscale, 5 palettes, auto or held range,
  max / center / min readouts), at 1 to 8 frames/s.
- Web UI served from flash and driven entirely from the device over bitwrench's bwserve protocol (SSE).
  Includes PNG and CSV snapshot, hover temperatures, and palette, rate and flip controls synced with the LCD.
- USB serial console for WiFi, palette, rate, range, I2C pins and diagnostics (`help`).
- BLE WiFi provisioning, used by `docs/setup.html` (Web Bluetooth, GitHub Pages), open only during a setup window.
- Auto-detects which connector the sensor is on (18/17 or 43/44).
- `tools/mock_device.js` replays captured device messages to work on the web UI without hardware.
- Vendored: bitwrench 2.1.16 embedded headers and browser bundle; Adafruit MLX90640 1.1.1, with its
  manifest trimmed to depend on Adafruit BusIO only.

Contributors: written with Claude (Anthropic) as a coding assistant: firmware, web UI, setup page and docs.
