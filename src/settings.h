// Persistent settings (NVS via Preferences).
#pragma once
#include <Arduino.h>

struct Settings {
  String ssid;
  String pass;
  String hostname;
  uint8_t palette = 0;      // index into PALETTES
  uint8_t rateIdx = 6;      // MLX refresh: 0=0.5 1=1 2=2 3=4 4=8 5=16 6=32 Hz (full frames are half: 6 = 16 fps)
  bool flipH = false;
  bool flipV = false;
  uint8_t interp = 2;       // 0 nearest, 1 bilinear, 2 bicubic
  bool denoise = true;      // motion-adaptive temporal filter
  bool dnAuto = true;       // use the per-frame-rate tuning instead of dnAlpha/dnFollow
  float dnAlpha = 0.18f;    // manual: blend toward each new value (0.05..1)
  float dnFollow = 2.5f;    // manual: a change bigger than this (C) is motion, taken at once
  bool dechess = true;      // remove the sensor's chess-pattern offset
  uint8_t median = 1;       // spatial median on the 32x24 image: 0 off, 1 cross (5-point, default), 2 3x3
  bool rangeAuto = true;
  float rangeLo = 20.0f;
  float rangeHi = 35.0f;
  int8_t sda = -1;          // -1 = use defaults / auto-probe
  int8_t scl = -1;
};

extern Settings settings;

void settingsLoad();
void settingsSave();        // view settings (palette, rate, flips, range, pins)
void settingsSaveSoon();    // debounced save, for sliders: writes once the value stops changing
void settingsLoop();        // call from loop(): performs a pending debounced save
void settingsSaveWifi();    // ssid, pass, hostname
void settingsClearWifi();

extern const char* const INTERP_NAMES[3];
extern const char* const MEDIAN_NAMES[3];
int medianIndex(const char* name);   // -1 when unknown
int interpIndex(const char* name);   // -1 when unknown

float rateHz(uint8_t idx);
int rateIdxFromHz(float hz);   // -1 when not a valid MLX rate
