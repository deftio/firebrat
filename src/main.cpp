// Firebrat: MLX90640 thermal camera on a LilyGO T-Display-S3.
// LCD live view (optional), a bitwrench web UI served from flash and over USB,
// a USB console, and BLE WiFi setup.
#include <Arduino.h>
#include "cli.h"
#include "config.h"
#include "display.h"
#include "net.h"
#include "settings.h"
#include "thermal.h"

struct Button {
  uint8_t pin;
  bool down;
  uint32_t since;
  bool longFired;
};
static Button b1 = {PIN_BUTTON_1, false, 0, false};
static Button b2 = {(uint8_t)(PIN_BUTTON_2 < 0 ? 255 : PIN_BUTTON_2), false, 0, false};

// Returns 1 on a short press (on release), 2 once when held past 1.5 s.
static int poll(Button& b) {
  if (b.pin == 255) return 0;   // not fitted on this board
  bool d = digitalRead(b.pin) == LOW;
  uint32_t now = millis();
  int ev = 0;
  if (d && !b.down) { b.since = now; b.longFired = false; }
  if (d && !b.longFired && now - b.since > 1500) { b.longFired = true; ev = 2; }
  if (!d && b.down && !b.longFired && now - b.since > 30) ev = 1;
  b.down = d;
  return ev;
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUTTON_1, INPUT_PULLUP);
  if (b2.pin != 255) pinMode(b2.pin, INPUT_PULLUP);
#if !FB_DISPLAY && !FB_GENERIC_S3
  pinMode(PIN_LCD_BL, OUTPUT);   // T-Display-S3 built without its screen: backlight off
  digitalWrite(PIN_LCD_BL, LOW);
#endif

  settingsLoad();
  displayBegin();
  displaySplash("thermal camera", "starting...");
  delay(300);
  Serial.printf("\n%s %s - type `help`\n", FB_NAME, FB_VERSION);

  thermalBegin();
  netBegin();
  bleBegin();
  cliBegin();
#if FB_DISPLAY
  xTaskCreatePinnedToCore(displayTask, "lcd", 6144, nullptr, 2, nullptr, 1);
#endif
  Serial.print("> ");
}

void loop() {
  cliLoop();
  settingsLoop();
  netLoop();
  bleLoop();

  int e1 = poll(b1), e2 = poll(b2);
  if (e1 == 1) {
    settings.palette = (settings.palette + 1) % PALETTE_COUNT;
    settingsSave();
    displayInvalidatePalette();
    netSettingsChanged();
  }
  if (e1 == 2) {
    settings.interp = (settings.interp + 1) % 3;
    settingsSave();
    netSettingsChanged();
  }
  if (e2 == 1) {
    settings.rangeAuto = !settings.rangeAuto;
    if (!settings.rangeAuto) {
      ThermalFrame* f = new ThermalFrame;
      thermalCopy(*f, 0xFFFFFFFF);
      if (f->seq) { settings.rangeLo = floorf(f->tmin); settings.rangeHi = ceilf(f->tmax); }
      delete f;
    }
    settingsSave();
    netSettingsChanged();
  }
  if (e2 == 2) {
    bleOpenWindow(BLE_MANUAL_WINDOW_MS);
    Serial.printf("\nBLE setup open for 5 min as %s\n> ", bleName().c_str());
  }
  delay(10);
}
