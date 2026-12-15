// =====================================================================
//  GAME BOX S3 — v11.5 STUDIO EDITION (ESP32-S3 + 2.8" ILI9341 320x240)
//  - Double-buffered ESP-IDF SPI DMA (40 / 80 MHz selectable, dirty strips)
//  - Cooperative Engine (60 Hz frame pacing, zero setjmp/longjmp)
//  - Visual Juice + LEDC PWM Round Micro Vibration Motor + LiPo ADC Gauge
// =====================================================================
#include "src/core/engine.h"

static Engine* g_engine = nullptr;

void setup() {
#ifndef HOST_TFT_EMU
  Serial.begin(115200);
#endif
  g_engine = new Engine();
  if (!g_engine || !g_engine->begin()) {
    while (true) { delay(100); }
  }
}

void loop() {
  uint32_t tStart = micros();
  if (g_engine) {
    g_engine->tick();
  }
  uint32_t elapsed = micros() - tStart;
  if (elapsed < 16667U) {
    uint32_t remMs = (16667U - elapsed) / 1000U;
    if (remMs > 0) delay(remMs);
  }
}
