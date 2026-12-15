#pragma once
#include <stdint.h>
#include "../core/types.h"

class Haptic {
public:
  void begin();
  void setLevel(uint8_t lvl); // 0=OFF, 1=LOW, 2=MED, 3=HIGH
  void cue(CueType c);
  void pulse(uint8_t duty, uint16_t ms, uint16_t pauseMs = 0, uint8_t repeats = 1);
  void update(uint32_t nowMs);
  void off();

private:
  void writeDuty(uint8_t duty);

  uint8_t  level     = 2;
  bool     attached  = false;
  bool     motorOn   = false;
  uint8_t  curDuty   = 0;
  uint16_t onDurMs   = 0;
  uint16_t offDurMs  = 0;
  uint8_t  remPulses = 0;
  uint32_t phaseEnd  = 0;
};
