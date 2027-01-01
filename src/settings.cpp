#include "settings.h"
#include <Preferences.h>
#include "config.h"

Settings settings;
static Preferences prefs;


static uint32_t saveAt = 0;
void settingsSaveSoon() { saveAt = millis() + 1500; if (!saveAt) saveAt = 1; }
void settingsLoop() {
  if (saveAt && (int32_t)(millis() - saveAt) >= 0) { saveAt = 0; settingsSave(); }
}

void settingsLoad() {
  prefs.begin("firebrat", true);
  settings.ssid = prefs.getString("ssid", "");
  settings.pass = prefs.getString("pass", "");
  settings.hostname = prefs.getString("host", FB_HOSTNAME);
  settings.palette = prefs.getUChar("pal", 0);
  settings.rateIdx = prefs.getUChar("rate", 6);
  settings.interp = prefs.getUChar("interp", 2);
  settings.denoise = prefs.getBool("denoise", true);
  settings.dnAuto = prefs.getBool("dnauto", true);
  settings.dnAlpha = prefs.getFloat("dnalpha", 0.18f);
  settings.dnFollow = prefs.getFloat("dnfollow", 2.5f);
  settings.dechess = prefs.getBool("dechess", true);
  settings.median = prefs.getUChar("median", 1);
  settings.flipH = prefs.getBool("fliph", false);
  settings.flipV = prefs.getBool("flipv", false);
  settings.rangeAuto = prefs.getBool("rauto", true);
  settings.rangeLo = prefs.getFloat("rlo", 20);
  settings.rangeHi = prefs.getFloat("rhi", 35);
  settings.unitF = prefs.getBool("unitf", false);
  settings.sda = prefs.getChar("sda", -1);
  settings.scl = prefs.getChar("scl", -1);
  prefs.end();
  if (settings.rateIdx > 6) settings.rateIdx = 6;
  if (settings.interp > 2) settings.interp = 2;
  if (settings.median > 2) settings.median = 0;
  settings.dnAlpha = constrain(settings.dnAlpha, 0.05f, 1.0f);
  settings.dnFollow = constrain(settings.dnFollow, 0.3f, 10.0f);
  if (settings.hostname.isEmpty()) settings.hostname = FB_HOSTNAME;
}

void settingsSave() {
  prefs.begin("firebrat", false);
  prefs.putUChar("pal", settings.palette);
  prefs.putUChar("rate", settings.rateIdx);
  prefs.putUChar("interp", settings.interp);
  prefs.putBool("denoise", settings.denoise);
  prefs.putBool("dnauto", settings.dnAuto);
  prefs.putFloat("dnalpha", settings.dnAlpha);
  prefs.putFloat("dnfollow", settings.dnFollow);
  prefs.putBool("dechess", settings.dechess);
  prefs.putUChar("median", settings.median);
  prefs.putBool("fliph", settings.flipH);
  prefs.putBool("flipv", settings.flipV);
  prefs.putBool("rauto", settings.rangeAuto);
  prefs.putFloat("rlo", settings.rangeLo);
  prefs.putFloat("rhi", settings.rangeHi);
  prefs.putBool("unitf", settings.unitF);
  prefs.putChar("sda", settings.sda);
  prefs.putChar("scl", settings.scl);
  prefs.end();
}

void settingsSaveWifi() {
  prefs.begin("firebrat", false);
  prefs.putString("ssid", settings.ssid);
  prefs.putString("pass", settings.pass);
  prefs.putString("host", settings.hostname);
  prefs.end();
}

void settingsClearWifi() {
  settings.ssid = "";
  settings.pass = "";
  prefs.begin("firebrat", false);
  prefs.remove("ssid");
  prefs.remove("pass");
  prefs.end();
}
