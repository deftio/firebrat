# HeatWrench

A pocket thermal camera: an **MLX90640** (32×24 IR array) on a **LilyGO T-Display-S3**.

- Live false-colour view on the 320×170 LCD, with max / center / min temperatures.
- A web UI served from the ESP32's flash and driven entirely from the device with
  [bitwrench](https://github.com/deftio/bitwrench)'s server-driven protocol (bwserve over SSE).
- WiFi setup from the USB serial console **or** from a Web Bluetooth page hosted on GitHub Pages.

It is also a dogfood project for bitwrench's embedded side; findings go in [DOGFOOD.md](DOGFOOD.md).

## Hardware

| Part | Notes |
|------|-------|
| LilyGO T-Display-S3 (ESP32-S3R8, 16 MB flash, 8 MB PSRAM) | ST7789 170×320 LCD on an 8-bit parallel bus |
| MLX90640 breakout (Adafruit, Pimoroni, SparkFun...) | 3.3 V, I2C address 0x33 |

Plug the sensor into either 4-pin JST connector on the board (3V3, GND, and two GPIOs).
At boot the firmware probes 18/17, 17/18, 43/44 and 44/43 for the MLX90640 at 0x33 and uses whichever answers.
Type `status` at the console to see which pins it found.
To fix the pins yourself, type `i2c <sda> <scl>`.

Buttons:

| Button | Short press | Long press (1.5 s) |
|--------|-------------|--------------------|
| BOOT (GPIO 0) | next palette | |
| KEY (GPIO 14) | auto range / hold current range | open the BLE setup window for 5 min |

## Build and flash

[PlatformIO](https://platformio.org/) CLI or the VS Code extension:

```sh
pio run -t upload        # build and flash
pio device monitor       # console at 115200
```

`tools/embed_web.py` runs before every build and gzips `web/` into `include/web_assets.h`,
so there is no filesystem image to upload.

## Getting it onto WiFi

### Option 1: USB console

Open any serial terminal at 115200 (`pio device monitor`, `screen`, or the Arduino IDE) and type:

```
wifi "My Network" "my password"
status
```

The console:

```
status                      WiFi, web, BLE and sensor state
wifi <ssid> [password]      save WiFi and connect (quote names with spaces)
wifi scan | wifi forget
name <hostname>             mDNS name (default heatwrench -> http://heatwrench.local/)
palette [iron|rainbow|gray|hot|arctic]
rate [1|2|4|8]              full frames per second
range auto | range <lo> <hi>
flip h | flip v
frame                       dump the current frame as CSV
ui                          print the bwserve messages the web UI receives
i2c scan | i2c <sda> <scl>
ble on | ble off
reboot
```

### Option 2: Bluetooth, from the GitHub Pages site

Open **`https://<user>.github.io/<repo>/setup.html`** (`docs/setup.html` in this repo) in Chrome or Edge,
on desktop or Android. On iOS, use the Bluefy browser, because Safari has no Web Bluetooth.
Click *Connect over Bluetooth*, pick `HeatWrench-XXXX`, scan, choose a network, and enter the password.
The page then shows the camera's address as a link.

The BLE service advertises only during a **setup window**:
- while no WiFi is saved, or WiFi is not connected
- for the first 5 minutes after boot
- for 5 minutes after a long press on KEY, or `ble on` at the console

Outside the window, nobody nearby can rewrite the WiFi settings. The password characteristic is write-only.

To publish the pages, enable GitHub Pages on the repo: *Settings → Pages → Deploy from branch → `main` / `docs`*.

## Web UI

Browse to the IP shown on the LCD, or to `http://heatwrench.local/`.

```
GET  /               -> /index.html: a bootstrap, about 15 lines
GET  /bitwrench.js   -> bitwrench 2.1.16, gzipped, from flash
GET  /thermal.js     -> the page-side canvas painter
GET  /bw/events      SSE: the device mounts the whole UI, then streams frames
POST /bw/events      bw_act_* button presses posted back by bw.actions
GET  /api/frame      current frame as JSON (degrees C)
GET  /api/status     device status as JSON
```

The device composes all of the UI in C++ (`bw::nest`, `bw::array`, `bwserve::mount`) and keeps it
current with `patch` messages. Each frame is one `batch`: a `call` to the page's registered
`thermal` remote, carrying the frame as base64 int16 centi-degrees, plus patches for the readouts.
Code never crosses the wire, so `thermal.js` only knows how to paint pixels.

## Layout

```
src/            firmware (main, thermal, display, net, ble, cli, settings)
web/            files served from flash (embedded at build time)
docs/           GitHub Pages: landing page and the BLE setup page
lib/bitwrench/  bitwrench 2.1.16 embedded headers (vendored, BSD-2-Clause)
lib/Adafruit_MLX90640/  Adafruit MLX90640 1.1.1 (vendored, see its library.json)
tools/          build helpers
```

## Licence

BSD-2-Clause, see [LICENSE](LICENSE). Vendored code keeps its own licence.
