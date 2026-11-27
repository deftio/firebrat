// WiFi, mDNS, HTTP + SSE (bitwrench) and BLE provisioning.
#pragma once
#include <Arduino.h>
#include <string>
#include <vector>

// ---- WiFi / web (net.cpp) ----
void netBegin();
void netLoop();                       // call from loop(): reconnect bookkeeping
void netConnect(const String& ssid, const String& pass);   // saves + connects
void netForget();
bool netIsConnected();
String netIp();
const char* netStateText();           // idle | connecting | connected | failed
String netStatusLine();               // short lines for the LCD side panel
String netStatusLine2();
void netSettingsChanged();            // re-mount device-owned controls in browsers
int netClientCount();
void netPrintStatus(Print& out);
void netDumpUi(Print& out);          // print the bwserve messages a browser receives
void netHandleAction(const char* body);   // a bw.actions post-back, from HTTP or USB

// A viewer's position in the stream (one per SSE stream, one for USB serial).
struct UiFeed {
  uint32_t seq = 0, lastFrame = 0, lastStatus = 0, rev = 0;
};
void netPageMessages(std::vector<std::string>& out);   // full page: send on connect
void netFeed(UiFeed& fd, std::vector<std::string>& out);   // what this viewer needs now

// ---- BLE provisioning (ble.cpp) ----
void bleBegin();
void bleLoop();
void bleOpenWindow(uint32_t ms);
void bleClose();
bool bleIsAdvertising();
const String& bleName();
void bleNotifyStatus();               // push WiFi state to a connected setup page
