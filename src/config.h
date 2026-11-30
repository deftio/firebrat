// Firebrat: build-time configuration.
//
// Build variants (see platformio.ini):
//   FB_DISPLAY=1               LilyGO T-Display-S3 with its LCD (default)
//   FB_DISPLAY=0               no screen: web UI and USB only
//   FB_GENERIC_S3=1            any ESP32-S3 board (no T-Display-S3 pins assumed)
#pragma once

#ifndef FB_DISPLAY
#define FB_DISPLAY 1
#endif
#ifndef FB_GENERIC_S3
#define FB_GENERIC_S3 0
#endif

#define FB_NAME         "Firebrat"
#include "version.h"          // FB_VERSION, generated from VERSION by tools/version.py
#define FB_HOSTNAME     "firebrat"   // default mDNS name: http://firebrat.local/

// ---- T-Display-S3 (ST7789, 170x320, 8-bit parallel) ----
#define PIN_POWER_ON    15   // must be HIGH for the LCD to run from battery
#define PIN_LCD_BL      38
#define PIN_LCD_D0      39
#define PIN_LCD_D1      40
#define PIN_LCD_D2      41
#define PIN_LCD_D3      42
#define PIN_LCD_D4      45
#define PIN_LCD_D5      46
#define PIN_LCD_D6      47
#define PIN_LCD_D7      48
#define PIN_LCD_RES     5
#define PIN_LCD_CS      6
#define PIN_LCD_DC      7
#define PIN_LCD_WR      8
#define PIN_LCD_RD      9

#define PIN_BUTTON_1    0    // BOOT: short = next palette, long = next interpolation
#if FB_GENERIC_S3
#define PIN_BUTTON_2    -1   // generic boards: no second key
#else
#define PIN_BUTTON_2    14   // KEY: short = hold range, long = BLE setup window
#endif
#define PIN_BAT_VOLT    4

// ---- MLX90640 on the Qwiic/STEMMA-QT style I2C connector ----
#define PIN_I2C_SDA     18
#define PIN_I2C_SCL     17
#define MLX_I2C_ADDR    0x33
#define MLX_W           32
#define MLX_H           24
#define MLX_PIXELS      (MLX_W * MLX_H)

// ---- Behaviour ----
#define WEB_STREAM_MAX_FPS   16       // cap for frames pushed to browsers (and over USB)
#define BLE_STREAM_MAX_FPS   16       // cap for the Bluetooth UI stream (compact frames)
#define BLE_NOTIFY_PER_TICK  8        // notifications sent per 10 ms loop while streaming
#define BLE_BOOT_WINDOW_MS   (5UL * 60UL * 1000UL)   // BLE setup open after boot
#define BLE_MANUAL_WINDOW_MS (5UL * 60UL * 1000UL)   // after long press / "ble on"
