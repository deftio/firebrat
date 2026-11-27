#include "thermal.h"
#include <Wire.h>
#include <Adafruit_MLX90640.h>
#include "settings.h"
#include "display.h"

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
// Timing, for `status`: how long getFrame() takes (both halves: waiting for
// the sensor + I2C + maths), how long our processing takes, and read errors.
static volatile uint32_t perfFrameUs = 0, perfProcUs = 0, perfErrors = 0, perfFrames = 0;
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

// A reset in the middle of a transfer (flashing does this) can leave the
// sensor holding SDA low. Clock it out: up to nine SCL pulses, then a STOP.
static void busRecover(int sdaPin, int sclPin) {
  pinMode(sdaPin, INPUT_PULLUP);
  pinMode(sclPin, OUTPUT_OPEN_DRAIN);
  digitalWrite(sclPin, HIGH);
  delayMicroseconds(5);
  for (int i = 0; i < 9 && digitalRead(sdaPin) == LOW; i++) {
    digitalWrite(sclPin, LOW);
    delayMicroseconds(5);
    digitalWrite(sclPin, HIGH);
    delayMicroseconds(5);
  }
  pinMode(sdaPin, OUTPUT_OPEN_DRAIN);   // STOP: SDA rises while SCL is high
  digitalWrite(sdaPin, LOW);
  delayMicroseconds(5);
  digitalWrite(sdaPin, HIGH);
  delayMicroseconds(5);
  pinMode(sdaPin, INPUT);
  pinMode(sclPin, INPUT);
}

static bool probe(int s, int c) {
  Wire.end();
  busRecover(s, c);
  if (!Wire.begin(s, c, 400000)) return false;
  Wire.beginTransmission(MLX_I2C_ADDR);
  return Wire.endTransmission() == 0;
}

static mlx90640_refreshrate_t rateEnum(uint8_t idx) {
  static const mlx90640_refreshrate_t R[] = {MLX90640_0_5_HZ, MLX90640_1_HZ, MLX90640_2_HZ,
                                             MLX90640_4_HZ, MLX90640_8_HZ, MLX90640_16_HZ,
                                             MLX90640_32_HZ};
  // 64 Hz (32 fps) was tried: half-frames cannot be read in 15.6 ms (about 20%
  // read errors) and noise is ~2.8x the 8 Hz level, so 32 Hz (16 fps) is the top.
  return R[idx < 7 ? idx : 4];
}

static void setClockFor(uint8_t idx) {
  // Above 8 Hz the frame no longer fits in a 400 kHz bus; FM+ needs short wires.
  Wire.setClock(idx >= 5 ? 1000000 : 400000);
}

// ---------------- image quality ----------------
// Pipeline per full frame (32x24):
//   1. chess fix   the sensor reads alternate pixels in two half-frames; their
//                  common offset flips sign every frame. Subtract it.
//   2. temporal    blend each pixel toward its new value; a change bigger than
//                  `follow` is real motion and is taken at once (no smear).
//   3. stats       max / min / center and the colour range, from this image,
//                  so step 4 cannot erase a small hot spot from the readouts.
//   4. median      optional spatial median (cross or 3x3) for the picture.
// Measured noise grows with the refresh rate (about 0.4 C at 4 fps, 0.6 at 8,
// 0.9 at 16), so the automatic tuning keeps `follow` above the noise and the
// averaging time near 1/3 s.
DenoiseTuning thermalTuningFor(uint8_t rateIdx) {
  switch (rateIdx) {
    case 6: return {0.18f, 2.5f};   // 16 fps
    case 5: return {0.25f, 2.0f};   // 8 fps
    case 4: return {0.35f, 1.5f};   // 4 fps
    default: return {0.5f, 1.5f};   // 2 fps and slower
  }
}

DenoiseTuning thermalTuning() {
  if (settings.dnAuto) return thermalTuningFor(settings.rateIdx);
  return {settings.dnAlpha, settings.dnFollow};
}

static void chessFix(float* t) {
  float chess = 0;
  for (int y = 0; y < MLX_H; y++)
    for (int x = 0; x < MLX_W; x++) chess += ((x + y) & 1) ? -t[y * MLX_W + x] : t[y * MLX_W + x];
  chess /= MLX_PIXELS;
  for (int y = 0; y < MLX_H; y++)
    for (int x = 0; x < MLX_W; x++) t[y * MLX_W + x] -= ((x + y) & 1) ? -chess : chess;
}

static void temporal(float* t, float* state, bool& primed) {
  const DenoiseTuning tune = thermalTuning();
  for (int i = 0; i < MLX_PIXELS; i++) {
    if (!primed) state[i] = t[i];
    else {
      float d = t[i] - state[i];
      state[i] += (fabsf(d) < tune.follow ? tune.alpha : 1.0f) * d;
    }
    t[i] = state[i];
  }
  primed = true;
}

static inline float med3(float a, float b, float c) {
  return a > b ? (b > c ? b : (a > c ? c : a)) : (a > c ? a : (b > c ? c : b));
}

static float medianOf(float* v, int n) {   // small n: insertion sort
  for (int i = 1; i < n; i++) {
    float k = v[i];
    int j = i - 1;
    while (j >= 0 && v[j] > k) { v[j + 1] = v[j]; j--; }
    v[j + 1] = k;
  }
  return v[n / 2];
}

static void medianFilter(const float* in, float* out, uint8_t mode) {
  for (int y = 0; y < MLX_H; y++)
    for (int x = 0; x < MLX_W; x++) {
      float v[9];
      int n = 0;
      for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
          if (mode == 1 && dx && dy) continue;   // cross: centre + 4 neighbours
          int yy = y + dy < 0 ? 0 : y + dy >= MLX_H ? MLX_H - 1 : y + dy;
          int xx = x + dx < 0 ? 0 : x + dx >= MLX_W ? MLX_W - 1 : x + dx;
          v[n++] = in[yy * MLX_W + xx];
        }
      out[y * MLX_W + x] = medianOf(v, n);
    }
  (void)med3;
}

// Live noise figures for tuning, on the final image: the mean frame-to-frame
// change per pixel (includes real motion) and the mean difference between
// horizontal neighbours (speckle plus real edges). Both smoothed.
static volatile float noiseTemporal = 0, noiseSpeckle = 0;
float thermalNoiseTemporal() { return noiseTemporal; }
float thermalNoiseSpeckle() { return noiseSpeckle; }

static void measureNoise(const float* img, float* prev, bool& have) {
  float dt = 0, ds = 0;
  for (int y = 0; y < MLX_H; y++)
    for (int x = 0; x < MLX_W; x++) {
      int i = y * MLX_W + x;
      if (have) dt += fabsf(img[i] - prev[i]);
      if (x) ds += fabsf(img[i] - img[i - 1]);
      prev[i] = img[i];
    }
  ds /= (MLX_W - 1) * MLX_H;
  dt /= MLX_PIXELS;
  noiseSpeckle = noiseSpeckle ? noiseSpeckle * 0.85f + ds * 0.15f : ds;
  if (have) noiseTemporal = noiseTemporal ? noiseTemporal * 0.85f + dt * 0.15f : dt;
  have = true;
}

static void readTask(void*) {
  static float raw[MLX_PIXELS];
  static float cur[MLX_PIXELS], filt[MLX_PIXELS], img[MLX_PIXELS], prevImg[MLX_PIXELS];
  bool primed = false, haveNoise = false;
  float viewLo = 20, viewHi = 35;
  bool wasAuto = true;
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
    uint32_t t0 = micros();
    if (mlx.getFrame(raw) != 0) {
      perfErrors++;
      if (++failures > 10) state = SensorState::Error;
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }
    failures = 0;
    state = SensorState::Running;
    uint32_t t1 = micros();
    perfFrameUs = perfFrameUs ? (perfFrameUs * 7 + (t1 - t0)) / 8 : (t1 - t0);
    perfFrames++;

    uint32_t now = millis();
    float dt = (now - lastMs) / 1000.0f;
    lastMs = now;
    if (dt > 0) fps = fps == 0 ? 1 / dt : fps * 0.8f + 0.2f / dt;

    for (int y = 0; y < MLX_H; y++) {
      int sy = settings.flipV ? MLX_H - 1 - y : y;
      for (int x = 0; x < MLX_W; x++) {
        // The sensor's native column order is mirrored relative to the scene.
        int sx = settings.flipH ? x : MLX_W - 1 - x;
        float v = raw[sy * MLX_W + sx];
        if (isnan(v) || v < -60 || v > 400) v = cur[y * MLX_W + x];  // keep last good
        cur[y * MLX_W + x] = v;
      }
    }
    static float out[MLX_PIXELS];
    memcpy(out, cur, sizeof out);
    if (settings.dechess) chessFix(out);
    if (settings.denoise) temporal(out, filt, primed);
    else primed = false;

    // Readouts come from this image, before the median (see the pipeline above).
    float mn = 1e9, mx = -1e9;
    for (int i = 0; i < MLX_PIXELS; i++) {
      if (out[i] < mn) mn = out[i];
      if (out[i] > mx) mx = out[i];
    }
    int cx = MLX_W / 2, cy = MLX_H / 2;
    float center = (out[(cy - 1) * MLX_W + cx - 1] + out[(cy - 1) * MLX_W + cx] +
                    out[cy * MLX_W + cx - 1] + out[cy * MLX_W + cx]) / 4;
    if (settings.median) medianFilter(out, img, settings.median);
    else memcpy(img, out, sizeof img);
    measureNoise(img, prevImg, haveNoise);

    xSemaphoreTake(lock, portMAX_DELAY);
    memcpy(shared.t, img, sizeof shared.t);
    shared.tcenter = center;
    shared.tmin = mn;
    shared.tmax = mx;
    // Colour range: smoothed so auto-scaling does not flicker. The LCD and
    // every browser use these two numbers, so they always agree.
    if (settings.rangeAuto) {
      float tlo = mn, thi = mx;
      if (thi - tlo < 3) { float m = (thi + tlo) / 2; tlo = m - 1.5f; thi = m + 1.5f; }   // a flat scene is not all noise
      if (shared.seq == 0 || !wasAuto) { viewLo = tlo; viewHi = thi; }
      viewLo += (tlo - viewLo) * 0.3f;
      viewHi += (thi - viewHi) * 0.3f;
      shared.lo = viewLo;
      shared.hi = viewHi;
    } else {
      shared.lo = settings.rangeLo;
      shared.hi = settings.rangeHi < settings.rangeLo + 0.5f ? settings.rangeLo + 0.5f : settings.rangeHi;
    }
    wasAuto = settings.rangeAuto;
    uint32_t t2 = micros();
    perfProcUs = perfProcUs ? (perfProcUs * 7 + (t2 - t1)) / 8 : (t2 - t1);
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

  // Saved pins, the T-Display-S3 connectors both ways round, then the
  // Arduino ESP32-S3 default Wire pins (8/9) for generic boards.
  const int cands[][2] = {{settings.sda, settings.scl}, {PIN_I2C_SDA, PIN_I2C_SCL},
                          {PIN_I2C_SCL, PIN_I2C_SDA}, {43, 44}, {44, 43}, {8, 9}};
  bool found = false;
  // The sensor may still be starting up after power-on: give it three rounds.
  for (int attempt = 0; attempt < 3 && !found; attempt++) {
    if (attempt) delay(250);
    for (auto& c : cands) {
      if (c[0] < 0 || c[1] < 0) continue;
      if (probe(c[0], c[1])) {
        sda = c[0];
        scl = c[1];
        found = true;
        break;
      }
    }
  }
  if (!found) {
    Wire.end();
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 400000);
    sda = PIN_I2C_SDA;
    scl = PIN_I2C_SCL;
    state = SensorState::NotFound;
    Serial.printf("MLX90640 not found at 0x%02X (tried SDA/SCL 18/17, 17/18, 43/44, 44/43, 8/9)\n", MLX_I2C_ADDR);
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

void thermalPrintPerf(Print& out) {
  out.printf("  frames:  %.1f fps measured  getFrame %.1f ms  processing %.2f ms  read errors %lu of %lu\n",
             shared.fps, perfFrameUs / 1000.0f, perfProcUs / 1000.0f, (unsigned long)perfErrors,
             (unsigned long)(perfFrames + perfErrors));
#if FB_DISPLAY
  out.printf("  lcd:     render %.1f ms  push %.1f ms\n", displayDrawUs() / 1000.0f, displayPushUs() / 1000.0f);
#endif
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
