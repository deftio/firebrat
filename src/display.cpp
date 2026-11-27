#include "display.h"
#include "config.h"
#if FB_DISPLAY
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

// Upscaling is separable with 4 taps per axis; nearest and bilinear just
// leave some taps at weight 0. Rebuilt when the interpolation setting changes.
struct Taps { uint8_t i[4]; float w[4]; };
static Taps tx[IMG_W], ty[IMG_H];
static uint8_t tapsFor = 255;

static void buildAxis(Taps* t, int outN, int srcN) {
  for (int o = 0; o < outN; o++) {
    float f = (o + 0.5f) / SCALE - 0.5f;   // source coordinate of this output pixel's centre
    int base = (int)floorf(f);
    float u = f - base;
    float w[4] = {0, 0, 0, 0};
    switch (settings.interp) {
      case 0: w[u < 0.5f ? 1 : 2] = 1; break;              // nearest
      case 1: w[1] = 1 - u; w[2] = u; break;               // bilinear
      default: {                                           // bicubic (Catmull-Rom)
        float u2 = u * u, u3 = u2 * u;
        w[0] = (-u3 + 2 * u2 - u) / 2;
        w[1] = (3 * u3 - 5 * u2 + 2) / 2;
        w[2] = (-3 * u3 + 4 * u2 + u) / 2;
        w[3] = (u3 - u2) / 2;
      }
    }
    for (int k = 0; k < 4; k++) {
      int idx = base - 1 + k;
      t[o].i[k] = idx < 0 ? 0 : idx >= srcN ? srcN - 1 : idx;
      t[o].w[k] = w[k];
    }
  }
}

static void buildTables() {
  buildAxis(tx, IMG_W, MLX_W);
  buildAxis(ty, IMG_H, MLX_H);
  tapsFor = settings.interp;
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
  canvas.drawString(FB_NAME, 160, 60);
  canvas.setFont(&fonts::Font2);
  canvas.setTextColor(TFT_LIGHTGREY);
  canvas.drawString(line1, 160, 105);
  canvas.drawString(line2, 160, 125);
  canvas.setTextDatum(top_left);
  canvas.pushSprite(0, 0);
}

static volatile uint32_t drawUs = 0, pushUs = 0;
uint32_t displayDrawUs() { return drawUs; }
uint32_t displayPushUs() { return pushUs; }

static void drawImage(const ThermalFrame& f) {
  float lo = f.lo, hi = f.hi;
  float k = 255.0f / (hi - lo);
  if (tapsFor != settings.interp) buildTables();

  // Horizontal pass on the 24 source rows (values in 0..255 palette units),
  // then the vertical pass straight into the sprite.
  static float q[MLX_PIXELS];
  static float (*hrow)[IMG_W] = nullptr;   // 21 KB, in PSRAM
  if (!hrow) hrow = (float(*)[IMG_W])ps_malloc(sizeof(float) * MLX_H * IMG_W);
  for (int i = 0; i < MLX_PIXELS; i++) q[i] = (f.t[i] - lo) * k;
  for (int y = 0; y < MLX_H; y++) {
    const float* r = q + y * MLX_W;
    for (int x = 0; x < IMG_W; x++) {
      const Taps& t = tx[x];
      hrow[y][x] = r[t.i[0]] * t.w[0] + r[t.i[1]] * t.w[1] + r[t.i[2]] * t.w[2] + r[t.i[3]] * t.w[3];
    }
  }
  uint16_t* buf = (uint16_t*)canvas.getBuffer();
  for (int y = 0; y < IMG_H; y++) {
    const Taps& t = ty[y];
    const float *r0 = hrow[t.i[0]], *r1 = hrow[t.i[1]], *r2 = hrow[t.i[2]], *r3 = hrow[t.i[3]];
    uint16_t* row = buf + (y + IMG_Y) * 320;
    for (int x = 0; x < IMG_W; x++) {
      float v = r0[x] * t.w[0] + r1[x] * t.w[1] + r2[x] * t.w[2] + r3[x] * t.w[3];
      row[x] = lut[v <= 0 ? 0 : v >= 255 ? 255 : (int)v];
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
  canvas.printf("%.1ffps %s", f.fps, INTERP_NAMES[settings.interp % 3]);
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
      uint32_t t0 = micros();
      if (thermalState() == SensorState::Running && have) drawImage(f);
      else drawNoSensor();
      drawSide(f, have);
      uint32_t t1 = micros();
      canvas.pushSprite(0, 0);
      uint32_t t2 = micros();
      drawUs = (drawUs * 7 + (t1 - t0)) / 8;
      pushUs = (pushUs * 7 + (t2 - t1)) / 8;
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

#else  // !FB_DISPLAY: no screen, keep the calls harmless

void displayBegin() {}
void displaySplash(const char*, const char*) {}
void displayTask(void*) { vTaskDelete(nullptr); }
void displayInvalidatePalette() {}
uint32_t displayDrawUs() { return 0; }
uint32_t displayPushUs() { return 0; }

#endif  // FB_DISPLAY
