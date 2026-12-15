#pragma once
#include <stdint.h>

// Fixed hardware pinout for Game Box S3 (ESP32-S3 N8R2 + 2.8" SPI ILI9341)
// Audio/speaker hardware is intentionally absent on this board.
namespace hw {

static constexpr int PIN_TFT_SCK  = 12;
static constexpr int PIN_TFT_MOSI = 11;
static constexpr int PIN_TFT_CS   = 10;
static constexpr int PIN_TFT_DC   = 13;
static constexpr int PIN_TFT_RST  = 14;
static constexpr int PIN_TFT_BL   = 21;

static constexpr int PIN_JOY_X    = 4;
static constexpr int PIN_JOY_Y    = 5;
static constexpr int PIN_JOY_SW   = 6;  // INPUT_PULLUP (Pause / Category Cycle)

static constexpr int PIN_BTN_A    = 15; // INPUT_PULLUP + EXT0 deep-sleep wake
static constexpr int PIN_BTN_B    = 16; // INPUT_PULLUP

// Optional expansion hardware (safe non-strapping ADC1 & LEDC GPIOs)
static constexpr int PIN_BAT_ADC  = 1;  // ADC1_CH0: 100k+100k divider from BAT+ (pre-boost) + 0.1uF cap
static constexpr int PIN_HAPTIC   = 17; // LEDC PWM -> NPN/MOSFET gate (+ flyback diode) to micro coin motor

// Display geometry
static constexpr int TFT_W        = 320;
static constexpr int TFT_H        = 240;
static constexpr int TFT_TOP_H    = 24;
static constexpr int TFT_PLAY_H   = TFT_H - TFT_TOP_H; // 216
static constexpr int TFT_STRIP_H  = 24;                // Exact divisor of 24 and 216

static constexpr int LFB_W        = 128;
static constexpr int LFB_H        = 64;
static constexpr int CFB_W        = 160;               // Exact 2x2 integer scale -> 320x216
static constexpr int CFB_H        = 108;

} // namespace hw
