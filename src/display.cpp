#include "display.h"
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "config.h"
#include "net.h"
#include "settings.h"
#include "thermal.h"

// ---------------- panel driver ----------------
class LGFX_TDisplayS3 : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 panel;
  lgfx::Bus_Parallel8 bus;
  lgfx::Light_PWM light;

 public:
  LGFX_TDisplayS3() {
    {
      auto cfg = bus.config();
      cfg.freq_write = 20000000;
      cfg.pin_wr = PIN_LCD_WR;
      cfg.pin_rd = PIN_LCD_RD;
      cfg.pin_rs = PIN_LCD_DC;
      cfg.pin_d0 = PIN_LCD_D0;
      cfg.pin_d1 = PIN_LCD_D1;
      cfg.pin_d2 = PIN_LCD_D2;
      cfg.pin_d3 = PIN_LCD_D3;
      cfg.pin_d4 = PIN_LCD_D4;
      cfg.pin_d5 = PIN_LCD_D5;
      cfg.pin_d6 = PIN_LCD_D6;
      cfg.pin_d7 = PIN_LCD_D7;
      bus.config(cfg);
      panel.setBus(&bus);
    }
    {
      auto cfg = panel.config();
      cfg.pin_cs = PIN_LCD_CS;
      cfg.pin_rst = PIN_LCD_RES;
      cfg.pin_busy = -1;
      cfg.memory_width = 240;
      cfg.memory_height = 320;
      cfg.panel_width = 170;
      cfg.panel_height = 320;
      cfg.offset_x = 35;
      cfg.offset_y = 0;
      cfg.offset_rotation = 0;
      cfg.readable = false;
      cfg.invert = true;
      cfg.rgb_order = false;
      cfg.dlen_16bit = false;
      cfg.bus_shared = false;
      panel.config(cfg);
    }
    {
      auto cfg = light.config();
      cfg.pin_bl = PIN_LCD_BL;
      cfg.invert = false;
      cfg.freq = 12000;
      cfg.pwm_channel = 7;
      light.config(cfg);
      panel.setLight(&light);
    }
    setPanel(&panel);
  }
};

static LGFX_TDisplayS3 lcd;
static LGFX_Sprite canvas(&lcd);

// ---------------- layout (landscape 320 x 170) ----------------
static const int SCALE = 7;
static const int IMG_W = MLX_W * SCALE;   // 224
static const int IMG_H = MLX_H * SCALE;   // 168
static const int IMG_Y = 1;
static const int SIDE_X = IMG_W + 4;      // 228
static const int SIDE_W = 320 - SIDE_X;   // 92

static uint16_t lut[256];
static volatile bool paletteDirty = true;
static uint8_t lutFor = 255;

// Bilinear sampling tables: for output column x, source index and weight.
static uint8_t xi0[IMG_W], xi1[IMG_W], yi0[IMG_H], yi1[IMG_H];
static uint8_t xw[IMG_W], yw[IMG_H];   // weight of the second sample, 0..255

static void buildTables() {
  for (int x = 0; x < IMG_W; x++) {
    float f = (x + 0.5f) / SCALE - 0.5f;
    if (f < 0) f = 0;
    int i = (int)f;
    if (i >= MLX_W - 1) { i = MLX_W - 2; f = MLX_W - 1; }
    xi0[x] = i; xi1[x] = i + 1; xw[x] = (uint8_t)((f - i) * 255);
  }
  for (int y = 0; y < IMG_H; y++) {
    float f = (y + 0.5f) / SCALE - 0.5f;
    if (f < 0) f = 0;
    int i = (int)f;
    if (i >= MLX_H - 1) { i = MLX_H - 2; f = MLX_H - 1; }
    yi0[y] = i; yi1[y] = i + 1; yw[y] = (uint8_t)((f - i) * 255);
  }
}

void displayInvalidatePalette() { paletteDirty = true; }

void displayBegin() {
  pinMode(PIN_POWER_ON, OUTPUT);
  digitalWrite(PIN_POWER_ON, HIGH);
  pinMode(PIN_LCD_RD, OUTPUT);
  digitalWrite(PIN_LCD_RD, HIGH);
  lcd.init();
  lcd.setRotation(1);
  lcd.setBrightness(200);
  lcd.fillScreen(TFT_BLACK);
  canvas.setPsram(true);
  canvas.setColorDepth(16);
  canvas.createSprite(320, 170);
  buildTables();
}

void displaySplash(const char* line1, const char* line2) {
  canvas.fillScreen(TFT_BLACK);
  canvas.setTextDatum(middle_center);
  canvas.setFont(&fonts::FreeSansBold18pt7b);
  canvas.setTextColor(0xFD20);
  canvas.drawString(HW_NAME, 160, 60);
  canvas.setFont(&fonts::Font2);
  canvas.setTextColor(TFT_LIGHTGREY);
  canvas.drawString(line1, 160, 105);
  canvas.drawString(line2, 160, 125);
  canvas.setTextDatum(top_left);
  canvas.pushSprite(0, 0);
}

// Smoothed display range so auto-scaling does not flicker. The web view
// uses the same numbers, so the browser and the LCD always agree.
static volatile float viewLo = 20, viewHi = 35;

void displayRange(float& lo, float& hi) {
  if (settings.rangeAuto) { lo = viewLo; hi = viewHi; }
  else { lo = settings.rangeLo; hi = settings.rangeHi < settings.rangeLo + 0.5f ? settings.rangeLo + 0.5f : settings.rangeHi; }
}

static void drawImage(const ThermalFrame& f) {
  float lo, hi;
  if (settings.rangeAuto) {
    float tlo = f.tmin, thi = f.tmax;
    if (thi - tlo < 2) { float m = (thi + tlo) / 2; tlo = m - 1; thi = m + 1; }
    viewLo += (tlo - viewLo) * 0.3f;
    viewHi += (thi - viewHi) * 0.3f;
    lo = viewLo; hi = viewHi;
  } else {
    lo = settings.rangeLo; hi = settings.rangeHi;
    if (hi - lo < 0.5f) hi = lo + 0.5f;
  }
  float k = 255.0f / (hi - lo);

  // Map every source pixel to 0..255 once, then interpolate bytes.
  static uint8_t q[MLX_PIXELS];
  for (int i = 0; i < MLX_PIXELS; i++) {
    float v = (f.t[i] - lo) * k;
    q[i] = v < 0 ? 0 : v > 255 ? 255 : (uint8_t)v;
  }

  uint16_t* buf = (uint16_t*)canvas.getBuffer();
  for (int y = 0; y < IMG_H; y++) {
    const uint8_t* r0 = q + yi0[y] * MLX_W;
    const uint8_t* r1 = q + yi1[y] * MLX_W;
    uint16_t wy = yw[y];
    uint16_t* row = buf + (y + IMG_Y) * 320;
    for (int x = 0; x < IMG_W; x++) {
      uint16_t wx = xw[x];
      uint32_t a = r0[xi0[x]] * (255 - wx) + r0[xi1[x]] * wx;
      uint32_t b = r1[xi0[x]] * (255 - wx) + r1[xi1[x]] * wx;
      row[x] = lut[(a * (255 - wy) + b * wy) / 65025];
    }
  }

  // Centre crosshair.
  int cx = IMG_W / 2, cy = IMG_Y + IMG_H / 2;
  canvas.drawFastHLine(cx - 8, cy, 6, TFT_WHITE);
  canvas.drawFastHLine(cx + 3, cy, 6, TFT_WHITE);
  canvas.drawFastVLine(cx, cy - 8, 6, TFT_WHITE);
  canvas.drawFastVLine(cx, cy + 3, 6, TFT_WHITE);

  // Colour bar with the range in use.
  int bx = SIDE_X, by = 118, bw = SIDE_W - 4;
  for (int i = 0; i < bw; i++) {
    uint16_t c = lut[i * 255 / (bw - 1)];
    canvas.drawFastVLine(bx + i, by, 8, (c >> 8) | (c << 8));
  }
  canvas.setFont(&fonts::Font0);
  canvas.setTextColor(TFT_LIGHTGREY);
  canvas.setCursor(bx, by + 10);
  canvas.printf("%.0f", lo);
  canvas.setTextDatum(top_right);
  char s[12];
  snprintf(s, sizeof s, "%.0f%s", hi, settings.rangeAuto ? "" : "*");
  canvas.drawString(s, bx + bw, by + 10);
  canvas.setTextDatum(top_left);
}

static void readout(int y, const char* label, float v, uint16_t color) {
  canvas.setFont(&fonts::Font0);
  canvas.setTextColor(TFT_DARKGREY);
  canvas.drawString(label, SIDE_X, y);
  canvas.setFont(&fonts::Font4);
  canvas.setTextColor(color);
  char s[16];
  snprintf(s, sizeof s, "%.1f", v);
  canvas.drawString(s, SIDE_X, y + 9);
}

static void drawSide(const ThermalFrame& f, bool haveFrame) {
  canvas.fillRect(SIDE_X - 4, 0, SIDE_W + 4, 170, TFT_BLACK);
  if (haveFrame) {
    readout(0, "MAX C", f.tmax, 0xFB00);
    readout(38, "CENTER", f.tcenter, TFT_WHITE);
    readout(76, "MIN C", f.tmin, 0x4D7F);
  }
  canvas.setFont(&fonts::Font0);
  canvas.setTextColor(TFT_DARKGREY);
  canvas.setCursor(SIDE_X, 140);
  canvas.printf("%s %.1ffps", PALETTES[settings.palette % PALETTE_COUNT].name, f.fps);
  canvas.setCursor(SIDE_X, 151);
  canvas.setTextColor(netIsConnected() ? TFT_GREEN : bleIsAdvertising() ? TFT_CYAN : TFT_ORANGE);
  canvas.print(netStatusLine());
  canvas.setCursor(SIDE_X, 161);
  canvas.setTextColor(TFT_DARKGREY);
  canvas.print(netStatusLine2());
}

static void drawNoSensor() {
  canvas.fillRect(0, 0, IMG_W + 2, 170, TFT_BLACK);
  canvas.setFont(&fonts::Font2);
  canvas.setTextColor(TFT_ORANGE);
  canvas.setCursor(6, 40);
  canvas.printf("MLX90640 %s", thermalStateText());
  canvas.setTextColor(TFT_LIGHTGREY);
  canvas.setCursor(6, 64);
  canvas.printf("expected at 0x%02X on", MLX_I2C_ADDR);
  canvas.setCursor(6, 82);
  canvas.printf("SDA %d / SCL %d", thermalSda(), thermalScl());
  canvas.setCursor(6, 110);
  canvas.print("serial: i2c scan");
}

void displayTask(void*) {
  static ThermalFrame f;
  bool have = false;
  uint32_t seq = 0, lastSide = 0;
  memset(&f, 0, sizeof f);
  for (;;) {
    if (paletteDirty || lutFor != settings.palette) {
      paletteDirty = false;
      lutFor = settings.palette;
      paletteBuildLut(settings.palette, lut);
    }
    bool fresh = thermalCopy(f, seq);
    if (fresh) {
      seq = f.seq;
      have = true;
    }
    uint32_t now = millis();
    if (fresh || now - lastSide > 500) {
      lastSide = now;
      if (thermalState() == SensorState::Running && have) drawImage(f);
      else drawNoSensor();
      drawSide(f, have);
      canvas.pushSprite(0, 0);
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}
