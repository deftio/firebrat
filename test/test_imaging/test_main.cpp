// Host unit tests for src/imaging.cpp (pio test -e native).
// These pin down the behaviour the camera, the browser painter and the host
// renderer must share: palettes, interpolation, denoise, frame encoding.
#include <math.h>
#include <string.h>
#include <string>
#include <unity.h>
#include "imaging.h"

static const int W = 32, H = 24, N = W * H;

void setUp() {}
void tearDown() {}

// ---------------- helpers ----------------
static std::string b64decode(const std::string& s) {
  static const std::string A = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out;
  int val = 0, bits = -8;
  for (char c : s) {
    if (c == '=') break;
    val = (val << 6) + (int)A.find(c);
    bits += 6;
    if (bits >= 0) { out += (char)((val >> bits) & 0xff); bits -= 8; }
  }
  return out;
}

static std::string field(const std::string& msg, const char* key) {   // 'key':'value' or 'key':value
  std::string k = std::string("'") + key + "':";
  size_t p = msg.find(k);
  if (p == std::string::npos) return "";
  p += k.size();
  if (msg[p] == '\'') { size_t e = msg.find('\'', p + 1); return msg.substr(p + 1, e - p - 1); }
  size_t e = msg.find_first_of(",}", p);
  return msg.substr(p, e - p);
}

// ---------------- names and lookups ----------------
static void test_names() {
  TEST_ASSERT_EQUAL(0, paletteIndex("iron"));
  TEST_ASSERT_EQUAL(0, paletteIndex("IRON"));
  TEST_ASSERT_EQUAL(4, paletteIndex("arctic"));
  TEST_ASSERT_EQUAL(-1, paletteIndex("plasma"));
  TEST_ASSERT_EQUAL(-1, paletteIndex(nullptr));
  TEST_ASSERT_EQUAL(5, PALETTE_COUNT);
  TEST_ASSERT_EQUAL(2, interpIndex("bicubic"));
  TEST_ASSERT_EQUAL(-1, interpIndex("lanczos"));
  TEST_ASSERT_EQUAL(1, medianIndex("cross"));
  TEST_ASSERT_EQUAL(2, medianIndex("3x3"));
}

static void test_rates() {
  TEST_ASSERT_EQUAL(6, rateIdxFromHz(32));   // 16 fps
  TEST_ASSERT_EQUAL(5, rateIdxFromHz(16));   // 8 fps
  TEST_ASSERT_EQUAL(-1, rateIdxFromHz(24));  // 12 fps is not a sensor rate
  TEST_ASSERT_EQUAL(-1, rateIdxFromHz(64));  // 32 fps was dropped: half-frames cannot be read in time
  TEST_ASSERT_EQUAL_FLOAT(32, rateHz(6));
  TEST_ASSERT_EQUAL_FLOAT(8, rateHz(99));    // out of range falls back to 8 Hz
}

static void test_palette_ends() {
  for (int p = 0; p < PALETTE_COUNT; p++) {
    uint8_t r, g, b;
    uint32_t first = PALETTES[p].stops[0], last = PALETTES[p].stops[PALETTES[p].count - 1];
    paletteRgb(p, 0, r, g, b);
    TEST_ASSERT_EQUAL_HEX32(first, (uint32_t)r << 16 | g << 8 | b);
    paletteRgb(p, 255, r, g, b);
    TEST_ASSERT_EQUAL_HEX32(last, (uint32_t)r << 16 | g << 8 | b);
  }
  uint8_t r, g, b;
  paletteRgb(paletteIndex("gray"), 128, r, g, b);
  TEST_ASSERT_INT_WITHIN(1, 128, r);
  TEST_ASSERT_TRUE(r == g && g == b);
}

static void test_lut_is_swapped_rgb565() {
  uint16_t lut[256];
  paletteBuildLut(paletteIndex("gray"), lut);
  TEST_ASSERT_EQUAL_HEX16(0x0000, lut[0]);
  TEST_ASSERT_EQUAL_HEX16(0xffff, lut[255]);
  uint16_t c = (uint16_t)((lut[200] >> 8) | (lut[200] << 8));   // un-swap
  TEST_ASSERT_EQUAL((200 & 0xf8) >> 3, c >> 11);                  // red channel of gray 200
}

// ---------------- upscaling ----------------
static void test_taps_sum_to_one() {
  Taps t[W * 10];
  for (uint8_t m = 0; m < 3; m++) {
    buildAxis(t, W * 10, W, 10, m);
    for (int o = 0; o < W * 10; o++) {
      float s = t[o].w[0] + t[o].w[1] + t[o].w[2] + t[o].w[3];
      TEST_ASSERT_FLOAT_WITHIN(1e-5f, 1.0f, s);
      for (int k = 0; k < 4; k++) TEST_ASSERT_TRUE(t[o].i[k] < W);
    }
  }
}

static float sample(const Taps& t, const float* src) {
  return src[t.i[0]] * t.w[0] + src[t.i[1]] * t.w[1] + src[t.i[2]] * t.w[2] + src[t.i[3]] * t.w[3];
}

static void test_nearest_picks_real_pixels() {
  float src[W];
  for (int i = 0; i < W; i++) src[i] = (float)i * 3 + 1;
  Taps t[W * 7];
  buildAxis(t, W * 7, W, 7, 0);
  for (int o = 0; o < W * 7; o++) TEST_ASSERT_EQUAL_FLOAT(src[o / 7], sample(t[o], src));
}

static void test_bilinear_and_bicubic_reproduce_a_ramp() {
  // Both are exact on a straight line away from the clamped edges.
  float src[W];
  for (int i = 0; i < W; i++) src[i] = 20.0f + 0.5f * i;
  for (uint8_t m = 1; m <= 2; m++) {
    Taps t[W * 10];
    buildAxis(t, W * 10, W, 10, m);
    for (int o = 25; o < W * 10 - 25; o++) {
      float f = (o + 0.5f) / 10 - 0.5f;
      TEST_ASSERT_FLOAT_WITHIN(1e-4f, 20.0f + 0.5f * f, sample(t[o], src));
    }
  }
}

static void test_bicubic_hits_source_values_at_pixel_centres() {
  float src[W];
  for (int i = 0; i < W; i++) src[i] = (float)((i * 37) % 11);
  Taps t[W * 10];
  buildAxis(t, W * 10, W, 10, 2);
  // Output pixel o sits on source centre i when (o + 0.5) / 10 - 0.5 == i: o = 10 i + 4.5, so check
  // the two neighbours average to it within the curve's local slope.
  for (int i = 2; i < W - 2; i++) {
    float mid = (sample(t[10 * i + 4], src) + sample(t[10 * i + 5], src)) / 2;
    TEST_ASSERT_FLOAT_WITHIN(0.6f, src[i], mid);
  }
}

// ---------------- denoise ----------------
static void test_chess_fix_removes_checkerboard() {
  float t[N];
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) t[y * W + x] = 25.0f + (((x + y) & 1) ? -0.4f : 0.4f);
  float removed = chessFix(t, W, H);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.4f, removed);
  for (int i = 0; i < N; i++) TEST_ASSERT_FLOAT_WITHIN(1e-4f, 25.0f, t[i]);
}

static void test_chess_fix_leaves_a_smooth_scene_alone() {
  float t[N];
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) t[y * W + x] = 20.0f + 0.3f * x + 0.2f * y;
  float before = t[N / 2 + 7];
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 0.0f, chessFix(t, W, H));
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, before, t[N / 2 + 7]);
}

static void test_temporal_averages_noise_and_follows_motion() {
  float state[4], t[4];
  bool primed = false;
  float frames[][4] = {{25, 25, 25, 25}, {25.4f, 24.6f, 25, 31}, {24.7f, 25.3f, 25, 31}};
  memcpy(t, frames[0], sizeof t);
  temporalFilter(t, state, 4, 0.25f, 2.0f, primed);
  TEST_ASSERT_TRUE(primed);
  TEST_ASSERT_EQUAL_FLOAT(25, t[0]);   // the first frame primes the state
  memcpy(t, frames[1], sizeof t);
  temporalFilter(t, state, 4, 0.25f, 2.0f, primed);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 25.1f, t[0]);   // small change: blended by alpha
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 24.9f, t[1]);
  TEST_ASSERT_EQUAL_FLOAT(31, t[3]);              // +6 C is motion: taken at once, no smear
  memcpy(t, frames[2], sizeof t);
  temporalFilter(t, state, 4, 0.25f, 2.0f, primed);
  TEST_ASSERT_TRUE(fabsf(t[0] - 25) < 0.2f && fabsf(t[1] - 25) < 0.2f);   // jitter stays damped
}

static void test_tuning_per_rate() {
  DenoiseTuning t16 = tuningForRate(6), t8 = tuningForRate(5), t4 = tuningForRate(4);
  TEST_ASSERT_TRUE(t16.alpha < t8.alpha && t8.alpha < t4.alpha);     // faster: blend less per frame
  TEST_ASSERT_TRUE(t16.follow > t8.follow && t8.follow >= t4.follow);  // noisier: higher motion threshold
}

static void test_median_removes_a_hot_pixel() {
  for (uint8_t mode = 1; mode <= 2; mode++) {
    float in[N], out[N];
    for (int i = 0; i < N; i++) in[i] = 24.0f;
    in[10 * W + 10] = 40.0f;
    medianFilter(in, out, W, H, mode);
    TEST_ASSERT_EQUAL_FLOAT(24.0f, out[10 * W + 10]);
  }
}

static void test_cross_keeps_a_one_pixel_line_3x3_does_not() {
  // Why cross is the default: a wire or a crack one pixel wide survives it.
  float in[N], cross[N], box[N];
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) in[y * W + x] = x == 16 ? 35.0f : 24.0f;
  medianFilter(in, cross, W, H, 1);
  medianFilter(in, box, W, H, 2);
  TEST_ASSERT_EQUAL_FLOAT(35.0f, cross[12 * W + 16]);
  TEST_ASSERT_EQUAL_FLOAT(24.0f, box[12 * W + 16]);
}

// ---------------- frame encoding ----------------
// Where a value lands in the palette, 0 (dark end) to 1 (bright end).
static float palettePos(float v, float lo, float hi) { return (v - lo) / (hi - lo); }

// Where the scene's pixels land with auto range: positions of mn and mx (0 = dark end, 1 = bright).
struct Placed { float lo, hi, at_mn, at_mx; };
static Placed placed(float mn, float mx) {
  Placed p;
  autoRange(mn, mx, p.lo, p.hi);
  p.at_mn = palettePos(mn, p.lo, p.hi);
  p.at_mx = palettePos(mx, p.lo, p.hi);
  return p;
}

static void test_auto_range_never_clips_the_scene() {
  const float scenes[][2] = {{-25, -15}, {-18, 5}, {2, 22}, {20.5f, 21.5f}, {20, 34}, {22, 70}, {150, 300}};
  for (auto& s : scenes) {
    Placed p = placed(s[0], s[1]);
    TEST_ASSERT_TRUE(p.lo <= s[0] && p.hi >= s[1]);
    TEST_ASSERT_TRUE(p.hi - p.lo >= AUTO_MIN_SPAN - 0.001f);
  }
}

static void test_auto_range_shows_cold_dark() {
  // Regression: pointing at something cold made the screen bright (pure min/max stretch put the
  // scene mid-palette, which is white in arctic).
  TEST_ASSERT_TRUE(placed(4.8f, 5.2f).at_mx <= 0.25f);    // a uniformly cold view
  TEST_ASSERT_TRUE(placed(-18, -10).at_mx <= 0.25f);       // inside a freezer
  TEST_ASSERT_TRUE(placed(2, 22).at_mn <= 0.05f);          // ice water in a room: the ice is the darkest
  // Regression (hardware check, 2026-11-30): a cool view (a window, an open fridge) came out pale blue
  // in arctic with a 0-45 deg C scale. Its middle must sit near the dark end.
  Placed cool = placed(12, 18);
  TEST_ASSERT_TRUE(palettePos(15, cool.lo, cool.hi) <= 0.2f);
}

static void test_auto_range_shows_hot_bright() {
  TEST_ASSERT_TRUE(placed(44.6f, 45.4f).at_mn >= 0.85f);   // a uniformly hot surface
  TEST_ASSERT_TRUE(placed(22, 70).at_mx >= 0.99f);         // coffee in a room: the coffee is the brightest
  TEST_ASSERT_TRUE(placed(22, 70).at_mn <= 0.3f);          // ...and the room stays dark
}

static void test_auto_range_puts_room_temperature_low_and_keeps_contrast() {
  Placed wall = placed(20.5f, 21.5f);
  float mid = palettePos(21.0f, wall.lo, wall.hi);
  TEST_ASSERT_TRUE(mid > 0.2f && mid < 0.4f);
  Placed hand = placed(22, 34);                             // a hand in front of a room
  TEST_ASSERT_TRUE(hand.at_mx - hand.at_mn >= 0.35f);       // still clearly brighter than the room
  TEST_ASSERT_TRUE(hand.at_mx >= 0.75f);
}

static void test_auto_range_is_continuous() {
  float lo1, hi1, lo2, hi2;
  autoRange(20.0f, 20.0f + AUTO_MIN_SPAN, lo1, hi1);       // where widening stops
  autoRange(20.0f, 20.0f + AUTO_MIN_SPAN - 0.01f, lo2, hi2);
  TEST_ASSERT_FLOAT_WITHIN(0.02f, lo1, lo2);
  TEST_ASSERT_FLOAT_WITHIN(0.02f, hi1, hi2);
}

static void test_robust_span_ignores_a_few_outlier_pixels() {
  float t[768];
  for (int i = 0; i < 768; i++) t[i] = 26.0f + (i % 7) * 0.4f;   // 26.0 .. 28.4
  t[100] = 33.0f; t[200] = 23.9f;                                // one noisy pixel each way (seen on hardware)
  float lo, hi;
  robustSpan(t, 768, lo, hi);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 26.0f, lo);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 28.4f, hi);
  for (int i = 0; i < 40; i++) t[300 + i] = 60.0f;              // a real hot object (40 pixels) still counts
  robustSpan(t, 768, lo, hi);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 60.0f, hi);
}

static void test_range_follow_ignores_jitter_and_glides_to_a_real_change() {
  // Regression: the range chased every frame (30% a frame), so it jumped with noise and scene edges.
  RangeFollow r;
  followRange(r, 20.0f, 30.0f, 0.06f);
  for (int i = 0; i < 50; i++) followRange(r, 20.0f + (i % 2 ? 0.4f : -0.4f), 30.0f + (i % 2 ? -0.4f : 0.4f), 0.06f);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 20.0f, r.lo);                // jitter inside the dead band: no change
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 30.0f, r.hi);
  followRange(r, 10.0f, 30.0f, 0.06f);                           // a real change: no jump in one frame
  TEST_ASSERT_TRUE(r.lo > 18.5f);
  for (int i = 0; i < 50; i++) followRange(r, 10.0f, 30.0f, 0.06f);   // ...and there within ~3 s
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 10.0f, r.lo);
}

static void test_range_follow_is_the_same_at_any_frame_rate() {
  RangeFollow slow, fast;
  followRange(slow, 20, 30, 0.25f);
  followRange(fast, 20, 30, 0.0625f);
  for (int i = 0; i < 4; i++) followRange(slow, 25, 40, 0.25f);   // 1 s at 4 fps
  for (int i = 0; i < 16; i++) followRange(fast, 25, 40, 0.0625f); // 1 s at 16 fps
  TEST_ASSERT_FLOAT_WITHIN(0.05f, slow.hi, fast.hi);
  TEST_ASSERT_FLOAT_WITHIN(0.05f, slow.lo, fast.lo);
}

static void test_base64_vectors() {
  std::string s;
  base64Append((const uint8_t*)"Man", 3, s);
  base64Append((const uint8_t*)"Ma", 2, s);
  base64Append((const uint8_t*)"M", 1, s);
  TEST_ASSERT_EQUAL_STRING("TWFuTWE=TQ==", s.c_str());
}

static void fill_scene(float* t) {
  for (int i = 0; i < N; i++) t[i] = 22.0f + (float)((i * 7919) % 1500) / 100.0f;   // 22.00 .. 36.99
  t[5] = -12.34f;   // below zero round-trips too
}

static void test_full_frame_roundtrip() {
  float t[N];
  fill_scene(t);
  std::string m = frameCall(t, W, H, 42, "iron", "bicubic", 22.1f, 30.3f, false);
  TEST_ASSERT_EQUAL(0, m.rfind("r{'v':1,'type':'call','name':'thermal','args':[{", 0));
  TEST_ASSERT_EQUAL_STRING("'}]}", m.substr(m.size() - 4).c_str());
  TEST_ASSERT_EQUAL_STRING("42", field(m, "seq").c_str());
  TEST_ASSERT_EQUAL_STRING("iron", field(m, "pal").c_str());
  TEST_ASSERT_EQUAL_STRING("22.10", field(m, "lo").c_str());
  std::string px = b64decode(field(m, "px"));
  TEST_ASSERT_EQUAL(N * 2, (int)px.size());
  for (int i = 0; i < N; i++) {
    int16_t c = (int16_t)((uint8_t)px[2 * i] | ((uint8_t)px[2 * i + 1] << 8));
    TEST_ASSERT_FLOAT_WITHIN(0.006f, t[i], c / 100.0f);
  }
}

static void test_compact_frame_roundtrip() {
  float t[N];
  fill_scene(t);
  std::string m = frameCall(t, W, H, 7, "hot", "nearest", 20, 30, true);
  float qlo = (float)atof(field(m, "qlo").c_str()), qhi = (float)atof(field(m, "qhi").c_str());
  TEST_ASSERT_FLOAT_WITHIN(0.006f, -12.34f, qlo);
  std::string q = b64decode(field(m, "q"));
  TEST_ASSERT_EQUAL(N, (int)q.size());
  float step = (qhi - qlo) / 255;
  for (int i = 0; i < N; i++) TEST_ASSERT_FLOAT_WITHIN(step / 2 + 0.01f, t[i], qlo + (uint8_t)q[i] * step);
  TEST_ASSERT_TRUE(m.size() < 1200);   // about 1 KB: what makes Bluetooth viable
}

static void test_units() {
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 32.0f, tempIn(0, true));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 212.0f, tempIn(100, true));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, -40.0f, tempIn(-40, true));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 36.6f, tempIn(36.6f, false));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 4.5f, deltaIn(2.5f, true));   // a difference has no offset
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 2.5f, deltaIn(2.5f, false));
}

static void test_frame_carries_unit_and_stays_celsius() {
  float t[N];
  fill_scene(t);
  TEST_ASSERT_EQUAL_STRING("C", field(frameCall(t, W, H, 1, "iron", "bicubic", 22, 30, false), "unit").c_str());
  std::string m = frameCall(t, W, H, 1, "iron", "bicubic", 22, 30, false, 'F');
  TEST_ASSERT_EQUAL_STRING("F", field(m, "unit").c_str());
  TEST_ASSERT_EQUAL_STRING("22.00", field(m, "lo").c_str());   // values are still degrees C
  TEST_ASSERT_EQUAL_STRING("F", field(frameCall(t, W, H, 1, "iron", "bicubic", 22, 30, true, 'F'), "unit").c_str());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_names);
  RUN_TEST(test_rates);
  RUN_TEST(test_palette_ends);
  RUN_TEST(test_lut_is_swapped_rgb565);
  RUN_TEST(test_taps_sum_to_one);
  RUN_TEST(test_nearest_picks_real_pixels);
  RUN_TEST(test_bilinear_and_bicubic_reproduce_a_ramp);
  RUN_TEST(test_bicubic_hits_source_values_at_pixel_centres);
  RUN_TEST(test_chess_fix_removes_checkerboard);
  RUN_TEST(test_chess_fix_leaves_a_smooth_scene_alone);
  RUN_TEST(test_temporal_averages_noise_and_follows_motion);
  RUN_TEST(test_tuning_per_rate);
  RUN_TEST(test_median_removes_a_hot_pixel);
  RUN_TEST(test_cross_keeps_a_one_pixel_line_3x3_does_not);
  RUN_TEST(test_auto_range_never_clips_the_scene);
  RUN_TEST(test_auto_range_shows_cold_dark);
  RUN_TEST(test_auto_range_shows_hot_bright);
  RUN_TEST(test_auto_range_puts_room_temperature_low_and_keeps_contrast);
  RUN_TEST(test_auto_range_is_continuous);
  RUN_TEST(test_robust_span_ignores_a_few_outlier_pixels);
  RUN_TEST(test_range_follow_ignores_jitter_and_glides_to_a_real_change);
  RUN_TEST(test_range_follow_is_the_same_at_any_frame_rate);
  RUN_TEST(test_base64_vectors);
  RUN_TEST(test_full_frame_roundtrip);
  RUN_TEST(test_compact_frame_roundtrip);
  RUN_TEST(test_units);
  RUN_TEST(test_frame_carries_unit_and_stays_celsius);
  return UNITY_END();
}
