#include "imaging.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

// ---------------- palettes ----------------
// Keep in step with PALETTES in docs/thermal.js and tools/firebrat.py.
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
const char* const INTERP_NAMES[3] = {"nearest", "bilinear", "bicubic"};
const char* const MEDIAN_NAMES[3] = {"off", "cross", "3x3"};
static const float RATES[] = {0.5f, 1, 2, 4, 8, 16, 32};

static int indexOf(const char* name, const char* const* names, int n) {
  if (!name) return -1;
  for (int i = 0; i < n; i++)
    if (strcasecmp(name, names[i]) == 0) return i;
  return -1;
}

int paletteIndex(const char* name) {
  for (int i = 0; name && i < PALETTE_COUNT; i++)
    if (strcasecmp(name, PALETTES[i].name) == 0) return i;
  return -1;
}
int interpIndex(const char* name) { return indexOf(name, INTERP_NAMES, 3); }
int medianIndex(const char* name) { return indexOf(name, MEDIAN_NAMES, 3); }

float rateHz(uint8_t idx) { return idx < 7 ? RATES[idx] : 8; }

int rateIdxFromHz(float hz) {
  for (int i = 0; i < 7; i++)
    if (fabsf(RATES[i] - hz) < 0.01f) return i;
  return -1;
}

void paletteRgb(uint8_t idx, int i, uint8_t& r, uint8_t& g, uint8_t& b) {
  const Palette& p = PALETTES[idx % PALETTE_COUNT];
  float pos = i / 255.0f * (p.count - 1);
  int a = (int)pos;
  if (a >= p.count - 1) a = p.count - 2;
  float f = pos - a;
  uint32_t c0 = p.stops[a], c1 = p.stops[a + 1];
  r = (uint8_t)(((c0 >> 16) & 0xff) * (1 - f) + ((c1 >> 16) & 0xff) * f);
  g = (uint8_t)(((c0 >> 8) & 0xff) * (1 - f) + ((c1 >> 8) & 0xff) * f);
  b = (uint8_t)((c0 & 0xff) * (1 - f) + (c1 & 0xff) * f);
}

void paletteBuildLut(uint8_t idx, uint16_t lut[256]) {
  for (int i = 0; i < 256; i++) {
    uint8_t r, g, b;
    paletteRgb(idx, i, r, g, b);
    uint16_t c = ((r & 0xf8) << 8) | ((g & 0xfc) << 3) | (b >> 3);
    lut[i] = (uint16_t)((c >> 8) | (c << 8));
  }
}

// ---------------- upscaling ----------------
void buildAxis(Taps* t, int outN, int srcN, int scale, uint8_t interp) {
  for (int o = 0; o < outN; o++) {
    float f = (o + 0.5f) / scale - 0.5f;   // source coordinate of this output pixel's centre
    int base = (int)floorf(f);
    float u = f - base;
    float w[4] = {0, 0, 0, 0};
    switch (interp) {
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
      t[o].i[k] = (uint8_t)(idx < 0 ? 0 : idx >= srcN ? srcN - 1 : idx);
      t[o].w[k] = w[k];
    }
  }
}

// ---------------- denoise ----------------
// Measured on a real camera: per-pixel noise grows with the refresh rate
// (about 0.4 C at 4 fps, 0.6 at 8, 0.9 at 16). The threshold stays above the
// noise and the averaging time stays near 1/3 s.
DenoiseTuning tuningForRate(uint8_t rateIdx) {
  switch (rateIdx) {
    case 6: return {0.18f, 2.5f};   // 16 fps
    case 5: return {0.25f, 2.0f};   // 8 fps
    case 4: return {0.35f, 1.5f};   // 4 fps
    default: return {0.5f, 1.5f};   // 2 fps and slower
  }
}

float chessFix(float* t, int w, int h) {
  float chess = 0;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) chess += ((x + y) & 1) ? -t[y * w + x] : t[y * w + x];
  chess /= (float)(w * h);
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) t[y * w + x] -= ((x + y) & 1) ? -chess : chess;
  return chess;
}

void temporalFilter(float* t, float* state, int n, float alpha, float follow, bool& primed) {
  for (int i = 0; i < n; i++) {
    if (!primed) state[i] = t[i];
    else {
      float d = t[i] - state[i];
      state[i] += (fabsf(d) < follow ? alpha : 1.0f) * d;
    }
    t[i] = state[i];
  }
  primed = true;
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

void autoRange(float mn, float mx, float& lo, float& hi) {
  float clo = mn, chi = mx;                       // the scene's own range...
  if (chi - clo < AUTO_MIN_SPAN) {                // ...widened when it is flat
    float m = (mn + mx) / 2;
    clo = m - AUTO_MIN_SPAN / 2;
    chi = m + AUTO_MIN_SPAN / 2;
  }
  lo = AUTO_CONTRAST * clo + (1 - AUTO_CONTRAST) * AUTO_ABS_LO;
  hi = AUTO_CONTRAST * chi + (1 - AUTO_CONTRAST) * AUTO_ABS_HI;
  if (lo > mn) lo = mn;                           // never clip the scene: a freezer still shows detail,
  if (hi < mx) hi = mx;                           // a soldering iron still shows its tip
}

void robustSpan(const float* t, int n, float& lo, float& hi) {
  const int k = AUTO_OUTLIERS + 1;              // keep the k coldest and k hottest, sorted
  if (n < 2 * k) {
    lo = hi = t[0];
    for (int i = 1; i < n; i++) { if (t[i] < lo) lo = t[i]; if (t[i] > hi) hi = t[i]; }
    return;
  }
  float cold[k], hot[k];
  int nc = 0, nh = 0;
  for (int i = 0; i < n; i++) {
    float v = t[i];
    if (nc < k || v < cold[nc - 1]) {           // insert into ascending list
      int j = nc < k ? nc++ : k - 1;
      while (j > 0 && cold[j - 1] > v) { cold[j] = cold[j - 1]; j--; }
      cold[j] = v;
    }
    if (nh < k || v > hot[nh - 1]) {            // insert into descending list
      int j = nh < k ? nh++ : k - 1;
      while (j > 0 && hot[j - 1] < v) { hot[j] = hot[j - 1]; j--; }
      hot[j] = v;
    }
  }
  lo = cold[k - 1];
  hi = hot[k - 1];
}

static void followEdge(float& cur, bool& moving, float target, float a) {
  if (fabsf(target - cur) > AUTO_DEADBAND) moving = true;
  if (!moving) return;
  cur += (target - cur) * a;
  if (fabsf(target - cur) < 0.05f) moving = false;
}

void followRange(RangeFollow& r, float lo, float hi, float dt) {
  if (!r.primed) { r.lo = lo; r.hi = hi; r.primed = true; r.movingLo = r.movingHi = false; return; }
  if (dt < 0) dt = 0;
  if (dt > 1) dt = 1;
  float a = 1 - expf(-dt / AUTO_TAU);
  followEdge(r.lo, r.movingLo, lo, a);
  followEdge(r.hi, r.movingHi, hi, a);
}

void medianFilter(const float* in, float* out, int w, int h, uint8_t mode) {
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      float v[9];
      int n = 0;
      for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
          if (mode == 1 && dx && dy) continue;   // cross: centre + 4 neighbours
          int yy = y + dy < 0 ? 0 : y + dy >= h ? h - 1 : y + dy;
          int xx = x + dx < 0 ? 0 : x + dx >= w ? w - 1 : x + dx;
          v[n++] = in[yy * w + xx];
        }
      out[y * w + x] = medianOf(v, n);
    }
}

// ---------------- frame encoding ----------------
static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

void base64Append(const uint8_t* in, size_t n, std::string& out) {
  out.reserve(out.size() + (n + 2) / 3 * 4);
  for (size_t i = 0; i < n; i += 3) {
    uint32_t v = (uint32_t)in[i] << 16 | (i + 1 < n ? (uint32_t)in[i + 1] << 8 : 0) | (i + 2 < n ? in[i + 2] : 0);
    out += B64[(v >> 18) & 63];
    out += B64[(v >> 12) & 63];
    out += i + 1 < n ? B64[(v >> 6) & 63] : '=';
    out += i + 2 < n ? B64[v & 63] : '=';
  }
}

std::string frameCall(const float* t, int w, int h, uint32_t seq, const char* pal, const char* interp,
                      float lo, float hi, bool compact, char unit) {
  char head[280];
  int n = snprintf(head, sizeof head,
                   "r{'v':1,'type':'call','name':'thermal','args':[{'w':%d,'h':%d,'seq':%lu,'pal':'%s',"
                   "'interp':'%s','lo':%.2f,'hi':%.2f,'unit':'%c',",
                   w, h, (unsigned long)seq, pal, interp, lo, hi, unit == 'F' ? 'F' : 'C');
  std::string call(head, n > 0 ? (size_t)n : 0);
  const int count = w * h;
  if (compact) {
    float qlo = 1e9f, qhi = -1e9f;
    for (int i = 0; i < count; i++) { qlo = fminf(qlo, t[i]); qhi = fmaxf(qhi, t[i]); }
    float k = qhi > qlo ? 255.0f / (qhi - qlo) : 0;
    std::string q(count, '\0');
    for (int i = 0; i < count; i++) q[i] = (char)(uint8_t)lroundf((t[i] - qlo) * k);
    char r[64];
    snprintf(r, sizeof r, "'qlo':%.2f,'qhi':%.2f,'q':'", qlo, qhi);
    call += r;
    base64Append((const uint8_t*)q.data(), (size_t)count, call);
  } else {
    std::string px((size_t)count * 2, '\0');
    for (int i = 0; i < count; i++) {
      int16_t c = (int16_t)lroundf(t[i] * 100);   // centi-degrees, little-endian
      px[2 * i] = (char)(c & 0xff);
      px[2 * i + 1] = (char)((c >> 8) & 0xff);
    }
    call += "'px':'";
    base64Append((const uint8_t*)px.data(), px.size(), call);
  }
  call += "'}]}";
  return call;
}
