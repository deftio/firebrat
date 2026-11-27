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
static const int MAX_ARGS = 6;

static void help() {
  Serial.println(F(
      "HeatWrench console\n"
      "  status                      show WiFi, web, BLE and sensor state\n"
      "  wifi <ssid> [password]      save WiFi and connect (quote names with spaces)\n"
      "  wifi scan                   list nearby networks\n"
      "  wifi forget                 erase saved WiFi\n"
      "  name <hostname>             mDNS name (default heatwrench -> heatwrench.local)\n"
      "  palette [name]              iron | rainbow | gray | hot | arctic\n"
      "  rate [fps]                  full frames per second: 1 | 2 | 4 | 8 (16 = 1 MHz I2C)\n"
      "  range auto | <lo> <hi>      colour range in C\n"
      "  flip h | v                  mirror the image\n"
      "  frame                       print the current 32x24 frame as CSV (C)\n"
      "  ui                          print the bwserve messages the web UI receives\n"
      "  i2c scan | i2c <sda> <scl>  scan the bus, or set the MLX90640 pins and reboot\n"
      "  ble on | off                open or close the BLE setup window (5 min)\n"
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

static void run(String& s) {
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

void cliLoop() {
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\r' || ch == '\n') {
      if (line.length()) {
        Serial.println();
        String cmd = line;
        line = "";
        run(cmd);
        Serial.print("> ");
      }
    } else if (ch == 8 || ch == 127) {
      if (line.length()) { line.remove(line.length() - 1); Serial.print("\b \b"); }
    } else if (line.length() < 200) {
      line += ch;
      Serial.print(ch);
    }
  }
}
