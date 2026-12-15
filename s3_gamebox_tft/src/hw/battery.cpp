#include "battery.h"
#include "pins.h"
#include <Arduino.h>

void Battery::begin() {
  lastSampleMs = 0;
  stableCount = 0;
  detected = false;
  smoothMv = 4000;
  socPct = 100;
}

uint8_t Battery::mvToPercent(uint16_t mv) {
  // Piecewise LiPo 1S curve under light handheld load
  if (mv >= 4180) return 100;
  if (mv <= 3300) return 0;
  struct Pt { uint16_t mv; uint8_t pct; };
  static const Pt CURVE[6] = {
    { 3300,   0 },
    { 3520,  12 },
    { 3680,  32 },
    { 3820,  58 },
    { 3980,  82 },
    { 4180, 100 }
  };
  for (int i = 0; i < 5; i++) {
    if (mv <= CURVE[i + 1].mv) {
      int num = (int)(mv - CURVE[i].mv) * (CURVE[i + 1].pct - CURVE[i].pct);
      int den = (int)(CURVE[i + 1].mv - CURVE[i].mv);
      return (uint8_t)(CURVE[i].pct + num / den);
    }
  }
  return 100;
}

void Battery::sample(uint8_t mode, uint8_t calPct, uint32_t nowMs) {
  if (mode == 0) {
    detected = false;
    return;
  }
  if (lastSampleMs != 0 && (nowMs - lastSampleMs) < 250) return;
  lastSampleMs = nowMs;

  int mn = 9999, mx = 0, sum = 0;
  for (int i = 0; i < 6; i++) {
    int mv = analogReadMilliVolts(hw::PIN_BAT_ADC);
    if (mv < mn) mn = mv;
    if (mv > mx) mx = mv;
    sum += mv;
  }
  lastSpreadMv = (uint16_t)(mx - mn);
  uint16_t adcMv = (uint16_t)((sum - mn - mx) / 4);
  lastAdcMv = adcMv;

  uint32_t scaledMv = ((uint32_t)adcMv * 2U * (uint32_t)calPct) / 100U;

  // Floating-pin / missing-divider protection in AUTO mode:
  // A 100k+100k LiPo divider with 0.1uF cap stays steady (spread < 95mV) in 2.6V..4.5V range.
  if (mode == 1) {
    bool plausible = (lastSpreadMv <= 95) && (scaledMv >= 2600 && scaledMv <= 4500);
    if (!plausible) {
      stableCount = 0;
      detected = false;
      return;
    }
    if (stableCount < 4) {
      stableCount++;
      if (stableCount < 4) return;
      smoothMv = (uint16_t)scaledMv;
      socPct = mvToPercent(smoothMv);
      detected = true;
      return;
    }
  } else {
    detected = true;
  }

  // Smooth EMA prevents bouncing % digits
  smoothMv = (uint16_t)(((uint32_t)smoothMv * 7U + scaledMv) / 8U);
  socPct = mvToPercent(smoothMv);
}
