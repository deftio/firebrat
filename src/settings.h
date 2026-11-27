// Persistent settings (NVS via Preferences).
#pragma once
#include <Arduino.h>

struct Settings {
  String ssid;
  String pass;
  String hostname;
  uint8_t palette = 0;      // index into PALETTES
  uint8_t rateIdx = 4;      // MLX refresh: 0=0.5 1=1 2=2 3=4 4=8 5=16 6=32 Hz
  bool flipH = false;
  bool flipV = false;
  bool rangeAuto = true;
  float rangeLo = 20.0f;
  float rangeHi = 35.0f;
  int8_t sda = -1;          // -1 = use defaults / auto-probe
  int8_t scl = -1;
};

extern Settings settings;

void settingsLoad();
void settingsSave();        // view settings (palette, rate, flips, range, pins)
void settingsSaveWifi();    // ssid, pass, hostname
void settingsClearWifi();

float rateHz(uint8_t idx);
int rateIdxFromHz(float hz);   // -1 when not a valid MLX rate
