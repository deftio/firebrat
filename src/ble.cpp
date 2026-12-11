// Bluetooth: WiFi provisioning (docs/setup.html) and the live UI stream
// (docs/camera.html).
//
// The camera always advertises, so the live camera page can connect at any
// time. WiFi credentials are accepted only during a setup window: while no
// WiFi is saved, while WiFi is not connected, for the first minutes after
// boot, and for a few minutes after a long press on KEY or `ble on`.
//
// The UI stream carries the same bitwrench messages as SSE and USB, one per
// line ('\n'), split into notifications of up to MTU-3 bytes. Frames use the
// compact 8-bit form and a lower rate cap, because BLE is slower than USB.
#include <BLE2902.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <WiFi.h>
#include "config.h"
#include "net.h"
#include "settings.h"

// Keep in step with docs/setup.js and docs/camera.js.
#define SVC_UUID    "8f3c0001-5a1e-4c2b-9d7e-6a7b48e1c0de"
#define CH_SSID     "8f3c0002-5a1e-4c2b-9d7e-6a7b48e1c0de"   // write
#define CH_PASS     "8f3c0003-5a1e-4c2b-9d7e-6a7b48e1c0de"   // write only, never readable
#define CH_CMD      "8f3c0004-5a1e-4c2b-9d7e-6a7b48e1c0de"   // write: connect | forget | scan
#define CH_STATUS   "8f3c0005-5a1e-4c2b-9d7e-6a7b48e1c0de"   // read + notify (JSON)
#define CH_NETS     "8f3c0006-5a1e-4c2b-9d7e-6a7b48e1c0de"   // read (JSON array of SSIDs)
#define CH_UI       "8f3c0007-5a1e-4c2b-9d7e-6a7b48e1c0de"   // notify: UI message stream
#define CH_UI_CMD   "8f3c0008-5a1e-4c2b-9d7e-6a7b48e1c0de"   // write: stream on | stream off | act <json>

// Console over Bluetooth: the standard Nordic UART Service, so any BLE
// terminal app works (nRF Connect, Serial Bluetooth Terminal, Bluefruit).
#define NUS_SVC     "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define NUS_RX      "6e400002-b5a3-f393-e0a9-e50e24dcca9e"   // write: keystrokes / lines in
#define NUS_TX      "6e400003-b5a3-f393-e0a9-e50e24dcca9e"   // notify: console output

static BLEServer* srv;
static BLECharacteristic *chStatus, *chNets, *chUi;
static uint16_t connId = 0;
static volatile bool streamOn = false, streamStart = false;
static String pendingAct;
static portMUX_TYPE actMux = portMUX_INITIALIZER_UNLOCKED;
static UiFeed bleFeed;
static std::string outbuf;          // bytes waiting to be notified
static size_t outpos = 0;
static BLECharacteristic* nusTx;
static std::string nusIn, nusOut;   // console in (from the phone) and out (to it)
static portMUX_TYPE nusMux = portMUX_INITIALIZER_UNLOCKED;
static portMUX_TYPE nusOutMux = portMUX_INITIALIZER_UNLOCKED;
// Bluetooth console session: a new number for each connection, so nothing typed or printed for one
// client ever reaches the next. Changed only under both locks.
static volatile uint32_t nusSession = 0;
static String name;
static bool advertising = false;
static volatile bool central = false;
static uint32_t windowUntil = 0;
static String pendingSsid, pendingPass;
static volatile bool doConnect = false, doForget = false, doScan = false, scanning = false;
static volatile bool statusDirty = false;
static volatile bool refused = false;   // a setup write arrived while the window was closed
static bool lastWindow = false;

const String& bleName() { return name; }
bool bleIsAdvertising() { return advertising && !central; }
bool bleIsConnected() { return central; }
bool bleIsStreaming() { return streamOn && central; }
void bleNotifyStatus() { statusDirty = true; }
void bleOpenWindow(uint32_t ms) { windowUntil = millis() + ms; }
void bleClose() { windowUntil = 0; }

static bool windowOpen() {
  return settings.ssid.isEmpty() || !WiFi.isConnected() || millis() < BLE_BOOT_WINDOW_MS ||
         (int32_t)(windowUntil - millis()) > 0;
}

static String jsonEsc(const String& s) {
  String o;
  for (char c : s) {
    if (c == '"' || c == '\\') o += '\\';
    if ((uint8_t)c >= 0x20) o += c;
  }
  return o;
}

static String statusJson(bool refusedNow = false) {
  String ip = netIp();
  String j = "{\"name\":\"" FB_NAME "\",\"fw\":\"" FB_VERSION "\",\"state\":\"";
  j += netStateText();
  j += "\",\"ssid\":\"" + jsonEsc(settings.ssid) + "\",\"ip\":\"" + ip + "\",\"host\":\"" +
       jsonEsc(settings.hostname) + "\"";
  if (scanning) j += ",\"scanning\":true";
  // The setup page checks this before Save, Scan and Forget, and `refused` tells it
  // a write was dropped because the window was closed (it used to fail silently).
  j += windowOpen() ? ",\"setup\":true" : ",\"setup\":false";
  if (refusedNow) j += ",\"refused\":true";
  j += "}";
  return j;
}

class ServerCb : public BLEServerCallbacks {
  void onConnect(BLEServer*, esp_ble_gatts_cb_param_t* param) override {
    newConsoleSession();
    central = true;
    connId = param->connect.conn_id;
    statusDirty = true;
  }
  void onDisconnect(BLEServer*) override {
    central = false;
    advertising = false;
    streamOn = false;
    newConsoleSession();
  }

  // Drop the console bytes of the last client, both ways, and start a new session number.
  static void newConsoleSession() {
    portENTER_CRITICAL(&nusMux);
    portENTER_CRITICAL(&nusOutMux);
    nusIn.clear();
    nusOut.clear();
    nusSession++;
    portEXIT_CRITICAL(&nusOutMux);
    portEXIT_CRITICAL(&nusMux);
  }
};

class WriteCb : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) override {
    if (!windowOpen()) { refused = true; statusDirty = true; return; }
    String v = String(c->getValue().c_str());
    String uuid = String(c->getUUID().toString().c_str());
    if (uuid == CH_SSID) pendingSsid = v;
    else if (uuid == CH_PASS) pendingPass = v;
    else if (uuid == CH_CMD) {
      v.trim();
      if (v == "connect") doConnect = true;
      else if (v == "forget") doForget = true;
      else if (v == "scan") doScan = true;
    }
  }
};

// The live UI stream: commands from the camera page.
class UiCmdCb : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) override {
    std::string v = c->getValue();
    if (v.rfind("stream on", 0) == 0) { streamStart = true; streamOn = true; }
    else if (v.rfind("stream off", 0) == 0) streamOn = false;
    else if (v.rfind("act ", 0) == 0) {
      portENTER_CRITICAL(&actMux);
      pendingAct = String(v.c_str() + 4);
      portEXIT_CRITICAL(&actMux);
    }
  }
};

bool bleSetupOpen() { return windowOpen(); }

class NusRxCb : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) override {
    std::string v = c->getValue();
    portENTER_CRITICAL(&nusMux);
    if (nusIn.size() + v.size() < 2048) nusIn += v;
    portEXIT_CRITICAL(&nusMux);
  }
};

uint32_t bleCliSession() { return nusSession; }

int bleCliRead(char* buf, int max) {
  portENTER_CRITICAL(&nusMux);
  int n = std::min((int)nusIn.size(), max);
  if (n) { memcpy(buf, nusIn.data(), n); nusIn.erase(0, n); }
  portEXIT_CRITICAL(&nusMux);
  return n;
}

// Console output is written by the main loop (xelp) and sent by the BLE task. Output written for an
// earlier session (a command still running when its client left) is dropped.
void bleCliPut(char c, uint32_t session) {
  if (!central) return;
  portENTER_CRITICAL(&nusOutMux);
  if (session == nusSession && nusOut.size() < 16384) nusOut += c;   // a long `snap` is ~5 KB
  portEXIT_CRITICAL(&nusOutMux);
}

static void pumpConsole() {
  if (!central) {
    portENTER_CRITICAL(&nusOutMux);
    nusOut.clear();
    portEXIT_CRITICAL(&nusOutMux);
    return;
  }
  uint16_t mtu = srv->getPeerMTU(connId);
  size_t chunk = mtu > 23 ? std::min<size_t>(mtu - 3, 509) : 20;
  uint8_t buf[512];
  for (int k = 0; k < BLE_NOTIFY_PER_TICK; k++) {
    size_t n;
    portENTER_CRITICAL(&nusOutMux);
    n = std::min(chunk, nusOut.size());
    memcpy(buf, nusOut.data(), n);
    nusOut.erase(0, n);
    portEXIT_CRITICAL(&nusOutMux);
    if (!n) break;
    nusTx->setValue(buf, n);
    nusTx->notify();
  }
}

static void pumpStream();

// Bluetooth sending runs in its own task (core 0), so slow notifications never
// hold up the main loop, the LCD or the USB stream.
static void bleTask(void*) {
  for (;;) {
    pumpStream();
    pumpConsole();
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

void bleBegin() {
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char n[24];
  snprintf(n, sizeof n, FB_NAME "-%02X%02X", mac[4], mac[5]);
  name = n;

  BLEDevice::init(name.c_str());
  BLEDevice::setMTU(517);   // let the browser negotiate large notifications
  srv = BLEDevice::createServer();
  srv->setCallbacks(new ServerCb());
  BLEService* svc = srv->createService(BLEUUID(SVC_UUID), 20);
  static WriteCb wcb;
  auto w = [&](const char* uuid) {
    BLECharacteristic* c = svc->createCharacteristic(uuid, BLECharacteristic::PROPERTY_WRITE);
    c->setCallbacks(&wcb);
  };
  w(CH_SSID);
  w(CH_PASS);
  w(CH_CMD);
  chStatus = svc->createCharacteristic(CH_STATUS, BLECharacteristic::PROPERTY_READ |
                                                      BLECharacteristic::PROPERTY_NOTIFY);
  chStatus->addDescriptor(new BLE2902());
  chNets = svc->createCharacteristic(CH_NETS, BLECharacteristic::PROPERTY_READ);
  chNets->setValue("[]");
  chUi = svc->createCharacteristic(CH_UI, BLECharacteristic::PROPERTY_NOTIFY);
  chUi->addDescriptor(new BLE2902());
  static UiCmdCb ucb;
  BLECharacteristic* uc = svc->createCharacteristic(CH_UI_CMD, BLECharacteristic::PROPERTY_WRITE |
                                                                   BLECharacteristic::PROPERTY_WRITE_NR);
  uc->setCallbacks(&ucb);
  svc->start();

  BLEService* nus = srv->createService(BLEUUID(NUS_SVC), 10);
  static NusRxCb nrx;
  BLECharacteristic* rx = nus->createCharacteristic(NUS_RX, BLECharacteristic::PROPERTY_WRITE |
                                                                BLECharacteristic::PROPERTY_WRITE_NR);
  rx->setCallbacks(&nrx);
  nusTx = nus->createCharacteristic(NUS_TX, BLECharacteristic::PROPERTY_NOTIFY);
  nusTx->addDescriptor(new BLE2902());
  nus->start();

  BLEAdvertising* adv = BLEDevice::getAdvertising();
  adv->addServiceUUID(SVC_UUID);
  adv->setScanResponse(true);
  xTaskCreatePinnedToCore(bleTask, "bletx", 6144, nullptr, 1, nullptr, 0);
  statusDirty = true;
}

static void finishScan() {
  int n = WiFi.scanComplete();
  if (n < 0) return;   // still running (-1) or failed (-2 handled below)
  String j = "[";
  int added = 0;
  for (int i = 0; i < n && j.length() < 440; i++) {
    String s = WiFi.SSID(i);
    if (s.isEmpty() || j.indexOf("\"" + jsonEsc(s) + "\"") >= 0) continue;
    if (added++) j += ",";
    j += "[\"" + jsonEsc(s) + "\"," + String(WiFi.RSSI(i)) + "," +
         (WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "0" : "1") + "]";
  }
  j += "]";
  WiFi.scanDelete();
  chNets->setValue(j.c_str());
  scanning = false;
  statusDirty = true;
}

// Send what is queued for the live UI stream, a few notifications per call.
// Notifications are not flow-controlled, so this paces them: too many at once
// and the stack drops some, which would corrupt a message.
static void pumpStream() {
  if (!streamOn || !central) { outbuf.clear(); outpos = 0; return; }
  if (streamStart) {
    streamStart = false;
    bleFeed = UiFeed();
    bleFeed.compact = true;
    bleFeed.maxFps = BLE_STREAM_MAX_FPS;
    outbuf.clear();
    outpos = 0;
    std::vector<std::string> msgs;
    netPageMessages(msgs);
    for (auto& m : msgs) { outbuf += m; outbuf += '\n'; }
  }
  if (outpos >= outbuf.size()) {
    outbuf.clear();
    outpos = 0;
    std::vector<std::string> msgs;
    netFeed(bleFeed, msgs);
    for (auto& m : msgs) { outbuf += m; outbuf += '\n'; }
  }
  uint16_t mtu = srv->getPeerMTU(connId);
  size_t chunk = mtu > 23 ? mtu - 3 : 20;
  if (chunk > 509) chunk = 509;
  for (int k = 0; k < BLE_NOTIFY_PER_TICK && outpos < outbuf.size(); k++) {
    size_t n = std::min(chunk, outbuf.size() - outpos);
    chUi->setValue((uint8_t*)outbuf.data() + outpos, n);
    chUi->notify();
    outpos += n;
  }
}

void bleLoop() {
  bool want = true;   // always discoverable for the live camera page; WiFi writes stay gated
  if (want && !advertising && !central) {
    BLEDevice::startAdvertising();
    advertising = true;
  } else if (!want && advertising && !central) {
    BLEDevice::stopAdvertising();
    advertising = false;
  }

  if (doConnect) {
    doConnect = false;
    if (!pendingSsid.isEmpty()) {
      Serial.printf("BLE: received WiFi credentials for \"%s\"\n", pendingSsid.c_str());
      netConnect(pendingSsid, pendingPass);
      pendingPass = "";
    }
  }
  if (doForget) {
    doForget = false;
    Serial.println("BLE: forget WiFi");
    netForget();
  }
  if (doScan && !scanning) {
    doScan = false;
    scanning = WiFi.scanNetworks(true) == WIFI_SCAN_RUNNING;
    statusDirty = true;
  }
  if (scanning) {
    if (WiFi.scanComplete() == WIFI_SCAN_FAILED) { scanning = false; statusDirty = true; }
    else finishScan();
  }
  String act;
  portENTER_CRITICAL(&actMux);
  if (pendingAct.length()) { act = pendingAct; pendingAct = ""; }
  portEXIT_CRITICAL(&actMux);
  if (act.length()) netHandleAction(act.c_str());

  bool w = windowOpen();
  if (w != lastWindow) { lastWindow = w; statusDirty = true; }   // the page shows whether setup is open

  if (statusDirty) {
    statusDirty = false;
    bool r = refused;   // reported once
    refused = false;
    String j = statusJson(r);
    chStatus->setValue(j.c_str());
    if (central) chStatus->notify();
  }
}
