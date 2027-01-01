// Firebrat console, built on xelp (github.com/deftio/xelp): two independent
// instances share one command table.
//
//   USB     the board's USB serial port, 115200. Also carries the live UI for
//           the GitHub Pages camera page (`stream on`, lines prefixed "UI:").
//   BLE     the Nordic UART Service, for any Bluetooth terminal app. Echo is
//           off (terminal apps show what you send). Commands that change WiFi,
//           the hostname, pins, the setup window or reboot only work while the
//           Bluetooth setup window is open.
//
// `act {json}` lines (button presses from the camera page) are not commands:
// they reach netHandleAction() through xelp's unknown-command hook, raw.
#include "cli.h"
#include <Arduino.h>
#include <WiFi.h>
#include <XelpArduino.h>
#include "config.h"
#include "display.h"
#include "net.h"
#include "settings.h"
#include "thermal.h"

// The Bluetooth console's Stream: the Nordic UART service. ble.cpp queues what the phone writes and
// sends what we write from its own task, so xelp only ever runs here, in loop(). Each Bluetooth
// connection is a session: output carries the session it was written for, and is dropped if that
// client has gone.
class BleStream : public Stream {
 public:
  int available() override {
    if (session != bleCliSession()) return 0;   // a new client: wait for startBleSession()
    if (pos == len) { len = bleCliRead(buf, sizeof buf); pos = 0; }
    return len - pos;
  }
  int read() override { return available() ? (uint8_t)buf[pos++] : -1; }
  int peek() override { return available() ? (uint8_t)buf[pos] : -1; }
  size_t write(uint8_t b) override { bleCliPut((char)b, session); return 1; }
  using Print::write;
  void flush() override {}
  void startSession(uint32_t s) { session = s; pos = len = 0; }
  uint32_t session = 0;

 private:
  char buf[64];
  int pos = 0, len = 0;
};

static BleStream bleStream;
static XelpArduino cliUsb, cliBle;   // each is an Arduino Print, writing to its own stream

static volatile bool streaming = false;     // USB live UI attached (camera page)
static volatile bool streamStart = false;   // send the page first (done by the stream task)
static UiFeed usbFeed;
// Held by the stream task while it prints a batch of UI: lines, and by setStreaming() while it turns
// the stream off, so console output after `stream off` never lands in the middle of a UI: line.
static SemaphoreHandle_t usbLineLock = nullptr;

// Over Bluetooth, anything that could lock the owner out needs the setup window.
static bool locked(XelpArduino& c) {
  if (&c != &cliBle || bleSetupOpen()) return false;
  c.println("locked over Bluetooth: open the setup window first (long-press KEY on the camera)");
  return true;
}

static bool is(const char* a, const char* b) { return strcasecmp(a, b) == 0; }
static void changed() { settingsSave(); netSettingsChanged(); }

// ---------------- commands (argv[0] is the command; `help` is built into xelp) ----------------

static void cmdStatus(XelpArduino& c, int, const char**) { netPrintStatus(c); }

static void cmdWifi(XelpArduino& c, int argc, const char** argv) {
  Print& o = c;
  if (argc < 2) { netPrintStatus(o); return; }
  if (argc == 2 && is(argv[1], "scan")) {
    o.println("Scanning...");
    int n = WiFi.scanNetworks();
    for (int i = 0; i < n; i++)
      o.printf("  %-32s %4d dBm %s\n", WiFi.SSID(i).c_str(), WiFi.RSSI(i),
               WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "open" : "");
    WiFi.scanDelete();
    if (n <= 0) o.println("  (none)");
    return;
  }
  if (locked(c)) return;
  if (argc == 2 && is(argv[1], "forget")) { netForget(); o.println("WiFi credentials erased."); return; }
  netConnect(argv[1], argc >= 3 ? argv[2] : "");
  o.println("Saved. Type `status` to watch it connect.");
}

static void cmdName(XelpArduino& c, int argc, const char** argv) {
  if (argc != 2) { c.printf("name: %s (http://%s.local/)\n", settings.hostname.c_str(), settings.hostname.c_str()); return; }
  if (locked(c)) return;
  settings.hostname = argv[1];
  settingsSaveWifi();
  c.println("Saved. Reboot to apply the new mDNS name.");
}

static void cmdPalette(XelpArduino& c, int argc, const char** argv) {
  if (argc == 2) {
    int i = paletteIndex(argv[1]);
    if (i < 0) { c.println("use iron, rainbow, gray, hot or arctic"); return; }
    settings.palette = i;
    displayInvalidatePalette();
    changed();
  }
  c.printf("palette: %s\n", PALETTES[settings.palette % PALETTE_COUNT].name);
}

static void cmdInterp(XelpArduino& c, int argc, const char** argv) {
  if (argc == 2) {
    int i = interpIndex(argv[1]);
    if (i < 0) { c.println("use nearest, bilinear or bicubic"); return; }
    settings.interp = i;
    changed();
  }
  c.printf("interp: %s\n", INTERP_NAMES[settings.interp % 3]);
}

static void printQuality(XelpArduino& c) {
  DenoiseTuning tu = thermalTuning();
  c.printf("denoise %s (%s: blend %.2f, motion %.1f C)  chess %s  median %s\n",
                settings.denoise ? "on" : "off", settings.dnAuto ? "auto" : "manual", tu.alpha, tu.follow,
                settings.dechess ? "on" : "off", MEDIAN_NAMES[settings.median % 3]);
}

static void toManual() {
  DenoiseTuning tu = thermalTuning();
  settings.dnAlpha = tu.alpha;
  settings.dnFollow = tu.follow;
  settings.dnAuto = false;
}

static void cmdDenoise(XelpArduino& c, int argc, const char** argv) {
  if (argc == 2) {
    if (is(argv[1], "auto")) { settings.dnAuto = true; settings.denoise = true; }
    else if (is(argv[1], "on") || is(argv[1], "off")) settings.denoise = is(argv[1], "on");
    else { c.println("denoise on | off | auto"); return; }
    changed();
  }
  printQuality(c);
}

static void cmdBlend(XelpArduino& c, int argc, const char** argv) {
  if (argc == 2) { toManual(); settings.dnAlpha = constrain((float)atof(argv[1]), 0.05f, 1.0f); changed(); }
  printQuality(c);
}

static void cmdMotion(XelpArduino& c, int argc, const char** argv) {
  if (argc == 2) { toManual(); settings.dnFollow = constrain((float)atof(argv[1]), 0.3f, 10.0f); changed(); }
  printQuality(c);
}

static void cmdChess(XelpArduino& c, int argc, const char** argv) {
  if (argc == 2) { settings.dechess = is(argv[1], "on"); changed(); }
  printQuality(c);
}

static void cmdMedian(XelpArduino& c, int argc, const char** argv) {
  if (argc == 2) {
    int i = medianIndex(argv[1]);
    if (i < 0) { c.println("use off, cross or 3x3"); return; }
    settings.median = i;
    changed();
  }
  printQuality(c);
}

static void cmdRate(XelpArduino& c, int argc, const char** argv) {
  if (argc == 2) {
    int i = rateIdxFromHz((float)atof(argv[1]) * 2);   // the sensor's sub-page rate is twice the frame rate
    if (i < 0) { c.println("use 1, 2, 4, 8 or 16"); return; }
    settings.rateIdx = i;
    thermalApplyRate();
    changed();
  }
  c.printf("rate: %g frames/s\n", rateHz(settings.rateIdx) / 2);
}

static void cmdRange(XelpArduino& c, int argc, const char** argv) {
  if (argc == 2 && is(argv[1], "auto")) settings.rangeAuto = true;
  else if (argc == 3) {
    settings.rangeLo = atof(argv[1]);
    settings.rangeHi = atof(argv[2]);
    settings.rangeAuto = false;
  } else if (argc != 1) { c.println("range auto | range <lo> <hi>"); return; }
  if (argc > 1) changed();
  if (settings.rangeAuto) c.println("range: auto");
  else c.printf("range: %.1f .. %.1f C\n", settings.rangeLo, settings.rangeHi);
}

static void cmdFlip(XelpArduino& c, int argc, const char** argv) {
  if (argc == 2 && is(argv[1], "h")) settings.flipH = !settings.flipH;
  else if (argc == 2 && is(argv[1], "v")) settings.flipV = !settings.flipV;
  if (argc == 2) changed();
  c.printf("flip h=%d v=%d\n", settings.flipH, settings.flipV);
}

static void cmdUnits(XelpArduino& c, int argc, const char** argv) {
  if (argc == 2 && (is(argv[1], "c") || is(argv[1], "f"))) { settings.unitF = is(argv[1], "f"); changed(); }
  else if (argc != 1) { c.println("units c | units f"); return; }
  c.printf("units: %s (shown on the screen and in the live views; data and commands stay in C)\n", settings.unitF ? "F" : "C");
}

static void printGrid(Print& o, const ThermalFrame& f) {
  for (int y = 0; y < MLX_H; y++) {
    for (int x = 0; x < MLX_W; x++) o.printf(x ? ",%.2f" : "%.2f", f.t[y * MLX_W + x]);
    o.println();
  }
}

static void cmdFrame(XelpArduino& c, int, const char**) {
  static ThermalFrame f;
  thermalCopy(f, 0xFFFFFFFF);
  if (f.seq == 0) { c.println("no frame yet"); return; }
  printGrid(c, f);
}

// `snap`: one machine-readable line with everything needed to rebuild the
// picture on a computer (tools/firebrat.py makes PNG/CSV/JSON from it).
static void cmdSnap(XelpArduino& c, int argc, const char** argv) {
  static ThermalFrame f;
  Print& o = c;
  thermalCopy(f, 0xFFFFFFFF);
  if (f.seq == 0) { o.println("SNAP:{\"error\":\"no frame yet\"}"); return; }
  if (argc == 2 && is(argv[1], "csv")) { printGrid(o, f); return; }
  DenoiseTuning tu = thermalTuning();
  o.printf("SNAP:{\"w\":%d,\"h\":%d,\"seq\":%lu,\"ms\":%lu,\"fps\":%.2f,\"pal\":\"%s\",\"interp\":\"%s\","
           "\"lo\":%.2f,\"hi\":%.2f,\"min\":%.2f,\"max\":%.2f,\"center\":%.2f,"
           "\"denoise\":%s,\"blend\":%.2f,\"motion\":%.2f,\"chess\":%s,\"median\":\"%s\",\"t\":[",
           MLX_W, MLX_H, (unsigned long)f.seq, (unsigned long)f.ms, f.fps, PALETTES[settings.palette % PALETTE_COUNT].name,
           INTERP_NAMES[settings.interp % 3], f.lo, f.hi, f.tmin, f.tmax, f.tcenter,
           settings.denoise ? "true" : "false", tu.alpha, tu.follow, settings.dechess ? "true" : "false",
           MEDIAN_NAMES[settings.median % 3]);
  for (int i = 0; i < MLX_PIXELS; i++) o.printf(i ? ",%.2f" : "%.2f", f.t[i]);
  o.println("]}");
}

static void cmdUi(XelpArduino& c, int, const char**) { netDumpUi(c); }

static void cmdI2c(XelpArduino& c, int argc, const char** argv) {
  if (argc == 3) {
    if (locked(c)) return;
    settings.sda = atoi(argv[1]);
    settings.scl = atoi(argv[2]);
    settingsSave();
    c.println("Saved. Rebooting...");
    delay(200);
    ESP.restart();
  }
  thermalI2cScan(c);
}

static void cmdBle(XelpArduino& c, int argc, const char** argv) {
  if (argc == 2 && !locked(c)) {
    if (is(argv[1], "on")) bleOpenWindow(BLE_MANUAL_WINDOW_MS);
    else bleClose();
  }
  c.printf("Bluetooth %s; WiFi setup window %s\n", bleName().c_str(),
                bleSetupOpen() ? "open" : "closed (it stays open while WiFi is down)");
}

static void setStreaming(bool on) {
  if (!on && usbLineLock) xSemaphoreTake(usbLineLock, portMAX_DELAY);   // let the current batch finish
  streaming = on;
  // While the live UI streams, the console stays quiet so every UI: line is whole.
  cliUsb.echo(on ? XELP_ECHO_OFF : XELP_ECHO_NORMAL);
  cliUsb.outputEnable(!on);
  if (on) streamStart = true;   // the stream task sends the page, so lines never interleave
  if (!on && usbLineLock) xSemaphoreGive(usbLineLock);
}

static void cmdStream(XelpArduino& c, int argc, const char** argv) {
  if (&c != &cliUsb) { c.println("stream is USB only; the camera page uses its own Bluetooth stream"); return; }
  if (argc == 2) setStreaming(is(argv[1], "on"));
}

static void cmdReboot(XelpArduino& c, int, const char**) {
  if (locked(c)) return;
  ESP.restart();
}

// Not a command table entry: anything xelp does not know arrives here raw.
// `act {json}` is a button press from the camera page (bw.actions).
static XELPRESULT unknownLine(XelpArduino& c, const char* args, int len) {
  while (len > 0 && (*args == ' ' || *args == '\t')) { args++; len--; }
  if (len > 4 && strncmp(args, "act ", 4) == 0) {
    char body[XELP_CMDBUFSZ + 1];
    int n = len - 4 < XELP_CMDBUFSZ ? len - 4 : XELP_CMDBUFSZ;
    memcpy(body, args + 4, n);
    body[n] = '\0';
    netHandleAction(body);
    return XELP_S_OK;
  }
  if (len > 0) c.println("unknown command; type help");
  return XELP_S_OK;
}

// One table for both consoles (const, in flash). `help` is xelp's own.
XELP_CMD_TABLE(kCommands,
    XELP_CMD(cmdStatus, "status", "WiFi, web, Bluetooth and sensor state"),
    XELP_CMD(cmdWifi, "wifi", "<ssid> [password] | scan | forget"),
    XELP_CMD(cmdName, "name", "[hostname]  mDNS name (firebrat -> firebrat.local)"),
    XELP_CMD(cmdPalette, "palette", "[iron|rainbow|gray|hot|arctic]"),
    XELP_CMD(cmdInterp, "interp", "[nearest|bilinear|bicubic]"),
    XELP_CMD(cmdDenoise, "denoise", "[on|off|auto]  temporal filter (auto: tuned per frame rate)"),
    XELP_CMD(cmdBlend, "blend", "<0.05-1>  denoise weight of each new frame (manual)"),
    XELP_CMD(cmdMotion, "motion", "<C>  changes above this show at once (manual)"),
    XELP_CMD(cmdChess, "chess", "[on|off]  remove the chess-pattern offset"),
    XELP_CMD(cmdMedian, "median", "[off|cross|3x3]  spatial median"),
    XELP_CMD(cmdRate, "rate", "[1|2|4|8|16]  full frames per second"),
    XELP_CMD(cmdRange, "range", "auto | <lo> <hi>  colour range in C"),
    XELP_CMD(cmdFlip, "flip", "h | v  mirror the image"),
    XELP_CMD(cmdUnits, "units", "[c|f]  temperatures shown in C or F"),
    XELP_CMD(cmdSnap, "snap", "[csv]  one snapshot: SNAP:{json} (see tools/firebrat.py)"),
    XELP_CMD(cmdFrame, "frame", "current 32x24 frame as CSV (C)"),
    XELP_CMD(cmdUi, "ui", "print the UI messages a browser receives"),
    XELP_CMD(cmdI2c, "i2c", "scan | <sda> <scl>  sensor pins (saves, reboots)"),
    XELP_CMD(cmdBle, "ble", "[on|off]  Bluetooth WiFi-setup window (5 min)"),
    XELP_CMD(cmdStream, "stream", "on | off  live UI over USB (camera page)"),
    XELP_CMD(cmdReboot, "reboot", "restart the camera"));

static void setup(XelpArduino& c, const char* about, Stream& s) {
  c.begin(about, s);   // lines end in CR LF (xelp's default on Arduino since 0.4.5)
  c.setPrompt("firebrat> ");
  c.commands(kCommands);
  c.onUnknown(&unknownLine);
}

// A fresh Bluetooth console for each client: no half-typed line, no history and no output from the
// last one (xelp's terminal contract, TIO-06 and TIO-15). restart() keeps the setup.
static void startBleSession() {
  bleStream.startSession(bleCliSession());
  cliBle.restart();
}

void cliBegin() {
  setup(cliUsb, FB_NAME " " FB_VERSION " console (xelp). Type help.\n", Serial);
  setup(cliBle, FB_NAME " " FB_VERSION " Bluetooth console (xelp). Type help.\n", bleStream);
  cliBle.echo(XELP_ECHO_OFF);   // terminal apps show what you send; restart() keeps it off
  bleStream.startSession(bleCliSession());
}

// The USB live stream runs in its own task (core 1, beside the sensor; Bluetooth is on core 0), so
// a slow Bluetooth viewer or a busy main loop cannot make it skip frames.
static void streamTask(void*) {
  std::vector<std::string> msgs;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(4));
    if (!streaming) continue;
    if (!Serial) { setStreaming(false); continue; }   // host closed the port
    msgs.clear();
    if (streamStart) {
      streamStart = false;
      usbFeed = UiFeed();
      netPageMessages(msgs);
    }
    netFeed(usbFeed, msgs);
    xSemaphoreTake(usbLineLock, portMAX_DELAY);
    if (streaming)   // re-checked under the lock: `stream off` may have arrived while composing
      for (auto& m : msgs) { Serial.print("UI:"); Serial.println(m.c_str()); }
    xSemaphoreGive(usbLineLock);
  }
}

void cliLoop() {
  static bool started = false;
  if (!started) {
    started = true;
    usbLineLock = xSemaphoreCreateMutex();
    xTaskCreatePinnedToCore(streamTask, "usbui", 8192, nullptr, 1, nullptr, 1);
  }
  cliUsb.poll();
  if (bleStream.session != bleCliSession()) startBleSession();
  cliBle.poll();
}
