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

class HorizonF1Game : public IApp {
public:
  // Extended 48-entry scene palette: [0..31] F1_PAL + [32..47] Track/Sky/HUD accents
  uint16_t pal[48] = {};
  static constexpr uint8_t C_SKY_TOP   = 32;
  static constexpr uint8_t C_SKY_HOR   = 33;
  static constexpr uint8_t C_GRASS_DK  = 34;
  static constexpr uint8_t C_GRASS_LT  = 35;
  static constexpr uint8_t C_ROAD_DK   = 36;
  static constexpr uint8_t C_ROAD_LT   = 37;
  static constexpr uint8_t C_KERB_RED  = 38;
  static constexpr uint8_t C_KERB_WHT  = 39;
  static constexpr uint8_t C_STRIPE    = 40;
  static constexpr uint8_t C_ERS_CYAN  = 41;
  static constexpr uint8_t C_WARN_GOLD = 42;
  static constexpr uint8_t C_BRAKE_RED = 43;

  struct Rival {
    float   s;       // continuous track distance
    float   lane;    // -0.75 .. +0.75
    float   spd;     // units/s
    bool    gold;
    bool    overtaken;
  };

  struct Seg {
    int16_t len;
    float   curve;
    float   hill;
  };

  static constexpr int NUM_SEGS = 14;
  Seg segs[NUM_SEGS] = {
    { 350,  0.00f,  0.0f },
    { 400,  0.55f,  0.6f },
    { 300,  0.00f, -0.4f },
    { 420, -0.85f,  0.5f }, // Sharp left hairpin
    { 360,  0.20f, -0.5f },
    { 480,  0.92f,  0.8f }, // Sharp right turn
    { 320,  0.00f,  0.0f },
    { 400, -0.65f, -0.7f },
    { 340,  0.40f,  0.3f },
    { 460, -0.95f,  0.4f }, // Fast chicane entry
    { 380,  0.85f, -0.6f }, // Exit sweep
    { 320,  0.00f,  0.0f },
    { 380,  0.50f,  0.2f },
    { 360, -0.30f, -0.2f }
  };
  float totalTrackLen = 0.0f;

  float trackPos = 0.0f;
  float playerX  = 0.0f;
  float speed    = 0.0f;
  float maxSpeed = 310.0f;
  float ers      = 0.45f; // 0..1 Boost bar charged by slipstream towing
  float slipHeat = 0.0f;
  float skidAmt  = 0.0f;

  int32_t score = 0;
  int     lap = 1;
  static constexpr int TOTAL_LAPS = 3;
  float   timeLeft = 58.0f;
  float   bumpCooldown = 0.0f;
  float   warnCurve = 0.0f;
  bool    ersBoosting = false;
  bool    braking = false;
  int8_t  steerDir = 0;
  uint32_t lapStartMs = 0;
  uint32_t bestLapMs = 0;

  static constexpr int MAX_RIVALS = 5;
  Rival rivals[MAX_RIVALS] = {};

  void buildPalette() {
    for (int i = 0; i < 32; i++) pal[i] = pgm_read_word(&F1_PAL[i]);
    pal[C_SKY_TOP]   = rgb565( 14,  28,  68);
    pal[C_SKY_HOR]   = rgb565( 56, 130, 198);
    pal[C_GRASS_DK]  = rgb565( 18,  86,  38);
    pal[C_GRASS_LT]  = rgb565( 30, 118,  52);
    pal[C_ROAD_DK]   = rgb565( 38,  42,  52);
    pal[C_ROAD_LT]   = rgb565( 48,  54,  66);
    pal[C_KERB_RED]  = rgb565(236,  44,  62);
    pal[C_KERB_WHT]  = rgb565(242, 246, 252);
    pal[C_STRIPE]    = rgb565(220, 226, 236);
    pal[C_ERS_CYAN]  = rgb565(  0, 212, 255);
    pal[C_WARN_GOLD] = rgb565(255, 206,  64);
    pal[C_BRAKE_RED] = rgb565(255,  64,  88);
    pal[44] = rgb565( 12,  20,  54);
    pal[45] = rgb565( 24,  44,  96);
    pal[46] = rgb565( 64,  78, 134);
    pal[47] = rgb565(228, 118,  72);
  }

  float segCurveAt(float s) const {
    float w = fmodf(s, totalTrackLen);
    if (w < 0.0f) w += totalTrackLen;
    float acc = 0.0f;
    for (int i = 0; i < NUM_SEGS; i++) {
      float end = acc + segs[i].len;
      if (w < end) {
        // Smooth blend over the last 70 units into the next segment (zero curve snapping!)
        int nextIdx = (i + 1) % NUM_SEGS;
        float rem = end - w;
        if (rem < 70.0f) {
          float t = (70.0f - rem) / 70.0f;
          return segs[i].curve * (1.0f - t) + segs[nextIdx].curve * t;
        }
        return segs[i].curve;
      }
      acc = end;
    }
    return 0.0f;
  }

  float segHillAt(float s) const {
    float w = fmodf(s, totalTrackLen);
    if (w < 0.0f) w += totalTrackLen;
    float acc = 0.0f;
    for (int i = 0; i < NUM_SEGS; i++) {
      if (w < acc + segs[i].len) return segs[i].hill;
      acc += segs[i].len;
    }
    return 0.0f;
  }

  void init(AppContext& ctx) override {
    buildPalette();
    totalTrackLen = 0.0f;
    for (int i = 0; i < NUM_SEGS; i++) totalTrackLen += segs[i].len;
    trackPos = 0.0f;
    playerX = 0.0f;
    speed = 0.0f;
    ers = 0.50f;
    slipHeat = 0.0f;
    skidAmt = 0.0f;
    score = 0;
    lap = 1;
    timeLeft = 58.0f;
    bumpCooldown = 0.0f;
    warnCurve = 0.0f;
    lapStartMs = millis();
    bestLapMs = ctx.store.getBestF1LapMs();

    for (int i = 0; i < MAX_RIVALS; i++) {
      rivals[i].s = 140.0f + i * 240.0f;
      rivals[i].lane = (i % 2 == 0) ? -0.42f : 0.42f;
      rivals[i].spd = 175.0f + (i % 3) * 28.0f;
      rivals[i].gold = (i % 2 == 1);
      rivals[i].overtaken = false;
    }
  }

  AppResult update(AppContext& ctx, float dt) override {
    Input& in = ctx.in;
    timeLeft -= dt;
    if (bumpCooldown > 0.0f) bumpCooldown -= dt;

    float sx = in.axisX();
    steerDir = (sx > 0.25f) ? 1 : ((sx < -0.25f) ? -1 : 0);

    bool throttle = in.downA() || (in.joyY() < 0);
    braking = in.downB() || (in.joyY() > 0 && speed > 70.0f);
    ersBoosting = (in.joyY() < 0) && (ers > 0.08f) && (speed > 100.0f);

    float curCurve = segCurveAt(trackPos);
    warnCurve = segCurveAt(trackPos + 150.0f); // Look-ahead 150 units for chevron alerts!

    float topSpd = ersBoosting ? 395.0f : maxSpeed;
    if (fabsf(playerX) > 1.02f) {
      topSpd *= 0.52f; // Grass off-road drag
      if (speed > 130.0f && (int)(millis() / 80) % 2 == 0) {
        ctx.juice.burst(160 + (int)(playerX * 30), 198, col::ORANGE, 2, 1.4f);
      }
    }

    if (braking) {
      speed -= 340.0f * dt;
    } else if (throttle || ersBoosting) {
      float accel = ersBoosting ? 245.0f : (155.0f * (1.0f - (speed / (topSpd + 40.0f))));
      speed += accel * dt;
    } else {
      speed -= 75.0f * dt;
    }

    if (ersBoosting) {
      ers = std::max(0.0f, ers - 0.34f * dt);
      ctx.juice.addFlash(col::CYAN, 35, 1);
    }

    speed = constrain(speed, 0.0f, topSpd);

    // Steering + speed/corner grip physics: overdriving sharp corners without braking loses lateral grip!
    float spdFrac = speed / maxSpeed;
    float lateralLoad = fabsf(curCurve) * spdFrac * spdFrac;
    float grip = (braking ? 1.32f : 1.0f) - std::max(0.0f, lateralLoad - 0.52f) * 0.65f;
    if (grip < 0.42f) grip = 0.42f;
    skidAmt = std::max(0.0f, lateralLoad - 0.60f);

    float steerRate = 1.95f * grip * (0.28f + 0.72f * spdFrac);
    playerX += sx * steerRate * dt;
    playerX -= curCurve * spdFrac * spdFrac * 1.42f * dt;
    playerX = constrain(playerX, -1.65f, 1.65f);

    float prevPos = trackPos;
    trackPos += speed * dt;
    score += (int32_t)(speed * dt * 0.65f);

    // Slipstream check behind rivals & overtake rewards + cooldown-safe bumper collisions
    slipHeat = 0.0f;
    for (int i = 0; i < MAX_RIVALS; i++) {
      rivals[i].s += rivals[i].spd * dt;
      float rel = rivals[i].s - trackPos;
      if (rel < -60.0f) {
        // Rivals safely passed spawn further ahead smoothly
        rivals[i].s = trackPos + 280.0f + (float)(i * 85);
        rivals[i].lane = (random(0, 2) == 0 ? -0.5f : 0.5f) + ((random(-25, 25)) / 100.0f);
        rivals[i].spd = 175.0f + (float)lap * 14.0f + random(0, 42);
        rivals[i].overtaken = false;
        score += 120;
        ctx.cue(CueType::SCORE, 160, 120);
      }
      // Slipstream draft window (behind rival within ~75 units & aligned within 0.35 lane)
      if (rel > 22.0f && rel < 95.0f && fabsf(playerX - rivals[i].lane) < 0.36f) {
        slipHeat = 1.0f;
        ers = std::min(1.0f, ers + 0.24f * dt);
        speed = std::min(topSpd, speed + 45.0f * dt);
      }
      // Physical contact with cooldown (never drains on consecutive frames)
      if (fabsf(rel) < 16.0f && fabsf(playerX - rivals[i].lane) < 0.28f && bumpCooldown <= 0.0f) {
        bumpCooldown = 0.45f;
        speed *= 0.54f;
        playerX += (playerX < rivals[i].lane) ? -0.28f : 0.28f;
        ctx.cue(CueType::HIT, 160 + (int)(playerX * 40), 170);
      }
    }

    // Lap completion check on true monotonic trackPos (no half-lap modulo warp bug!)
    int newLap = (int)(trackPos / totalTrackLen) + 1;
    if (newLap > lap && prevPos > 0.0f) {
      uint32_t now = millis();
      uint32_t lapMs = now - lapStartMs;
      lapStartMs = now;
      ctx.store.saveBestF1LapMs(lapMs);
      bool pb = (bestLapMs == 0 || lapMs < bestLapMs);
      if (pb) bestLapMs = lapMs;
      lap = newLap;
      if (lap > TOTAL_LAPS) {
        score += (int32_t)(timeLeft * 35.0f) + 500;
        if (score >= 2500) ctx.awardTrophy(6);
        ctx.finishScore(score, 35);
        return AppResult::GAME_OVER;
      }
      timeLeft += 24.0f;
      if (pb) ctx.gfx.showToast("NEW BEST LAP!", 1400);
      ctx.cue(CueType::POWERUP, 160, 60);
    }

    if (timeLeft <= 0.0f) {
      if (score >= 2500) ctx.awardTrophy(6);
      ctx.finishScore(score, 12);
      return AppResult::GAME_OVER;
    }
    return AppResult::RUNNING;
  }

  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    int horizon = 34 + (int)(segHillAt(trackPos) * 5.0f);

    // 1. Multi-Band Sunset Sky + Warm Horizon Sun Glow
    for (int y = 0; y < horizon; y++) {
      uint8_t c = (y < horizon - 18) ? 44 : ((y < horizon - 10) ? 45 : ((y < horizon - 4) ? 46 : 47));
      memset(&g.cfb[y][0], c, hw::CFB_W);
    }
    g.cfbDisc(126, horizon - 5, 7, C_WARN_GOLD);
    // Distant mountains silhouette
    for (int x = 0; x < hw::CFB_W; x++) {
      int mh = 4 + (int)(4.0f * sinf((float)x * 0.06f + trackPos * 0.002f));
      for (int y = horizon - mh; y < horizon; y++) {
        if (y >= 0 && y < hw::CFB_H) g.cfb[y][x] = 24;
      }
    }

    // 2. Pseudo-3D Curved & Striping Road Rasterizer
    float camCurve = segCurveAt(trackPos);
    for (int y = horizon; y < hw::CFB_H; y++) {
      float zNorm = (float)(y - horizon + 1) / (float)(hw::CFB_H - horizon); // 0..1 near
      float worldZ = 1.0f / (zNorm + 0.06f);
      float roadScale = zNorm * 68.0f + 5.0f;
      float bend = camCurve * (1.0f - zNorm) * (1.0f - zNorm) * 44.0f;
      int roadCenter = (int)(80.0f - playerX * zNorm * 56.0f + bend);
      int halfW = (int)roadScale;
      int kerbW = std::max(1, halfW / 7);

      float stripePhase = trackPos * 0.14f + worldZ * 1.4f;
      bool alt = ((int)floorf(stripePhase) & 1) != 0;

      uint8_t grassC = alt ? C_GRASS_DK : C_GRASS_LT;
      uint8_t kerbC  = alt ? C_KERB_RED : C_KERB_WHT;
      uint8_t roadC  = alt ? C_ROAD_DK  : C_ROAD_LT;

      int lx = roadCenter - halfW;
      int rx = roadCenter + halfW;
      for (int x = 0; x < hw::CFB_W; x++) {
        if (x < lx - kerbW || x >= rx + kerbW) {
          g.cfb[y][x] = grassC;
        } else if (x < lx || x >= rx) {
          g.cfb[y][x] = kerbC;
        } else {
          g.cfb[y][x] = roadC;
        }
      }
      // Crisp lane markings & center line
      if (!alt && halfW > 12) {
        g.cfbPixel(roadCenter - halfW / 3, y, C_STRIPE);
        g.cfbPixel(roadCenter + halfW / 3, y, C_STRIPE);
      }
    }

    // 3. Roadside track props (trees)
    for (int k = 4; k >= 1; k--) {
      float dz = (float)k * 36.0f - fmodf(trackPos, 36.0f);
      if (dz < 6.0f) continue;
      float zNorm = std::max(0.05f, 1.0f - dz / 160.0f);
      int py = horizon + (int)(zNorm * (hw::CFB_H - horizon));
      if (py < horizon + 4 || py >= hw::CFB_H - 6) continue;
      int halfW = (int)(zNorm * 68.0f + 5.0f);
      int rc = (int)(80.0f - playerX * zNorm * 56.0f + camCurve * (1.0f - zNorm) * (1.0f - zNorm) * 44.0f);
      if (k % 2 == 0) g.cfbSprite(rc - halfW - 18, py - 18, F1_PROP_TREE, F1_PROP_TREE_W, F1_PROP_TREE_H, F1_PAL_TRANSPARENT, 1);
      else            g.cfbSprite(rc + halfW + 4,  py - 18, F1_PROP_TREE, F1_PROP_TREE_W, F1_PROP_TREE_H, F1_PAL_TRANSPARENT, 1);
    }

    // 4. Rivals depth-sorted painter's order (far -> near)
    for (int i = 0; i < MAX_RIVALS; i++) {
      float rel = rivals[i].s - trackPos;
      if (rel < 4.0f || rel > 175.0f) continue;
      float zNorm = 1.0f - (rel / 185.0f);
      int sy = horizon + (int)(zNorm * (hw::CFB_H - horizon)) - 10;
      int halfW = (int)(zNorm * 68.0f + 5.0f);
      int rc = (int)(80.0f - playerX * zNorm * 56.0f + camCurve * (1.0f - zNorm) * (1.0f - zNorm) * 44.0f);
      int sx = rc + (int)(rivals[i].lane * (float)halfW) - 14;
      const uint8_t* sp = rivals[i].gold ? F1_RIVAL_GOLD : F1_RIVAL_RED;
      g.cfbSprite(sx, sy, sp, F1_RIVAL_RED_W, F1_RIVAL_RED_H, F1_PAL_TRANSPARENT, 1);
    }

    // 5. Player F1 Car
    const uint8_t* carSpr = (steerDir < 0) ? F1_CAR_L : ((steerDir > 0) ? F1_CAR_R : F1_CAR_MID);
    int carX = 80 - F1_CAR_MID_W / 2;
    int carY = 85 + (ersBoosting ? ((millis() / 40) & 1) : 0);
    g.cfbSprite(carX, carY, carSpr, F1_CAR_MID_W, F1_CAR_MID_H, F1_PAL_TRANSPARENT, 1);
    if (braking) {
      g.cfbRect(carX + 12, carY + 13, 8, 2, C_BRAKE_RED);
    }
    if (ersBoosting) {
      int ph = (int)((millis() >> 4) & 7);
      for (int i = 0; i < 6; i++) {
        int sy = 36 + i * 11 + (ph & 3);
        int sw = 6 + ((i + ph) % 7);
        g.cfbRect(2, sy, sw, 1, C_ERS_CYAN);
        g.cfbRect(hw::CFB_W - 2 - sw, sy + 2, sw, 1, C_ERS_CYAN);
      }
    }

    // 6. Corner warning chevrons + ERS Bar & Slipstream indicator
    if (fabsf(warnCurve) > 0.45f) {
      int wx = (warnCurve > 0) ? 136 : 12;
      bool blink = ((millis() / 130) & 1) == 0;
      if (blink) {
        g.cfbRect(wx, 18, 12, 8, C_WARN_GOLD);
        g.cfbRect(wx + ((warnCurve > 0) ? 8 : 2), 20, 2, 4, C_ROAD_DK);
      }
    }
    // ERS meter (bottom-left)
    g.cfbFrame(4, 98, 42, 6, C_STRIPE);
    int ersW = (int)(ers * 40.0f);
    if (ersW > 0) g.cfbRect(5, 99, ersW, 4, ersBoosting ? C_KERB_WHT : C_ERS_CYAN);
    if (slipHeat > 0.5f) g.cfbRect(48, 99, 6, 4, C_WARN_GOLD);

    char hudL[24], hudR[24];
    snprintf(hudL, sizeof(hudL), "L%d/3  %dkmh", lap, (int)speed);
    snprintf(hudR, sizeof(hudR), "%ds  %ld", (int)ceilf(timeLeft), (long)score);
    g.flushCfb(pal, 48, hudL, hudR, &ctx.juice,
               ctx.in.downA() && ctx.in.downB(), 0,
               ersBoosting ? "ERS+" : (skidAmt > 0.1f ? "SLIP" : nullptr),
               ersBoosting ? rgb565(0, 88, 120) : rgb565(120, 42, 16));
  }
};

IApp* createHorizonF1Game() { return new HorizonF1Game(); }
