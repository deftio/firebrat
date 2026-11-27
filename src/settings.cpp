#include "settings.h"
#include <Preferences.h>
#include "config.h"

Settings settings;
static Preferences prefs;
static const float RATES[] = {0.5f, 1, 2, 4, 8, 16, 32};

float rateHz(uint8_t idx) { return idx < 7 ? RATES[idx] : 8; }

int rateIdxFromHz(float hz) {
  for (int i = 0; i < 7; i++)
    if (fabsf(RATES[i] - hz) < 0.01f) return i;
  return -1;
}

void settingsLoad() {
  prefs.begin("heatwrench", true);
  settings.ssid = prefs.getString("ssid", "");
  settings.pass = prefs.getString("pass", "");
  settings.hostname = prefs.getString("host", HW_HOSTNAME);
  settings.palette = prefs.getUChar("pal", 0);
  settings.rateIdx = prefs.getUChar("rate", 4);
  settings.flipH = prefs.getBool("fliph", false);
  settings.flipV = prefs.getBool("flipv", false);
  settings.rangeAuto = prefs.getBool("rauto", true);
  settings.rangeLo = prefs.getFloat("rlo", 20);
  settings.rangeHi = prefs.getFloat("rhi", 35);
  settings.sda = prefs.getChar("sda", -1);
  settings.scl = prefs.getChar("scl", -1);
  prefs.end();
  if (settings.rateIdx > 6) settings.rateIdx = 4;
  if (settings.hostname.isEmpty()) settings.hostname = HW_HOSTNAME;
}

void settingsSave() {
  prefs.begin("heatwrench", false);
  prefs.putUChar("pal", settings.palette);
  prefs.putUChar("rate", settings.rateIdx);
  prefs.putBool("fliph", settings.flipH);
  prefs.putBool("flipv", settings.flipV);
  prefs.putBool("rauto", settings.rangeAuto);
  prefs.putFloat("rlo", settings.rangeLo);
  prefs.putFloat("rhi", settings.rangeHi);
  prefs.putChar("sda", settings.sda);
  prefs.putChar("scl", settings.scl);
  prefs.end();
}

void settingsSaveWifi() {
  prefs.begin("heatwrench", false);
  prefs.putString("ssid", settings.ssid);
  prefs.putString("pass", settings.pass);
  prefs.putString("host", settings.hostname);
  prefs.end();
}

void settingsClearWifi() {
  settings.ssid = "";
  settings.pass = "";
  prefs.begin("heatwrench", false);
  prefs.remove("ssid");
  prefs.remove("pass");
  prefs.end();
}
