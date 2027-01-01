// Firebrat imaging core: everything that turns 32x24 temperatures into a
// picture or a message, with no Arduino or hardware dependencies, so the same
// code runs on the camera and in the native unit tests (test/).
//
// Keep in step with docs/thermal.js (browser painter) and tools/firebrat.py
// (host renderer): palettes, interpolation, frame encoding. test/ checks it.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string>

// ---------------- names and lookups ----------------
struct Palette {
  const char* name;
  const uint32_t* stops;  // 0xRRGGBB, evenly spaced
  uint8_t count;
};
extern const Palette PALETTES[];
extern const uint8_t PALETTE_COUNT;
extern const char* const INTERP_NAMES[3];   // nearest, bilinear, bicubic
extern const char* const MEDIAN_NAMES[3];   // off, cross, 3x3

int paletteIndex(const char* name);   // -1 when unknown (case-insensitive)
int interpIndex(const char* name);    // -1 when unknown
int medianIndex(const char* name);    // -1 when unknown

// Sensor refresh index 0..6 = 0.5, 1, 2, 4, 8, 16, 32 Hz (sub-pages). A full
// frame needs two sub-pages, so frames per second are half of this.
float rateHz(uint8_t idx);
int rateIdxFromHz(float hz);          // -1 when not a valid sensor rate

// 256-entry colour table. rgb565 swapped for LovyanGFX sprite buffers.
void paletteRgb(uint8_t idx, int i, uint8_t& r, uint8_t& g, uint8_t& b);
void paletteBuildLut(uint8_t idx, uint16_t lut565swapped[256]);

// ---------------- upscaling ----------------
// Separable 4-tap filter. For output pixel o: value = sum w[k] * src[i[k]].
// Nearest and bilinear leave some taps at weight 0; bicubic is Catmull-Rom.
struct Taps { uint8_t i[4]; float w[4]; };
void buildAxis(Taps* t, int outN, int srcN, int scale, uint8_t interp);

// ---------------- denoise ----------------
struct DenoiseTuning { float alpha, follow; };
DenoiseTuning tuningForRate(uint8_t rateIdx);   // the automatic tuning per frame rate

// Subtract the sensor's chess-pattern offset (mean of t * (-1)^(x+y)).
// Returns the offset that was removed.
float chessFix(float* t, int w, int h);

// Blend each pixel toward its new value; a change bigger than `follow` is
// motion and is taken at once. `primed` false (re)starts from this frame.
void temporalFilter(float* t, float* state, int n, float alpha, float follow, bool& primed);

// Spatial median: mode 1 = cross (5-point), 2 = 3x3. Edges clamp. in != out.
void medianFilter(const float* in, float* out, int w, int h, uint8_t mode);

// ---------------- colour range ----------------
// Auto range: half contrast, half absolute. The window is the scene's own range (a flat scene widened
// to AUTO_MIN_SPAN around its middle) averaged with a fixed scale, AUTO_ABS_LO..AUTO_ABS_HI, and then
// stretched just enough to keep the whole scene in view. So colour follows real temperature (cold
// things dark, hot things bright, room temperature in the lower third), and differences within a scene still
// show. The LCD and every viewer use the result, so they always agree.
#define AUTO_MIN_SPAN  8.0f    // a flatter scene is widened to this, so noise is not stretched
#define AUTO_ABS_LO    15.0f   // the fixed scale: 15 deg C at the dark end (cool things look dark)...
#define AUTO_ABS_HI    42.0f   // ...42 deg C at the bright end (skin is bright, a room stays low)
#define AUTO_CONTRAST  0.5f    // 1 = pure min/max stretch, 0 = the fixed scale only
void autoRange(float mn, float mx, float& lo, float& hi);

// The scene's span for auto range: the AUTO_OUTLIERS coldest and hottest pixels are ignored, so one
// noisy pixel (seen: a single pixel 2-4 deg C off for one frame) cannot move the whole colour scale.
// A real hot or cold spot still shows, at the end colour.
#define AUTO_OUTLIERS  4
void robustSpan(const float* t, int n, float& lo, float& hi);

// Hysteresis for the colour range: an edge moves only once its target is more than AUTO_DEADBAND
// away, then glides to it with time constant AUTO_TAU seconds (the same at 4 and 16 fps).
#define AUTO_DEADBAND  0.5f
#define AUTO_TAU       0.6f
struct RangeFollow { float lo = 0, hi = 0; bool movingLo = false, movingHi = false, primed = false; };
void followRange(RangeFollow& r, float lo, float hi, float dtSeconds);

// ---------------- display units ----------------
// Temperatures are degrees C everywhere in the data (frames, CSV, recordings,
// the console's `frame`/`snap`/`range`); only the numbers people read are shown
// in the chosen unit. A temperature converts with the offset, a difference
// (noise, the motion threshold) without it.
inline float tempIn(float c, bool fahrenheit) { return fahrenheit ? c * 1.8f + 32.0f : c; }
inline float deltaIn(float dc, bool fahrenheit) { return fahrenheit ? dc * 1.8f : dc; }

// ---------------- frame encoding (bwserve `call thermal`) ----------------
void base64Append(const uint8_t* in, size_t n, std::string& out);

// The `call` op that hands one frame to the page's `thermal` remote, in the
// relaxed (r-prefixed, single-quoted) form. Full: 'px' = base64 int16
// centi-degrees, little-endian. Compact (Bluetooth): 'q' = base64 uint8 steps
// between 'qlo' and 'qhi'. Values stay degrees C; 'unit' ('C' or 'F') is how
// the page shows them (hover read-out, snapshot captions).
std::string frameCall(const float* t, int w, int h, uint32_t seq, const char* pal, const char* interp,
                      float lo, float hi, bool compact, char unit = 'C');
