// BLE WiFi provisioning for the GitHub Pages setup page (docs/setup.html).
//
// The service is open only during a setup window: while no WiFi is saved,
// while WiFi is not connected, for the first minutes after boot, and for a few
// minutes after a long press on KEY or `ble on` at the console. Outside the
// window the radio does not advertise, so nobody nearby can rewrite the WiFi.
#include <BLE2902.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <WiFi.h>
#include "config.h"
#include "net.h"
#include "settings.h"

// Keep in step with docs/setup.html.
#define SVC_UUID    "8f3c0001-5a1e-4c2b-9d7e-6a7b48e1c0de"
#define CH_SSID     "8f3c0002-5a1e-4c2b-9d7e-6a7b48e1c0de"   // write
#define CH_PASS     "8f3c0003-5a1e-4c2b-9d7e-6a7b48e1c0de"   // write only, never readable
#define CH_CMD      "8f3c0004-5a1e-4c2b-9d7e-6a7b48e1c0de"   // write: connect | forget | scan
#define CH_STATUS   "8f3c0005-5a1e-4c2b-9d7e-6a7b48e1c0de"   // read + notify (JSON)
#define CH_NETS     "8f3c0006-5a1e-4c2b-9d7e-6a7b48e1c0de"   // read (JSON array of SSIDs)

static BLEServer* srv;
static BLECharacteristic *chStatus, *chNets;
static String name;
static bool advertising = false;
static volatile bool central = false;
static uint32_t windowUntil = 0;
static String pendingSsid, pendingPass;
static volatile bool doConnect = false, doForget = false, doScan = false, scanning = false;
static volatile bool statusDirty = false;

const String& bleName() { return name; }
bool bleIsAdvertising() { return advertising || central; }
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

static String statusJson() {
  String ip = netIp();
  String j = "{\"name\":\"" HW_NAME "\",\"fw\":\"" HW_VERSION "\",\"state\":\"";
  j += netStateText();
  j += "\",\"ssid\":\"" + jsonEsc(settings.ssid) + "\",\"ip\":\"" + ip + "\",\"host\":\"" +
       jsonEsc(settings.hostname) + "\"";
  if (scanning) j += ",\"scanning\":true";
  j += "}";
  return j;
}

class ServerCb : public BLEServerCallbacks {
  void onConnect(BLEServer*) override { central = true; statusDirty = true; }
  void onDisconnect(BLEServer*) override { central = false; advertising = false; }
};

class WriteCb : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) override {
    if (!windowOpen()) return;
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

void bleBegin() {
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char n[24];
  snprintf(n, sizeof n, HW_NAME "-%02X%02X", mac[4], mac[5]);
  name = n;

  BLEDevice::init(name.c_str());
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
  svc->start();

  BLEAdvertising* adv = BLEDevice::getAdvertising();
  adv->addServiceUUID(SVC_UUID);
  adv->setScanResponse(true);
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

void bleLoop() {
  bool want = windowOpen();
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
  if (statusDirty) {
    statusDirty = false;
    String j = statusJson();
    chStatus->setValue(j.c_str());
    if (central) chStatus->notify();
  }
}
