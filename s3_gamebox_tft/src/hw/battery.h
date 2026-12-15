#pragma once
#include <stdint.h>

class Battery {
public:
  void begin();
  // mode: 0=OFF, 1=AUTO-DETECT, 2=FORCE ON; calPct: 80..120 (default 100 for 100k+100k divider)
  void sample(uint8_t mode, uint8_t calPct, uint32_t nowMs);

  bool     isPresent()  const { return detected; }
  uint16_t millivolts() const { return smoothMv; }
  uint8_t  percent()    const { return socPct; }
  bool     isLow()      const { return detected && socPct <= 15; }
  uint16_t rawAdcMv()   const { return lastAdcMv; }
  uint16_t spreadMv()   const { return lastSpreadMv; }

private:
  static uint8_t mvToPercent(uint16_t mv);

  bool     detected     = false;
  uint16_t smoothMv     = 4000;
  uint16_t lastAdcMv    = 0;
  uint16_t lastSpreadMv = 0;
  uint8_t  socPct       = 100;
  uint8_t  stableCount  = 0;
  uint32_t lastSampleMs = 0;
};
