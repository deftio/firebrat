// HeatWrench: build-time configuration for the LilyGO T-Display-S3.
#pragma once

#define HW_NAME         "HeatWrench"
#define HW_VERSION      "0.1.0"
#define HW_HOSTNAME     "heatwrench"   // default mDNS name: http://heatwrench.local/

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

#define PIN_BUTTON_1    0    // BOOT key: next palette
#define PIN_BUTTON_2    14   // KEY: short = hold range, long = BLE setup window
#define PIN_BAT_VOLT    4

// ---- MLX90640 on the Qwiic/STEMMA-QT style I2C connector ----
#define PIN_I2C_SDA     18
#define PIN_I2C_SCL     17
#define MLX_I2C_ADDR    0x33
#define MLX_W           32
#define MLX_H           24
#define MLX_PIXELS      (MLX_W * MLX_H)

// ---- Behaviour ----
#define WEB_STREAM_MAX_FPS   8        // cap for frames pushed to browsers
#define BLE_BOOT_WINDOW_MS   (5UL * 60UL * 1000UL)   // BLE setup open after boot
#define BLE_MANUAL_WINDOW_MS (5UL * 60UL * 1000UL)   // after long press / "ble on"
