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
static volatile bool wantRemount = false;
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
  if (bleIsAdvertising()) return "BLE setup";
  if (netState == NetState::Connecting) return "WiFi...";
  if (settings.ssid.isEmpty()) return "no WiFi";
  return "WiFi failed";
}

String netStatusLine2() {
  if (netIsConnected()) return settings.hostname + ".local";
  if (bleIsAdvertising()) return bleName();
  return settings.ssid.isEmpty() ? String("serial: help") : settings.ssid.substring(0, 15);
}

// ---------------- WiFi ----------------
static void onWifiEvent(WiFiEvent_t ev, WiFiEventInfo_t) {
  switch (ev) {
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
      netState = NetState::Connected;
      Serial.printf("WiFi connected: http://%s/  (http://%s.local/)\n",
                    WiFi.localIP().toString().c_str(), settings.hostname.c_str());
      wantRemount = true;   // device panel shows the address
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
  WiFi.disconnect(true);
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
  return bw::nest("div", "hw_group", bw::array({
      bw::taco("div", "hw_group_title", title),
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
  static const uint8_t rateChoices[] = {2, 3, 4, 5};   // sub-page 2/4/8/16 Hz = 1/2/4/8 fps
  for (uint8_t r : rateChoices) {
    snprintf(act, sizeof act, "rate-%d", r);
    snprintf(label, sizeof label, "%g fps", rateHz(r) / 2);
    rate.push_back(btn(label, act, settings.rateIdx == r));
  }
  return bw::nest_attr("div", "'id':'hw-controls'", bw::array({
      group("Palette", pal),
      group("Frame rate", rate),
      group("View", {btn("Auto range", "range-auto", settings.rangeAuto),
                     btn("Hold range", "range-hold", !settings.rangeAuto),
                     btn("Flip H", "flip-h", settings.flipH),
                     btn("Flip V", "flip-v", settings.flipV)}),
  }));
}

static std::string infoRow(const char* label, const char* id, const std::string& value) {
  return bw::nest("div", "hw_info_row", bw::array({
      bw::taco("span", "bw_text_muted", label), bw::taco_id("span", id, value.c_str())}));
}

static std::string infoTaco() {
  return bw::nest("div", "hw_info", bw::array({
      infoRow("Network", "hw-ssid", esc(settings.ssid)),
      infoRow("Address", "hw-ip", netIp().c_str()),
      infoRow("mDNS", "hw-host", esc(settings.hostname + ".local")),
      infoRow("Signal", "hw-rssi", "--"),
      infoRow("Sensor", "hw-sensor", thermalStateText()),
      infoRow("Uptime", "hw-up", "--"),
      infoRow("Free heap", "hw-heap", "--"),
      infoRow("Viewers", "hw-viewers", "--"),
      infoRow("Firmware", "hw-fw", HW_NAME " " HW_VERSION " / bitwrench " BITWRENCH_EMBEDDED_VERSION),
  }));
}

static std::string pageTaco() {
  std::string navbar = bw::nest("nav", "bw_bccl_navbar bw_bccl_navbar_dark",
      bw::nest("div", "bw_container", bw::taco_attr("a", "'href':'/','class':'bw_bccl_navbar_brand'", HW_NAME)));

  std::string head = bw::nest("div", "hw_head", bw::array({
      bw::taco("span", "bw_text_muted", "MLX90640 " "\xC2\xB7" " 32" "\xC3\x97" "24 thermal"),
      bw::taco_attr("span", "'id':'hw-conn','class':'bw_bccl_badge bw_success'", "live")}));

  std::string stage = bw::nest("div", "hw_stage", bw::array({
      bw::taco_attr("canvas", "'id':'hw-canvas','width':32,'height':24", ""),
      bw::taco("div", "hw_cross", ""),
      bw::taco_attr("div", "'id':'hw-tip','class':'hw_tip'", "")}));

  std::string viewer = card(nullptr, bw::array({
      stage,
      bw::taco_attr("div", "'class':'hw_bar','id':'hw-bar'," + barStyle(), ""),
      bw::nest("div", "hw_scale", bw::array({bw::taco_id("span", "hw-lo", "--"),
                                              bw::taco_id("span", "hw-hi", "--")})),
      bw::nest("div", "hw_tools", bw::array({
          btn("Pause", "pause", false, "hw-pause"),
          btn("Smooth: on", "smooth", false, "hw-smooth"),
          btn("Save PNG", "save-png", false),
          btn("Save CSV", "save-csv", false)})),
  }));

  std::string side = bw::nest("div", "hw_side", bw::array({
      bw::nest("div", "hw_stats", bw::array({stat("Max " DEG "C", "hw-max"), stat("Center " DEG "C", "hw-ctr"),
                                              stat("Min " DEG "C", "hw-min"), stat("Frames/s", "hw-fps")})),
      card("Controls", bw::nest_attr("div", "'id':'hw-controls-slot'", controlsTaco())),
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
  return bwserve::batch({bwserve::mount("#hw-controls-slot", controlsTaco()),
                         bwserve::patch_attr("hw-bar", "", barStyle())});
}

void netSettingsChanged() { wantRemount = true; }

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
static std::string frameMessage(const ThermalFrame& f) {
  static int16_t cdeg[MLX_PIXELS];
  for (int i = 0; i < MLX_PIXELS; i++) cdeg[i] = (int16_t)lroundf(f.t[i] * 100);  // little-endian
  float lo, hi;
  displayRange(lo, hi);
  char head[200];
  snprintf(head, sizeof head,
           "r{'v':1,'type':'call','name':'thermal','args':[{'w':%d,'h':%d,'seq':%lu,'pal':'%s',"
           "'lo':%.2f,'hi':%.2f,'px':'",
           MLX_W, MLX_H, (unsigned long)f.seq, PALETTES[settings.palette % PALETTE_COUNT].name, lo, hi);
  std::string call(head);
  base64((const uint8_t*)cdeg, sizeof cdeg, call);
  call += "'}]}";

  char mx[12], mn[12], ct[12], fp[12], l[16], h[24];
  snprintf(mx, sizeof mx, "%.1f", f.tmax);
  snprintf(mn, sizeof mn, "%.1f", f.tmin);
  snprintf(ct, sizeof ct, "%.1f", f.tcenter);
  snprintf(fp, sizeof fp, "%.1f", f.fps);
  snprintf(l, sizeof l, "%.1f " DEG "C", lo);
  snprintf(h, sizeof h, "%.1f " DEG "C%s", hi, settings.rangeAuto ? "" : " (held)");
  return bwserve::batch({call, bwserve::patch("hw-max", mx), bwserve::patch("hw-min", mn),
                         bwserve::patch("hw-ctr", ct), bwserve::patch("hw-fps", fp),
                         bwserve::patch("hw-lo", l), bwserve::patch("hw-hi", h)});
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
  return bwserve::batch({bwserve::patch("hw-rssi", rssi), bwserve::patch("hw-up", up),
                         bwserve::patch("hw-heap", heap), bwserve::patch("hw-viewers", viewers),
                         bwserve::patch("hw-sensor", thermalStateText()),
                         bwserve::patch("hw-ip", netIp().c_str())});
}

static void webTask(void*) {
  static ThermalFrame f;
  uint32_t seq = 0, lastFrame = 0, lastStatus = 0;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(10));
    uint32_t now = millis();
    if (wantRemount) {
      wantRemount = false;
      if (events.count()) events.send(controlsMessage().c_str(), nullptr, now);
    }
    if (!events.count()) continue;
    // Do not queue frames behind a slow browser: skip until it catches up.
    if (events.avgPacketsWaiting() > 3) continue;
    if (now - lastFrame >= 1000 / WEB_STREAM_MAX_FPS && thermalCopy(f, seq)) {
      seq = f.seq;
      lastFrame = now;
      events.send(frameMessage(f).c_str(), nullptr, now);
    }
    if (now - lastStatus >= 2000) {
      lastStatus = now;
      events.send(statusMessage().c_str(), nullptr, now);
    }
  }
}

// ---------------- actions posted back by bw.actions ----------------
static void handleAction(const char* body) {
  bw_action_t act;
  if (!bw_parse_action(body, &act)) return;
  const char* a = act.action;
  bool viewChanged = true;
  if (strncmp(a, "pal-", 4) == 0) {
    int i = paletteIndex(a + 4);
    if (i < 0) return;
    settings.palette = i;
    displayInvalidatePalette();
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
              HW_NAME, HW_VERSION, BITWRENCH_EMBEDDED_VERSION, netIp().c_str(),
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
              handleAction(body);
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
  static ThermalFrame f;
  thermalCopy(f, 0xFFFFFFFF);
  out.printf("UI:%s\n", bwserve::mount("#app", pageTaco()).c_str());
  out.printf("UI:%s\n", statusMessage().c_str());
  out.printf("UI:%s\n", controlsMessage().c_str());
  if (f.seq) out.printf("UI:%s\n", frameMessage(f).c_str());
}

void netPrintStatus(Print& out) {
  out.printf("%s %s (bitwrench %s)\n", HW_NAME, HW_VERSION, BITWRENCH_EMBEDDED_VERSION);
  out.printf("  wifi:    %s  ssid=\"%s\"", netStateText(), settings.ssid.c_str());
  if (netIsConnected()) out.printf("  rssi=%d dBm", WiFi.RSSI());
  out.println();
  if (netIsConnected())
    out.printf("  web:     http://%s/   http://%s.local/\n", netIp().c_str(), settings.hostname.c_str());
  out.printf("  viewers: %d\n", events.count());
  out.printf("  ble:     %s  (%s)\n", bleIsAdvertising() ? "advertising" : "off", bleName().c_str());
  out.printf("  sensor:  %s  SDA=%d SCL=%d  rate=%g Hz  palette=%s  range=%s\n", thermalStateText(),
             thermalSda(), thermalScl(), rateHz(settings.rateIdx) / 2,
             PALETTES[settings.palette % PALETTE_COUNT].name,
             settings.rangeAuto ? "auto" : (String(settings.rangeLo, 1) + ".." + String(settings.rangeHi, 1)).c_str());
  out.printf("  heap:    %u free, psram %u free\n", (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
}
