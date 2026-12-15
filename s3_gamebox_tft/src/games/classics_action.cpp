#include "classics_all.h"
#include "../hw/display.h"
#include "../hw/input.h"
#include "../core/storage.h"
#include "../gfx/colors.h"
#include "../gfx/assets.h"
#include <Arduino.h>
#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <string.h>

// =====================================================================
//  10. DINO RUN HD (160x108 DESERT SUNSET, CROUCH + PTERODACTYLS)
// =====================================================================
class DinoRunGame : public IApp {
public:
  float dy = 68.0f, vy = 0.0f;
  bool duck = false;
  struct Obs { float x; uint8_t kind; bool active; }; // 0=cactus, 1=tall saguaro, 2=low ptero
  Obs obs[4] = {};
  float spawnT = 0.6f, scoreF = 0.0f, scrollX = 0.0f;
  static constexpr float GND_Y = 88.0f;

  void init(AppContext& /*ctx*/) override {
    dy = 68.0f; vy = 0.0f; duck = false; scoreF = 0.0f; spawnT = 0.55f; scrollX = 0.0f;
    memset(obs, 0, sizeof(obs));
  }
  AppResult update(AppContext& ctx, float dt) override {
    float spd = 72.0f + std::min(75.0f, scoreF * 0.11f);
    scoreF += dt * 16.0f;
    scrollX += spd * dt;
    int32_t sc = (int32_t)scoreF;

    duck = (ctx.in.joyY() > 0 && dy >= 67.5f);
    if ((ctx.in.pressedA() || ctx.in.dirPressedY() < 0) && dy >= 67.5f) {
      vy = -178.0f; duck = false;
      ctx.cue(CueType::JUMP, 54, 180);
    }
    vy += 450.0f * dt;
    dy += vy * dt;
    if (dy > 68.0f) { dy = 68.0f; vy = 0.0f; }

    spawnT -= dt;
    if (spawnT <= 0.0f) {
      spawnT = 0.78f + (float)random(0, 62) / 100.0f;
      for (int i = 0; i < 4; i++) if (!obs[i].active) {
        uint8_t k = (sc > 70 && random(0, 3) == 0) ? 2 : (uint8_t)random(0, 2);
        obs[i] = { 166.0f, k, true };
        break;
      }
    }

    float dTop = duck ? (dy + 9.0f) : (dy + 2.0f);
    float dBot = dy + 19.0f;
    for (int i = 0; i < 4; i++) if (obs[i].active) {
      obs[i].x -= spd * dt;
      if (obs[i].x < -26.0f) { obs[i].active = false; continue; }
      float oTop = (obs[i].kind == 2) ? 58.0f : ((obs[i].kind == 1) ? 68.0f : 74.0f);
      float oBot = (obs[i].kind == 2) ? 74.0f : GND_Y;
      float oW   = (obs[i].kind == 2) ? 20.0f : 9.0f;
      if (obs[i].x < 36.0f && obs[i].x + oW > 21.0f && dTop < oBot && dBot > oTop) {
        if (sc >= 500) ctx.awardTrophy(4);
        ctx.finishScore(sc, (uint16_t)std::min<int32_t>(35, sc / 25));
        return AppResult::GAME_OVER;
      }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.clearCfb(C_BG);
    // Starry sky + crescent moon + parallax desert mesas
    for (int i = 0; i < 12; i++) {
      int sx = ((i * 37 + 11) - (int)(scrollX * 0.10f)) % 160;
      if (sx < 0) sx += 160;
      g.cfbPixel(sx, 14 + (i * 19) % 36, (i & 1) ? C_DKGRAY : C_GRAY);
    }
    g.cfbDisc(136, 22, 6, C_GOLD);
    g.cfbDisc(139, 20, 5, C_BG);
    for (int x = 0; x < 160; x++) {
      int mx = (x + (int)(scrollX * 0.25f)) % 80;
      int mh = (mx < 24) ? (10 + mx / 2) : (mx < 46 ? 22 : (mx < 64 ? 22 - (mx - 46) : 8));
      g.cfbRect(x, (int)GND_Y - mh, 1, mh, C_DKGRAY);
    }
    // Desert ground + scrolling pebbles
    g.cfbRect(0, (int)GND_Y, 160, 20, C_BROWN);
    g.cfbRect(0, (int)GND_Y, 160, 1, C_ORANGE);
    g.cfbRect(0, (int)GND_Y + 1, 160, 1, C_GOLD);
    for (int i = 0; i < 16; i++) {
      int px = ((i * 23) - (int)scrollX) % 160;
      if (px < 0) px += 160;
      g.cfbRect(px, (int)GND_Y + 4 + (i % 4) * 3, 2 + (i & 1), 1, (i & 1) ? C_ORANGE : C_DKGRAY);
    }

    // Hero Dino (2x crispy PAL16 sprite or dedicated crouch form)
    if (duck) {
      int ry = (int)dy + 9;
      g.cfbRect(18, ry + 3, 18, 7, C_GREEN);
      g.cfbRect(20, ry + 1, 14, 3, C_LIME);
      g.cfbRect(32, ry, 10, 6, C_LIME);
      g.cfbPixel(39, ry + 2, C_WHITE);
      g.cfbRect(14, ry + 4, 5, 3, C_GREEN);
      int leg = ((millis() / 90) & 1);
      g.cfbRect(22 + leg * 4, ry + 9, 3, 2, C_GREEN);
      g.cfbRect(29 - leg * 4, ry + 9, 3, 2, C_GREEN);
    } else {
      g.cfbSprite(18, (int)dy, ((millis() / 110) & 1) ? SPR_DINO_A : SPR_DINO_B,
                  SPR_DINO_A_W, SPR_DINO_A_H, 0, 2);
    }

    // Obstacles
    for (int i = 0; i < 4; i++) if (obs[i].active) {
      int ox = (int)obs[i].x;
      if (obs[i].kind == 2) {
        g.cfbSprite(ox, 58, ((millis() / 130) & 1) ? SPR_BIRD_UP : SPR_BIRD_DN,
                    SPR_BIRD_UP_W, SPR_BIRD_UP_H, 0, 2);
      } else {
        int h = obs[i].kind ? 20 : 14;
        int cy = (int)GND_Y - h;
        g.cfbRect(ox + 2, cy, 5, h, C_GREEN);
        g.cfbRect(ox + 3, cy + 1, 1, h - 2, C_LIME);
        g.cfbRect(ox, cy + 4, 2, 5, C_GREEN);
        g.cfbRect(ox + 7, cy + 3, 2, 6, C_GREEN);
        g.cfbPixel(ox + 1, cy + 2, C_WHITE);
      }
    }

    char sb[24];
    snprintf(sb, sizeof(sb), "DIST:%ld", (long)scoreF);
    g.flushCfb(PAL16, 16, sb, "Up/A:Jump   Dn:Duck", &ctx.juice);
  }
};

// =====================================================================
//  12. STAR DODGER
// =====================================================================
class DodgerGame : public IApp {
public:
  float px = 64, py = 48, scoreF = 0;
  struct Star { float x, y, vy; };
  Star st[12] = {};
  void init(AppContext& /*ctx*/) override {
    px = 64; py = 48; scoreF = 0;
    for (int i = 0; i < 12; i++) st[i] = { (float)random(4, 124), (float)-random(0, 64), 26.0f + random(0, 26) };
  }
  AppResult update(AppContext& ctx, float dt) override {
    px = constrain(px + ctx.in.axisX() * 88.0f * dt, 4.0f, 123.0f);
    py = constrain(py + ctx.in.axisY() * 68.0f * dt, 10.0f, 59.0f);
    scoreF += dt * 20.0f;
    float mult = 1.0f + scoreF * 0.003f;
    for (int i = 0; i < 12; i++) {
      st[i].y += st[i].vy * mult * dt;
      if (st[i].y > 64) { st[i].y = 4; st[i].x = (float)random(4, 124); }
      if (hypotf(st[i].x - px, st[i].y - py) < 3.6f) {
        ctx.finishScore((int32_t)scoreF, (uint16_t)(scoreF / 20));
        return AppResult::GAME_OVER;
      }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    g.setDrawColor(C_CYAN); g.drawDisc((int)px, (int)py, 3);
    g.setDrawColor(C_ORANGE);
    for (int i = 0; i < 12; i++) g.drawBox((int)st[i].x - 1, (int)st[i].y - 1, 3, 3);
    char sb[20]; snprintf(sb, sizeof(sb), "%ld", (long)scoreF);
    g.setDrawColor(C_WHITE); g.setFont(FONT_ID_SMALL); g.drawStr(2, 7, sb);
    g.sendBuffer(&ctx.juice);
  }
};

// =====================================================================
//  14. WHACK-A-MOLE
// =====================================================================
class WhackMoleGame : public IApp {
public:
  int cx = 1, cy = 1, activeHole = -1;
  bool isBomb = false;
  float holeT = 0.0f, timeLeft = 35.0f;
  int32_t score = 0;
  void init(AppContext& /*ctx*/) override {
    cx = 1; cy = 1; activeHole = 4; isBomb = false; holeT = 0.9f; timeLeft = 35.0f; score = 0;
  }
  AppResult update(AppContext& ctx, float dt) override {
    timeLeft -= dt;
    if (timeLeft <= 0.0f) { ctx.finishScore(score, (uint16_t)(score / 25)); return AppResult::GAME_OVER; }
    cx = constrain(cx + ctx.in.dirPressedX(), 0, 2);
    cy = constrain(cy + ctx.in.dirPressedY(), 0, 2);
    holeT -= dt;
    if (holeT <= 0.0f) {
      activeHole = (int)random(0, 9);
      isBomb = (random(0, 5) == 0);
      holeT = std::max(0.45f, 1.0f - score * 0.001f);
    }
    if (ctx.in.pressedA()) {
      int sel = cy * 3 + cx;
      if (sel == activeHole) {
        if (isBomb) { score = std::max<int32_t>(0, score - 50); ctx.cue(CueType::HIT); }
        else        { score += 30; ctx.cue(CueType::SCORE); }
        holeT = 0.0f;
      } else ctx.cue(CueType::MOVE);
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) {
      int x = 22 + c * 32, y = 14 + r * 17;
      g.setDrawColor(C_DKGRAY); g.drawBox(x, y + 6, 16, 4);
      if (r * 3 + c == activeHole) {
        if (isBomb) g.drawSprite(x + 4, y, SPR_BOMB_W, SPR_BOMB_H, SPR_BOMB);
        else g.drawSprite(x + 3, y, SPR_MOLE_W, SPR_MOLE_H, SPR_MOLE);
      }
      if (r == cy && c == cx) { g.setDrawColor(C_CYAN); g.drawFrame(x - 2, y - 2, 20, 14); }
    }
    char sb[28]; snprintf(sb, sizeof(sb), "T:%ds  %ld", (int)ceilf(timeLeft), (long)score);
    g.setDrawColor(C_GOLD); g.setFont(FONT_ID_SMALL); g.drawStr(2, 7, sb);
    g.sendBuffer(&ctx.juice);
  }
};

// =====================================================================
//  19. LUNAR LANDER
// =====================================================================
class LunarLanderGame : public IApp {
public:
  float px = 64, py = 12, vx = 6, vy = 0, fuel = 100.0f;
  int padX = 52; int32_t score = 0;
  bool thrusting = false;
  void init(AppContext& /*ctx*/) override {
    px = 20 + random(0, 80); py = 10; vx = 4; vy = 0; fuel = 100; score = 0; padX = 24 + (int)random(0, 64); thrusting = false;
  }
  AppResult update(AppContext& ctx, float dt) override {
    thrusting = false;
    if (fuel > 0.0f) {
      if (ctx.in.joyX() != 0) { vx += ctx.in.axisX() * 28.0f * dt; fuel -= 8.0f * dt; }
      if (ctx.in.downA() || ctx.in.joyY() < 0) { vy -= 36.0f * dt; fuel -= 18.0f * dt; thrusting = true; }
    }
    vy += 16.0f * dt; px = constrain(px + vx * dt, 4.0f, 124.0f); py += vy * dt;
    if (py >= 56.0f) {
      bool onPad = (px >= padX && px <= padX + 20);
      if (onPad && fabsf(vy) < 15.0f && fabsf(vx) < 12.0f) {
        score = 200 + (int32_t)(fuel * 3.0f);
        ctx.cue(CueType::WIN);
      } else {
        score = 20; ctx.cue(CueType::EXPLODE);
      }
      ctx.finishScore(score, (uint16_t)(score / 20));
      return AppResult::GAME_OVER;
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    g.setDrawColor(C_DKGRAY); g.drawHLine(0, 58, 128);
    // Landing pad with velocity-status beacons (Green=Safe, Red=Too Fast!)
    g.setDrawColor(C_GOLD); g.drawBox(padX, 57, 22, 3);
    g.setDrawColor((fabsf(vy) < 15.0f && fabsf(vx) < 12.0f) ? C_GREEN : C_RED);
    g.drawBox(padX, 55, 2, 2); g.drawBox(padX + 20, 55, 2, 2);
    // Apollo Lunar Module
    int lx = (int)px, ly = (int)py;
    g.setDrawColor(C_CYAN); g.drawBox(lx - 3, ly - 5, 7, 3);   // Crew cabin dome
    g.setDrawColor(C_GOLD); g.drawBox(lx - 4, ly - 2, 9, 3);   // Gold foil stage
    g.setDrawColor(C_WHITE);
    g.drawLine(lx - 3, ly + 1, lx - 5, ly + 3);                // Left leg strut
    g.drawLine(lx + 3, ly + 1, lx + 5, ly + 3);                // Right leg strut
    if (thrusting) {
      int fl = 3 + ((millis() / 45) & 3);
      g.setDrawColor(C_ORANGE); g.drawBox(lx - 1, ly + 1, 3, fl);
      g.setDrawColor(C_YELLOW); g.drawPixel(lx, ly + 2);
    }
    char sb[28]; snprintf(sb, sizeof(sb), "FUEL:%d VY:%d", (int)fuel, (int)vy);
    g.setDrawColor(C_WHITE); g.setFont(FONT_ID_SMALL); g.drawStr(2, 7, sb);
    g.sendBuffer(&ctx.juice);
  }
};

// =====================================================================
//  28..29 HELI CAVE & TURBO ROAD
// =====================================================================
class HeliCaveGame : public IApp {
public:
  float hy = 30, vy = 0, scoreF = 0;
  uint8_t topH[32] = {}, gap[32] = {};
  uint32_t scrollT = 0;
  void init(AppContext& /*ctx*/) override {
    hy = 30; vy = 0; scoreF = 0; scrollT = millis();
    for (int i = 0; i < 32; i++) { topH[i] = 10; gap[i] = 34; }
  }
  AppResult update(AppContext& ctx, float dt) override {
    if (ctx.in.downA() || ctx.in.joyY() < 0) vy -= 145.0f * dt;
    else vy += 110.0f * dt;
    vy = constrain(vy, -58.0f, 58.0f);
    hy += vy * dt;
    scoreF += dt * 25.0f;
    if (millis() - scrollT >= 55) {
      scrollT = millis();
      for (int i = 0; i < 31; i++) { topH[i] = topH[i + 1]; gap[i] = gap[i + 1]; }
      int nt = constrain((int)topH[30] + (int)random(-4, 5), 4, 24);
      topH[31] = (uint8_t)nt;
      gap[31] = (uint8_t)std::max(18, 34 - (int)(scoreF / 60));
    }
    if (hy < topH[5] || hy + 6 > topH[5] + gap[5]) {
      ctx.finishScore((int32_t)scoreF, (uint16_t)(scoreF / 25)); return AppResult::GAME_OVER;
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    g.setDrawColor(C_BROWN);
    for (int i = 0; i < 32; i++) {
      g.drawBox(i * 4, 0, 4, topH[i]);
      int bot = topH[i] + gap[i];
      g.drawBox(i * 4, bot, 4, 64 - bot);
    }
    g.setDrawColor(C_CYAN); g.drawSprite(18, (int)hy, SPR_HELI_W, SPR_HELI_H, SPR_HELI);
    char sb[20]; snprintf(sb, sizeof(sb), "%ld", (long)scoreF);
    g.setDrawColor(C_WHITE); g.setFont(FONT_ID_SMALL); g.drawStr(2, 7, sb);
    g.sendBuffer(&ctx.juice);
  }
};

class TurboRoadGame : public IApp {
public:
  float px = 60, scoreF = 0;
  struct Car { float x, y, spd; };
  Car cars[4] = {};
  void init(AppContext& /*ctx*/) override {
    px = 60; scoreF = 0;
    for (int i = 0; i < 4; i++) cars[i] = { 30.0f + (i % 3) * 26.0f, -12.0f - i * 24.0f, 32.0f + i * 5.0f };
  }
  AppResult update(AppContext& ctx, float dt) override {
    float mult = ctx.in.downA() ? 1.75f : 1.0f;
    px = constrain(px + ctx.in.axisX() * 82.0f * dt, 24.0f, 94.0f);
    scoreF += dt * 35.0f * mult;
    for (int i = 0; i < 4; i++) {
      cars[i].y += cars[i].spd * mult * dt;
      if (cars[i].y > 68) {
        cars[i].y = -12;
        cars[i].x = 26.0f + (float)random(0, 4) * 20.0f;
      }
      if (fabsf(cars[i].x - px) < 7.5f && fabsf(cars[i].y - 50.0f) < 9.5f) {
        ctx.finishScore((int32_t)scoreF, (uint16_t)(scoreF / 30)); return AppResult::GAME_OVER;
      }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    g.setDrawColor(C_DKGRAY); g.drawVLine(22, 0, 64); g.drawVLine(105, 0, 64);
    g.setDrawColor(C_CYAN); g.drawSprite((int)px, 50, SPR_RACER_W, SPR_RACER_H, SPR_RACER);
    g.setDrawColor(C_RED);
    for (int i = 0; i < 4; i++) g.drawSprite((int)cars[i].x, (int)cars[i].y, SPR_RACER_W, SPR_RACER_H, SPR_RACER);
    char sb[20]; snprintf(sb, sizeof(sb), "%ld", (long)scoreF);
    g.setDrawColor(C_GOLD); g.setFont(FONT_ID_SMALL); g.drawStr(2, 7, sb);
    g.sendBuffer(&ctx.juice);
  }
};

// =====================================================================
//  36..51 ACTION/SPORTS PACK: BOWLING, SKI FREE, GEO DASH, TANKS, FISHING,
//  LODE RUNNER, AIR HOCKEY, MINI GOLF, ARTILLERY, PIANO TILES, REACTION
// =====================================================================
class BowlingGame : public IApp {
public:
  uint16_t pinsMask = 0x3FF;
  int frame = 1, ball = 1, s1 = 0, s2 = 0, turn = 0;
  float aim = 0.0f, spin = 0.0f, bx = 64, by = 58;
  bool rolling = false; uint8_t phase = 0; float pwr = 0.0f;

  void init(AppContext& /*ctx*/) override {
    pinsMask = 0x3FF; frame = 1; ball = 1; s1 = s2 = turn = 0; phase = 0; aim = 0; spin = 0; rolling = false;
  }
  AppResult update(AppContext& ctx, float dt) override {
    int8_t dx = (turn == 1 && ctx.in.p2.active) ? ctx.in.p2.dx : ctx.in.joyX();
    bool pA = (turn == 1 && ctx.in.p2.active) ? ctx.in.p2.edgeA : ctx.in.pressedA();
    if (!rolling) {
      if (phase == 0) {
        aim = constrain(aim + dx * 28.0f * dt, -18.0f, 18.0f);
        if (pA) { phase = 1; pwr = 0.0f; ctx.cue(CueType::SELECT); }
      } else {
        pwr = fmodf(pwr + 2.2f * dt, 2.0f);
        spin = constrain(spin + dx * 32.0f * dt, -20.0f, 20.0f);
        if (pA) { rolling = true; bx = 64.0f + aim; by = 58.0f; ctx.cue(CueType::SHOOT); }
      }
    } else {
      by -= 65.0f * dt;
      bx += spin * 0.45f * dt;
      if (by <= 22.0f) {
        rolling = false; phase = 0;
        int hit = 0;
        for (int p = 0; p < 10; p++) if (pinsMask & (1 << p)) {
          float px = 54.0f + (p % 4) * 6.5f;
          if (fabsf(bx - px) < 9.5f || random(0, 3) == 0) { pinsMask &= (uint16_t)~(1 << p); hit++; }
        }
        if (turn == 0) s1 += hit * 10; else s2 += hit * 10;
        ctx.cue(hit >= 5 ? CueType::WIN : CueType::SCORE);
        if (pinsMask == 0 || ball == 2) {
          pinsMask = 0x3FF; ball = 1;
          if (ctx.in.p2.active) turn ^= 1;
          if (turn == 0) frame++;
        } else ball = 2;
        if (frame > 5) { ctx.finishScore(s1, (uint16_t)(s1 / 15)); return AppResult::GAME_OVER; }
      }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    g.setDrawColor(C_DKGRAY); g.drawVLine(36, 8, 56); g.drawVLine(92, 8, 56);
    for (int r = 0, p = 0; r < 4; r++) for (int c = 0; c <= r; c++, p++) if (pinsMask & (1 << p)) {
      g.setDrawColor(C_WHITE); g.drawBox(64 - r * 3 + c * 6, 12 + r * 3, 2, 2);
    }
    g.setDrawColor(C_CYAN); g.drawDisc(rolling ? (int)bx : (int)(64 + aim), rolling ? (int)by : 57, 3);
    if (!rolling && phase == 1) { g.setDrawColor(C_GOLD); g.drawBox(10, 50 - (int)(pwr * 12), 4, (int)(pwr * 12)); }
    char sb[28]; snprintf(sb, sizeof(sb), "F%d P1:%d P2:%d", frame, s1, s2);
    g.setDrawColor(C_GOLD); g.setFont(FONT_ID_SMALL); g.drawStr(2, 7, sb);
    g.sendBuffer(&ctx.juice);
  }
};

class SkiFreeGame : public IApp {
public:
  float sx = 64, yetiY = -20, scoreF = 0;
  struct Tree { float x, y; };
  Tree tr[10] = {};
  void init(AppContext& /*ctx*/) override {
    sx = 64; yetiY = -18; scoreF = 0;
    for (int i = 0; i < 10; i++) tr[i] = { (float)random(4, 120), 64.0f + i * 12.0f };
  }
  AppResult update(AppContext& ctx, float dt) override {
    float spd = ctx.in.downA() ? 86.0f : 48.0f;
    sx = constrain(sx + ctx.in.axisX() * 68.0f * dt, 4.0f, 118.0f);
    scoreF += spd * dt * 0.4f;
    for (int i = 0; i < 10; i++) {
      tr[i].y -= spd * dt;
      if (tr[i].y < -8) { tr[i].y = 66; tr[i].x = (float)random(4, 120); }
      if (fabsf(tr[i].x - sx) < 5.0f && fabsf(tr[i].y - 16.0f) < 5.0f) {
        ctx.finishScore((int32_t)scoreF, (uint16_t)(scoreF / 20)); return AppResult::GAME_OVER;
      }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    g.setDrawColor(C_CYAN); g.drawSprite((int)sx, 16, SPR_SKIER_W, SPR_SKIER_H, SPR_SKIER);
    g.setDrawColor(C_GREEN);
    for (int i = 0; i < 10; i++) g.drawSprite((int)tr[i].x, (int)tr[i].y, SPR_TREE_W, SPR_TREE_H, SPR_TREE);
    char sb[20]; snprintf(sb, sizeof(sb), "%ldm", (long)scoreF);
    g.setDrawColor(C_WHITE); g.setFont(FONT_ID_SMALL); g.drawStr(2, 7, sb);
    g.sendBuffer(&ctx.juice);
  }
};

class GeoDashGame : public IApp {
public:
  float cy = 46.0f, vy = 0.0f, scoreF = 0.0f;
  float spk[4] = { 90, 145, 200, 260 };
  void init(AppContext& /*ctx*/) override {
    cy = 46; vy = 0; scoreF = 0;
    for (int i = 0; i < 4; i++) spk[i] = 95.0f + i * 52.0f;
  }
  AppResult update(AppContext& ctx, float dt) override {
    float spd = 68.0f + std::min(40.0f, scoreF * 0.05f);
    scoreF += dt * 22.0f;
    if ((ctx.in.downA() || ctx.in.joyY() < 0) && cy >= 45.8f) {
      vy = -132.0f; ctx.cue(CueType::JUMP, 50, 175);
    }
    vy += 360.0f * dt; cy += vy * dt;
    if (cy > 46.0f) { cy = 46.0f; vy = 0.0f; }

    // Cube rendered at x=[18..26], y=[cy..cy+8]; spike tip aligned cleanly at [spk+2..spk+6, 48..54]
    for (int i = 0; i < 4; i++) {
      spk[i] -= spd * dt;
      if (spk[i] < -10) spk[i] = 136.0f + (float)random(0, 32);
      if (spk[i] + 5 > 19.0f && spk[i] + 1 < 25.0f && cy + 7.0f > 48.0f) {
        ctx.finishScore((int32_t)scoreF, (uint16_t)(scoreF / 20)); return AppResult::GAME_OVER;
      }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    g.setDrawColor(C_CYAN); g.drawHLine(0, 54, 128);
    g.drawSprite(18, (int)cy, SPR_GEOCUBE_W, SPR_GEOCUBE_H, SPR_GEOCUBE);
    g.setDrawColor(C_RED);
    for (int i = 0; i < 4; i++) {
      int x = (int)spk[i];
      g.drawLine(x, 54, x + 3, 47); g.drawLine(x + 3, 47, x + 6, 54);
    }
    char sb[20]; snprintf(sb, sizeof(sb), "%ld", (long)scoreF);
    g.setDrawColor(C_WHITE); g.setFont(FONT_ID_SMALL); g.drawStr(2, 7, sb);
    g.sendBuffer(&ctx.juice);
  }
};

class TanksGame : public IApp {
public:
  float x1 = 16, y1 = 32, a1 = 0, x2 = 104, y2 = 32, a2 = 3.14f;
  float bx = -1, by = 0, bvx = 0, bvy = 0; int bBounces = 0, bOwner = 0;
  int32_t score = 0;
  void init(AppContext& /*ctx*/) override { x1 = 16; y1 = 32; a1 = 0; x2 = 104; y2 = 32; a2 = 3.14f; bx = -1; score = 0; }
  AppResult update(AppContext& ctx, float dt) override {
    x1 = constrain(x1 + ctx.in.axisX() * 44.0f * dt, 6.0f, 114.0f);
    y1 = constrain(y1 + ctx.in.axisY() * 44.0f * dt, 10.0f, 54.0f);
    if (ctx.in.axisX() != 0 || ctx.in.axisY() != 0) a1 = atan2f(ctx.in.axisY(), ctx.in.axisX());
    if (ctx.in.p2.active) {
      x2 = constrain(x2 + ctx.in.p2.dx * 44.0f * dt, 6.0f, 114.0f);
      y2 = constrain(y2 + ctx.in.p2.dy * 44.0f * dt, 10.0f, 54.0f);
      if (ctx.in.p2.dx || ctx.in.p2.dy) a2 = atan2f((float)ctx.in.p2.dy, (float)ctx.in.p2.dx);
    } else {
      y2 += sinf(millis() * 0.002f) * 28.0f * dt;
      a2 = atan2f(y1 - y2, x1 - x2);
    }
    if (bx < 0 && ctx.in.pressedA()) {
      bx = x1 + cosf(a1) * 7; by = y1 + sinf(a1) * 7;
      bvx = cosf(a1) * 95.0f; bvy = sinf(a1) * 95.0f; bBounces = 2; bOwner = 1; ctx.cue(CueType::SHOOT);
    } else if (bx < 0 && !ctx.in.p2.active && random(0, 75) == 0) {
      bx = x2 + cosf(a2) * 7; by = y2 + sinf(a2) * 7;
      bvx = cosf(a2) * 85.0f; bvy = sinf(a2) * 85.0f; bBounces = 1; bOwner = 2;
    }
    if (bx >= 0) {
      bx += bvx * dt; by += bvy * dt;
      if (bx < 3 || bx > 125) { bvx = -bvx; bBounces--; }
      if (by < 9 || by > 61) { bvy = -bvy; bBounces--; }
      if (bBounces < 0) bx = -1;
      else if (bOwner == 1 && hypotf(bx - x2, by - y2) < 6) { bx = -1; score += 100; ctx.cue(CueType::EXPLODE); x2 = 104; y2 = (float)random(14, 52); }
      else if (bOwner == 2 && hypotf(bx - x1, by - y1) < 6) { ctx.finishScore(score, (uint16_t)(score / 25)); return AppResult::GAME_OVER; }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    g.setDrawColor(C_DKGRAY); g.drawFrame(2, 8, 124, 54);
    g.setDrawColor(C_CYAN); g.drawSprite((int)x1 - 4, (int)y1 - 3, SPR_TANK_W, SPR_TANK_H, SPR_TANK);
    g.setDrawColor(C_RED); g.drawSprite((int)x2 - 4, (int)y2 - 3, SPR_TANK_W, SPR_TANK_H, SPR_TANK, true);
    if (bx >= 0) { g.setDrawColor(C_YELLOW); g.drawDisc((int)bx, (int)by, 1); }
    char sb[24]; snprintf(sb, sizeof(sb), "TANKS  %ld", (long)score);
    g.setDrawColor(C_WHITE); g.setFont(FONT_ID_SMALL); g.drawStr(2, 6, sb);
    g.sendBuffer(&ctx.juice);
  }
};

class FishingGame : public IApp {
public:
  enum FState : uint8_t { CAST = 0, WAIT, REEL };
  FState st = CAST;
  float timer = 1.2f, fishProg = 0.35f, tension = 0.25f;
  int32_t score = 0; int fishCaught = 0;
  void init(AppContext& /*ctx*/) override { st = CAST; timer = 1.0f; score = 0; fishCaught = 0; }
  AppResult update(AppContext& ctx, float dt) override {
    if (st == CAST) {
      if (ctx.in.pressedA()) { st = WAIT; timer = 0.8f + (float)random(0, 14) / 10.0f; ctx.cue(CueType::SELECT); }
    } else if (st == WAIT) {
      timer -= dt;
      if (timer <= 0.0f) {
        st = REEL; fishProg = 0.35f; tension = 0.25f;
        ctx.cue(CueType::POWERUP, 160, 120);
      }
    } else {
      // Holding A reels fish in smoothly while building tension; feathering prevents snapping!
      if (ctx.in.downA()) {
        fishProg += 0.44f * dt;
        tension += 0.62f * dt;
      } else {
        fishProg -= 0.14f * dt;
        tension = std::max(0.0f, tension - 0.52f * dt);
      }
      if (tension >= 1.0f || fishProg <= 0.0f) {
        ctx.cue(CueType::HIT);
        ctx.finishScore(score, (uint16_t)(score / 25));
        return AppResult::GAME_OVER;
      }
      if (fishProg >= 1.0f) {
        fishCaught++; score += 100 + (int32_t)random(0, 60);
        ctx.cue(CueType::WIN);
        st = CAST;
      }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    g.setDrawColor(C_BLUE); g.drawBox(0, 28, 128, 36);
    g.setDrawColor(C_CYAN); g.drawSprite(10, 21, SPR_BOAT_W, SPR_BOAT_H, SPR_BOAT);
    if (st == WAIT) {
      g.setDrawColor(C_WHITE); g.drawLine(19, 24, 72, 34);
      g.setDrawColor(C_GOLD); g.setFont(FONT_ID_UI); g.drawStr(36, 18, "WAIT FOR BITE...");
    } else if (st == CAST) {
      g.setDrawColor(C_WHITE); g.setFont(FONT_ID_UI); g.drawStr(28, 18, "[A] CAST LINE");
    } else {
      g.drawSprite(110 - (int)(fishProg * 80), 40, SPR_FISH_W, SPR_FISH_H, SPR_FISH, true);
      g.setDrawColor(C_WHITE); g.drawFrame(14, 52, 100, 7);
      g.setDrawColor(tension > 0.75f ? C_RED : C_CYAN); g.drawBox(15, 53, (int)(tension * 98), 5);
      g.setDrawColor(C_GREEN); g.drawBox(15, 11, (int)(fishProg * 98), 4);
    }
    char sb[24]; snprintf(sb, sizeof(sb), "FISH:%d  %ld", fishCaught, (long)score);
    g.setDrawColor(C_GOLD); g.setFont(FONT_ID_SMALL); g.drawStr(2, 7, sb);
    g.sendBuffer(&ctx.juice);
  }
};

class LodeRunnerGame : public IApp {
public:
  // 3 Multi-Tier Levels + Facing-Only Dig + Non-Blocking Gravity!
  static constexpr int GW = 16, GH = 8;
  uint8_t map[GH][GW] = {}; // 0=air, 1=brick, 2=ladder, 3=gold, 4=dug
  float dugTmr[GH][GW] = {};
  float px = 2, py = 6, g1x = 12, g1y = 6;
  int8_t facing = 1;
  int lvl = 0, goldLeft = 0; int32_t score = 0;

  void loadLevel(int l) {
    static const char* const LV[3][8] = {
      {
        "................",
        "..G..L.....G.L..",
        "#####L#######L##",
        ".....L.......L..",
        ".G.L.L...G...L..",
        "###L#######L####",
        "...L.......L....",
        "################"
      },
      {
        "................",
        ".G....L....G....",
        "####L###L#####L#",
        "....L...L.....L.",
        "..L.G...L.G...L.",
        "##L#######L###L#",
        "..L.......L.....",
        "################"
      },
      {
        "..G..........G..",
        "####L####L####L#",
        "....L....L....L.",
        ".G..L..G.L..G.L.",
        "#L#####L###L###.",
        ".L.....L...L....",
        ".L.....L...L....",
        "################"
      }
    };
    lvl = l % 3; goldLeft = 0;
    memset(dugTmr, 0, sizeof(dugTmr));
    for (int y = 0; y < GH; y++) for (int x = 0; x < GW; x++) {
      char ch = LV[lvl][y][x];
      map[y][x] = (ch == '#') ? 1 : ((ch == 'L') ? 2 : ((ch == 'G') ? 3 : 0));
      if (ch == 'G') goldLeft++;
    }
    px = 1; py = 6; g1x = 13; g1y = 6;
  }
  void init(AppContext& /*ctx*/) override { score = 0; facing = 1; loadLevel(0); }
  AppResult update(AppContext& ctx, float dt) override {
    for (int y = 0; y < GH; y++) for (int x = 0; x < GW; x++) if (map[y][x] == 4) {
      dugTmr[y][x] -= dt;
      if (dugTmr[y][x] <= 0.0f) map[y][x] = 1;
    }
    int ix = (int)(px + 0.4f), iy = (int)(py + 0.4f);
    if (ctx.in.joyX() != 0) facing = ctx.in.joyX();

    bool onLadder = (iy >= 0 && iy < GH && map[iy][ix] == 2);
    bool supported = onLadder || (iy + 1 < GH && (map[iy + 1][ix] == 1 || map[iy + 1][ix] == 2));

    if (!supported) {
      py += 4.6f * dt; // Non-blocking smooth gravity!
    } else {
      float nx = px + ctx.in.axisX() * 4.5f * dt;
      int nxi = (int)(nx + 0.4f);
      if (nxi >= 0 && nxi < GW && map[iy][nxi] != 1) px = nx;
      if (onLadder && ctx.in.joyY() != 0) {
        float ny = py + ctx.in.axisY() * 4.0f * dt;
        int nyi = (int)(ny + 0.4f);
        if (nyi >= 0 && nyi < GH && map[nyi][ix] != 1) py = ny;
      }
    }

    // Dig strictly in current facing direction!
    if (ctx.in.pressedA() || ctx.in.pressedB()) {
      int tx = ix + facing, ty = iy + 1;
      if (tx >= 0 && tx < GW && ty < GH && map[ty][tx] == 1 && map[iy][tx] == 0) {
        map[ty][tx] = 4; dugTmr[ty][tx] = 4.0f; ctx.cue(CueType::SHOOT);
      }
    }

    ix = (int)(px + 0.4f); iy = (int)(py + 0.4f);
    if (iy >= 0 && iy < GH && map[iy][ix] == 3) {
      map[iy][ix] = 0; goldLeft--; score += 100; ctx.cue(CueType::SCORE);
      if (goldLeft <= 0) { score += 250; loadLevel(lvl + 1); ctx.cue(CueType::WIN); }
    }

    // Simple Patrol Guard
    g1x += ((px > g1x) ? 1.8f : -1.8f) * dt;
    if (fabsf(g1x - px) < 0.6f && fabsf(g1y - py) < 0.7f) {
      ctx.finishScore(score, (uint16_t)(score / 25)); return AppResult::GAME_OVER;
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    for (int y = 0; y < GH; y++) for (int x = 0; x < GW; x++) {
      if (map[y][x] == 1) { g.setDrawColor(C_BROWN); g.drawBox(x * 8, 8 + y * 7, 7, 6); }
      else if (map[y][x] == 2) { g.setDrawColor(C_YELLOW); g.drawVLine(x * 8 + 1, 8 + y * 7, 7); g.drawVLine(x * 8 + 5, 8 + y * 7, 7); g.drawHLine(x * 8 + 1, 11 + y * 7, 5); }
      else if (map[y][x] == 3) g.drawSprite(x * 8, 8 + y * 7, SPR_GEM_W, SPR_GEM_H, SPR_GEM);
    }
    g.drawSprite((int)(px * 8), 8 + (int)(py * 7), SPR_HERO_W, SPR_HERO_H, SPR_HERO, facing < 0);
    g.drawSprite((int)(g1x * 8), 8 + (int)(g1y * 7), SPR_SLIME_W, SPR_SLIME_H, SPR_SLIME);
    char sb[24]; snprintf(sb, sizeof(sb), "LV%d GOLD:%d %ld", lvl + 1, goldLeft, (long)score);
    g.setDrawColor(C_WHITE); g.setFont(FONT_ID_SMALL); g.drawStr(2, 6, sb);
    g.sendBuffer(&ctx.juice);
  }
};

class AirHockeyGame : public IApp {
public:
  float p1x = 24, p1y = 32, p2x = 104, p2y = 32, bx = 64, by = 32, bvx = 52, bvy = 22;
  int s1 = 0, s2 = 0;
  void init(AppContext& /*ctx*/) override { p1x = 24; p1y = 32; p2x = 104; p2y = 32; bx = 64; by = 32; bvx = 48; bvy = 20; s1 = s2 = 0; }
  AppResult update(AppContext& ctx, float dt) override {
    p1x = constrain(p1x + ctx.in.axisX() * 82.0f * dt, 8.0f, 58.0f);
    p1y = constrain(p1y + ctx.in.axisY() * 82.0f * dt, 12.0f, 54.0f);
    if (ctx.in.p2.active) {
      p2x = constrain(p2x + ctx.in.p2.dx * 82.0f * dt, 70.0f, 120.0f);
      p2y = constrain(p2y + ctx.in.p2.dy * 82.0f * dt, 12.0f, 54.0f);
    } else {
      p2y = constrain(p2y + (by - p2y) * 3.8f * dt, 12.0f, 54.0f);
      p2x = constrain(p2x + ((bx > 66 ? bx : 104.0f) - p2x) * 2.5f * dt, 70.0f, 118.0f);
    }
    bx += bvx * dt; by += bvy * dt; bvx *= 0.995f; bvy *= 0.995f;
    if (by < 10 || by > 56) { bvy = -bvy; by = constrain(by, 10.0f, 56.0f); }
    if (hypotf(bx - p1x, by - p1y) < 7.0f) { float a = atan2f(by - p1y, bx - p1x); bvx = cosf(a) * 98.0f; bvy = sinf(a) * 98.0f; ctx.cue(CueType::SHOOT); }
    if (hypotf(bx - p2x, by - p2y) < 7.0f) { float a = atan2f(by - p2y, bx - p2x); bvx = cosf(a) * 98.0f; bvy = sinf(a) * 98.0f; ctx.cue(CueType::SHOOT); }
    if (bx < 3 && by >= 22 && by <= 44) { s2++; bx = 64; by = 32; bvx = 35; ctx.cue(CueType::HIT); }
    else if (bx < 4) { bvx = fabsf(bvx); bx = 4; }
    if (bx > 125 && by >= 22 && by <= 44) { s1++; bx = 64; by = 32; bvx = -35; ctx.cue(CueType::SCORE); }
    else if (bx > 124) { bvx = -fabsf(bvx); bx = 124; }
    if (s1 >= 5 || s2 >= 5) { ctx.finishScore(s1 * 100 - s2 * 20, s1 > s2 ? 25 : 5); return AppResult::GAME_OVER; }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    g.setDrawColor(C_DKGRAY); g.drawFrame(2, 8, 124, 52); g.drawVLine(64, 8, 52);
    g.setDrawColor(C_CYAN); g.drawDisc((int)p1x, (int)p1y, 4);
    g.setDrawColor(C_RED); g.drawDisc((int)p2x, (int)p2y, 4);
    g.setDrawColor(C_WHITE); g.drawDisc((int)bx, (int)by, 2);
    char sb[24]; snprintf(sb, sizeof(sb), "%d : %d", s1, s2);
    g.setDrawColor(C_GOLD); g.setFont(FONT_ID_UI); g.drawStr(54, 7, sb);
    g.sendBuffer(&ctx.juice);
  }
};

class MiniGolfGame : public IApp {
public:
  float bx = 18, by = 44, bvx = 0, bvy = 0, hx = 108, hy = 22, aimA = 0.0f, pwr = 0.4f;
  int hole = 1, strokes = 0; bool charging = false, moving = false;
  void setupHole(int h) {
    hole = h; bx = 18; by = (h & 1) ? 46.0f : 20.0f; bvx = bvy = 0;
    hx = 104 + (float)(h % 3) * 4.0f; hy = (h & 1) ? 20.0f : 44.0f; moving = charging = false;
  }
  void init(AppContext& /*ctx*/) override { strokes = 0; setupHole(1); }
  AppResult update(AppContext& ctx, float dt) override {
    if (!moving) {
      aimA += ctx.in.axisX() * 2.2f * dt; // Frame-rate independent smooth dt aiming!
      if (ctx.in.downA()) { charging = true; pwr = fmodf(pwr + 1.1f * dt, 1.0f); }
      else if (charging) {
        charging = false; moving = true; strokes++;
        float spd = 30.0f + pwr * 88.0f;
        bvx = cosf(aimA) * spd; bvy = sinf(aimA) * spd;
        ctx.cue(CueType::SHOOT);
      }
    } else {
      bx += bvx * dt; by += bvy * dt; bvx *= powf(0.28f, dt); bvy *= powf(0.28f, dt);
      if (bx < 6 || bx > 122) { bvx = -bvx; bx = constrain(bx, 6.0f, 122.0f); }
      if (by < 10 || by > 58) { bvy = -bvy; by = constrain(by, 10.0f, 58.0f); }
      if (hypotf(bx - hx, by - hy) < 4.5f) {
        ctx.cue(CueType::WIN);
        if (hole >= 5) { ctx.finishScore(std::max<int32_t>(50, 500 - strokes * 25), 25); return AppResult::GAME_OVER; }
        setupHole(hole + 1);
      }
      if (hypotf(bvx, bvy) < 4.0f) { bvx = bvy = 0; moving = false; }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    g.setDrawColor(C_GREEN); g.drawFrame(4, 9, 120, 50);
    g.setDrawColor(C_WHITE); g.drawCircle((int)hx, (int)hy, 3);
    g.setDrawColor(C_GOLD); g.drawVLine((int)hx, (int)hy - 8, 8);
    g.setDrawColor(C_WHITE); g.drawDisc((int)bx, (int)by, 2);
    if (!moving) {
      g.setDrawColor(C_CYAN);
      g.drawLine((int)bx, (int)by, (int)(bx + cosf(aimA) * (10 + pwr * 12)), (int)(by + sinf(aimA) * (10 + pwr * 12)));
    }
    char sb[24]; snprintf(sb, sizeof(sb), "H%d/5  PUTT:%d", hole, strokes);
    g.setDrawColor(C_WHITE); g.setFont(FONT_ID_SMALL); g.drawStr(2, 7, sb);
    g.sendBuffer(&ctx.juice);
  }
};

class ArtilleryGame : public IApp {
public:
  float ang[2] = { -0.78f, -2.35f }, pwr[2] = { 0.65f, 0.65f }, wind = 0.0f;
  int turn = 0; bool flying = false;
  float bx = 0, by = 0, bvx = 0, bvy = 0; int32_t score = 0;
  void init(AppContext& /*ctx*/) override { turn = 0; flying = false; score = 0; wind = (float)random(-15, 16); }
  AppResult update(AppContext& ctx, float dt) override {
    if (!flying) {
      int8_t dx = (turn == 1 && ctx.in.p2.active) ? ctx.in.p2.dx : ctx.in.joyX();
      int8_t dy = (turn == 1 && ctx.in.p2.active) ? ctx.in.p2.dy : ctx.in.joyY();
      bool fire = (turn == 1 && ctx.in.p2.active) ? ctx.in.p2.edgeA : ctx.in.pressedA();
      if (turn == 1 && !ctx.in.p2.active) {
        ang[1] = -2.30f; pwr[1] = 0.62f + (float)random(-10, 11) / 100.0f; fire = true;
      } else {
        ang[turn] += dx * 1.1f * dt;
        pwr[turn] = constrain(pwr[turn] - dy * 0.45f * dt, 0.2f, 1.0f);
      }
      if (fire) {
        flying = true; bx = turn == 0 ? 16.0f : 112.0f; by = 52.0f;
        float sp = pwr[turn] * 115.0f;
        bvx = cosf(ang[turn]) * sp; bvy = sinf(ang[turn]) * sp;
        ctx.cue(CueType::SHOOT);
      }
    } else {
      bvx += wind * dt; bvy += 58.0f * dt;
      bx += bvx * dt; by += bvy * dt;
      if (turn == 0 && hypotf(bx - 112, by - 54) < 7) { score = 300; ctx.cue(CueType::EXPLODE); ctx.finishScore(score, 25); return AppResult::GAME_OVER; }
      if (turn == 1 && hypotf(bx - 16,  by - 54) < 7) { ctx.cue(CueType::EXPLODE); ctx.finishScore(20, 5); return AppResult::GAME_OVER; }
      if (by > 58 || bx < 0 || bx > 128) { flying = false; turn ^= 1; wind = (float)random(-16, 17); }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    g.setDrawColor(C_BROWN); g.drawBox(0, 56, 128, 8);
    g.drawSprite(12, 50, SPR_TANK_W, SPR_TANK_H, SPR_TANK);
    g.drawSprite(108, 50, SPR_TANK_W, SPR_TANK_H, SPR_TANK, true);
    if (!flying) {
      float sx = turn == 0 ? 16 : 112;
      g.setDrawColor(C_CYAN); g.drawLine((int)sx, 52, (int)(sx + cosf(ang[turn]) * 10), (int)(52 + sinf(ang[turn]) * 10));
    } else { g.setDrawColor(C_GOLD); g.drawDisc((int)bx, (int)by, 2); }
    char sb[28]; snprintf(sb, sizeof(sb), "P%d PWR:%d W:%+d", turn + 1, (int)(pwr[turn] * 100), (int)wind);
    g.setDrawColor(C_WHITE); g.setFont(FONT_ID_SMALL); g.drawStr(2, 7, sb);
    g.sendBuffer(&ctx.juice);
  }
};

class PianoTilesGame : public IApp {
public:
  struct Tile { float y; int lane; };
  Tile tiles[4] = {};
  int32_t score = 0; float spd = 34.0f;
  void init(AppContext& /*ctx*/) override {
    score = 0; spd = 34.0f;
    for (int i = 0; i < 4; i++) tiles[i] = { -16.0f - i * 20.0f, (int)random(0, 4) };
  }
  AppResult update(AppContext& ctx, float dt) override {
    int hitLane = -1;
    if (ctx.in.dirPressedX() < 0) hitLane = 0;
    else if (ctx.in.dirPressedY() > 0) hitLane = 1;
    else if (ctx.in.dirPressedY() < 0) hitLane = 2;
    else if (ctx.in.dirPressedX() > 0) hitLane = 3;

    spd = 34.0f + std::min(55.0f, score * 0.4f);
    for (int i = 0; i < 4; i++) {
      tiles[i].y += spd * dt;
      if (hitLane == tiles[i].lane && tiles[i].y >= 36 && tiles[i].y <= 60) {
        tiles[i].y = -24.0f; tiles[i].lane = (int)random(0, 4);
        score += 10; ctx.cue(CueType::SCORE, 40 + hitLane * 80, 180); hitLane = -1;
      } else if (tiles[i].y > 60) {
        ctx.finishScore(score, (uint16_t)(score / 20)); return AppResult::GAME_OVER;
      }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    for (int l = 1; l < 4; l++) { g.setDrawColor(C_DKGRAY); g.drawVLine(l * 32, 8, 56); }
    g.setDrawColor(C_CYAN); g.drawHLine(0, 50, 128);
    g.setDrawColor(C_WHITE);
    for (int i = 0; i < 4; i++) g.drawBox(tiles[i].lane * 32 + 4, (int)tiles[i].y, 24, 12);
    char sb[20]; snprintf(sb, sizeof(sb), "TILES %ld", (long)score);
    g.setDrawColor(C_GOLD); g.setFont(FONT_ID_SMALL); g.drawStr(2, 7, sb);
    g.sendBuffer(&ctx.juice);
  }
};

class ReactionGame : public IApp {
public:
  uint8_t state = 0; // 0=Wait, 1=Flash Go, 2=Done
  uint32_t goAtMs = 0;
  int32_t msRes = 0;
  void init(AppContext& /*ctx*/) override { state = 0; goAtMs = millis() + 1400 + (uint32_t)random(0, 2400); msRes = 0; }
  AppResult update(AppContext& ctx, float /*dt*/) override {
    uint32_t now = millis();
    if (state == 0) {
      if ((int32_t)(now - goAtMs) >= 0) {
        state = 1; ctx.cue(CueType::POWERUP, 160, 120);
      } else if (ctx.in.pressedA()) {
        ctx.finishScore(0, 0); return AppResult::GAME_OVER;
      }
    } else if (state == 1) {
      if (ctx.in.pressedA()) {
        msRes = (int32_t)(now - goAtMs);
        int32_t sc = std::max<int32_t>(50, 800 - msRes);
        ctx.finishScore(sc, 20); return AppResult::GAME_OVER;
      }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.hdClear(state == 1 ? col::CYAN : col::BG_DARK, col::BG_VOID);
    g.hdText(160, 120, 3, state == 1 ? col::BG_VOID : col::WHITE,
             state == 1 ? "PRESS [A] NOW!" : "WAIT FOR CYAN FLASH...", true, state == 0);
    g.hdFlush(true, &ctx.juice);
  }
};

IApp* createDinoRunGame()     { return new DinoRunGame(); }
IApp* createDodgerGame()      { return new DodgerGame(); }
IApp* createWhackMoleGame()   { return new WhackMoleGame(); }
IApp* createLunarLanderGame() { return new LunarLanderGame(); }
IApp* createHeliCaveGame()    { return new HeliCaveGame(); }
IApp* createTurboRoadGame()   { return new TurboRoadGame(); }
IApp* createBowlingGame()     { return new BowlingGame(); }
IApp* createSkiFreeGame()     { return new SkiFreeGame(); }
IApp* createGeoDashGame()     { return new GeoDashGame(); }
IApp* createTanksGame()       { return new TanksGame(); }
IApp* createFishingGame()     { return new FishingGame(); }
IApp* createLodeRunnerGame()  { return new LodeRunnerGame(); }
IApp* createAirHockeyGame()   { return new AirHockeyGame(); }
IApp* createMiniGolfGame()    { return new MiniGolfGame(); }
IApp* createArtilleryGame()   { return new ArtilleryGame(); }
IApp* createPianoTilesGame()  { return new PianoTilesGame(); }
IApp* createReactionGame()    { return new ReactionGame(); }
