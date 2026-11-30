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
// they reach netHandleAction() through xelp's default handler, raw.
#include "cli.h"
#include <Arduino.h>
#include <WiFi.h>
#include <XelpArduino.h>
#include "config.h"
#include "display.h"
#include "net.h"
#include "settings.h"
#include "thermal.h"

static XelpCLI cliUsb, cliBle;

static volatile bool streaming = false;     // USB live UI attached (camera page)
static volatile bool streamStart = false;   // send the page first (done by the stream task)
static UiFeed usbFeed;
// Held by the stream task while it prints a batch of UI: lines, and by setStreaming() while it turns
// the stream off, so console output after `stream off` never lands in the middle of a UI: line.
static SemaphoreHandle_t usbLineLock = nullptr;

static void usbOut(char c) { Serial.write(c); }
static void usbBksp() { Serial.print("\b \b"); }
static void bleOut(char c) { bleCliPut(c); }

// Print adapter, so status/scan/dump helpers that take a Print& write through
// whichever xelp instance ran the command.
class CliPrint : public Print {
 public:
  explicit CliPrint(XelpCLI& c) : con(c) {}
  size_t write(uint8_t b) override {
    if (b == '\n') XelpPutc(con.raw(), '\r');
    XelpPutc(con.raw(), (char)b);
    return 1;
  }
  XelpCLI& con;   // not `cli`: Arduino defines a cli() macro
};
static CliPrint usbPrint(cliUsb), blePrint(cliBle);
static Print& out(XelpCLI& c) { return &c == &cliBle ? (Print&)blePrint : (Print&)usbPrint; }

// Over Bluetooth, anything that could lock the owner out needs the setup window.
static bool locked(XelpCLI& c) {
  if (&c != &cliBle || bleSetupOpen()) return false;
  out(c).println("locked over Bluetooth: open the setup window first (long-press KEY on the camera)");
  return true;
}

static bool is(const char* a, const char* b) { return strcasecmp(a, b) == 0; }
static void changed() { settingsSave(); netSettingsChanged(); }

// ---------------- commands (XelpCLI easy API: argv[0] is the command) ----------------

static void cmdHelp(XelpCLI& c, int, const char**) { c.help(); }

static void cmdStatus(XelpCLI& c, int, const char**) { netPrintStatus(out(c)); }

static void cmdWifi(XelpCLI& c, int argc, const char** argv) {
  Print& o = out(c);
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

static void cmdName(XelpCLI& c, int argc, const char** argv) {
  if (argc != 2) { out(c).printf("name: %s (http://%s.local/)\n", settings.hostname.c_str(), settings.hostname.c_str()); return; }
  if (locked(c)) return;
  settings.hostname = argv[1];
  settingsSaveWifi();
  out(c).println("Saved. Reboot to apply the new mDNS name.");
}

static void cmdPalette(XelpCLI& c, int argc, const char** argv) {
  if (argc == 2) {
    int i = paletteIndex(argv[1]);
    if (i < 0) { out(c).println("use iron, rainbow, gray, hot or arctic"); return; }
    settings.palette = i;
    displayInvalidatePalette();
    changed();
  }
  out(c).printf("palette: %s\n", PALETTES[settings.palette % PALETTE_COUNT].name);
}

static void cmdInterp(XelpCLI& c, int argc, const char** argv) {
  if (argc == 2) {
    int i = interpIndex(argv[1]);
    if (i < 0) { out(c).println("use nearest, bilinear or bicubic"); return; }
    settings.interp = i;
    changed();
  }
  out(c).printf("interp: %s\n", INTERP_NAMES[settings.interp % 3]);
}

static void printQuality(XelpCLI& c) {
  DenoiseTuning tu = thermalTuning();
  out(c).printf("denoise %s (%s: blend %.2f, motion %.1f C)  chess %s  median %s\n",
                settings.denoise ? "on" : "off", settings.dnAuto ? "auto" : "manual", tu.alpha, tu.follow,
                settings.dechess ? "on" : "off", MEDIAN_NAMES[settings.median % 3]);
}

static void toManual() {
  DenoiseTuning tu = thermalTuning();
  settings.dnAlpha = tu.alpha;
  settings.dnFollow = tu.follow;
  settings.dnAuto = false;
}

static void cmdDenoise(XelpCLI& c, int argc, const char** argv) {
  if (argc == 2) {
    if (is(argv[1], "auto")) { settings.dnAuto = true; settings.denoise = true; }
    else if (is(argv[1], "on") || is(argv[1], "off")) settings.denoise = is(argv[1], "on");
    else { out(c).println("denoise on | off | auto"); return; }
    changed();
  }
  printQuality(c);
}

static void cmdBlend(XelpCLI& c, int argc, const char** argv) {
  if (argc == 2) { toManual(); settings.dnAlpha = constrain((float)atof(argv[1]), 0.05f, 1.0f); changed(); }
  printQuality(c);
}

static void cmdMotion(XelpCLI& c, int argc, const char** argv) {
  if (argc == 2) { toManual(); settings.dnFollow = constrain((float)atof(argv[1]), 0.3f, 10.0f); changed(); }
  printQuality(c);
}

static void cmdChess(XelpCLI& c, int argc, const char** argv) {
  if (argc == 2) { settings.dechess = is(argv[1], "on"); changed(); }
  printQuality(c);
}

static void cmdMedian(XelpCLI& c, int argc, const char** argv) {
  if (argc == 2) {
    int i = medianIndex(argv[1]);
    if (i < 0) { out(c).println("use off, cross or 3x3"); return; }
    settings.median = i;
    changed();
  }
  printQuality(c);
}

static void cmdRate(XelpCLI& c, int argc, const char** argv) {
  if (argc == 2) {
    int i = rateIdxFromHz((float)atof(argv[1]) * 2);   // the sensor's sub-page rate is twice the frame rate
    if (i < 0) { out(c).println("use 1, 2, 4, 8 or 16"); return; }
    settings.rateIdx = i;
    thermalApplyRate();
    changed();
  }
  out(c).printf("rate: %g frames/s\n", rateHz(settings.rateIdx) / 2);
}

static void cmdRange(XelpCLI& c, int argc, const char** argv) {
  if (argc == 2 && is(argv[1], "auto")) settings.rangeAuto = true;
  else if (argc == 3) {
    settings.rangeLo = atof(argv[1]);
    settings.rangeHi = atof(argv[2]);
    settings.rangeAuto = false;
  } else if (argc != 1) { out(c).println("range auto | range <lo> <hi>"); return; }
  if (argc > 1) changed();
  if (settings.rangeAuto) out(c).println("range: auto");
  else out(c).printf("range: %.1f .. %.1f C\n", settings.rangeLo, settings.rangeHi);
}

static void cmdFlip(XelpCLI& c, int argc, const char** argv) {
  if (argc == 2 && is(argv[1], "h")) settings.flipH = !settings.flipH;
  else if (argc == 2 && is(argv[1], "v")) settings.flipV = !settings.flipV;
  if (argc == 2) changed();
  out(c).printf("flip h=%d v=%d\n", settings.flipH, settings.flipV);
}

static void printGrid(Print& o, const ThermalFrame& f) {
  for (int y = 0; y < MLX_H; y++) {
    for (int x = 0; x < MLX_W; x++) o.printf(x ? ",%.2f" : "%.2f", f.t[y * MLX_W + x]);
    o.println();
  }
}

static void cmdFrame(XelpCLI& c, int, const char**) {
  static ThermalFrame f;
  thermalCopy(f, 0xFFFFFFFF);
  if (f.seq == 0) { out(c).println("no frame yet"); return; }
  printGrid(out(c), f);
}

// `snap`: one machine-readable line with everything needed to rebuild the
// picture on a computer (tools/firebrat.py makes PNG/CSV/JSON from it).
static void cmdSnap(XelpCLI& c, int argc, const char** argv) {
  static ThermalFrame f;
  Print& o = out(c);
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

static void cmdUi(XelpCLI& c, int, const char**) { netDumpUi(out(c)); }

static void cmdI2c(XelpCLI& c, int argc, const char** argv) {
  if (argc == 3) {
    if (locked(c)) return;
    settings.sda = atoi(argv[1]);
    settings.scl = atoi(argv[2]);
    settingsSave();
    out(c).println("Saved. Rebooting...");
    delay(200);
    ESP.restart();
  }
  thermalI2cScan(out(c));
}

static void cmdBle(XelpCLI& c, int argc, const char** argv) {
  if (argc == 2 && !locked(c)) {
    if (is(argv[1], "on")) bleOpenWindow(BLE_MANUAL_WINDOW_MS);
    else bleClose();
  }
  out(c).printf("Bluetooth %s; WiFi setup window %s\n", bleName().c_str(),
                bleSetupOpen() ? "open" : "closed (it stays open while WiFi is down)");
}

static void setStreaming(bool on) {
  if (!on && usbLineLock) xSemaphoreTake(usbLineLock, portMAX_DELAY);   // let the current batch finish
  streaming = on;
  // While the live UI streams, the console stays quiet so every UI: line is whole.
  XELP_SET_ECHO(*cliUsb.raw(), on ? XELP_ECHO_OFF : XELP_ECHO_NORMAL);
  XELP_SET_OUT_ENABLE(*cliUsb.raw(), on ? 0 : 1);
  if (on) streamStart = true;   // the stream task sends the page, so lines never interleave
  if (!on && usbLineLock) xSemaphoreGive(usbLineLock);
}

static void cmdStream(XelpCLI& c, int argc, const char** argv) {
  if (&c != &cliUsb) { out(c).println("stream is USB only; the camera page uses its own Bluetooth stream"); return; }
  if (argc == 2) setStreaming(is(argv[1], "on"));
}

static void cmdReboot(XelpCLI& c, int, const char**) {
  if (locked(c)) return;
  ESP.restart();
}

// Not a command table entry: anything xelp does not know arrives here raw.
// `act {json}` is a button press from the camera page (bw.actions).
static XELPRESULT unknownLine(XELP* ths, const char* args, int len) {
  while (len > 0 && (*args == ' ' || *args == '\t')) { args++; len--; }
  if (len > 4 && strncmp(args, "act ", 4) == 0) {
    char body[XELP_CMDBUFSZ + 1];
    int n = len - 4 < XELP_CMDBUFSZ ? len - 4 : XELP_CMDBUFSZ;
    memcpy(body, args + 4, n);
    body[n] = '\0';
    netHandleAction(body);
    return XELP_S_OK;
  }
  if (len > 0) XelpOut(ths, "unknown command; type help\r\n", 0);
  return XELP_S_OK;
}

static void registerCommands(XelpCLI& c) {
  // commands() returns false if the table is full (XELP_MAX_CLI_CMDS, set in include/xelp_ovr.h).
  bool ok = c.commands({
      {"help", "list commands", cmdHelp},
      {"status", "WiFi, web, Bluetooth and sensor state", cmdStatus},
      {"wifi", "<ssid> [password] | scan | forget", cmdWifi},
      {"name", "[hostname]  mDNS name (firebrat -> firebrat.local)", cmdName},
      {"palette", "[iron|rainbow|gray|hot|arctic]", cmdPalette},
      {"interp", "[nearest|bilinear|bicubic]", cmdInterp},
      {"denoise", "[on|off|auto]  temporal filter (auto: tuned per frame rate)", cmdDenoise},
      {"blend", "<0.05-1>  denoise weight of each new frame (manual)", cmdBlend},
      {"motion", "<C>  changes above this show at once (manual)", cmdMotion},
      {"chess", "[on|off]  remove the chess-pattern offset", cmdChess},
      {"median", "[off|cross|3x3]  spatial median", cmdMedian},
      {"rate", "[1|2|4|8|16]  full frames per second", cmdRate},
      {"range", "auto | <lo> <hi>  colour range in C", cmdRange},
      {"flip", "h | v  mirror the image", cmdFlip},
      {"snap", "[csv]  one snapshot: SNAP:{json} (see tools/firebrat.py)", cmdSnap},
      {"frame", "current 32x24 frame as CSV (C)", cmdFrame},
      {"ui", "print the UI messages a browser receives", cmdUi},
      {"i2c", "scan | <sda> <scl>  sensor pins (saves, reboots)", cmdI2c},
      {"ble", "[on|off]  Bluetooth WiFi-setup window (5 min)", cmdBle},
      {"stream", "on | off  live UI over USB (camera page)", cmdStream},
      {"reboot", "restart the camera", cmdReboot},
  });
  if (!ok) Serial.println("console: command table full; raise XELP_MAX_CLI_CMDS in include/xelp_ovr.h");
  c.setDefaultCommandHandler(&unknownLine);
}

void cliBegin() {
  cliUsb.begin(FB_NAME " " FB_VERSION " console (xelp). Type help.\r\n", &usbOut);
  cliUsb.setBackspace(&usbBksp);
  cliUsb.setPrompt("firebrat> ");
  registerCommands(cliUsb);

  cliBle.begin(FB_NAME " " FB_VERSION " Bluetooth console (xelp). Type help.\r\n", &bleOut);
  cliBle.setPrompt("firebrat> ");
  XELP_SET_ECHO(*cliBle.raw(), XELP_ECHO_OFF);   // terminal apps show what you send
  registerCommands(cliBle);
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
  cliUsb.poll(Serial);
  char buf[64];
  int n;
  while ((n = bleCliRead(buf, sizeof buf)) > 0)
    for (int i = 0; i < n; i++) cliBle.parseKey(buf[i]);
}
