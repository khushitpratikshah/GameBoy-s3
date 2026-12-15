#include "flagship_games.h"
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

class DoomLiteGame : public IApp {
public:
  uint16_t pal[48] = {};
  static constexpr uint8_t C_CEIL   = 32;
  static constexpr uint8_t C_FLOOR  = 33;
  static constexpr uint8_t C_DOOR   = 34;
  static constexpr uint8_t C_DOOR_OK= 35;
  static constexpr uint8_t C_PLASMA = 36;
  static constexpr uint8_t C_KEY    = 37;
  static constexpr uint8_t C_GREEN  = 38;
  static constexpr uint8_t C_RED    = 39;
  static constexpr uint8_t C_WHITE  = 40;

  static constexpr int MAP_S = 16;
  uint8_t sector = 1;
  uint8_t mapGrid[MAP_S][MAP_S] = {};
  float   zBuf[hw::CFB_W] = {};

  float px = 2.5f, py = 2.5f, dirA = 0.0f;
  int   hp = 100, ammo = 32;
  int32_t score = 0;
  bool  hasKey = false;
  float keyX = 0.0f, keyY = 0.0f;

  // Blaster heat gauge (prevents mindless spam & adds tactical rhythm)
  float gunHeat = 0.0f;
  bool  overheated = false;
  float shootAnim = 0.0f;

  struct Enemy { float x, y; int hp; bool alive; float fireTmr, hurtTmr; };
  struct Medkit{ float x, y; bool active; };
  struct Bolt  { float x, y, vx, vy; bool active; };

  static constexpr int MAX_E = 8;
  static constexpr int MAX_M = 4;
  static constexpr int MAX_B = 10;
  Enemy  enms[MAX_E]  = {};
  Medkit meds[MAX_M]  = {};
  Bolt   bolts[MAX_B] = {};

  void buildPalette() {
    for (int i = 0; i < 32; i++) pal[i] = pgm_read_word(&DOOM_PAL[i]);
    pal[C_CEIL]    = rgb565( 12,  14,  22);
    pal[C_FLOOR]   = rgb565( 28,  24,  22);
    pal[C_DOOR]    = rgb565(180,  36,  56); // Locked portal red
    pal[C_DOOR_OK] = rgb565(  0, 212, 255); // Unlocked exit cyan
    pal[C_PLASMA]  = rgb565(255, 136,  32);
    pal[C_KEY]     = rgb565(255, 212,  64);
    pal[C_GREEN]   = rgb565( 42, 226, 154);
    pal[C_RED]     = rgb565(255,  64,  96);
    pal[C_WHITE]   = rgb565(248, 250, 255);
    pal[41] = rgb565( 18,  22,  34); // Ceiling near
    pal[42] = rgb565( 11,  14,  22); // Ceiling mid
    pal[43] = rgb565(  5,   7,  12); // Ceiling horizon fog
    pal[44] = rgb565( 12,  10,  10); // Floor horizon fog
    pal[45] = rgb565( 22,  19,  16); // Floor mid
    pal[46] = rgb565( 36,  31,  26); // Floor near
    pal[47] = col::BLACK;
  }

  void loadSector(uint8_t sec) {
    sector = sec;
    hasKey = false;
    memset(bolts, 0, sizeof(bolts));

    static const char* const M1[16] = {
      "1111111111111111",
      "1..............1",
      "1..11....11....1",
      "1..1......1..1.1",
      "1............1.1",
      "1....1111......1",
      "1....1..1..11..1",
      "1..............1",
      "1..11......11..1",
      "1..1........1..1",
      "1......11......1",
      "1..1........1..1",
      "1..1..1111..1..1",
      "1...........1..1",
      "1..............3",
      "1111111111111111"
    };
    static const char* const M2[16] = {
      "1111111111111111",
      "1........1.....1",
      "1.111.11.1.111.1",
      "1.1......1...1.1",
      "1.1..111...1.1.1",
      "1....1.....1...1",
      "111..1.11111..11",
      "1..............1",
      "1..111....111..1",
      "1..1........1..1",
      "1....11..11....1",
      "1..1........1..1",
      "1..1..1111..1..1",
      "1..............3",
      "1..............1",
      "1111111111111111"
    };
    const char* const* src = (sec == 1) ? M1 : M2;
    for (int y = 0; y < MAP_S; y++)
      for (int x = 0; x < MAP_S; x++)
        mapGrid[y][x] = (src[y][x] == '1') ? 1 : ((src[y][x] == '3') ? 3 : 0);

    px = 1.6f; py = 1.6f; dirA = 0.0f;
    if (sec == 1) {
      keyX = 13.5f; keyY = 2.5f;
      enms[0] = {  6.5f,  4.5f, 3, true, 1.0f, 0.0f };
      enms[1] = { 12.5f,  3.5f, 3, true, 1.4f, 0.0f };
      enms[2] = {  8.5f,  8.5f, 4, true, 1.1f, 0.0f };
      enms[3] = {  4.5f, 11.5f, 4, true, 1.6f, 0.0f };
      enms[4] = { 11.5f, 13.5f, 5, true, 0.9f, 0.0f };
      enms[5].alive = enms[6].alive = enms[7].alive = false;
      meds[0] = {  6.5f, 6.5f, true };
      meds[1] = { 13.5f, 10.5f, true };
      meds[2].active = meds[3].active = false;
    } else {
      keyX = 13.5f; keyY = 3.5f;
      enms[0] = {  5.5f,  3.5f, 4, true, 0.9f, 0.0f };
      enms[1] = { 11.5f,  4.5f, 4, true, 1.1f, 0.0f };
      enms[2] = {  7.5f,  7.5f, 5, true, 0.8f, 0.0f };
      enms[3] = {  3.5f, 10.5f, 5, true, 1.2f, 0.0f };
      enms[4] = { 12.5f,  9.5f, 5, true, 1.0f, 0.0f };
      enms[5] = { 12.5f, 13.5f, 6, true, 0.7f, 0.0f };
      enms[6].alive = enms[7].alive = false;
      meds[0] = { 4.5f, 7.5f, true };
      meds[1] = { 9.5f, 13.5f, true };
      meds[2].active = meds[3].active = false;
    }
  }

  struct DoomSave {
    uint8_t sector;
    int32_t score;
    int16_t hp;
    int16_t ammo;
  };
  static constexpr uint32_t SAVE_MAGIC = 0x444F4F32;

  void init(AppContext& ctx) override {
    buildPalette();
    hp = 100; ammo = 40; score = 0;
    gunHeat = 0.0f; overheated = false; shootAnim = 0.0f;
    DoomSave sv{};
    if (ctx.store.loadBlobCrc("sv_doom", SAVE_MAGIC, 1, sv) && sv.sector == 2) {
      score = sv.score;
      hp = std::max(50, (int)sv.hp);
      ammo = std::max(24, (int)sv.ammo);
      loadSector(2);
      ctx.gfx.showToast("RESUMED SECTOR 2", 1400);
    } else {
      loadSector(1);
    }
  }

  bool hasLineOfSight(float x0, float y0, float x1, float y1) const {
    float dx = x1 - x0, dy = y1 - y0;
    float d = sqrtf(dx * dx + dy * dy);
    int steps = std::max(2, (int)(d * 6.0f));
    for (int s = 1; s < steps; s++) {
      float t = (float)s / (float)steps;
      int mx = (int)(x0 + dx * t), my = (int)(y0 + dy * t);
      if (mx < 0 || mx >= MAP_S || my < 0 || my >= MAP_S || mapGrid[my][mx] > 0) return false;
    }
    return true;
  }

  bool isWalkable(float nx, float ny) const {
    static const float R = 0.22f;
    for (int oy = -1; oy <= 1; oy += 2) {
      for (int ox = -1; ox <= 1; ox += 2) {
        int gx = (int)(nx + ox * R), gy = (int)(ny + oy * R);
        if (gx < 0 || gx >= MAP_S || gy < 0 || gy >= MAP_S) return false;
        uint8_t c = mapGrid[gy][gx];
        if (c == 1) return false;
        if (c == 3 && !hasKey) return false;
      }
    }
    return true;
  }

  AppResult update(AppContext& ctx, float dt) override {
    Input& in = ctx.in;
    if (shootAnim > 0.0f) shootAnim = std::max(0.0f, shootAnim - dt);

    // Heat dissipation
    gunHeat = std::max(0.0f, gunHeat - (overheated ? 0.55f : 0.42f) * dt);
    if (overheated && gunHeat <= 0.15f) overheated = false;

    float sx = in.axisX();
    float sy = in.axisY();
    bool strafe = in.downB();

    if (strafe) {
      float tx = px + cosf(dirA + 1.5708f) * sx * 3.1f * dt;
      float ty = py + sinf(dirA + 1.5708f) * sx * 3.1f * dt;
      if (isWalkable(tx, py)) px = tx;
      if (isWalkable(px, ty)) py = ty;
    } else {
      dirA += sx * 2.5f * dt;
    }

    float moveSpd = -sy * 3.3f * dt;
    float nx = px + cosf(dirA) * moveSpd;
    float ny = py + sinf(dirA) * moveSpd;
    if (isWalkable(nx, py)) px = nx;
    if (isWalkable(px, ny)) py = ny;

    // Keycard & Exit Portal trigger
    if (!hasKey && hypotf(px - keyX, py - keyY) < 0.72f) {
      hasKey = true;
      score += 250;
      ctx.cue(CueType::POWERUP, 160, 120);
      ctx.gfx.showToast("KEYCARD ACQUIRED", 1500);
    }
    if (hasKey && mapGrid[(int)py][(int)px] == 3) {
      score += 500 + hp * 5;
      ctx.cue(CueType::WIN, 160, 120);
      if (sector == 1) {
        DoomSave sv{ 2, score, (int16_t)hp, (int16_t)ammo };
        ctx.store.saveBlobCrc("sv_doom", SAVE_MAGIC, 1, sv);
        loadSector(2);
        return AppResult::RUNNING;
      } else {
        ctx.store.clearBlob("sv_doom");
        ctx.awardTrophy(9); // SLAYER
        ctx.finishScore(score, 45);
        return AppResult::GAME_OVER;
      }
    }

    // Medkits pickup
    for (int i = 0; i < MAX_M; i++) {
      if (meds[i].active && hypotf(px - meds[i].x, py - meds[i].y) < 0.65f) {
        meds[i].active = false;
        hp = std::min(100, hp + 35);
        ammo += 12;
        ctx.cue(CueType::POWERUP, 160, 140);
      }
    }

    // Hitscan Plasma Shot (wall-occluded against zBuf[80]!)
    if (in.pressedA() && !overheated && ammo > 0) {
      ammo--;
      shootAnim = 0.14f;
      gunHeat += 0.24f;
      if (gunHeat >= 1.0f) { gunHeat = 1.0f; overheated = true; }
      ctx.cue(CueType::SHOOT, 160, 140);

      // Find nearest visible enemy along center aiming cone (wall occlusion enforced!)
      int bestIdx = -1;
      float bestDist = 1e6f;
      float fwdX = cosf(dirA), fwdY = sinf(dirA);
      for (int e = 0; e < MAX_E; e++) {
        if (!enms[e].alive) continue;
        float ex = enms[e].x - px, ey = enms[e].y - py;
        float depth = ex * fwdX + ey * fwdY;
        float perp = fabsf(-fwdY * ex + fwdX * ey);
        if (depth > 0.25f && depth < bestDist && perp < (0.36f + depth * 0.04f)) {
          if (hasLineOfSight(px, py, enms[e].x, enms[e].y)) {
            bestDist = depth;
            bestIdx = e;
          }
        }
      }
      if (bestIdx >= 0) {
        enms[bestIdx].hp -= 2;
        enms[bestIdx].hurtTmr = 0.16f;
        ctx.cue(CueType::SCORE, 160, 96);
        if (enms[bestIdx].hp <= 0) {
          enms[bestIdx].alive = false;
          score += 180;
          ammo += 4;
          ctx.cue(CueType::EXPLODE, 160, 108);
        }
      }
    }

    // Enemies update & fire visible dodgeable 3D Plasma Bolts
    for (int e = 0; e < MAX_E; e++) {
      Enemy& em = enms[e];
      if (!em.alive) continue;
      if (em.hurtTmr > 0.0f) em.hurtTmr -= dt;
      float dist = hypotf(px - em.x, py - em.y);
      if (dist < 8.5f && hasLineOfSight(em.x, em.y, px, py)) {
        if (dist > 1.8f) {
          float mx = em.x + ((px - em.x) / dist) * 0.9f * dt;
          float my = em.y + ((py - em.y) / dist) * 0.9f * dt;
          if (mapGrid[(int)my][(int)mx] == 0) { em.x = mx; em.y = my; }
        }
        em.fireTmr -= dt;
        if (em.fireTmr <= 0.0f) {
          em.fireTmr = 1.65f + (e % 2) * 0.45f;
          for (int b = 0; b < MAX_B; b++) {
            if (!bolts[b].active) {
              bolts[b] = { em.x, em.y, ((px - em.x) / dist) * 3.8f, ((py - em.y) / dist) * 3.8f, true };
              break;
            }
          }
        }
      }
    }

    // Update dodgeable 3D Plasma Bolts
    for (int b = 0; b < MAX_B; b++) {
      if (!bolts[b].active) continue;
      bolts[b].x += bolts[b].vx * dt;
      bolts[b].y += bolts[b].vy * dt;
      int gx = (int)bolts[b].x, gy = (int)bolts[b].y;
      if (gx < 0 || gx >= MAP_S || gy < 0 || gy >= MAP_S || mapGrid[gy][gx] > 0) {
        bolts[b].active = false;
        continue;
      }
      if (hypotf(bolts[b].x - px, bolts[b].y - py) < 0.34f) {
        bolts[b].active = false;
        hp -= 14;
        ctx.cue(CueType::HIT, 160, 120);
        if (hp <= 0) {
          hp = 0;
          ctx.finishScore(score, 15);
          return AppResult::GAME_OVER;
        }
      }
    }
    return AppResult::RUNNING;
  }

  void drawBillboard(Display& g, float wx, float wy, const uint8_t* spr, uint8_t sw, uint8_t sh,
                     uint8_t solidCol, float sizeScale) {
    float dx = wx - px, dy = wy - py;
    float fwdX = cosf(dirA), fwdY = sinf(dirA);
    float rightX = -fwdY, rightY = fwdX;
    float depth = dx * fwdX + dy * fwdY;
    if (depth <= 0.25f) return;
    float side = dx * rightX + dy * rightY;
    int screenX = (int)(80.0f + (side / depth) * 76.0f);
    int sprH = std::max(3, (int)((96.0f / depth) * sizeScale));
    int sprW = std::max(3, sprH * sw / sh);
    int x0 = screenX - sprW / 2, y0 = 54 - sprH / 2;

    for (int sx = 0; sx < sprW; sx++) {
      int cx = x0 + sx;
      if (cx < 0 || cx >= hw::CFB_W || depth >= zBuf[cx]) continue;
      int tx = (sx * sw) / sprW;
      for (int sy = 0; sy < sprH; sy++) {
        int cy = y0 + sy;
        if (cy < 0 || cy >= hw::CFB_H) continue;
        if (!spr) {
          g.cfb[cy][cx] = solidCol;
        } else {
          int ty = (sy * sh) / sprH;
          uint8_t colIdx = pgm_read_byte(&spr[ty * sw + tx]);
          if (colIdx != DOOM_PAL_TRANSPARENT) g.cfb[cy][cx] = colIdx;
        }
      }
    }
  }

  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    // Depth-lit Ceiling & Floor atmospheric gradient
    for (int y = 0; y < 54; y++) {
      uint8_t c = (y < 18) ? 41 : ((y < 36) ? 42 : 43);
      memset(&g.cfb[y][0], c, hw::CFB_W);
    }
    for (int y = 54; y < hw::CFB_H; y++) {
      uint8_t c = (y < 70) ? 44 : ((y < 88) ? 45 : 46);
      memset(&g.cfb[y][0], c, hw::CFB_W);
    }

    float dirX = cosf(dirA), dirY = sinf(dirA);
    float planeX = -dirY * 0.66f, planeY = dirX * 0.66f;

    // 1. Raycast 160 textured columns (un-clamped close-up wall height!)
    for (int x = 0; x < hw::CFB_W; x++) {
      float camX = 2.0f * (float)x / (float)hw::CFB_W - 1.0f;
      float rdx = dirX + planeX * camX;
      float rdy = dirY + planeY * camX;
      int mapX = (int)px, mapY = (int)py;
      float deltaDistX = (fabsf(rdx) < 1e-5f) ? 1e30f : fabsf(1.0f / rdx);
      float deltaDistY = (fabsf(rdy) < 1e-5f) ? 1e30f : fabsf(1.0f / rdy);
      int stepX = (rdx < 0) ? -1 : 1;
      int stepY = (rdy < 0) ? -1 : 1;
      float sideDistX = (rdx < 0) ? (px - mapX) * deltaDistX : (mapX + 1.0f - px) * deltaDistX;
      float sideDistY = (rdy < 0) ? (py - mapY) * deltaDistY : (mapY + 1.0f - py) * deltaDistY;

      uint8_t hitTile = 0;
      int side = 0;
      for (int iter = 0; iter < 32; iter++) {
        if (sideDistX < sideDistY) { sideDistX += deltaDistX; mapX += stepX; side = 0; }
        else                       { sideDistY += deltaDistY; mapY += stepY; side = 1; }
        if (mapX < 0 || mapX >= MAP_S || mapY < 0 || mapY >= MAP_S) { hitTile = 1; break; }
        if (mapGrid[mapY][mapX] > 0) { hitTile = mapGrid[mapY][mapX]; break; }
      }

      float perpDist = (side == 0) ? (sideDistX - deltaDistX) : (sideDistY - deltaDistY);
      if (perpDist < 0.08f) perpDist = 0.08f;
      zBuf[x] = perpDist;

      // TRUE perspective wall height (no squashing at <= 108!)
      int lineH = (int)(108.0f / perpDist);
      int drawStart = 54 - lineH / 2;
      int drawEnd   = 54 + lineH / 2;
      int clipStart = std::max(0, drawStart);
      int clipEnd   = std::min(hw::CFB_H - 1, drawEnd);

      float wallX = (side == 0) ? (py + perpDist * rdy) : (px + perpDist * rdx);
      wallX -= floorf(wallX);
      int texX = std::min(15, std::max(0, (int)(wallX * 16.0f)));

      for (int y = clipStart; y <= clipEnd; y++) {
        if (hitTile == 3) {
          bool border = (y - drawStart < 4 || drawEnd - y < 4 || texX < 2 || texX > 13);
          g.cfb[y][x] = border ? C_WHITE : (hasKey ? C_DOOR_OK : C_DOOR);
        } else {
          int d = y - drawStart;
          int texY = (lineH > 0) ? ((d * 16) / lineH) & 15 : 0;
          uint8_t tc = pgm_read_byte(&DOOM_TEX_WALL[texY * 16 + texX]);
          if (side == 1 && tc < 28) tc = (uint8_t)std::min(31, tc + 3);
          if (perpDist > 4.2f && tc < 29) {
            tc = (uint8_t)std::min(31, tc + (perpDist > 6.8f ? 4 : 2));
          }
          g.cfb[y][x] = tc;
        }
      }
    }

    // 2. Depth-buffered 3D Sprites (Medkits, Keycard, Enemies, Plasma Bolts)
    if (!hasKey) drawBillboard(g, keyX, keyY, nullptr, 6, 6, C_KEY, 0.35f);
    for (int i = 0; i < MAX_M; i++) {
      if (meds[i].active) drawBillboard(g, meds[i].x, meds[i].y, DOOM_MEDKIT, DOOM_MEDKIT_W, DOOM_MEDKIT_H, 0, 0.5f);
    }
    for (int e = 0; e < MAX_E; e++) {
      if (!enms[e].alive) continue;
      const uint8_t* sp = (enms[e].hurtTmr > 0.0f || ((millis() / 180) & 1)) ? DOOM_DRONE_B : DOOM_DRONE_A;
      drawBillboard(g, enms[e].x, enms[e].y, sp, DOOM_DRONE_A_W, DOOM_DRONE_A_H, 0, 0.85f);
    }
    for (int b = 0; b < MAX_B; b++) {
      if (bolts[b].active) {
        drawBillboard(g, bolts[b].x, bolts[b].y, nullptr, 4, 4, C_PLASMA, 0.26f);
        drawBillboard(g, bolts[b].x, bolts[b].y, nullptr, 2, 2, C_WHITE, 0.12f);
      }
    }

    // 3. Crosshair, Plasma Gun Viewmodel, Heat & HP Bar
    g.cfbPixel(80, 54, C_WHITE);
    g.cfbPixel(78, 54, C_DOOR_OK); g.cfbPixel(82, 54, C_DOOR_OK);
    const uint8_t* gSpr = (shootAnim > 0.0f) ? DOOM_GUN_FIRE : DOOM_GUN_IDLE;
    g.cfbSprite(58, 78 + (shootAnim > 0.0f ? 2 : 0), gSpr, DOOM_GUN_IDLE_W, DOOM_GUN_IDLE_H, DOOM_PAL_TRANSPARENT, 1);

    // Blaster Heat Gauge (bottom-left) & Keycard Status
    g.cfbFrame(4, 98, 42, 5, C_WHITE);
    g.cfbRect(5, 99, (int)(gunHeat * 40.0f), 3, overheated ? C_RED : C_PLASMA);
    g.cfbRect(150, 98, 6, 6, hasKey ? C_KEY : C_RED);

    char hudL[24], hudR[24];
    snprintf(hudL, sizeof(hudL), "HP %d  AMMO %d", hp, ammo);
    snprintf(hudR, sizeof(hudR), "S%u  %ld", (unsigned)sector, (long)score);
    g.flushCfb(pal, 48, hudL, hudR, &ctx.juice,
               ctx.in.downA() && ctx.in.downB(), 0,
               overheated ? "HEAT!" : (hasKey ? "KEY OK" : "FIND KEY"),
               hasKey ? rgb565(0, 88, 120) : rgb565(92, 24, 34));
  }
};

IApp* createDoomLiteGame() { return new DoomLiteGame(); }
