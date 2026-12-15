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
//  5. FLAPPY BIRD HD (160x108 SKYLINE PARALLAX + 3D SHADED PIPES)
// =====================================================================
class FlappyGame : public IApp {
public:
  uint16_t pal[16] = {};
  float by = 48.0f, vy = 0.0f, scrollBg = 0.0f;
  struct Pipe { float x; int gapY; bool passed; };
  Pipe pipes[3] = {};
  int32_t score = 0;

  void init(AppContext& /*ctx*/) override {
    for (int i = 0; i < 16; i++) pal[i] = PAL16[i];
    pal[0] = rgb565( 12,  24,  54); // Deep twilight sky
    pal[1] = rgb565( 22,  46,  92); // Mid horizon
    pal[11]= rgb565( 18,  26,  44); // City silhouette
    by = 46.0f; vy = 0.0f; scrollBg = 0.0f; score = 0;
    for (int i = 0; i < 3; i++) pipes[i] = { 130.0f + i * 62.0f, 26 + (int)random(0, 40), false };
  }
  AppResult update(AppContext& ctx, float dt) override {
    if (ctx.in.pressedA() || ctx.in.dirPressedY() < 0) {
      vy = -124.0f;
      ctx.cue(CueType::JUMP, 68, (int)(by * 2));
    }
    vy += 340.0f * dt;
    by += vy * dt;
    if (by < 2.0f || by > 91.0f) {
      if (score >= 10) ctx.awardTrophy(1);
      ctx.finishScore(score, (uint16_t)std::min<int32_t>(30, score * 2));
      return AppResult::GAME_OVER;
    }
    float spd = 56.0f + std::min(42.0f, (float)score * 1.4f);
    scrollBg += spd * 0.3f * dt;
    for (int i = 0; i < 3; i++) {
      pipes[i].x -= spd * dt;
      if (pipes[i].x < -18.0f) {
        pipes[i].x += 186.0f;
        pipes[i].gapY = 22 + (int)random(0, 42);
        pipes[i].passed = false;
      }
      if (!pipes[i].passed && pipes[i].x + 12 < 32) {
        pipes[i].passed = true; score++;
        ctx.cue(CueType::SCORE, 80, 50);
      }
      if (32 + 8 > pipes[i].x && 32 < pipes[i].x + 14) {
        if (by < pipes[i].gapY || by + 6 > pipes[i].gapY + 30) {
          if (score >= 10) ctx.awardTrophy(1);
          ctx.finishScore(score, (uint16_t)std::min<int32_t>(30, score * 2));
          return AppResult::GAME_OVER;
        }
      }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.clearCfb(0);
    g.cfbRect(0, 48, hw::CFB_W, 50, 1);
    for (int b = 0; b < 9; b++) {
      int bx = (b * 24 - ((int)scrollBg % 24));
      int bh = 16 + ((b * 13) % 24);
      g.cfbRect(bx, 96 - bh, 18, bh, 11);
    }
    g.cfbRect(0, 96, hw::CFB_W, 12, C_GREEN);
    g.cfbRect(0, 96, hw::CFB_W, 2, C_LIME);
    for (int i = 0; i < 3; i++) {
      int px = (int)pipes[i].x, gy = pipes[i].gapY, gb = gy + 30;
      g.cfbRect(px, 0, 14, gy, C_GREEN);
      g.cfbRect(px + 2, 0, 3, gy, C_LIME);
      g.cfbRect(px - 1, gy - 4, 16, 4, C_LIME);
      g.cfbRect(px, gb, 14, 96 - gb, C_GREEN);
      g.cfbRect(px + 2, gb, 3, 96 - gb, C_LIME);
      g.cfbRect(px - 1, gb, 16, 4, C_LIME);
    }
    g.cfbSprite(30, (int)by, (vy < 0) ? SPR_BIRD_UP : SPR_BIRD_DN, SPR_BIRD_UP_W, SPR_BIRD_UP_H, 0, 1);
    char sb[20]; snprintf(sb, sizeof(sb), "SCORE %ld", (long)score);
    g.flushCfb(pal, 16, "FLAPPY HD", sb, &ctx.juice);
  }
};

// =====================================================================
//  6. NEON SNAKE (64x32 grid, 2x2 px cells)
// =====================================================================
class SnakeGame : public IApp {
public:
  int8_t sx[128] = {}, sy[128] = {};
  int len = 4;
  int8_t dx = 1, dy = 0, qx = 1, qy = 0;
  int8_t ax = 18, ay = 8;
  uint32_t stepTmr = 0;
  int32_t score = 0;

  void placeApple() {
    for (int tries = 0; tries < 50; tries++) {
      int8_t nx = (int8_t)random(1, 31), ny = (int8_t)random(3, 30);
      bool hit = false;
      for (int i = 0; i < len; i++) if (sx[i] == nx && sy[i] == ny) hit = true;
      if (!hit) { ax = nx; ay = ny; return; }
    }
  }
  void init(AppContext& /*ctx*/) override {
    len = 4; dx = 1; dy = 0; qx = 1; qy = 0; score = 0;
    for (int i = 0; i < len; i++) { sx[i] = 12 - i; sy[i] = 16; }
    placeApple(); stepTmr = millis();
  }
  AppResult update(AppContext& ctx, float /*dt*/) override {
    int8_t jx = ctx.in.joyX(), jy = ctx.in.joyY();
    if (jx != 0 && dx == 0) { qx = jx; qy = 0; }
    else if (jy != 0 && dy == 0) { qx = 0; qy = jy; }

    uint32_t spd = (uint32_t)std::max(55, 130 - len * 3);
    if (millis() - stepTmr >= spd) {
      stepTmr = millis();
      dx = qx; dy = qy;
      int8_t nx = sx[0] + dx, ny = sy[0] + dy;
      if (nx < 1 || nx >= 31 || ny < 2 || ny >= 31) {
        if (len >= 15) ctx.awardTrophy(2);
        ctx.finishScore(score, (uint16_t)(len));
        return AppResult::GAME_OVER;
      }
      for (int i = 0; i < len - 1; i++) {
        if (sx[i] == nx && sy[i] == ny) {
          if (len >= 15) ctx.awardTrophy(2);
          ctx.finishScore(score, (uint16_t)(len));
          return AppResult::GAME_OVER;
        }
      }
      for (int i = std::min(127, len); i > 0; i--) { sx[i] = sx[i - 1]; sy[i] = sy[i - 1]; }
      sx[0] = nx; sy[0] = ny;
      if (nx == ax && ny == ay) {
        if (len < 126) len++;
        score += 10;
        placeApple();
        ctx.cue(CueType::SCORE, nx * 10, ny * 6);
      }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.clearBuffer();
    g.setDrawColor(C_DKGRAY); g.drawFrame(0, 6, 128, 58);
    g.drawSprite(ax * 4, ay * 2 - 2, SPR_APPLE_W, SPR_APPLE_H, SPR_APPLE);
    for (int i = len - 1; i >= 0; i--) {
      g.setDrawColor(i == 0 ? C_WHITE : C_CYAN);
      g.drawBox(sx[i] * 4, sy[i] * 2, 3, 2);
    }
    char sb[24]; snprintf(sb, sizeof(sb), "LEN %d  %ld", len, (long)score);
    g.setDrawColor(C_GOLD); g.setFont(FONT_ID_SMALL); g.drawStr(2, 6, sb);
    g.sendBuffer(&ctx.juice);
  }
};

// =====================================================================
//  8. PONG PRO (1P AI OR 2P PHONE CONTROLLER)
// =====================================================================
class PongGame : public IApp {
public:
  float p1y = 24, p2y = 24, bx = 64, by = 32, bvx = 68, bvy = 32;
  int s1 = 0, s2 = 0;

  void resetBall(int dir) {
    bx = 64; by = 32;
    bvx = (float)dir * 66.0f;
    bvy = (random(0, 2) ? 1.0f : -1.0f) * (24.0f + random(0, 26));
  }
  void init(AppContext& /*ctx*/) override {
    p1y = 24; p2y = 24; s1 = 0; s2 = 0; resetBall(1);
  }
  AppResult update(AppContext& ctx, float dt) override {
    p1y = constrain(p1y + ctx.in.axisY() * 76.0f * dt, 8.0f, 48.0f);
    if (ctx.in.p2.active) {
      p2y = constrain(p2y + (float)ctx.in.p2.dy * 76.0f * dt, 8.0f, 48.0f);
    } else {
      float aim = by - 7.0f;
      if (p2y + 2 < aim) p2y += 56.0f * dt;
      else if (p2y - 2 > aim) p2y -= 56.0f * dt;
      p2y = constrain(p2y, 8.0f, 48.0f);
    }
    bx += bvx * dt; by += bvy * dt;
    if (by < 8) { by = 8; bvy = fabsf(bvy); }
    if (by > 61) { by = 61; bvy = -fabsf(bvy); }

    if (bx <= 9 && bx >= 4 && by >= p1y - 2 && by <= p1y + 16) {
      bx = 9; bvx = fabsf(bvx) * 1.06f;
      bvy = ((by - (p1y + 7.0f)) / 7.0f) * 58.0f;
      ctx.cue(CueType::SHOOT, 24, (int)(by * 3));
    }
    if (bx >= 117 && bx <= 122 && by >= p2y - 2 && by <= p2y + 16) {
      bx = 117; bvx = -fabsf(bvx) * 1.06f;
      bvy = ((by - (p2y + 7.0f)) / 7.0f) * 58.0f;
      ctx.cue(CueType::SHOOT, 290, (int)(by * 3));
    }
    if (bx < 0) { s2++; ctx.cue(CueType::HIT); resetBall(1); }
    else if (bx > 128) { s1++; ctx.cue(CueType::SCORE); resetBall(-1); }

    if (s1 >= 5 || s2 >= 5) {
      if (s1 > s2) ctx.awardTrophy(5);
      ctx.finishScore(s1 * 100 - s2 * 20, s1 > s2 ? 25 : 5);
      return AppResult::GAME_OVER;
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.clearBuffer();
    g.setDrawColor(C_DKGRAY); g.drawHLine(0, 7, 128);
    for (int y = 9; y < 63; y += 6) g.drawVLine(64, y, 3);
    g.setDrawColor(C_CYAN); g.drawBox(4, (int)p1y, 3, 14);
    g.setDrawColor(ctx.in.p2.active ? C_GREEN : C_RED); g.drawBox(121, (int)p2y, 3, 14);
    g.setDrawColor(C_WHITE); g.drawDisc((int)bx, (int)by, 2);
    char sb[24]; snprintf(sb, sizeof(sb), "%d : %d %s", s1, s2, ctx.in.p2.active ? "2P" : "AI");
    g.setDrawColor(C_GOLD); g.setFont(FONT_ID_UI); g.drawStr(46, 7, sb);
    g.sendBuffer(&ctx.juice);
  }
};

// =====================================================================
//  9. BREAKOUT HD (160x108 BEVELED BRICKS, ARMOR CRACKS & MULTI-BALL)
// =====================================================================
class BreakoutGame : public IApp {
public:
  uint16_t pal[16] = {};
  float padX = 64.0f, padW = 30.0f;
  struct Ball { float x, y, vx, vy; bool active; };
  Ball balls[3] = {};
  uint8_t bricks[5][10] = {};
  struct Drop { float x, y; uint8_t kind; bool active; };
  Drop drops[3] = {};
  int lives = 3; int32_t score = 0; float wideTmr = 0.0f;

  void spawnWave() {
    for (int r = 0; r < 5; r++) for (int c = 0; c < 10; c++) bricks[r][c] = (r == 0) ? 2 : 1;
    balls[0] = { padX + padW * 0.5f, 92.0f, 68.0f, -78.0f, true };
    balls[1].active = balls[2].active = false;
  }
  void init(AppContext& /*ctx*/) override {
    for (int i = 0; i < 16; i++) pal[i] = PAL16[i];
    pal[0] = rgb565(10, 12, 22); pal[1] = col::CYAN;
    padX = 65; padW = 30; lives = 3; score = 0; wideTmr = 0;
    memset(drops, 0, sizeof(drops)); spawnWave();
  }
  AppResult update(AppContext& ctx, float dt) override {
    if (wideTmr > 0.0f) { wideTmr -= dt; if (wideTmr <= 0.0f) padW = 30.0f; }
    padX = constrain(padX + ctx.in.axisX() * 124.0f * dt, 2.0f, 158.0f - padW);

    for (int d = 0; d < 3; d++) if (drops[d].active) {
      drops[d].y += 42.0f * dt;
      if (drops[d].y >= 95 && drops[d].x >= padX && drops[d].x <= padX + padW) {
        drops[d].active = false;
        if (drops[d].kind == 0) {
          for (int b = 1; b < 3; b++) if (!balls[b].active) {
            balls[b] = { padX + padW * 0.5f, 90.0f, (b == 1 ? -72.0f : 72.0f), -76.0f, true }; break;
          }
        } else { wideTmr = 10.0f; padW = 44.0f; }
        ctx.cue(CueType::POWERUP, (int)(padX * 2), 200);
      } else if (drops[d].y > 108) drops[d].active = false;
    }

    int activeBalls = 0, bricksLeft = 0;
    for (int r = 0; r < 5; r++) for (int c = 0; c < 10; c++) if (bricks[r][c]) bricksLeft++;
    if (bricksLeft == 0) { score += 350; spawnWave(); ctx.cue(CueType::WIN); return AppResult::RUNNING; }

    for (int b = 0; b < 3; b++) {
      if (!balls[b].active) continue;
      activeBalls++;
      float prevX = balls[b].x, prevY = balls[b].y;
      balls[b].x += balls[b].vx * dt; balls[b].y += balls[b].vy * dt;
      if (balls[b].x < 2) { balls[b].x = 2; balls[b].vx = fabsf(balls[b].vx); }
      if (balls[b].x > 157) { balls[b].x = 157; balls[b].vx = -fabsf(balls[b].vx); }
      if (balls[b].y < 14) { balls[b].y = 14; balls[b].vy = fabsf(balls[b].vy); }

      if (balls[b].vy > 0 && balls[b].y >= 95 && balls[b].y <= 100 &&
          balls[b].x >= padX - 2 && balls[b].x <= padX + padW + 2) {
        float rel = (balls[b].x - (padX + padW * 0.5f)) / (padW * 0.5f);
        balls[b].vx = rel * 98.0f;
        balls[b].vy = -fabsf(balls[b].vy);
        ctx.cue(CueType::SELECT, (int)(balls[b].x * 2), 200);
      }
      if (balls[b].y > 109) { balls[b].active = false; continue; }

      int c = (int)((balls[b].x - 5.0f) / 15.0f), r = (int)((balls[b].y - 18.0f) / 8.0f);
      if (r >= 0 && r < 5 && c >= 0 && c < 10 && bricks[r][c] > 0) {
        int pc = (int)((prevX - 5.0f) / 15.0f), pr = (int)((prevY - 18.0f) / 8.0f);
        if (pc != c && pr == r) balls[b].vx = -balls[b].vx;
        else balls[b].vy = -balls[b].vy;
        bricks[r][c]--;
        score += (bricks[r][c] == 0) ? 25 : 10;
        ctx.cue(CueType::SCORE, (int)(balls[b].x * 2), (int)(balls[b].y * 2));
        if (bricks[r][c] == 0 && random(0, 5) == 0) {
          for (int d = 0; d < 3; d++) if (!drops[d].active) {
            drops[d] = { balls[b].x, balls[b].y, (uint8_t)random(0, 2), true }; break;
          }
        }
      }
    }
    if (activeBalls == 0) {
      lives--; ctx.cue(CueType::HIT);
      if (lives <= 0) { ctx.finishScore(score, (uint16_t)(score / 20)); return AppResult::GAME_OVER; }
      balls[0] = { padX + padW * 0.5f, 92.0f, 64.0f, -76.0f, true };
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.clearCfb(0);
    static const uint8_t RC[5] = { C_GRAY, C_RED, C_ORANGE, C_GOLD, C_CYAN };
    for (int r = 0; r < 5; r++) for (int c = 0; c < 10; c++) if (bricks[r][c]) {
      int bx = 5 + c * 15, by = 18 + r * 8;
      uint8_t bc = (bricks[r][c] == 2) ? (uint8_t)C_WHITE : RC[r];
      g.cfbRect(bx, by, 14, 6, bc);
      g.cfbRect(bx, by, 14, 1, C_WHITE);
      g.cfbRect(bx, by + 5, 14, 1, C_DKGRAY);
    }
    g.cfbRect((int)padX, 97, (int)padW, 4, C_CYAN);
    g.cfbRect((int)padX, 97, 3, 4, C_WHITE);
    g.cfbRect((int)(padX + padW - 3), 97, 3, 4, C_WHITE);
    for (int b = 0; b < 3; b++) if (balls[b].active) g.cfbDisc((int)balls[b].x, (int)balls[b].y, 2, C_WHITE);
    for (int d = 0; d < 3; d++) if (drops[d].active) g.cfbRect((int)drops[d].x - 3, (int)drops[d].y - 2, 6, 4, drops[d].kind ? C_CYAN : C_GOLD);
    char sb[20]; snprintf(sb, sizeof(sb), "%ld", (long)score);
    g.flushCfb(pal, 16, "BREAKOUT HD", sb, &ctx.juice, false, 0, nullptr, 0, lives);
  }
};

// =====================================================================
//  11. SPACE INVADERS
// =====================================================================
class InvadersGame : public IApp {
public:
  float px = 60.0f, bx = -1, by = -1, ebx = -1, eby = -1;
  uint8_t en[3][8] = {};
  float gx = 10.0f, gy = 10.0f, gdir = 1.0f;
  int32_t score = 0;
  int lives = 3;

  void resetWave() {
    for (int r = 0; r < 3; r++) for (int c = 0; c < 8; c++) en[r][c] = 1;
    gx = 10; gy = 10; gdir = 1; bx = by = -1; ebx = eby = -1;
  }
  void init(AppContext& /*ctx*/) override { px = 60; score = 0; lives = 3; resetWave(); }
  AppResult update(AppContext& ctx, float dt) override {
    px = constrain(px + ctx.in.axisX() * 84.0f * dt, 4.0f, 115.0f);
    if (ctx.in.pressedA() && by < 0) { bx = px + 4; by = 52; ctx.cue(CueType::SHOOT, (int)(bx * 2.5f), 170); }
    if (by >= 0) {
      by -= 115.0f * dt;
      if (by < 0) by = -1;
    }
    int alive = 0;
    float minX = 128, maxX = 0;
    for (int r = 0; r < 3; r++) for (int c = 0; c < 8; c++) if (en[r][c]) {
      alive++;
      float ex = gx + c * 13, ey = gy + r * 9;
      minX = std::min(minX, ex); maxX = std::max(maxX, ex + 9);
      if (by >= 0 && bx >= ex && bx <= ex + 9 && by >= ey && by <= ey + 6) {
        en[r][c] = 0; by = -1; score += (3 - r) * 15;
        ctx.cue(CueType::SCORE, (int)(ex * 2.5f), (int)(ey * 3));
      }
      if (ey + 6 >= 54) lives = 0;
    }
    if (alive == 0) { score += 150; resetWave(); ctx.cue(CueType::WIN); return AppResult::RUNNING; }

    float spd = 16.0f + (24 - alive) * 1.4f;
    gx += gdir * spd * dt;
    if (gdir > 0 && maxX > 124) { gdir = -1; gy += 3.5f; }
    else if (gdir < 0 && minX < 4) { gdir = 1; gy += 3.5f; }

    if (eby < 0 && random(0, 40) == 0) {
      for (int k = 0; k < 16; k++) {
        int r = random(0, 3), c = random(0, 8);
        if (en[r][c]) { ebx = gx + c * 13 + 4; eby = gy + r * 9 + 6; break; }
      }
    }
    if (eby >= 0) {
      eby += 68.0f * dt;
      if (eby > 64) eby = -1;
      else if (ebx >= px && ebx <= px + 9 && eby >= 55 && eby <= 61) {
        eby = -1; lives--; ctx.cue(CueType::HIT);
      }
    }
    if (lives <= 0) { ctx.finishScore(score, (uint16_t)(score / 25)); return AppResult::GAME_OVER; }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.clearBuffer();
    bool anim = ((millis() / 320) & 1) != 0;
    for (int r = 0; r < 3; r++) for (int c = 0; c < 8; c++) if (en[r][c]) {
      const uint8_t* sp = (r == 0) ? (anim ? SPR_INV0 : SPR_INV0_B) : ((r == 1) ? (anim ? SPR_INV1 : SPR_INV1_B) : (anim ? SPR_INV2 : SPR_INV2_B));
      g.drawSprite((int)(gx + c * 13), (int)(gy + r * 9), 9, 6, sp);
    }
    g.drawSprite((int)px, 55, SPR_CANNON_W, SPR_CANNON_H, SPR_CANNON);
    if (by >= 0) { g.setDrawColor(C_CYAN); g.drawVLine((int)bx, (int)by, 4); }
    if (eby >= 0) { g.setDrawColor(C_RED); g.drawVLine((int)ebx, (int)eby, 4); }
    char sb[24]; snprintf(sb, sizeof(sb), "HP:%d  %ld", lives, (long)score);
    g.setDrawColor(C_WHITE); g.setFont(FONT_ID_SMALL); g.drawStr(2, 7, sb);
    g.sendBuffer(&ctx.juice);
  }
};

// =====================================================================
//  15. PAC-MAN HD (160x108 NEON MAZE + TUNNEL + POWER COMBOS)
// =====================================================================
class PacmanGame : public IApp {
public:
  uint16_t pal[16] = {};
  static constexpr int MW = 16, MH = 11;
  uint8_t maze[MH][MW] = {};
  int px = 1, py = 5, pdx = 1, pdy = 0, qdx = 1, qdy = 0;
  int gx[2] = { 14, 14 }, gy[2] = { 1, 9 }, gdx[2] = { -1, -1 }, gdy[2] = { 0, 0 };
  float frightTmr = 0.0f;
  uint32_t stepMs = 0;
  int32_t score = 0;
  int dotsLeft = 0;

  void buildMaze() {
    static const char* const M[11] = {
      "################",
      "#P......#.....P#",
      "#.###.#.#.#.###.",
      "#.............##",
      "###.#.###.#.###.",
      "................",
      "###.#.###.#.###.",
      "#.............##",
      "#.###.#.#.#.###.",
      "#P......#.....P#",
      "################"
    };
    dotsLeft = 0;
    for (int y = 0; y < MH; y++) {
      for (int x = 0; x < MW; x++) {
        char ch = M[y][x];
        maze[y][x] = (ch == '#') ? 1 : ((ch == 'P') ? 3 : 2);
        if (ch != '#') dotsLeft++;
      }
    }
    px = 8; py = 5; maze[py][px] = 0; dotsLeft--;
    gx[0] = 1; gy[0] = 1; gx[1] = 14; gy[1] = 9;
  }
  void init(AppContext& /*ctx*/) override {
    for (int i = 0; i < 16; i++) pal[i] = PAL16[i];
    pal[0] = rgb565(6, 8, 16);
    score = 0; frightTmr = 0; pdx = 1; pdy = 0; qdx = 1; qdy = 0; stepMs = millis(); buildMaze();
  }
  AppResult update(AppContext& ctx, float dt) override {
    if (frightTmr > 0.0f) frightTmr = std::max(0.0f, frightTmr - dt);
    if (ctx.in.joyX() != 0) { qdx = ctx.in.joyX(); qdy = 0; }
    else if (ctx.in.joyY() != 0) { qdx = 0; qdy = ctx.in.joyY(); }

    if (millis() - stepMs >= 165) {
      stepMs = millis();
      int nqx = (px + qdx + MW) % MW, nqy = (py + qdy + MH) % MH;
      if (maze[nqy][nqx] != 1) { pdx = qdx; pdy = qdy; }
      int nx = (px + pdx + MW) % MW, ny = (py + pdy + MH) % MH;
      if (maze[ny][nx] != 1) { px = nx; py = ny; }

      if (maze[py][px] == 2) { maze[py][px] = 0; dotsLeft--; score += 10; ctx.cue(CueType::MOVE); }
      else if (maze[py][px] == 3) { maze[py][px] = 0; dotsLeft--; score += 50; frightTmr = 6.5f; ctx.cue(CueType::POWERUP); }

      for (int g = 0; g < 2; g++) {
        int bestDx = gdx[g], bestDy = gdy[g];
        int opts[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};
        int bestSc = -9999;
        for (int k = 0; k < 4; k++) {
          int tx = (gx[g] + opts[k][0] + MW) % MW, ty = (gy[g] + opts[k][1] + MH) % MH;
          if (maze[ty][tx] == 1) continue;
          int d = abs(tx - px) + abs(ty - py);
          int sc = (frightTmr > 0) ? d : -d;
          sc += (int)random(0, 3);
          if (sc > bestSc) { bestSc = sc; bestDx = opts[k][0]; bestDy = opts[k][1]; }
        }
        gx[g] = (gx[g] + bestDx + MW) % MW; gy[g] = (gy[g] + bestDy + MH) % MH;
        gdx[g] = bestDx; gdy[g] = bestDy;

        if (gx[g] == px && gy[g] == py) {
          if (frightTmr > 0.0f) {
            score += 200; gx[g] = 8; gy[g] = 5; ctx.cue(CueType::SCORE);
          } else {
            ctx.finishScore(score, (uint16_t)(score / 30));
            return AppResult::GAME_OVER;
          }
        }
      }
      if (dotsLeft <= 0) { score += 300; buildMaze(); ctx.cue(CueType::WIN); }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.clearCfb(0);
    for (int y = 0; y < MH; y++) {
      for (int x = 0; x < MW; x++) {
        int rx = x * 10, ry = 14 + y * 8;
        if (maze[y][x] == 1) {
          g.cfbRect(rx + 1, ry + 1, 8, 6, C_BLUE);
          g.cfbFrame(rx + 1, ry + 1, 8, 6, C_SKY);
        } else if (maze[y][x] == 2) {
          g.cfbRect(rx + 4, ry + 3, 2, 2, C_WHITE);
        } else if (maze[y][x] == 3) {
          if ((millis() / 160) & 1) g.cfbDisc(rx + 5, ry + 4, 2, C_GOLD);
        }
      }
    }
    int pmx = px * 10 + 5, pmy = 14 + py * 8 + 4;
    g.cfbDisc(pmx, pmy, 3, C_YELLOW);
    if ((millis() / 110) & 1) g.cfbRect(pmx + pdx * 2 - 1, pmy + pdy * 2 - 1, 2, 2, 0);
    for (int k = 0; k < 2; k++) {
      uint8_t bodyIdx = (frightTmr > 0) ? (uint8_t)C_CYAN : ((k == 0) ? (uint8_t)C_RED : (uint8_t)C_MAGENTA);
      const uint8_t* sp = ((millis() / 200) & 1) ? SPR_GHOST : SPR_GHOST_B;
      int ox = gx[k] * 10 + 1, oy = 14 + gy[k] * 8;
      for (int sr = 0; sr < SPR_GHOST_H; sr++) {
        for (int sc = 0; sc < SPR_GHOST_W; sc++) {
          uint8_t pxIdx = pgm_read_byte(&sp[sr * SPR_GHOST_W + sc]);
          if (pxIdx) g.cfbPixel(ox + sc, oy + sr, (pxIdx == 1) ? bodyIdx : pxIdx);
        }
      }
    }
    char sb[24]; snprintf(sb, sizeof(sb), "SCORE %ld", (long)score);
    g.flushCfb(pal, 16, frightTmr > 0 ? "FRIGHT MODE!" : "PAC-MAN HD", sb, &ctx.juice);
  }
};

// =====================================================================
//  17. ASTEROIDS
// =====================================================================
class AsteroidsGame : public IApp {
public:
  float sx = 64, sy = 34, svx = 0, svy = 0, sang = 0;
  struct Rock { float x, y, vx, vy; int sz; bool active; };
  struct Shot { float x, y, vx, vy; float life; };
  Rock rocks[12] = {};
  Shot shots[6]  = {};
  int32_t score = 0;

  void spawnWave() {
    for (int i = 0; i < 6; i++) {
      rocks[i] = { (float)random(0, 128), (i & 1) ? 8.0f : 58.0f,
                   (float)random(-22, 23), (float)random(-18, 19), 2, true };
      if (fabsf(rocks[i].vx) < 8) rocks[i].vx = 12;
    }
    for (int i = 6; i < 12; i++) rocks[i].active = false;
  }
  void init(AppContext& /*ctx*/) override {
    sx = 64; sy = 34; svx = svy = 0; sang = 0; score = 0;
    memset(shots, 0, sizeof(shots)); spawnWave();
  }
  AppResult update(AppContext& ctx, float dt) override {
    sang += ctx.in.axisX() * 4.2f * dt;
    if (ctx.in.joyY() < 0) { svx += cosf(sang) * 76.0f * dt; svy += sinf(sang) * 76.0f * dt; }
    svx *= 0.985f; svy *= 0.985f;
    sx = fmodf(sx + svx * dt + 128.0f, 128.0f);
    sy = fmodf(sy + svy * dt + 64.0f, 64.0f);
    if (ctx.in.pressedA()) {
      for (int i = 0; i < 6; i++) if (shots[i].life <= 0) {
        shots[i] = { sx, sy, cosf(sang) * 115.0f, sinf(sang) * 115.0f, 1.1f };
        ctx.cue(CueType::SHOOT); break;
      }
    }
    for (int i = 0; i < 6; i++) if (shots[i].life > 0) {
      shots[i].x = fmodf(shots[i].x + shots[i].vx * dt + 128.0f, 128.0f);
      shots[i].y = fmodf(shots[i].y + shots[i].vy * dt + 64.0f, 64.0f);
      shots[i].life -= dt;
    }
    int activeR = 0;
    for (int i = 0; i < 12; i++) if (rocks[i].active) {
      activeR++;
      rocks[i].x = fmodf(rocks[i].x + rocks[i].vx * dt + 128.0f, 128.0f);
      rocks[i].y = fmodf(rocks[i].y + rocks[i].vy * dt + 64.0f, 64.0f);
      float rad = rocks[i].sz == 2 ? 6.0f : 3.0f;
      if (hypotf(rocks[i].x - sx, rocks[i].y - sy) < rad + 2.5f) {
        ctx.finishScore(score, (uint16_t)(score / 25)); return AppResult::GAME_OVER;
      }
      for (int s = 0; s < 6; s++) if (shots[s].life > 0 && hypotf(rocks[i].x - shots[s].x, rocks[i].y - shots[s].y) < rad + 1.5f) {
        shots[s].life = 0; rocks[i].active = false; score += 30;
        ctx.cue(CueType::EXPLODE);
        if (rocks[i].sz == 2) {
          for (int k = 0; k < 2; k++) for (int n = 0; n < 12; n++) if (!rocks[n].active) {
            rocks[n] = { rocks[i].x, rocks[i].y, (k ? 24.0f : -24.0f), (k ? -18.0f : 18.0f), 1, true }; break;
          }
        }
        break;
      }
    }
    if (activeR == 0) { score += 200; spawnWave(); }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.clearBuffer();
    g.setDrawColor(C_CYAN);
    int x0 = (int)(sx + cosf(sang) * 4), y0 = (int)(sy + sinf(sang) * 4);
    int x1 = (int)(sx + cosf(sang + 2.4f) * 3.5f), y1 = (int)(sy + sinf(sang + 2.4f) * 3.5f);
    int x2 = (int)(sx + cosf(sang - 2.4f) * 3.5f), y2 = (int)(sy + sinf(sang - 2.4f) * 3.5f);
    g.drawLine(x0, y0, x1, y1); g.drawLine(x1, y1, x2, y2); g.drawLine(x2, y2, x0, y0);
    g.setDrawColor(C_ORANGE);
    for (int i = 0; i < 12; i++) if (rocks[i].active) g.drawCircle((int)rocks[i].x, (int)rocks[i].y, rocks[i].sz * 3);
    g.setDrawColor(C_WHITE);
    for (int i = 0; i < 6; i++) if (shots[i].life > 0) g.drawPixel((int)shots[i].x, (int)shots[i].y);
    char sb[20]; snprintf(sb, sizeof(sb), "%ld", (long)score);
    g.setDrawColor(C_GOLD); g.setFont(FONT_ID_SMALL); g.drawStr(2, 7, sb);
    g.sendBuffer(&ctx.juice);
  }
};

// =====================================================================
//  18. BOSS RUSH HD (160x108 PARALLAX + 2x DREADNOUGHT + EMP WAVE)
// =====================================================================
class BossRushGame : public IApp {
public:
  uint16_t pal[16] = {};
  float px = 26, py = 54, bx = 128, by = 54, bvy = 36, starOff = 0.0f;
  int hp = 5, wave = 1, bossHp = 32, bossMaxHp = 32;
  int32_t score = 0;
  float empCharge = 0.5f, fireCd = 0.0f, bossFireCd = 0.7f, invTmr = 0.0f, empRingR = 0.0f;
  struct Bul { float x, y, vx, vy; bool enemy, active; };
  Bul buls[36] = {};

  void spawnWave(int w) {
    wave = w; bossMaxHp = 26 + w * 14; bossHp = bossMaxHp; bx = 128; by = 54;
    memset(buls, 0, sizeof(buls));
  }
  void init(AppContext& /*ctx*/) override {
    for (int i = 0; i < 16; i++) pal[i] = PAL16[i];
    pal[0] = rgb565(6, 8, 18); pal[1] = col::CYAN;
    px = 26; py = 54; hp = 5; empCharge = 0.5f; fireCd = 0; bossFireCd = 0.7f; invTmr = 0; empRingR = 0; score = 0;
    spawnWave(1);
  }
  AppResult update(AppContext& ctx, float dt) override {
    starOff += 34.0f * dt;
    if (invTmr > 0) invTmr -= dt;
    if (fireCd > 0) fireCd -= dt;
    if (empRingR > 0) { empRingR += 180.0f * dt; if (empRingR > 160.0f) empRingR = 0.0f; }

    px = constrain(px + ctx.in.axisX() * 88.0f * dt, 6.0f, 102.0f);
    py = constrain(py + ctx.in.axisY() * 88.0f * dt, 16.0f, 96.0f);

    if ((ctx.in.downA() || ctx.in.pressedA()) && fireCd <= 0.0f) {
      fireCd = 0.13f;
      for (int i = 0; i < 36; i++) if (!buls[i].active) {
        buls[i] = { px + 8, py, 185.0f, 0.0f, false, true }; break;
      }
    }
    if (ctx.in.pressedB() && empCharge >= 1.0f) {
      empCharge = 0.0f; empRingR = 4.0f;
      for (int i = 0; i < 36; i++) if (buls[i].active && buls[i].enemy) {
        buls[i].active = false; score += 10;
      }
      ctx.cue(CueType::POWERUP, (int)(px * 2), (int)(py * 2));
    }

    by += bvy * dt;
    if (by < 22 || by > 84) bvy = -bvy;
    bossFireCd -= dt;
    if (bossFireCd <= 0.0f) {
      bossFireCd = std::max(0.26f, 0.72f - wave * 0.08f);
      for (int k = -1; k <= 1; k++) {
        for (int i = 0; i < 36; i++) if (!buls[i].active) {
          buls[i] = { bx - 12, by, -84.0f - wave * 8.0f, (float)k * 32.0f, true, true }; break;
        }
      }
    }

    for (int i = 0; i < 36; i++) if (buls[i].active) {
      buls[i].x += buls[i].vx * dt; buls[i].y += buls[i].vy * dt;
      if (buls[i].x < 0 || buls[i].x > 160 || buls[i].y < 0 || buls[i].y > 108) { buls[i].active = false; continue; }
      if (buls[i].enemy) {
        float d = hypotf(buls[i].x - px, buls[i].y - py);
        if (d < 12.0f && d >= 4.0f) empCharge = std::min(1.0f, empCharge + 0.16f * dt * 10.0f);
        if (d < 4.0f && invTmr <= 0.0f) {
          buls[i].active = false; hp--; invTmr = 1.2f; ctx.cue(CueType::HIT);
          if (hp <= 0) { ctx.finishScore(score, (uint16_t)(score / 30)); return AppResult::GAME_OVER; }
        }
      } else {
        if (hypotf(buls[i].x - bx, buls[i].y - by) < 12.0f) {
          buls[i].active = false; bossHp--; score += 15;
          if (bossHp <= 0) {
            score += 250 * wave;
            if (wave >= 3) ctx.awardTrophy(11);
            spawnWave(wave + 1);
            ctx.cue(CueType::EXPLODE);
            break;
          }
        }
      }
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.clearCfb(0);
    for (int s = 0; s < 14; s++) {
      int sx = (160 - (((int)starOff + s * 29) % 160));
      int sy = 16 + ((s * 17) % 86);
      g.cfbPixel(sx, sy, (s & 1) ? C_DKGRAY : C_GRAY);
    }
    if (invTmr <= 0.0f || (((int)(millis() / 60) & 1) == 0)) {
      g.cfbSprite((int)px - 4, (int)py - 3, SPR_JET, SPR_JET_W, SPR_JET_H, 0, 1);
    }
    g.cfbSprite((int)bx - 19, (int)by - 9, SPR_BOSS, SPR_BOSS_W, SPR_BOSS_H, 0, 2);
    if (empRingR > 0.0f) g.cfbDisc((int)px, (int)py, (int)empRingR / 6, C_CYAN);
    for (int i = 0; i < 36; i++) if (buls[i].active) {
      g.cfbRect((int)buls[i].x - 1, (int)buls[i].y - 1, buls[i].enemy ? 3 : 4, 2, buls[i].enemy ? C_ORANGE : C_YELLOW);
    }
    // Bottom EMP charge + Boss HP bar
    g.cfbFrame(4, 99, 44, 5, C_WHITE);
    g.cfbRect(5, 100, (int)(empCharge * 42.0f), 3, empCharge >= 1.0f ? C_CYAN : C_SKY);
    g.cfbFrame(98, 99, 56, 5, C_WHITE);
    g.cfbRect(99, 100, (bossHp * 54) / bossMaxHp, 3, C_RED);
    char hl[20], hr[20];
    snprintf(hl, sizeof(hl), "WAVE %d", wave); snprintf(hr, sizeof(hr), "%ld", (long)score);
    g.flushCfb(pal, 16, hl, hr, &ctx.juice, false, 0, empCharge >= 1.0f ? "EMP READY" : nullptr, rgb565(0, 68, 92), hp);
  }
};

// =====================================================================
//  20..27 COMPACT ARCADE PACK: MISSILE, FROGGER, DEFENDER, TEMPEST, GALAGA, TRON, SUB, BOMBER
// =====================================================================
class MissileCmdGame : public IApp {
public:
  float cx = 64, cy = 32;
  struct Msl { float x, y, vx, vy; bool active; };
  struct Exp { float x, y, r; bool active; };
  Msl msls[8] = {}; Exp exps[5] = {};
  uint8_t cities = 0x3F; int32_t score = 0; float spawnT = 0.8f;

  void init(AppContext& /*ctx*/) override {
    cx = 64; cy = 32; cities = 0x3F; score = 0; spawnT = 0.6f;
    memset(msls, 0, sizeof(msls)); memset(exps, 0, sizeof(exps));
  }
  AppResult update(AppContext& ctx, float dt) override {
    cx = constrain(cx + ctx.in.axisX() * 88.0f * dt, 4.0f, 124.0f);
    cy = constrain(cy + ctx.in.axisY() * 76.0f * dt, 8.0f, 54.0f);
    if (ctx.in.pressedA()) {
      for (int i = 0; i < 5; i++) if (!exps[i].active) {
        exps[i] = { cx, cy, 2.0f, true }; ctx.cue(CueType::EXPLODE); break;
      }
    }
    spawnT -= dt;
    if (spawnT <= 0.0f) {
      spawnT = std::max(0.45f, 1.35f - score * 0.002f);
      for (int i = 0; i < 8; i++) if (!msls[i].active) {
        float sx = (float)random(6, 122), tx = (float)random(10, 118);
        msls[i] = { sx, 6.0f, (tx - sx) * 0.25f, 14.0f + score * 0.02f, true }; break;
      }
    }
    for (int e = 0; e < 5; e++) if (exps[e].active) {
      exps[e].r += 24.0f * dt;
      if (exps[e].r > 13.0f) exps[e].active = false;
    }
    for (int i = 0; i < 8; i++) if (msls[i].active) {
      msls[i].x += msls[i].vx * dt; msls[i].y += msls[i].vy * dt;
      for (int e = 0; e < 5; e++) if (exps[e].active && hypotf(msls[i].x - exps[e].x, msls[i].y - exps[e].y) <= exps[e].r) {
        msls[i].active = false; score += 25; ctx.cue(CueType::SCORE); break;
      }
      if (msls[i].active && msls[i].y >= 57) {
        msls[i].active = false;
        int b = constrain((int)(msls[i].x / 21), 0, 5);
        cities &= (uint8_t)~(1 << b);
        ctx.cue(CueType::HIT);
      }
    }
    if (cities == 0) { ctx.finishScore(score, (uint16_t)(score / 20)); return AppResult::GAME_OVER; }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    for (int c = 0; c < 6; c++) if (cities & (1 << c)) { g.setDrawColor(C_CYAN); g.drawBox(8 + c * 20, 57, 12, 6); }
    for (int i = 0; i < 8; i++) if (msls[i].active) { g.setDrawColor(C_RED); g.drawLine((int)msls[i].x, 6, (int)msls[i].x, (int)msls[i].y); }
    for (int e = 0; e < 5; e++) if (exps[e].active) { g.setDrawColor(C_ORANGE); g.drawCircle((int)exps[e].x, (int)exps[e].y, (int)exps[e].r); }
    g.setDrawColor(C_WHITE); g.drawLine((int)cx - 3, (int)cy, (int)cx + 3, (int)cy); g.drawLine((int)cx, (int)cy - 3, (int)cx, (int)cy + 3);
    char sb[20]; snprintf(sb, sizeof(sb), "%ld", (long)score);
    g.setDrawColor(C_GOLD); g.setFont(FONT_ID_SMALL); g.drawStr(2, 6, sb);
    g.sendBuffer(&ctx.juice);
  }
};

class FroggerGame : public IApp {
public:
  float fx = 60, fy = 56;
  float laneX[4] = { 10, 80, 30, 100 };
  int lives = 3; int32_t score = 0;

  void init(AppContext& /*ctx*/) override { fx = 60; fy = 56; lives = 3; score = 0; }
  AppResult update(AppContext& ctx, float dt) override {
    if (ctx.in.dirPressedX() != 0) fx = constrain(fx + ctx.in.dirPressedX() * 8.0f, 4.0f, 118.0f);
    if (ctx.in.dirPressedY() != 0) {
      fy = constrain(fy + ctx.in.dirPressedY() * 8.0f, 8.0f, 56.0f);
      if (ctx.in.dirPressedY() < 0) score += 10;
    }
    static const float SPD[4] = { 28.0f, -34.0f, 24.0f, -30.0f };
    for (int i = 0; i < 4; i++) laneX[i] = fmodf(laneX[i] + SPD[i] * dt + 160.0f, 160.0f);

    if (fy <= 10) { score += 100; fy = 56; ctx.cue(CueType::WIN); }
    else if (fy >= 36 && fy <= 50) { // Road cars
      int ln = (fy > 42) ? 0 : 1;
      for (int k = 0; k < 2; k++) {
        float cx = fmodf(laneX[ln] + k * 75.0f, 160.0f) - 16.0f;
        if (fx + 6 > cx && fx < cx + 14) { lives--; fy = 56; ctx.cue(CueType::HIT); }
      }
    } else if (fy >= 16 && fy <= 30) { // River logs (carry frog or drown!)
      int ln = (fy > 22) ? 2 : 3;
      bool onLog = false;
      for (int k = 0; k < 2; k++) {
        float lx = fmodf(laneX[ln] + k * 80.0f, 160.0f) - 24.0f;
        if (fx + 4 >= lx && fx <= lx + 26) { onLog = true; fx += SPD[ln] * dt; }
      }
      if (!onLog || fx < 0 || fx > 124) { lives--; fy = 56; fx = 60; ctx.cue(CueType::HIT); }
    }
    if (lives <= 0) { ctx.finishScore(score, (uint16_t)(score / 25)); return AppResult::GAME_OVER; }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    g.setDrawColor(C_BLUE); g.drawBox(0, 14, 128, 20);
    g.setDrawColor(C_DKGRAY); g.drawBox(0, 35, 128, 17);
    for (int ln = 0; ln < 4; ln++) {
      for (int k = 0; k < 2; k++) {
        int x = (int)(fmodf(laneX[ln] + k * (ln < 2 ? 75.0f : 80.0f), 160.0f) - 20.0f);
        if (ln < 2) { g.setDrawColor(C_RED); g.drawBox(x, ln == 0 ? 45 : 37, 14, 5); }
        else        { g.setDrawColor(C_BROWN); g.drawBox(x, ln == 2 ? 25 : 17, 26, 6); }
      }
    }
    g.setDrawColor(C_GREEN); g.drawSprite((int)fx, (int)fy, SPR_FROG_W, SPR_FROG_H, SPR_FROG);
    char sb[24]; snprintf(sb, sizeof(sb), "HP:%d  %ld", lives, (long)score);
    g.setDrawColor(C_WHITE); g.setFont(FONT_ID_SMALL); g.drawStr(2, 6, sb);
    g.sendBuffer(&ctx.juice);
  }
};

class DefenderGame : public IApp {
public:
  float cam = 0, px = 40, py = 32, dir = 1;
  struct En { float x, y, vx; bool active; };
  struct Laser { float x, y, vx; bool active; };
  En ens[8] = {}; Laser lzr[4] = {};
  int32_t score = 0; int lives = 3;

  void init(AppContext& /*ctx*/) override {
    cam = 0; px = 40; py = 32; dir = 1; score = 0; lives = 3;
    memset(lzr, 0, sizeof(lzr));
    for (int i = 0; i < 8; i++) ens[i] = { (float)random(20, 500), (float)random(12, 54), (i & 1 ? 18.0f : -18.0f), true };
  }
  AppResult update(AppContext& ctx, float dt) override {
    if (ctx.in.joyX() != 0) dir = ctx.in.joyX();
    cam = fmodf(cam + dir * 48.0f * dt + 512.0f, 512.0f);
    py = constrain(py + ctx.in.axisY() * 68.0f * dt, 10.0f, 56.0f);
    if (ctx.in.pressedA()) {
      for (int i = 0; i < 4; i++) if (!lzr[i].active) { lzr[i] = { cam + (dir > 0 ? 48.0f : 32.0f), py + 3, dir * 180.0f, true }; ctx.cue(CueType::SHOOT); break; }
    }
    int left = 0;
    for (int i = 0; i < 8; i++) if (ens[i].active) {
      left++;
      ens[i].x = fmodf(ens[i].x + ens[i].vx * dt + 512.0f, 512.0f);
      float sx = fmodf(ens[i].x - cam + 512.0f, 512.0f);
      if (fabsf(sx - 40.0f) < 6 && fabsf(ens[i].y - py) < 6) { lives--; ens[i].active = false; ctx.cue(CueType::HIT); }
    }
    if (left == 0) for (int i = 0; i < 8; i++) ens[i] = { (float)random(20, 500), (float)random(12, 54), 24.0f, true };
    for (int l = 0; l < 4; l++) if (lzr[l].active) {
      lzr[l].x = fmodf(lzr[l].x + lzr[l].vx * dt + 512.0f, 512.0f);
      float sx = fmodf(lzr[l].x - cam + 512.0f, 512.0f);
      if (sx > 130 && sx < 380) lzr[l].active = false;
      for (int i = 0; i < 8; i++) if (ens[i].active && fabsf(fmodf(ens[i].x - lzr[l].x + 768.0f, 512.0f) - 256.0f) < 8 && fabsf(ens[i].y - lzr[l].y) < 7) {
        ens[i].active = false; lzr[l].active = false; score += 50; ctx.cue(CueType::SCORE);
      }
    }
    if (lives <= 0) { ctx.finishScore(score, (uint16_t)(score / 25)); return AppResult::GAME_OVER; }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    g.setDrawColor(C_DKGRAY); g.drawHLine(0, 8, 128);
    g.drawSprite(36, (int)py, SPR_JET_W, SPR_JET_H, SPR_JET, dir < 0);
    for (int i = 0; i < 8; i++) if (ens[i].active) {
      float sx = fmodf(ens[i].x - cam + 512.0f, 512.0f);
      g.setDrawColor(C_ORANGE); g.drawPixel((int)(32 + ens[i].x * 64.0f / 512.0f), 4);
      if (sx < 124) g.drawSprite((int)sx, (int)ens[i].y, SPR_INV1_W, SPR_INV1_H, SPR_INV1);
    }
    for (int l = 0; l < 4; l++) if (lzr[l].active) {
      float sx = fmodf(lzr[l].x - cam + 512.0f, 512.0f);
      if (sx < 126) { g.setDrawColor(C_CYAN); g.drawHLine((int)sx, (int)lzr[l].y, 6); }
    }
    char sb[20]; snprintf(sb, sizeof(sb), "HP:%d %ld", lives, (long)score);
    g.setDrawColor(C_WHITE); g.setFont(FONT_ID_SMALL); g.drawStr(2, 6, sb);
    g.sendBuffer(&ctx.juice);
  }
};

class TempestGame : public IApp {
public:
  int lane = 3;
  struct En { int ln; float z; bool active; };
  En ens[8] = {}; int32_t score = 0; int lives = 3;
  void init(AppContext& /*ctx*/) override {
    lane = 3; score = 0; lives = 3;
    for (int i = 0; i < 8; i++) ens[i] = { (int)random(0, 8), 0.1f + i * 0.15f, true };
  }
  AppResult update(AppContext& ctx, float dt) override {
    if (ctx.in.dirPressedX() != 0 || ctx.in.repX(1) || ctx.in.repX(-1)) {
      int d = ctx.in.dirPressedX() != 0 ? ctx.in.dirPressedX() : (ctx.in.repX(1) ? 1 : -1);
      lane = (lane + d + 8) % 8;
    }
    if (ctx.in.pressedA()) {
      ctx.cue(CueType::SHOOT);
      for (int i = 0; i < 8; i++) if (ens[i].active && ens[i].ln == lane) {
        ens[i].z = 0.05f; ens[i].ln = (int)random(0, 8); score += 30; ctx.cue(CueType::SCORE);
      }
    }
    for (int i = 0; i < 8; i++) if (ens[i].active) {
      ens[i].z += (0.28f + score * 0.0002f) * dt;
      if (ens[i].z >= 1.0f) {
        ens[i].z = 0.05f; ens[i].ln = (int)random(0, 8); lives--; ctx.cue(CueType::HIT);
      }
    }
    if (lives <= 0) { ctx.finishScore(score, (uint16_t)(score / 25)); return AppResult::GAME_OVER; }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    for (int i = 0; i < 8; i++) {
      float a = i * 0.785398f;
      int x0 = 64 + (int)(cosf(a) * 8), y0 = 34 + (int)(sinf(a) * 6);
      int x1 = 64 + (int)(cosf(a) * 44), y1 = 34 + (int)(sinf(a) * 26);
      g.setDrawColor(i == lane ? C_CYAN : C_DKGRAY); g.drawLine(x0, y0, x1, y1);
    }
    float sa = lane * 0.785398f;
    g.setDrawColor(C_YELLOW); g.drawDisc(64 + (int)(cosf(sa) * 44), 34 + (int)(sinf(sa) * 26), 3);
    for (int i = 0; i < 8; i++) {
      float ea = ens[i].ln * 0.785398f;
      float rad = 8.0f + ens[i].z * 36.0f;
      g.setDrawColor(C_RED); g.drawDisc(64 + (int)(cosf(ea) * rad), 34 + (int)(sinf(ea) * (rad * 0.6f)), 2);
    }
    char sb[24]; snprintf(sb, sizeof(sb), "HP:%d %ld", lives, (long)score);
    g.setDrawColor(C_WHITE); g.setFont(FONT_ID_SMALL); g.drawStr(2, 7, sb);
    g.sendBuffer(&ctx.juice);
  }
};

class GalagaGame : public IApp {
public:
  float px = 60, bx = -1, by = -1;
  struct En { float x, y, vx, vy; bool diving, alive; };
  En ens[8] = {}; int32_t score = 0; int lives = 3;
  void init(AppContext& /*ctx*/) override {
    px = 60; by = -1; score = 0; lives = 3;
    for (int i = 0; i < 8; i++) ens[i] = { 16.0f + i * 13.0f, 14.0f + (i & 1) * 10.0f, 0, 0, false, true };
  }
  AppResult update(AppContext& ctx, float dt) override {
    px = constrain(px + ctx.in.axisX() * 88.0f * dt, 4.0f, 115.0f);
    if (ctx.in.pressedA() && by < 0) { bx = px + 4; by = 52; ctx.cue(CueType::SHOOT); }
    if (by >= 0) { by -= 125.0f * dt; if (by < 0) by = -1; }
    int alive = 0;
    for (int i = 0; i < 8; i++) if (ens[i].alive) {
      alive++;
      if (!ens[i].diving && random(0, 120) == 0) { ens[i].diving = true; ens[i].vx = (px - ens[i].x) * 0.6f; ens[i].vy = 38.0f; }
      if (ens[i].diving) {
        ens[i].x += ens[i].vx * dt; ens[i].y += ens[i].vy * dt;
        if (ens[i].y > 62) { ens[i].diving = false; ens[i].x = 16.0f + i * 13.0f; ens[i].y = 14.0f; }
        if (fabsf(ens[i].x - px) < 7 && fabsf(ens[i].y - 54) < 7) { lives--; ens[i].diving = false; ens[i].y = 14; ctx.cue(CueType::HIT); }
      }
      if (by >= 0 && fabsf(bx - ens[i].x - 4) < 7 && fabsf(by - ens[i].y - 3) < 6) {
        ens[i].alive = false; by = -1; score += ens[i].diving ? 80 : 40; ctx.cue(CueType::SCORE);
      }
    }
    if (alive == 0) init(ctx); // keep playing escalating
    if (lives <= 0) { ctx.finishScore(score, (uint16_t)(score / 25)); return AppResult::GAME_OVER; }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    for (int i = 0; i < 8; i++) if (ens[i].alive)
      g.drawSprite((int)ens[i].x, (int)ens[i].y, SPR_GALAGA_W, SPR_GALAGA_H, ((millis() / 200) & 1) ? SPR_GALAGA : SPR_GALAGA_B);
    g.drawSprite((int)px, 55, SPR_CANNON_W, SPR_CANNON_H, SPR_CANNON);
    if (by >= 0) { g.setDrawColor(C_CYAN); g.drawVLine((int)bx, (int)by, 4); }
    char sb[24]; snprintf(sb, sizeof(sb), "HP:%d %ld", lives, (long)score);
    g.setDrawColor(C_WHITE); g.setFont(FONT_ID_SMALL); g.drawStr(2, 7, sb);
    g.sendBuffer(&ctx.juice);
  }
};

class TronGame : public IApp {
public:
  // Fixed H=27 grid (H*2+2 = 56 < 64) so lightcycles never clip bottom frame!
  static constexpr int GW = 62, GH = 27;
  uint8_t grid[GH][GW] = {};
  int x1 = 15, y1 = 13, dx1 = 1, dy1 = 0;
  int x2 = 46, y2 = 13, dx2 = -1, dy2 = 0;
  uint32_t lastMs = 0; int32_t score = 0;

  void init(AppContext& /*ctx*/) override {
    memset(grid, 0, sizeof(grid));
    x1 = 15; y1 = 13; dx1 = 1; dy1 = 0;
    x2 = 46; y2 = 13; dx2 = -1; dy2 = 0;
    lastMs = millis(); score = 0;
  }
  AppResult update(AppContext& ctx, float /*dt*/) override {
    if (ctx.in.joyX() != 0 && dx1 == 0) { dx1 = ctx.in.joyX(); dy1 = 0; }
    else if (ctx.in.joyY() != 0 && dy1 == 0) { dx1 = 0; dy1 = ctx.in.joyY(); }
    if (ctx.in.p2.active) {
      if (ctx.in.p2.dx != 0 && dx2 == 0) { dx2 = ctx.in.p2.dx; dy2 = 0; }
      else if (ctx.in.p2.dy != 0 && dy2 == 0) { dx2 = 0; dy2 = ctx.in.p2.dy; }
    }
    if (millis() - lastMs >= 75) {
      lastMs = millis();
      if (!ctx.in.p2.active) {
        int nx = x2 + dx2, ny = y2 + dy2;
        if (nx < 0 || nx >= GW || ny < 0 || ny >= GH || grid[ny][nx]) {
          int opts[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};
          for (int k = 0; k < 4; k++) {
            int tx = x2 + opts[k][0], ty = y2 + opts[k][1];
            if (tx >= 0 && tx < GW && ty >= 0 && ty < GH && !grid[ty][tx]) { dx2 = opts[k][0]; dy2 = opts[k][1]; break; }
          }
        }
      }
      grid[y1][x1] = 1; grid[y2][x2] = 2;
      x1 += dx1; y1 += dy1; x2 += dx2; y2 += dy2;
      bool dead1 = (x1 < 0 || x1 >= GW || y1 < 0 || y1 >= GH || grid[y1][x1]);
      bool dead2 = (x2 < 0 || x2 >= GW || y2 < 0 || y2 >= GH || grid[y2][x2]);
      if (dead1 || dead2) {
        score = dead2 && !dead1 ? 300 : 50;
        ctx.finishScore(score, dead2 && !dead1 ? 25 : 5);
        return AppResult::GAME_OVER;
      }
      score += 2;
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    g.setDrawColor(C_DKGRAY); g.drawFrame(1, 7, GW * 2 + 2, GH * 2 + 2);
    for (int y = 0; y < GH; y++) for (int x = 0; x < GW; x++) if (grid[y][x]) {
      g.setDrawColor(grid[y][x] == 1 ? C_CYAN : C_ORANGE);
      g.drawBox(2 + x * 2, 8 + y * 2, 2, 2);
    }
    g.setDrawColor(C_WHITE); g.drawBox(2 + x1 * 2, 8 + y1 * 2, 2, 2); g.drawBox(2 + x2 * 2, 8 + y2 * 2, 2, 2);
    char sb[24]; snprintf(sb, sizeof(sb), "TRON %s  %ld", ctx.in.p2.active ? "2P" : "AI", (long)score);
    g.setDrawColor(C_CYAN); g.setFont(FONT_ID_SMALL); g.drawStr(2, 6, sb);
    g.sendBuffer(&ctx.juice);
  }
};

class SubHuntGame : public IApp {
public:
  float bx = 60, cx[2] = { -1, -1 }, cy[2] = { 0, 0 };
  struct Sub { float x, y, vx; bool active; };
  Sub subs[4] = {}; int32_t score = 0;
  void init(AppContext& /*ctx*/) override {
    bx = 60; cx[0] = cx[1] = -1; score = 0;
    for (int i = 0; i < 4; i++) subs[i] = { (float)random(10, 110), 26.0f + i * 9.0f, (i & 1 ? 22.0f : -26.0f), true };
  }
  AppResult update(AppContext& ctx, float dt) override {
    bx = constrain(bx + ctx.in.axisX() * 64.0f * dt, 6.0f, 112.0f);
    if (ctx.in.pressedA() || ctx.in.pressedB()) {
      for (int c = 0; c < 2; c++) if (cx[c] < 0) { cx[c] = bx + 4; cy[c] = 18; ctx.cue(CueType::SHOOT); break; }
    }
    for (int c = 0; c < 2; c++) if (cx[c] >= 0) {
      cy[c] += 42.0f * dt;
      if (cy[c] > 62) cx[c] = -1;
    }
    for (int s = 0; s < 4; s++) {
      subs[s].x += subs[s].vx * dt;
      if (subs[s].x < 2 || subs[s].x > 116) subs[s].vx = -subs[s].vx;
      for (int c = 0; c < 2; c++) if (cx[c] >= 0 && fabsf(cx[c] - subs[s].x - 4) < 7 && fabsf(cy[c] - subs[s].y - 3) < 5) {
        cx[c] = -1; score += (s + 1) * 20; subs[s].x = (subs[s].vx > 0) ? 4 : 114; ctx.cue(CueType::EXPLODE);
      }
    }
    if (ctx.in.downB() && ctx.in.downA()) {}
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    g.setDrawColor(C_BLUE); g.drawHLine(0, 17, 128);
    g.drawSprite((int)bx, 11, SPR_BOAT_W, SPR_BOAT_H, SPR_BOAT);
    for (int s = 0; s < 4; s++) g.drawSprite((int)subs[s].x, (int)subs[s].y, SPR_FISH_W, SPR_FISH_H, SPR_FISH, subs[s].vx < 0);
    g.setDrawColor(C_GOLD);
    for (int c = 0; c < 2; c++) if (cx[c] >= 0) g.drawDisc((int)cx[c], (int)cy[c], 1);
    char sb[20]; snprintf(sb, sizeof(sb), "SUB %ld", (long)score);
    g.setDrawColor(C_WHITE); g.setFont(FONT_ID_SMALL); g.drawStr(2, 7, sb);
    g.sendBuffer(&ctx.juice);
  }
};

class BombermanGame : public IApp {
public:
  static constexpr int GW = 15, GH = 9;
  uint8_t map[GH][GW] = {}; // 0=floor, 1=solid, 2=crate
  float px = 1.0f, py = 1.0f, bx = -1, by = -1, bTmr = 0.0f;
  struct En { float x, y, vx, vy; bool alive; };
  En slimes[3] = {};
  int32_t score = 0;

  void init(AppContext& /*ctx*/) override {
    memset(map, 0, sizeof(map)); score = 0; px = 1; py = 1; bx = -1;
    for (int y = 0; y < GH; y++) for (int x = 0; x < GW; x++) {
      if (y == 0 || y == GH - 1 || x == 0 || x == GW - 1 || ((x % 2 == 0) && (y % 2 == 0))) map[y][x] = 1;
      else if ((x + y > 3) && random(0, 3) == 0) map[y][x] = 2;
    }
    slimes[0] = { 13, 1, -1.6f, 0, true };
    slimes[1] = {  1, 7, 1.6f, 0, true };
    slimes[2] = { 13, 7, 0, -1.5f, true };
  }
  AppResult update(AppContext& ctx, float dt) override {
    float nx = px + ctx.in.axisX() * 4.2f * dt, ny = py + ctx.in.axisY() * 4.2f * dt;
    if (map[(int)(py + 0.3f)][(int)(nx + 0.3f)] == 0) px = nx;
    if (map[(int)(ny + 0.3f)][(int)(px + 0.3f)] == 0) py = ny;
    if (ctx.in.pressedA() && bx < 0) { bx = (float)(int)(px + 0.4f); by = (float)(int)(py + 0.4f); bTmr = 1.6f; ctx.cue(CueType::SELECT); }
    if (bx >= 0) {
      bTmr -= dt;
      if (bTmr <= 0.0f) {
        int ix = (int)bx, iy = (int)by; bx = -1;
        ctx.cue(CueType::EXPLODE);
        int dirs[5][2] = {{0,0},{1,0},{-1,0},{0,1},{0,-1}};
        for (int k = 0; k < 5; k++) {
          int tx = ix + dirs[k][0], ty = iy + dirs[k][1];
          if (tx > 0 && tx < GW - 1 && ty > 0 && ty < GH - 1) {
            if (map[ty][tx] == 2) { map[ty][tx] = 0; score += 15; }
            for (int e = 0; e < 3; e++) if (slimes[e].alive && hypotf(slimes[e].x - tx, slimes[e].y - ty) < 1.1f) { slimes[e].alive = false; score += 100; }
            if (hypotf(px - tx, py - ty) < 0.8f) { ctx.finishScore(score, (uint16_t)(score / 20)); return AppResult::GAME_OVER; }
          }
        }
      }
    }
    int alive = 0;
    for (int e = 0; e < 3; e++) if (slimes[e].alive) {
      alive++;
      float sx = slimes[e].x + slimes[e].vx * dt, sy = slimes[e].y + slimes[e].vy * dt;
      if (map[(int)(sy + 0.3f)][(int)(sx + 0.3f)] != 0) { slimes[e].vx = -slimes[e].vx; slimes[e].vy = -slimes[e].vy; }
      else { slimes[e].x = sx; slimes[e].y = sy; }
      if (hypotf(slimes[e].x - px, slimes[e].y - py) < 0.65f) { ctx.finishScore(score, (uint16_t)(score / 20)); return AppResult::GAME_OVER; }
    }
    if (alive == 0) { score += 300; init(ctx); }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx; g.clearBuffer();
    for (int y = 0; y < GH; y++) for (int x = 0; x < GW; x++) {
      if (map[y][x] == 1) { g.setDrawColor(C_GRAY); g.drawBox(4 + x * 8, 8 + y * 6, 7, 5); }
      else if (map[y][x] == 2) g.drawSprite(4 + x * 8, 8 + y * 6, SPR_CRATE_W, SPR_CRATE_H, SPR_CRATE);
    }
    if (bx >= 0) g.drawSprite(4 + (int)bx * 8, 8 + (int)by * 6, SPR_BOMB_W, SPR_BOMB_H, ((millis() / 120) & 1) ? SPR_BOMB : SPR_BOMB_B);
    g.drawSprite(4 + (int)(px * 8), 8 + (int)(py * 6), SPR_BOMBER_W, SPR_BOMBER_H, SPR_BOMBER);
    for (int e = 0; e < 3; e++) if (slimes[e].alive)
      g.drawSprite(4 + (int)(slimes[e].x * 8), 8 + (int)(slimes[e].y * 6), SPR_SLIME_W, SPR_SLIME_H, SPR_SLIME);
    char sb[20]; snprintf(sb, sizeof(sb), "BOMB %ld", (long)score);
    g.setDrawColor(C_GOLD); g.setFont(FONT_ID_SMALL); g.drawStr(2, 6, sb);
    g.sendBuffer(&ctx.juice);
  }
};

IApp* createFlappyGame()     { return new FlappyGame(); }
IApp* createSnakeGame()      { return new SnakeGame(); }
IApp* createPongGame()       { return new PongGame(); }
IApp* createBreakoutGame()   { return new BreakoutGame(); }
IApp* createInvadersGame()   { return new InvadersGame(); }
IApp* createPacmanGame()     { return new PacmanGame(); }
IApp* createAsteroidsGame()  { return new AsteroidsGame(); }
IApp* createBossRushGame()   { return new BossRushGame(); }
IApp* createMissileCmdGame() { return new MissileCmdGame(); }
IApp* createFroggerGame()    { return new FroggerGame(); }
IApp* createDefenderGame()   { return new DefenderGame(); }
IApp* createTempestGame()    { return new TempestGame(); }
IApp* createGalagaGame()     { return new GalagaGame(); }
IApp* createTronGame()       { return new TronGame(); }
IApp* createSubHuntGame()    { return new SubHuntGame(); }
IApp* createBombermanGame()  { return new BombermanGame(); }
