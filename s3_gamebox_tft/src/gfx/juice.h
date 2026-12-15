#pragma once
#include <stdint.h>
#include "../core/types.h"
#include "../gfx/colors.h"

struct JuiceSpark {
  float   x, y, vx, vy;
  uint16_t col;
  uint8_t life;
  uint8_t maxLife;
};

// Silent handheld feedback engine: replaces missing buzzer with crisp
// non-destructive screen-edge color flashes, micro hit-stop, shake & sparks.
class Juice {
public:
  static constexpr int MAX_SPARKS = 24;

  void reset();
  void step(uint32_t nowMs);

  void addShake(uint8_t ampPx, uint16_t ms);
  void addFlash(uint16_t col565, uint16_t ms, uint8_t thickness = 3);
  void addHitStop(uint16_t ms);
  void burst(int x, int y, uint16_t col565, uint8_t count = 8, float speed = 2.6f);
  void trigger(CueType c, int x = 160, int y = 120);

  bool     inHitStop() const;
  int      shakeX() const { return curShakeX; }
  int      shakeY() const { return curShakeY; }
  bool     flashActive() const { return flashRemainMs > 0; }
  uint16_t flashColor() const { return flashCol; }
  uint8_t  flashWidth() const { return flashThick; }

  const JuiceSpark* sparks() const { return pts; }

private:
  JuiceSpark pts[MAX_SPARKS] = {};
  uint32_t shakeEndMs = 0;
  uint8_t  shakeAmp = 0;
  int      curShakeX = 0;
  int      curShakeY = 0;

  uint32_t flashEndMs = 0;
  uint16_t flashRemainMs = 0;
  uint16_t flashCol = 0;
  uint8_t  flashThick = 2;

  uint32_t hitStopEndMs = 0;
  uint32_t lastStepMs = 0;
};
