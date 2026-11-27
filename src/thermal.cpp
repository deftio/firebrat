#include "thermal.h"
#include <Wire.h>
#include <Adafruit_MLX90640.h>
#include "settings.h"

// ---------------- palettes ----------------
// Keep in step with PALETTES in web/app.js.
static const uint32_t P_IRON[] = {0x000010, 0x2c0a6b, 0x7a0f8a, 0xc22a5a, 0xec5f1f, 0xfba40a, 0xfde16b, 0xffffff};
static const uint32_t P_RAINBOW[] = {0x200060, 0x0000ff, 0x00a0ff, 0x00ff80, 0xa0ff00, 0xffd000, 0xff4000, 0xff0000};
static const uint32_t P_GRAY[] = {0x000000, 0xffffff};
static const uint32_t P_HOT[] = {0x000000, 0x800000, 0xff0000, 0xff8000, 0xffff00, 0xffffff};
static const uint32_t P_ARCTIC[] = {0x000020, 0x0030a0, 0x00a0e0, 0xa0f0ff, 0xffffff, 0xffe080, 0xff8000, 0xc00000};

const Palette PALETTES[] = {
    {"iron", P_IRON, 8},
    {"rainbow", P_RAINBOW, 8},
    {"gray", P_GRAY, 2},
    {"hot", P_HOT, 6},
    {"arctic", P_ARCTIC, 8},
};
const uint8_t PALETTE_COUNT = sizeof(PALETTES) / sizeof(PALETTES[0]);

int paletteIndex(const char* name) {
  for (int i = 0; i < PALETTE_COUNT; i++)
    if (strcasecmp(name, PALETTES[i].name) == 0) return i;
  return -1;
}

void paletteBuildLut(uint8_t idx, uint16_t lut[256]) {
  const Palette& p = PALETTES[idx % PALETTE_COUNT];
  for (int i = 0; i < 256; i++) {
    float pos = i / 255.0f * (p.count - 1);
    int a = (int)pos;
    if (a >= p.count - 1) a = p.count - 2;
    float f = pos - a;
    uint32_t c0 = p.stops[a], c1 = p.stops[a + 1];
    uint8_t r = ((c0 >> 16) & 0xff) * (1 - f) + ((c1 >> 16) & 0xff) * f;
    uint8_t g = ((c0 >> 8) & 0xff) * (1 - f) + ((c1 >> 8) & 0xff) * f;
    uint8_t b = (c0 & 0xff) * (1 - f) + (c1 & 0xff) * f;
    uint16_t c = ((r & 0xf8) << 8) | ((g & 0xfc) << 3) | (b >> 3);
    lut[i] = (c >> 8) | (c << 8);
  }
}

// ---------------- sensor ----------------
static Adafruit_MLX90640 mlx;
static ThermalFrame shared;
static SemaphoreHandle_t lock;
static volatile SensorState state = SensorState::Starting;
static volatile bool rateDirty = false;
static int sda = PIN_I2C_SDA, scl = PIN_I2C_SCL;

SensorState thermalState() { return state; }
int thermalSda() { return sda; }
int thermalScl() { return scl; }
uint32_t thermalSeq() { return shared.seq; }
void thermalApplyRate() { rateDirty = true; }

const char* thermalStateText() {
  switch (state) {
    case SensorState::Starting: return "starting";
    case SensorState::NotFound: return "not found";
    case SensorState::Running: return "running";
    default: return "error";
  }
}

static bool probe(int s, int c) {
  Wire.end();
  if (!Wire.begin(s, c, 400000)) return false;
  Wire.beginTransmission(MLX_I2C_ADDR);
  return Wire.endTransmission() == 0;
}

static mlx90640_refreshrate_t rateEnum(uint8_t idx) {
  static const mlx90640_refreshrate_t R[] = {MLX90640_0_5_HZ, MLX90640_1_HZ, MLX90640_2_HZ,
                                             MLX90640_4_HZ, MLX90640_8_HZ, MLX90640_16_HZ,
                                             MLX90640_32_HZ};
  return R[idx < 7 ? idx : 4];
}

static void setClockFor(uint8_t idx) {
  // Above 8 Hz the frame no longer fits in a 400 kHz bus; FM+ needs short wires.
  Wire.setClock(idx >= 5 ? 1000000 : 400000);
}

static void readTask(void*) {
  static float raw[MLX_PIXELS];
  uint32_t lastMs = millis();
  float fps = 0;
  int failures = 0;
  for (;;) {
    if (rateDirty) {
      rateDirty = false;
      mlx.setRefreshRate(rateEnum(settings.rateIdx));
      setClockFor(settings.rateIdx);
    }
    // getFrame() blocks until both sub-pages have been read.
    if (mlx.getFrame(raw) != 0) {
      if (++failures > 10) state = SensorState::Error;
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }
    failures = 0;
    state = SensorState::Running;

    uint32_t now = millis();
    float dt = (now - lastMs) / 1000.0f;
    lastMs = now;
    if (dt > 0) fps = fps == 0 ? 1 / dt : fps * 0.8f + 0.2f / dt;

    xSemaphoreTake(lock, portMAX_DELAY);
    float mn = 1e9, mx = -1e9;
    for (int y = 0; y < MLX_H; y++) {
      int sy = settings.flipV ? MLX_H - 1 - y : y;
      for (int x = 0; x < MLX_W; x++) {
        // The sensor's native column order is mirrored relative to the scene.
        int sx = settings.flipH ? x : MLX_W - 1 - x;
        float v = raw[sy * MLX_W + sx];
        if (isnan(v) || v < -60 || v > 400) v = shared.t[y * MLX_W + x];  // keep last good
        shared.t[y * MLX_W + x] = v;
        if (v < mn) mn = v;
        if (v > mx) mx = v;
      }
    }
    int cx = MLX_W / 2, cy = MLX_H / 2;
    shared.tcenter = (shared.t[(cy - 1) * MLX_W + cx - 1] + shared.t[(cy - 1) * MLX_W + cx] +
                      shared.t[cy * MLX_W + cx - 1] + shared.t[cy * MLX_W + cx]) / 4;
    shared.tmin = mn;
    shared.tmax = mx;
    shared.ms = now;
    shared.fps = fps;
    shared.seq++;
    xSemaphoreGive(lock);
  }
}

bool thermalCopy(ThermalFrame& out, uint32_t afterSeq) {
  if (shared.seq == afterSeq) return false;
  xSemaphoreTake(lock, portMAX_DELAY);
  memcpy(&out, &shared, sizeof(ThermalFrame));
  xSemaphoreGive(lock);
  return true;
}

void thermalBegin() {
  lock = xSemaphoreCreateMutex();
  memset(&shared, 0, sizeof(shared));

  // Saved pins first, then the T-Display-S3 connectors in both orientations.
  const int cands[][2] = {{settings.sda, settings.scl}, {PIN_I2C_SDA, PIN_I2C_SCL},
                          {PIN_I2C_SCL, PIN_I2C_SDA}, {43, 44}, {44, 43}};
  bool found = false;
  for (auto& c : cands) {
    if (c[0] < 0 || c[1] < 0) continue;
    if (probe(c[0], c[1])) {
      sda = c[0];
      scl = c[1];
      found = true;
      break;
    }
  }
  if (!found) {
    Wire.end();
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 400000);
    sda = PIN_I2C_SDA;
    scl = PIN_I2C_SCL;
    state = SensorState::NotFound;
    Serial.printf("MLX90640 not found at 0x%02X (tried SDA/SCL 18/17, 17/18, 43/44, 44/43)\n", MLX_I2C_ADDR);
    return;
  }
  Serial.printf("MLX90640 found on SDA=%d SCL=%d\n", sda, scl);
  if (!mlx.begin(MLX_I2C_ADDR, &Wire)) {
    state = SensorState::Error;
    Serial.println("MLX90640 begin() failed (EEPROM read)");
    return;
  }
  mlx.setMode(MLX90640_CHESS);
  mlx.setResolution(MLX90640_ADC_18BIT);
  mlx.setRefreshRate(rateEnum(settings.rateIdx));
  setClockFor(settings.rateIdx);
  xTaskCreatePinnedToCore(readTask, "mlx", 8192, nullptr, 3, nullptr, 1);
}

void thermalI2cScan(Print& out) {
  out.printf("I2C scan on SDA=%d SCL=%d:", sda, scl);
  int n = 0;
  for (uint8_t a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      out.printf(" 0x%02X", a);
      n++;
    }
  }
  out.println(n ? "" : " (none)");
}
