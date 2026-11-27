// USB serial console. Plug in, open a terminal at 115200, type `help`.
#include "cli.h"
#include <Arduino.h>
#include <WiFi.h>
#include "config.h"
#include "display.h"
#include "net.h"
#include "settings.h"
#include "thermal.h"

static String line;
static bool streaming = false;   // USB viewer (docs/camera.html) attached
static UiFeed usbFeed;
static const int MAX_ARGS = 6;

static void help() {
  Serial.println(F(
      "Firebrat console\n"
      "  status                      show WiFi, web, BLE and sensor state\n"
      "  wifi <ssid> [password]      save WiFi and connect (quote names with spaces)\n"
      "  wifi scan                   list nearby networks\n"
      "  wifi forget                 erase saved WiFi\n"
      "  name <hostname>             mDNS name (default firebrat -> firebrat.local)\n"
      "  palette [name]              iron | rainbow | gray | hot | arctic\n"
      "  interp [name]               nearest | bilinear | bicubic\n"
      "  denoise on | off | auto     temporal filter; auto = tuning per frame rate (default)\n"
      "  blend <0.05-1>              denoise: weight of each new frame (manual tuning)\n"
      "  motion <C>                  denoise: changes above this are motion, shown at once\n"
      "  chess on | off              remove the sensor's chess-pattern offset (default on)\n"
      "  median off | cross | 3x3    spatial median on the 32x24 image (default off)\n"
      "  rate [fps]                  full frames per second: 1 | 2 | 4 | 8 | 16 (8+ use 1 MHz I2C)\n"
      "  range auto | <lo> <hi>      colour range in C\n"
      "  flip h | v                  mirror the image\n"
      "  snap [csv]                  one snapshot: SNAP:{json} line (or the CSV grid); see tools/firebrat.py\n"
      "  frame                       print the current 32x24 frame as CSV (C)\n"
      "  ui                          print the bwserve messages the web UI receives\n"
      "  i2c scan | i2c <sda> <scl>  scan the bus, or set the MLX90640 pins and reboot\n"
      "  ble on | off                open or close the BLE setup window (5 min)\n"
      "  stream on | off             send the web UI over this serial port (used by the\n"
      "                              GitHub Pages camera page; Web Serial)\n"
      "  reboot"));
}

// Split on spaces, honouring "double quotes" so SSIDs and passwords can hold spaces.
static int tokenize(String& s, String* out) {
  int n = 0;
  size_t i = 0;
  while (i < s.length() && n < MAX_ARGS) {
    while (i < s.length() && s[i] == ' ') i++;
    if (i >= s.length()) break;
    String tok;
    if (s[i] == '"') {
      i++;
      while (i < s.length() && s[i] != '"') tok += s[i++];
      i++;
    } else {
      while (i < s.length() && s[i] != ' ') tok += s[i++];
    }
    out[n++] = tok;
  }
  return n;
}

static void cmdWifi(String* a, int n) {
  if (n < 2) { netPrintStatus(Serial); return; }
  if (a[1] == "forget" && n == 2) { netForget(); Serial.println("WiFi credentials erased."); return; }
  if (a[1] == "scan" && n == 2) {
    Serial.println("Scanning...");
    int c = WiFi.scanNetworks();
    for (int i = 0; i < c; i++)
      Serial.printf("  %-32s %4d dBm %s\n", WiFi.SSID(i).c_str(), WiFi.RSSI(i),
                    WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "open" : "");
    WiFi.scanDelete();
    if (c <= 0) Serial.println("  (none)");
    return;
  }
  String pass = n >= 3 ? a[2] : String("");
  netConnect(a[1], pass);
  Serial.println("Saved. Type `status` to watch it connect.");
}

static void cmdFrame() {
  static ThermalFrame f;
  thermalCopy(f, 0xFFFFFFFF);
  if (f.seq == 0) { Serial.println("no frame yet"); return; }
  for (int y = 0; y < MLX_H; y++) {
    for (int x = 0; x < MLX_W; x++) Serial.printf(x ? ",%.2f" : "%.2f", f.t[y * MLX_W + x]);
    Serial.println();
  }
}

// `snap`: one machine-readable line with everything needed to rebuild the
// picture on a computer (tools/firebrat.py makes PNG/CSV/JSON from it).
static void cmdSnap(bool csv) {
  static ThermalFrame f;
  thermalCopy(f, 0xFFFFFFFF);
  if (f.seq == 0) { Serial.println("SNAP:{\"error\":\"no frame yet\"}"); return; }
  if (csv) { cmdFrame(); return; }
  DenoiseTuning tu = thermalTuning();
  Serial.printf("SNAP:{\"w\":%d,\"h\":%d,\"seq\":%lu,\"ms\":%lu,\"fps\":%.2f,\"pal\":\"%s\",\"interp\":\"%s\","
                "\"lo\":%.2f,\"hi\":%.2f,\"min\":%.2f,\"max\":%.2f,\"center\":%.2f,"
                "\"denoise\":%s,\"blend\":%.2f,\"motion\":%.2f,\"chess\":%s,\"median\":\"%s\",\"t\":[",
                MLX_W, MLX_H, (unsigned long)f.seq, (unsigned long)f.ms, f.fps, PALETTES[settings.palette % PALETTE_COUNT].name,
                INTERP_NAMES[settings.interp % 3], f.lo, f.hi, f.tmin, f.tmax, f.tcenter,
                settings.denoise ? "true" : "false", tu.alpha, tu.follow, settings.dechess ? "true" : "false",
                MEDIAN_NAMES[settings.median % 3]);
  for (int i = 0; i < MLX_PIXELS; i++) Serial.printf(i ? ",%.2f" : "%.2f", f.t[i]);
  Serial.println("]}");
}

static void run(String& s) {
  // `act <json>` carries a bw.actions post-back from the USB camera page.
  // JSON has quotes and may have spaces, so it skips the tokenizer.
  if (s.startsWith("act ")) {
    netHandleAction(s.c_str() + 4);
    return;
  }
  String a[MAX_ARGS];
  int n = tokenize(s, a);
  if (!n) return;
  String c = a[0];
  c.toLowerCase();

  if (c == "help" || c == "?") help();
  else if (c == "status") netPrintStatus(Serial);
  else if (c == "wifi") cmdWifi(a, n);
  else if (c == "name" && n == 2) {
    settings.hostname = a[1];
    settingsSaveWifi();
    Serial.println("Saved. Reboot to apply the new mDNS name.");
  } else if (c == "palette") {
    if (n == 2) {
      int i = paletteIndex(a[1].c_str());
      if (i < 0) { Serial.println("unknown palette"); return; }
      settings.palette = i;
      settingsSave();
      displayInvalidatePalette();
      netSettingsChanged();
    }
    Serial.printf("palette: %s\n", PALETTES[settings.palette].name);
  } else if (c == "interp") {
    if (n == 2) {
      int i = interpIndex(a[1].c_str());
      if (i < 0) { Serial.println("use nearest, bilinear or bicubic"); return; }
      settings.interp = i;
      settingsSave();
      netSettingsChanged();
    }
    Serial.printf("interp: %s\n", INTERP_NAMES[settings.interp % 3]);
  } else if (c == "denoise" || c == "blend" || c == "motion" || c == "chess" || c == "median") {
    if (n == 2) {
      if (c == "denoise" && a[1] == "auto") settings.dnAuto = true, settings.denoise = true;
      else if (c == "denoise") settings.denoise = a[1] == "on";
      else if (c == "chess") settings.dechess = a[1] == "on";
      else if (c == "median") {
        int i = medianIndex(a[1].c_str());
        if (i < 0) { Serial.println("use off, cross or 3x3"); return; }
        settings.median = i;
      } else {
        DenoiseTuning tu = thermalTuning();
        settings.dnAlpha = tu.alpha;
        settings.dnFollow = tu.follow;
        settings.dnAuto = false;
        if (c == "blend") settings.dnAlpha = constrain(a[1].toFloat(), 0.05f, 1.0f);
        else settings.dnFollow = constrain(a[1].toFloat(), 0.3f, 10.0f);
      }
      settingsSave();
      netSettingsChanged();
    }
    DenoiseTuning tu = thermalTuning();
    Serial.printf("denoise %s (%s: blend %.2f, motion %.1f C)  chess %s  median %s\n",
                  settings.denoise ? "on" : "off", settings.dnAuto ? "auto" : "manual", tu.alpha, tu.follow,
                  settings.dechess ? "on" : "off", MEDIAN_NAMES[settings.median % 3]);
  } else if (c == "stream" && n == 2) {
    streaming = a[1] == "on";
    if (streaming) {
      // A fresh viewer: send the whole page, then frames from now on.
      std::vector<std::string> msgs;
      netPageMessages(msgs);
      for (auto& m : msgs) Serial.printf("UI:%s\n", m.c_str());
      usbFeed = UiFeed();
    }
  } else if (c == "rate") {
    if (n == 2) {
      int i = rateIdxFromHz(a[1].toFloat() * 2);   // sub-page rate is twice the frame rate
      if (i < 0) { Serial.println("use 1, 2, 4, 8 or 16"); return; }
      settings.rateIdx = i;
      settingsSave();
      thermalApplyRate();
      netSettingsChanged();
    }
    Serial.printf("rate: %g frames/s\n", rateHz(settings.rateIdx) / 2);
  } else if (c == "range") {
    if (n == 2 && a[1] == "auto") settings.rangeAuto = true;
    else if (n == 3) {
      settings.rangeLo = a[1].toFloat();
      settings.rangeHi = a[2].toFloat();
      settings.rangeAuto = false;
    } else { Serial.println("range auto | range <lo> <hi>"); return; }
    settingsSave();
    netSettingsChanged();
    Serial.println("ok");
  } else if (c == "flip" && n == 2) {
    if (a[1] == "h") settings.flipH = !settings.flipH;
    else if (a[1] == "v") settings.flipV = !settings.flipV;
    settingsSave();
    netSettingsChanged();
    Serial.printf("flip h=%d v=%d\n", settings.flipH, settings.flipV);
  } else if (c == "frame") cmdFrame();
  else if (c == "snap") cmdSnap(n == 2 && a[1] == "csv");
  else if (c == "ui") netDumpUi(Serial);
  else if (c == "i2c") {
    if (n == 3) {
      settings.sda = a[1].toInt();
      settings.scl = a[2].toInt();
      settingsSave();
      Serial.println("Saved. Rebooting...");
      delay(200);
      ESP.restart();
    } else thermalI2cScan(Serial);
  } else if (c == "ble" && n == 2) {
    if (a[1] == "on") { bleOpenWindow(BLE_MANUAL_WINDOW_MS); Serial.printf("BLE setup open as %s\n", bleName().c_str()); }
    else { bleClose(); Serial.println("BLE setup window closed (stays open while WiFi is down)"); }
  } else if (c == "reboot") ESP.restart();
  else Serial.println("unknown command; type `help`");
}

void cliBegin() { line.reserve(128); }

static void streamTick() {
  if (!streaming) return;
  if (!Serial) { streaming = false; return; }   // host closed the port
  static std::vector<std::string> msgs;
  msgs.clear();
  netFeed(usbFeed, msgs);
  for (auto& m : msgs) {
    Serial.print("UI:");
    Serial.println(m.c_str());
  }
}

void cliLoop() {
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\r' || ch == '\n') {
      if (line.length()) {
        if (!streaming) Serial.println();
        String cmd = line;
        line = "";
        run(cmd);
        if (!streaming) Serial.print("> ");
      }
    } else if (ch == 8 || ch == 127) {
      if (line.length()) {
        line.remove(line.length() - 1);
        if (!streaming) Serial.print("\b \b");
      }
    } else if (line.length() < 1000) {
      line += ch;
      if (!streaming) Serial.print(ch);   // no echo while streaming: keep UI: lines whole
    }
  }
  streamTick();
}
