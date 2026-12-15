#include "juice.h"
#include <Arduino.h>
#include <algorithm>
#include <math.h>
#include <string.h>

void Juice::reset() {
  memset(pts, 0, sizeof(pts));
  shakeEndMs = 0;
  shakeAmp = 0;
  curShakeX = 0;
  curShakeY = 0;
  flashEndMs = 0;
  flashRemainMs = 0;
  flashCol = 0;
  flashThick = 2;
  hitStopEndMs = 0;
  lastStepMs = millis();
}

void Juice::addShake(uint8_t ampPx, uint16_t ms) {
  uint32_t until = millis() + ms;
  if (ampPx >= shakeAmp || until > shakeEndMs) {
    shakeAmp = ampPx;
    shakeEndMs = until;
  }
}

void Juice::addFlash(uint16_t col565, uint16_t ms, uint8_t thickness) {
  flashCol = col565;
  flashEndMs = millis() + ms;
  flashRemainMs = ms;
  flashThick = thickness;
}

void Juice::addHitStop(uint16_t ms) {
  uint32_t until = millis() + ms;
  if (until > hitStopEndMs) hitStopEndMs = until;
}

void Juice::burst(int x, int y, uint16_t col565, uint8_t count, float speed) {
  uint8_t spawned = 0;
  for (int i = 0; i < MAX_SPARKS && spawned < count; i++) {
    if (pts[i].life == 0) {
      float ang = (6.28318f * spawned) / (float)(count ? count : 1) + ((i & 3) * 0.18f);
      float sp = speed * (0.65f + 0.12f * ((spawned + i) % 5));
      pts[i].x = (float)x;
      pts[i].y = (float)y;
      pts[i].vx = cosf(ang) * sp;
      pts[i].vy = sinf(ang) * sp;
      pts[i].col = col565;
      pts[i].maxLife = (uint8_t)(10 + (spawned % 6));
      pts[i].life = pts[i].maxLife;
      spawned++;
    }
  }
}

void Juice::trigger(CueType c, int x, int y) {
  switch (c) {
    case CueType::MOVE:
      break;
    case CueType::SELECT:
      addFlash(col::CYAN, 45, 1);
      break;
    case CueType::BACK:
      addFlash(col::MUTED, 55, 1);
      break;
    case CueType::JUMP:
      burst(x, y, col::CYAN, 5, 1.5f);
      break;
    case CueType::SHOOT:
      burst(x, y, PAL16[C_YELLOW], 4, 2.2f);
      addShake(1, 35);
      break;
    case CueType::HIT:
      burst(x, y, col::RED, 10, 2.4f);
      addShake(3, 120);
      addFlash(col::RED, 95, 3);
      addHitStop(32); // ~2 frame tactical hit-stop
      break;
    case CueType::SCORE:
      burst(x, y, col::CYAN, 8, 2.1f);
      addFlash(col::CYAN, 80, 2);
      break;
    case CueType::POWERUP:
      burst(x, y, col::GOLD, 12, 2.5f);
      addFlash(col::GOLD, 120, 3);
      addHitStop(24);
      break;
    case CueType::EXPLODE:
      burst(x, y, col::ORANGE, 16, 3.0f);
      addShake(4, 180);
      addFlash(col::ORANGE, 120, 3);
      addHitStop(36);
      break;
    case CueType::WIN:
      burst(x, y, col::GOLD, 18, 2.8f);
      addFlash(col::GOLD, 220, 4);
      break;
    case CueType::OVER:
      burst(x, y, col::RED, 14, 2.6f);
      addShake(4, 220);
      addFlash(col::RED, 220, 4);
      break;
  }
}

bool Juice::inHitStop() const {
  return hitStopEndMs != 0 && (int32_t)(hitStopEndMs - millis()) > 0;
}

void Juice::step(uint32_t nowMs) {
  if (lastStepMs == 0) lastStepMs = nowMs;
  uint32_t dtMs = nowMs - lastStepMs;
  if (dtMs > 50) dtMs = 50;
  lastStepMs = nowMs;

  if (shakeEndMs && (int32_t)(shakeEndMs - nowMs) > 0) {
    uint32_t rem = shakeEndMs - nowMs;
    int amp = (rem > 100) ? (int)shakeAmp : std::max(1, (int)(shakeAmp * rem / 100));
    int ph = (int)((nowMs / 16) & 3);
    curShakeX = (ph == 0) ? -amp : ((ph == 2) ? amp : ((ph == 1) ? -amp / 2 : amp / 2));
    curShakeY = ((ph & 1) == 0) ? (amp / 2) : -(amp / 2);
  } else {
    shakeEndMs = 0;
    shakeAmp = 0;
    curShakeX = 0;
    curShakeY = 0;
  }

  if (flashEndMs && (int32_t)(flashEndMs - nowMs) > 0) {
    flashRemainMs = (uint16_t)(flashEndMs - nowMs);
  } else {
    flashEndMs = 0;
    flashRemainMs = 0;
  }

  if (hitStopEndMs && (int32_t)(hitStopEndMs - nowMs) <= 0) {
    hitStopEndMs = 0;
  }

  float scale = (float)dtMs / 16.0f;
  if (scale <= 0.0f) return;
  for (int i = 0; i < MAX_SPARKS; i++) {
    if (pts[i].life > 0) {
      pts[i].x += pts[i].vx * scale;
      pts[i].y += pts[i].vy * scale;
      pts[i].vx *= 0.94f;
      pts[i].vy = pts[i].vy * 0.94f + 0.06f * scale;
      pts[i].life--;
    }
  }
}
