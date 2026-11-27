// WiFi, mDNS, HTTP + SSE (bitwrench) and BLE provisioning.
#pragma once
#include <Arduino.h>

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

// ---- BLE provisioning (ble.cpp) ----
void bleBegin();
void bleLoop();
void bleOpenWindow(uint32_t ms);
void bleClose();
bool bleIsAdvertising();
const String& bleName();
void bleNotifyStatus();               // push WiFi state to a connected setup page
