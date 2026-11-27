#include "net.h"
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <string>
#include "bitwrench.h"
#include "bitwrench_embedded.h"
#include "bwserve.h"
#include "config.h"
#include "display.h"
#include "settings.h"
#include "thermal.h"
#include "web_assets.h"

static AsyncWebServer server(80);
static AsyncEventSource events("/bw/events");

enum class NetState { Idle, Connecting, Connected, Failed };
static volatile NetState netState = NetState::Idle;
static uint32_t connectStarted = 0;
static volatile uint32_t uiRev = 0;      // bumped whenever device-owned controls change
static volatile uint32_t tuneRev = 0;    // bumped when a slider moves (patched, not re-mounted)
static volatile bool mdnsUp = false;

bool netIsConnected() { return WiFi.status() == WL_CONNECTED; }
String netIp() { return netIsConnected() ? WiFi.localIP().toString() : String(""); }
int netClientCount() { return events.count(); }

const char* netStateText() {
  switch (netState) {
    case NetState::Connecting: return "connecting";
    case NetState::Connected: return "connected";
    case NetState::Failed: return "failed";
    default: return "idle";
  }
}

String netStatusLine() {
  if (netIsConnected()) return netIp();
  if (bleSetupOpen()) return "BLE setup";
  if (netState == NetState::Connecting) return "WiFi...";
  if (settings.ssid.isEmpty()) return "no WiFi";
  return "WiFi failed";
}

String netStatusLine2() {
  if (netIsConnected()) return settings.hostname + ".local";
  if (bleSetupOpen()) return bleName();
  return settings.ssid.isEmpty() ? String("serial: help") : settings.ssid.substring(0, 15);
}

// ---------------- WiFi ----------------
static void onWifiEvent(WiFiEvent_t ev, WiFiEventInfo_t) {
  switch (ev) {
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
      netState = NetState::Connected;
      Serial.printf("WiFi connected: http://%s/  (http://%s.local/)\n",
                    WiFi.localIP().toString().c_str(), settings.hostname.c_str());
      uiRev++;   // device panel shows the address
      bleNotifyStatus();
      break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
      if (netState == NetState::Connected) {
        netState = NetState::Connecting;
        connectStarted = millis();
      }
      bleNotifyStatus();
      break;
    default: break;
  }
}

static void startWifi() {
  if (settings.ssid.isEmpty()) {
    netState = NetState::Idle;
    return;
  }
  WiFi.disconnect(true);
  delay(50);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(settings.hostname.c_str());
  WiFi.setAutoReconnect(true);
  WiFi.begin(settings.ssid.c_str(), settings.pass.c_str());
  netState = NetState::Connecting;
  connectStarted = millis();
  Serial.printf("WiFi: connecting to \"%s\"\n", settings.ssid.c_str());
  bleNotifyStatus();
}

void netConnect(const String& ssid, const String& pass) {
  settings.ssid = ssid;
  settings.pass = pass;
  settingsSaveWifi();
  startWifi();
}

void netForget() {
  settingsClearWifi();
  WiFi.disconnect(false, true);   // drop the AP and its stored config, keep the radio on (BLE + scans still work)
  netState = NetState::Idle;
  bleNotifyStatus();
}

// ---------------- bitwrench UI composed on the device ----------------
// The page served from flash is a bootstrap. Everything on it is mounted here,
// in C++ with bitwrench.h, and kept current with patches. Strings that come
// from settings go through bw::escape() so an apostrophe in an SSID cannot
// break the relaxed-JSON frame.
static std::string esc(const String& s) { return bw::escape(s.c_str()); }

#define DEG "\xC2\xB0"   // degree sign, UTF-8

static std::string btn(const char* label, const char* action, bool active, const char* id = nullptr) {
  std::string a = std::string("'class':'bw_bccl_btn bw_bccl_btn_sm ") +
                  (active ? "bw_primary" : "bw_bccl_btn_outline bw_primary") + " bw_act_" + action + "'";
  if (id) a += std::string(",'id':'") + id + "'";
  return bw::taco_attr("button", a, label);
}

static std::string group(const char* title, const std::vector<std::string>& buttons) {
  return bw::nest("div", "fb_group", bw::array({
      bw::taco("div", "fb_group_title", title),
      bw::nest_attr("div", "'class':'bw_bccl_btn_group','role':'group'", bw::array(buttons)),
  }));
}

static std::string card(const char* title, const std::string& body) {
  std::vector<std::string> kids;
  if (title) kids.push_back(bw::taco("h5", "bw_bccl_card_title", title));
  kids.push_back(body);
  return bw::nest("div", "bw_bccl_card", bw::nest("div", "bw_bccl_card_body", bw::array(kids)));
}

// Same shape bw.makeStatCard() produces, with an id on the value to patch.
static std::string stat(const char* label, const char* id) {
  return bw::nest("div", "bw_bccl_statCard bw_stat_card", bw::array({
      bw::taco_attr("div", std::string("'class':'bw_stat_value','id':'") + id + "'", "--"),
      bw::taco("div", "bw_stat_label", label)}));
}

static std::string barStyle() {
  const Palette& p = PALETTES[settings.palette % PALETTE_COUNT];
  std::string g = "'style':'background:linear-gradient(90deg";
  char c[10];
  for (int i = 0; i < p.count; i++) {
    snprintf(c, sizeof c, ",#%06lx", (unsigned long)p.stops[i]);
    g += c;
  }
  return g + ")'";
}

static std::string controlsTaco() {
  std::vector<std::string> pal, rate;
  char act[24], label[12];
  for (int i = 0; i < PALETTE_COUNT; i++) {
    snprintf(act, sizeof act, "pal-%s", PALETTES[i].name);
    pal.push_back(btn(PALETTES[i].name, act, settings.palette == i));
  }
  static const uint8_t rateChoices[] = {3, 4, 5, 6};   // sub-page 4/8/16/32 Hz = 2/4/8/16 fps
  for (uint8_t r : rateChoices) {
    snprintf(act, sizeof act, "rate-%d", r);
    snprintf(label, sizeof label, "%g fps", rateHz(r) / 2);
    rate.push_back(btn(label, act, settings.rateIdx == r));
  }
  std::vector<std::string> interp;
  for (int i = 0; i < 3; i++) {
    snprintf(act, sizeof act, "interp-%s", INTERP_NAMES[i]);
    interp.push_back(btn(INTERP_NAMES[i], act, settings.interp == i));
  }
  return bw::nest_attr("div", "'id':'fb-controls'", bw::array({
      group("Palette", pal),
      group("Interpolation", interp),
      group("Frame rate", rate),
      group("View", {btn("Auto range", "range-auto", settings.rangeAuto),
                     btn("Hold range", "range-hold", !settings.rangeAuto),
                     btn("Flip H", "flip-h", settings.flipH),
                     btn("Flip V", "flip-v", settings.flipV)}),
  }));
}

// Image quality: filters and their live effect. Sliders are patched, never
// re-mounted, so dragging one is not interrupted by its own update.
static std::string slider(const char* label, const char* id, const char* action,
                          float lo, float hi, float step, float value, const char* unit) {
  char attrs[220], val[16], vid[32];
  snprintf(attrs, sizeof attrs,
           "'type':'range','id':'%s','class':'fb_slider bw_act_%s','min':'%g','max':'%g','step':'%g',"
           "'value':'%g','aria-label':'%s'", id, action, lo, hi, step, value, label);
  snprintf(val, sizeof val, "%.2f%s", value, unit);
  snprintf(vid, sizeof vid, "%s-v", id);
  return bw::nest("label", "fb_slider_row", bw::array({
      bw::taco("span", "fb_slider_label", label),
      bw::taco_attr("input", attrs, ""),
      bw::taco_attr("span", std::string("'id':'") + vid + "','class':'fb_slider_value'", val)}));
}

static std::string autoClass() {
  return std::string("'class':'bw_bccl_btn bw_bccl_btn_sm ") +
         (settings.dnAuto ? "bw_primary" : "bw_bccl_btn_outline bw_primary") + " bw_act_dn-auto'";
}

static std::string qualityTaco() {
  DenoiseTuning tu = thermalTuning();
  std::vector<std::string> med;
  char act[24];
  for (int i = 0; i < 3; i++) {
    snprintf(act, sizeof act, "median-%s", MEDIAN_NAMES[i]);
    med.push_back(btn(MEDIAN_NAMES[i], act, settings.median == i));
  }
  return bw::nest_attr("div", "'id':'fb-quality'", bw::array({
      group("Denoise", {btn("Temporal", "dn-temporal", settings.denoise),
                        bw::taco_attr("button", autoClass() + ",'id':'fb-dn-auto'", "Auto-tune"),
                        btn("Chess fix", "dn-chess", settings.dechess)}),
      slider("Blend", "fb-dn-alpha", "dn-alpha", 0.05f, 1.0f, 0.01f, tu.alpha, ""),
      slider("Motion", "fb-dn-follow", "dn-follow", 0.3f, 6.0f, 0.1f, tu.follow, " " DEG "C"),
      group("Median", med),
      bw::nest("div", "fb_noise", bw::array({
          bw::taco("span", "bw_text_muted", "Change/frame"), bw::taco_id("span", "fb-noise", "--"),
          bw::taco("span", "bw_text_muted", "Speckle"), bw::taco_id("span", "fb-speckle", "--")})),
  }));
}

// Slider positions and values, for every viewer, without re-mounting.
static std::string tuneMessage() {
  DenoiseTuning tu = thermalTuning();
  char a[16], f[24], av[48], fv[48];
  snprintf(a, sizeof a, "%.2f", tu.alpha);
  snprintf(f, sizeof f, "%.2f " DEG "C", tu.follow);
  snprintf(av, sizeof av, "'value':'%.2f'", tu.alpha);
  snprintf(fv, sizeof fv, "'value':'%.1f'", tu.follow);
  return bwserve::batch({bwserve::patch("fb-dn-alpha-v", a), bwserve::patch("fb-dn-follow-v", f),
                         bwserve::patch_attr("fb-dn-alpha", "", av), bwserve::patch_attr("fb-dn-follow", "", fv),
                         bwserve::patch_attr("fb-dn-auto", "Auto-tune", autoClass())});
}

static std::string infoRow(const char* label, const char* id, const std::string& value) {
  return bw::nest("div", "fb_info_row", bw::array({
      bw::taco("span", "bw_text_muted", label), bw::taco_id("span", id, value.c_str())}));
}

static std::string infoTaco() {
  return bw::nest("div", "fb_info", bw::array({
      infoRow("Network", "fb-ssid", esc(settings.ssid)),
      infoRow("Address", "fb-ip", netIp().c_str()),
      infoRow("mDNS", "fb-host", esc(settings.hostname + ".local")),
      infoRow("Signal", "fb-rssi", "--"),
      infoRow("Sensor", "fb-sensor", thermalStateText()),
      infoRow("Uptime", "fb-up", "--"),
      infoRow("Free heap", "fb-heap", "--"),
      infoRow("Viewers", "fb-viewers", "--"),
      infoRow("Firmware", "fb-fw", FB_NAME " " FB_VERSION " / bitwrench " BITWRENCH_EMBEDDED_VERSION),
  }));
}

static std::string pageTaco() {
  std::string brand = bw::nest_attr("a", "'href':'./','class':'fb_brand'", bw::array({
      bw::taco_attr("img", "'src':'img/logo.svg','alt':'','width':30,'height':30", ""),
      bw::taco("span", FB_NAME)}));
  std::string navbar = bw::nest("nav", "fb_topbar", bw::nest("div", "bw_bccl_container", brand));

  std::string head = bw::nest("div", "fb_head", bw::array({
      bw::taco("span", "bw_text_muted", "MLX90640 " "\xC2\xB7" " 32" "\xC3\x97" "24 thermal camera"),
      bw::nest("div", "fb_head_right", bw::array({
          bw::taco_attr("span", "'id':'fb-conn','class':'bw_bccl_badge bw_success'", "live"),
          bw::taco_attr("button", "'class':'bw_bccl_btn bw_bccl_btn_sm bw_bccl_btn_outline bw_primary bw_act_theme',"
                                  "'title':'Light or dark','aria-label':'Switch light or dark theme'", "\xE2\x97\x90")}))}));

  std::string stage = bw::nest("div", "fb_stage", bw::array({
      bw::taco_attr("canvas", "'id':'fb-canvas','width':320,'height':240", ""),
      bw::taco("div", "fb_cross", ""),
      bw::taco_attr("div", "'id':'fb-tip','class':'fb_tip'", "")}));

  std::string viewer = card(nullptr, bw::array({
      stage,
      bw::taco_attr("div", "'class':'fb_bar','id':'fb-bar'," + barStyle(), ""),
      bw::nest("div", "fb_scale", bw::array({bw::taco_id("span", "fb-lo", "--"),
                                              bw::taco_id("span", "fb-hi", "--")})),
      bw::nest("div", "fb_tools", bw::array({
          btn("Pause", "pause", false, "fb-pause"),
          btn("Snapshot", "save-png", false),
          btn("CSV", "save-csv", false),
          btn("\xE2\x97\x8F Record video", "rec-video", false, "fb-rec"),
          btn("\xE2\x97\x8F Record data", "rec-data", false, "fb-rec-data")})),
  }));

  std::string side = bw::nest("div", "fb_side", bw::array({
      bw::nest("div", "fb_stats", bw::array({stat("Max " DEG "C", "fb-max"), stat("Center " DEG "C", "fb-ctr"),
                                              stat("Min " DEG "C", "fb-min"), stat("Frames/s", "fb-fps")})),
      card("Controls", bw::nest_attr("div", "'id':'fb-controls-slot'", controlsTaco())),
      card("Image quality", bw::nest_attr("div", "'id':'fb-quality-slot'", qualityTaco())),
      card("Device", infoTaco()),
  }));

  return bw::nest("div", bw::array({
      navbar,
      bw::nest("div", "bw_bccl_container", bw::array({
          head,
          bw::nest("div", "bw_bccl_row bw_row", bw::array({
              bw::nest("div", "bw_bccl_col bw_col_md_7", viewer),
              bw::nest("div", "bw_bccl_col bw_col_md_5", side)})),
      })),
  }));
}

// After a settings change: re-mount the controls (active states) and restyle the bar.
static std::string controlsMessage() {
  return bwserve::batch({bwserve::mount("#fb-controls-slot", controlsTaco()),
                         bwserve::mount("#fb-quality-slot", qualityTaco()),
                         bwserve::patch_attr("fb-bar", "", barStyle())});
}

void netSettingsChanged() { uiRev++; }

// ---------------- frame streaming ----------------
static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static void base64(const uint8_t* in, size_t n, std::string& out) {
  out.reserve(out.size() + (n + 2) / 3 * 4);
  for (size_t i = 0; i < n; i += 3) {
    uint32_t v = in[i] << 16 | (i + 1 < n ? in[i + 1] << 8 : 0) | (i + 2 < n ? in[i + 2] : 0);
    out += B64[(v >> 18) & 63];
    out += B64[(v >> 12) & 63];
    out += i + 1 < n ? B64[(v >> 6) & 63] : '=';
    out += i + 2 < n ? B64[v & 63] : '=';
  }
}

// One SSE frame per thermal frame: a `call` to the page's `thermal` remote,
// plus patches for every number that changed. bwserve.h has no builder for
// `call`, so that op is composed here in the same relaxed form.
// Full frames are int16 centi-degrees ('px'). Compact frames (Bluetooth) are
// 8-bit steps between the frame's own min and max ('q', 'qlo', 'qhi'): about
// 0.05 C per step for a 12 C scene, and 1 KB instead of 2 KB of base64.
static std::string frameMessage(const ThermalFrame& f, bool compact = false) {
  float lo = f.lo, hi = f.hi;
  char head[260];
  int n = snprintf(head, sizeof head,
           "r{'v':1,'type':'call','name':'thermal','args':[{'w':%d,'h':%d,'seq':%lu,'pal':'%s',"
           "'interp':'%s','lo':%.2f,'hi':%.2f,",
           MLX_W, MLX_H, (unsigned long)f.seq, PALETTES[settings.palette % PALETTE_COUNT].name,
           INTERP_NAMES[settings.interp % 3], lo, hi);
  std::string call(head, n);
  if (compact) {
    float qlo = 1e9, qhi = -1e9;
    for (int i = 0; i < MLX_PIXELS; i++) { qlo = fminf(qlo, f.t[i]); qhi = fmaxf(qhi, f.t[i]); }
    float k = qhi > qlo ? 255.0f / (qhi - qlo) : 0;
    uint8_t q[MLX_PIXELS];
    for (int i = 0; i < MLX_PIXELS; i++) q[i] = (uint8_t)lroundf((f.t[i] - qlo) * k);
    char r[64];
    snprintf(r, sizeof r, "'qlo':%.2f,'qhi':%.2f,'q':'", qlo, qhi);
    call += r;
    base64(q, sizeof q, call);
  } else {
    int16_t cdeg[MLX_PIXELS];   // on the stack: the streams run on different tasks
    for (int i = 0; i < MLX_PIXELS; i++) cdeg[i] = (int16_t)lroundf(f.t[i] * 100);  // little-endian
    call += "'px':'";
    base64((const uint8_t*)cdeg, sizeof cdeg, call);
  }
  call += "'}]}";

  char mx[12], mn[12], ct[12], fp[12], l[16], h[24];
  snprintf(mx, sizeof mx, "%.1f", f.tmax);
  snprintf(mn, sizeof mn, "%.1f", f.tmin);
  snprintf(ct, sizeof ct, "%.1f", f.tcenter);
  snprintf(fp, sizeof fp, "%.1f", f.fps);
  snprintf(l, sizeof l, "%.1f " DEG "C", lo);
  snprintf(h, sizeof h, "%.1f " DEG "C%s", hi, settings.rangeAuto ? "" : " (held)");
  char nz[16], sp[16];
  snprintf(nz, sizeof nz, "%.2f " DEG "C", thermalNoiseTemporal());
  snprintf(sp, sizeof sp, "%.2f " DEG "C", thermalNoiseSpeckle());
  return bwserve::batch({call, bwserve::patch("fb-max", mx), bwserve::patch("fb-min", mn),
                         bwserve::patch("fb-ctr", ct), bwserve::patch("fb-fps", fp),
                         bwserve::patch("fb-lo", l), bwserve::patch("fb-hi", h),
                         bwserve::patch("fb-noise", nz), bwserve::patch("fb-speckle", sp)});
}

static std::string statusMessage() {
  char rssi[16], up[24], heap[16], viewers[8];
  if (netIsConnected()) snprintf(rssi, sizeof rssi, "%d dBm", WiFi.RSSI());
  else strcpy(rssi, "--");
  uint32_t s = millis() / 1000;
  snprintf(up, sizeof up, "%luh %02lum %02lus", (unsigned long)(s / 3600),
           (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
  snprintf(heap, sizeof heap, "%u KB", (unsigned)(ESP.getFreeHeap() / 1024));
  snprintf(viewers, sizeof viewers, "%u", (unsigned)events.count());
  return bwserve::batch({bwserve::patch("fb-rssi", rssi), bwserve::patch("fb-up", up),
                         bwserve::patch("fb-heap", heap), bwserve::patch("fb-viewers", viewers),
                         bwserve::patch("fb-sensor", thermalStateText()),
                         bwserve::patch("fb-ip", netIp().c_str())});
}

// ---------------- feeds: what each viewer should be sent next ----------------
// The WiFi (SSE) stream and the USB serial stream are two transports for the
// same messages; each keeps a UiFeed and asks for its next batch.

void netPageMessages(std::vector<std::string>& out) {
  out.push_back(bwserve::mount("#app", pageTaco()));
  out.push_back(statusMessage());
}

void netFeed(UiFeed& fd, std::vector<std::string>& out) {
  uint32_t now = millis();
  if (fd.rev != uiRev) {
    fd.rev = uiRev;
    fd.tune = tuneRev;
    out.push_back(controlsMessage());
  }
  if (fd.tune != tuneRev) {
    fd.tune = tuneRev;
    out.push_back(tuneMessage());
  }
  // The cap leaves 5 ms slack so a 16 fps sensor is not halved by timer jitter.
  if (now - fd.lastFrame + 5 >= 1000u / (fd.maxFps ? fd.maxFps : WEB_STREAM_MAX_FPS)) {
    ThermalFrame* f = new ThermalFrame;
    if (thermalCopy(*f, fd.seq)) {
      fd.seq = f->seq;
      fd.lastFrame = now;
      out.push_back(frameMessage(*f, fd.compact));
    }
    delete f;
  }
  if (now - fd.lastStatus >= 2000) {
    fd.lastStatus = now;
    out.push_back(statusMessage());
  }
}

static void webTask(void*) {
  UiFeed fd;
  std::vector<std::string> msgs;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(10));
    if (!events.count()) { fd.rev = uiRev; fd.tune = tuneRev; continue; }
    // Do not queue frames behind a slow browser: skip until it catches up.
    if (events.avgPacketsWaiting() > 3) continue;
    msgs.clear();
    netFeed(fd, msgs);
    for (auto& m : msgs) events.send(m.c_str(), nullptr, millis());
  }
}

// ---------------- actions posted back by bw.actions ----------------
void netHandleAction(const char* body) {
  bw_action_t act;
  if (!bw_parse_action(body, &act)) return;
  const char* a = act.action;
  bool viewChanged = true;
  if (strncmp(a, "pal-", 4) == 0) {
    int i = paletteIndex(a + 4);
    if (i < 0) return;
    settings.palette = i;
    displayInvalidatePalette();
  } else if (strncmp(a, "interp-", 7) == 0) {
    int i = interpIndex(a + 7);
    if (i < 0) return;
    settings.interp = i;
  } else if (strncmp(a, "rate-", 5) == 0) {
    int r = atoi(a + 5);
    if (r < 0 || r > 6) return;
    settings.rateIdx = r;
    thermalApplyRate();
  } else if (strcmp(a, "range-auto") == 0) {
    settings.rangeAuto = true;
  } else if (strcmp(a, "range-hold") == 0) {
    ThermalFrame f;
    if (settings.rangeAuto && thermalCopy(f, 0)) {
      settings.rangeLo = floorf(f.tmin);
      settings.rangeHi = ceilf(f.tmax);
    }
    settings.rangeAuto = false;
  } else if (strcmp(a, "dn-temporal") == 0 || strcmp(a, "denoise") == 0) {
    settings.denoise = !settings.denoise;
  } else if (strcmp(a, "dn-chess") == 0) {
    settings.dechess = !settings.dechess;
  } else if (strcmp(a, "dn-auto") == 0) {
    if (settings.dnAuto) {   // to manual: start from the values in use
      DenoiseTuning tu = thermalTuning();
      settings.dnAlpha = tu.alpha;
      settings.dnFollow = tu.follow;
    }
    settings.dnAuto = !settings.dnAuto;
  } else if (strncmp(a, "median-", 7) == 0) {
    int i = medianIndex(a + 7);
    if (i < 0) return;
    settings.median = i;
  } else if (strcmp(a, "dn-alpha") == 0 || strcmp(a, "dn-follow") == 0) {
    char v[16];
    if (!bw_action_field(&act, "value", v, sizeof v)) return;
    if (settings.dnAuto) {
      DenoiseTuning tu = thermalTuning();
      settings.dnAlpha = tu.alpha;
      settings.dnFollow = tu.follow;
      settings.dnAuto = false;
    }
    if (a[3] == 'a') settings.dnAlpha = constrain((float)atof(v), 0.05f, 1.0f);
    else settings.dnFollow = constrain((float)atof(v), 0.3f, 10.0f);
    settingsSaveSoon();   // a drag sends many values: write flash once it settles
    tuneRev++;
    return;
  } else if (strcmp(a, "flip-h") == 0) {
    settings.flipH = !settings.flipH;
  } else if (strcmp(a, "flip-v") == 0) {
    settings.flipV = !settings.flipV;
  } else {
    viewChanged = false;
  }
  if (viewChanged) {
    settingsSave();
    netSettingsChanged();
  }
}

// ---------------- HTTP ----------------
static void sendGz(AsyncWebServerRequest* req, const char* mime, const uint8_t* data, size_t len,
                   bool immutable) {
  AsyncWebServerResponse* r = req->beginResponse(200, mime, data, len);
  r->addHeader("Content-Encoding", "gzip");
  r->addHeader("Cache-Control", immutable ? "max-age=31536000, immutable" : "no-cache");
  req->send(r);
}

static void sendFrameJson(AsyncWebServerRequest* req) {
  ThermalFrame* f = new ThermalFrame;
  thermalCopy(*f, 0xFFFFFFFF);   // any frame, even one already seen
  if (f->seq == 0) {
    delete f;
    req->send(503, "application/json", "{\"error\":\"no frame yet\"}");
    return;
  }
  AsyncResponseStream* s = req->beginResponseStream("application/json");
  s->printf("{\"w\":%d,\"h\":%d,\"seq\":%lu,\"min\":%.2f,\"max\":%.2f,\"center\":%.2f,\"t\":[",
            MLX_W, MLX_H, (unsigned long)f->seq, f->tmin, f->tmax, f->tcenter);
  for (int i = 0; i < MLX_PIXELS; i++) s->printf(i ? ",%.2f" : "%.2f", f->t[i]);
  s->print("]}");
  delete f;
  req->send(s);
}

void netBegin() {
  WiFi.onEvent(onWifiEvent);
  WiFi.mode(WIFI_STA);

  for (size_t i = 0; i < WEB_ASSET_COUNT; i++) {
    const WebAsset* a = &WEB_ASSETS[i];
    server.on(a->path, HTTP_GET, [a](AsyncWebServerRequest* req) {
      sendGz(req, a->mime, a->data, a->len, false);
    });
  }
  server.on("/", HTTP_GET, [](AsyncWebServerRequest* req) {
    req->redirect("/index.html");
  });
  server.on("/bitwrench.js", HTTP_GET, [](AsyncWebServerRequest* req) {
    sendGz(req, "application/javascript", bitwrench_js_gz, bitwrench_js_gz_len, true);
  });
  server.on("/api/frame", HTTP_GET, sendFrameJson);
  server.on("/api/status", HTTP_GET, [](AsyncWebServerRequest* req) {
    AsyncResponseStream* s = req->beginResponseStream("application/json");
    s->printf("{\"name\":\"%s\",\"version\":\"%s\",\"bitwrench\":\"%s\",\"ip\":\"%s\","
              "\"host\":\"%s\",\"sensor\":\"%s\",\"viewers\":%u,\"uptime\":%lu}",
              FB_NAME, FB_VERSION, BITWRENCH_EMBEDDED_VERSION, netIp().c_str(),
              settings.hostname.c_str(), thermalStateText(), (unsigned)events.count(),
              (unsigned long)(millis() / 1000));
    req->send(s);
  });

  events.onConnect([](AsyncEventSourceClient* client) {
    client->send(bwserve::mount("#app", pageTaco()).c_str(), nullptr, millis());
    client->send(statusMessage().c_str(), nullptr, millis());
  });
  server.addHandler(&events);

  // bw.connect('/bw/events') posts bw_act_* clicks back to the stream URL.
  server.on("/bw/events", HTTP_POST, [](AsyncWebServerRequest* req) { req->send(204); }, nullptr,
            [](AsyncWebServerRequest* req, uint8_t* data, size_t len, size_t index, size_t total) {
              if (index != 0 || len != total || len > 1023) return;   // one small body only
              char body[1024];
              memcpy(body, data, len);
              body[len] = '\0';
              netHandleAction(body);
            });
  server.onNotFound([](AsyncWebServerRequest* req) { req->send(404, "text/plain", "not found"); });
  server.begin();

  xTaskCreatePinnedToCore(webTask, "web", 8192, nullptr, 2, nullptr, 0);
  startWifi();
}

void netLoop() {
  if (netState == NetState::Connecting && millis() - connectStarted > 20000) {
    netState = NetState::Failed;   // auto-reconnect keeps trying in the background
    Serial.println("WiFi: not connected after 20 s (still retrying). Check the SSID/password.");
    bleNotifyStatus();
  }
  if (netIsConnected() && !mdnsUp) {
    mdnsUp = MDNS.begin(settings.hostname.c_str());
    if (mdnsUp) MDNS.addService("http", "tcp", 80);
  }
  if (netIsConnected() && netState != NetState::Connected) netState = NetState::Connected;
}

// `ui` at the console: print the exact messages a browser receives, one per
// line, so the page can be tested off-device by replaying them.
void netDumpUi(Print& out) {
  std::vector<std::string> msgs;
  netPageMessages(msgs);
  UiFeed fd;
  fd.rev = uiRev - 1;   // include the controls message too
  netFeed(fd, msgs);
  for (auto& m : msgs) out.printf("UI:%s\n", m.c_str());
}

void netPrintStatus(Print& out) {
  out.printf("%s %s (bitwrench %s)\n", FB_NAME, FB_VERSION, BITWRENCH_EMBEDDED_VERSION);
  out.printf("  wifi:    %s  ssid=\"%s\"", netStateText(), settings.ssid.c_str());
  if (netIsConnected()) out.printf("  rssi=%d dBm", WiFi.RSSI());
  out.println();
  if (netIsConnected())
    out.printf("  web:     http://%s/   http://%s.local/\n", netIp().c_str(), settings.hostname.c_str());
  out.printf("  viewers: %d\n", events.count());
  out.printf("  ble:     %s  (%s)  wifi setup %s%s\n", bleIsAdvertising() ? "advertising" : "off", bleName().c_str(),
             bleSetupOpen() ? "open" : "closed", bleIsStreaming() ? "  streaming" : "");
  out.printf("  sensor:  %s  SDA=%d SCL=%d  rate=%g fps  palette=%s  interp=%s  denoise=%s  range=%s\n", thermalStateText(),
             thermalSda(), thermalScl(), rateHz(settings.rateIdx) / 2,
             PALETTES[settings.palette % PALETTE_COUNT].name, INTERP_NAMES[settings.interp % 3],
             settings.denoise ? "on" : "off", settings.rangeAuto ? "auto" : (String(settings.rangeLo, 1) + ".." + String(settings.rangeHi, 1)).c_str());
  thermalPrintPerf(out);
  out.printf("  heap:    %u free, psram %u free\n", (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
}
