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

class ContraHdGame : public IApp {
public:
  uint16_t pal[48] = {};
  static constexpr uint8_t C_SKY     = 32;
  static constexpr uint8_t C_JUNGLE  = 33;
  static constexpr uint8_t C_WATER   = 34;
  static constexpr uint8_t C_ROCK    = 35;
  static constexpr uint8_t C_BUL_PLY = 36;
  static constexpr uint8_t C_BUL_LSR = 37;
  static constexpr uint8_t C_BUL_ENM = 38;
  static constexpr uint8_t C_FIRE    = 39;

  enum Weapon : uint8_t { W_RIFLE = 0, W_SPREAD, W_LASER, W_RAPID };
  struct Bullet { float x, y, vx, vy; bool active, enemy, laser; };
  struct Enemy  { float x, y, vx; int hp; uint8_t kind; bool active; float shootTmr; }; // 0=trooper, 1=turret
  struct Pod    { float x, y; Weapon w; bool active; };
  struct Plat   { float x, y, w; bool bridge, destroyed; };

  uint8_t stage = 1; // 1 = Jungle Horizontal + Wall Boss, 2 = Waterfall Vertical Climb + Core Boss
  float camX = 0.0f, camY = 0.0f;

  // Player state
  float px = 28.0f, py = 68.0f, vx = 0.0f, vy = 0.0f;
  int8_t facing = 1;
  bool onGround = false, prone = false;
  float dropThruTmr = 0.0f;
  float invulnTmr = 0.0f;
  float fireCooldown = 0.0f;
  Weapon weapon = W_RIFLE;
  int lives = 30; // Konami 30-life tribute with compact badge
  int32_t score = 0;

  // World entities
  static constexpr int MAX_BUL = 28;
  static constexpr int MAX_ENM = 16;
  static constexpr int MAX_PLAT = 14;
  static constexpr int MAX_POD  = 3;
  Bullet buls[MAX_BUL]  = {};
  Enemy  enms[MAX_ENM]  = {};
  Plat   plats[MAX_PLAT]= {};
  Pod    pods[MAX_POD]  = {};
  int    platCount = 0;

  // Stage Boss state
  bool   bossActive = false;
  int    bossPhase  = 1;
  int    bossHp     = 45;
  float  bossX = 0.0f, bossY = 0.0f, bossTmr = 0.0f;

  void buildPalette() {
    for (int i = 0; i < 32; i++) pal[i] = pgm_read_word(&CPAL[i]);
    pal[C_SKY]     = rgb565( 10,  22,  46);
    pal[C_JUNGLE]  = rgb565( 16,  52,  32);
    pal[C_WATER]   = rgb565( 28, 128, 224);
    pal[C_ROCK]    = rgb565( 78,  64,  54);
    pal[C_BUL_PLY] = rgb565(255, 228,  72);
    pal[C_BUL_LSR] = rgb565(  0, 236, 255);
    pal[C_BUL_ENM] = rgb565(255,  64, 108);
    pal[C_FIRE]    = rgb565(255, 132,  32);
    for (int i = 40; i < 48; i++) pal[i] = col::BLACK;
  }

  void clearEntities() {
    memset(buls, 0, sizeof(buls));
    memset(enms, 0, sizeof(enms));
    memset(pods, 0, sizeof(pods));
    memset(plats, 0, sizeof(plats));
    platCount = 0;
  }

  void setupStage(uint8_t st) {
    stage = st;
    clearEntities();
    bossActive = false;
    bossPhase = 1;

    if (st == 1) {
      camX = 0.0f; camY = 0.0f;
      px = 28.0f; py = 64.0f; vx = 0.0f; vy = 0.0f;
      // Jungle floor + destructible bridge + high ledges -> Stage 1 Base Wall Boss at x=780
      plats[platCount++] = {   0, 88, 240, false, false };
      plats[platCount++] = { 240, 88, 110, true,  false }; // Bridge that charges/detonates sequentially!
      plats[platCount++] = { 370, 88, 450, false, false };
      plats[platCount++] = {  90, 62,  75, false, false };
      plats[platCount++] = { 260, 56,  65, false, false };
      plats[platCount++] = { 430, 62,  80, false, false };
      plats[platCount++] = { 560, 52,  85, false, false };

      for (int i = 0; i < 10; i++) {
        enms[i] = { 160.0f + i * 62.0f, (i % 3 == 0) ? 50.0f : 68.0f, (i % 2 ? -22.0f : 18.0f),
                    (i % 4 == 2) ? 4 : 2, (uint8_t)(i % 4 == 2 ? 1 : 0), true, 1.0f + (i % 3) * 0.4f };
      }
      pods[0] = { 170.0f, 30.0f, W_SPREAD, false };
      pods[1] = { 410.0f, 26.0f, W_LASER,  false };
      pods[2] = { 610.0f, 28.0f, W_RAPID,  false };

      bossX = 768.0f; bossY = 28.0f; bossHp = 55;
    } else {
      // Stage 2 Vertical Waterfall Climb! (World Y counts down from base 420 -> summit 0)
      camX = 0.0f; camY = 330.0f;
      px = 36.0f; py = 398.0f; vx = 0.0f; vy = 0.0f;
      plats[platCount++] = {  10, 424, 140, false, false }; // Bottom safe ground
      plats[platCount++] = {  24, 386,  64, false, false };
      plats[platCount++] = {  86, 350,  60, false, false };
      plats[platCount++] = {  18, 314,  68, false, false };
      plats[platCount++] = {  76, 278,  68, false, false };
      plats[platCount++] = {  20, 240,  62, false, false };
      plats[platCount++] = {  82, 204,  62, false, false };
      plats[platCount++] = {  22, 168,  66, false, false };
      plats[platCount++] = {  78, 132,  66, false, false };
      plats[platCount++] = {  20,  96, 120, false, false }; // Boss Summit Ledge

      for (int i = 0; i < 8; i++) {
        float ey = 368.0f - i * 36.0f;
        enms[i] = { (i % 2 == 0) ? 110.0f : 36.0f, ey - 20.0f, 0.0f, 3, (uint8_t)(i % 2), true, 1.2f };
      }
      pods[0] = {  30.0f, 330.0f, W_SPREAD, false };
      pods[1] = { 120.0f, 220.0f, W_LASER,  false };

      bossX = 62.0f; bossY = 20.0f; bossHp = 70;
    }
  }

  struct ContraSave {
    uint8_t stage;
    int32_t score;
    uint8_t lives;
    uint8_t weapon;
  };
  static constexpr uint32_t SAVE_MAGIC = 0x434E5432;

  void init(AppContext& ctx) override {
    buildPalette();
    lives = 30;
    score = 0;
    weapon = W_RIFLE;
    invulnTmr = 0.5f;
    ContraSave sv{};
    if (ctx.store.loadBlobCrc("sv_contra", SAVE_MAGIC, 1, sv) && sv.stage == 2) {
      lives = std::max<int>(10, (int)sv.lives);
      score = sv.score;
      weapon = (Weapon)(sv.weapon & 3);
      setupStage(2);
      ctx.gfx.showToast("RESUMED STAGE 2", 1400);
    } else {
      setupStage(1);
    }
  }

  void spawnBullet(float x, float y, float bvx, float bvy, bool enemy, bool laser = false) {
    for (int i = 0; i < MAX_BUL; i++) {
      if (!buls[i].active) {
        buls[i] = { x, y, bvx, bvy, true, enemy, laser };
        return;
      }
    }
  }

  void respawnPlayer(AppContext& ctx) {
    lives--;
    invulnTmr = 2.0f;
    vx = vy = 0.0f;
    weapon = W_RIFLE;
    ctx.cue(CueType::HIT, 80, 60);
    // Find closest intact platform inside current camera view
    float bestDist = 1e6f, rx = px, ry = (stage == 1) ? 44.0f : (camY + 30.0f);
    for (int i = 0; i < platCount; i++) {
      if (plats[i].destroyed) continue;
      if (stage == 1 && plats[i].x + plats[i].w >= camX + 16.0f && plats[i].x <= camX + 140.0f) {
        rx = constrain(px, plats[i].x + 8.0f, plats[i].x + plats[i].w - 16.0f);
        ry = plats[i].y - 24.0f;
        break;
      }
      if (stage == 2) {
        float d = fabsf((camY + 60.0f) - plats[i].y);
        if (d < bestDist) {
          bestDist = d;
          rx = plats[i].x + plats[i].w * 0.5f;
          ry = plats[i].y - 24.0f;
        }
      }
    }
    px = rx;
    py = ry;
  }

  AppResult update(AppContext& ctx, float dt) override {
    Input& in = ctx.in;
    if (invulnTmr > 0.0f) invulnTmr -= dt;
    if (dropThruTmr > 0.0f) dropThruTmr -= dt;
    if (fireCooldown > 0.0f) fireCooldown -= dt;

    int8_t jx = in.joyX();
    int8_t jy = in.joyY();
    if (jx != 0) facing = jx;
    prone = (onGround && jy > 0 && jx == 0);

    vx = prone ? 0.0f : ((float)jx * 76.0f);
    px += vx * dt;
    if (stage == 1) px = std::max(camX + 4.0f, std::min(800.0f, px));
    else            px = constrain(px, 4.0f, (float)hw::CFB_W - 18.0f);

    // Reliable drop-through (Down + A) at ANY height on elevated ledges!
    if (onGround && in.pressedA()) {
      if (jy > 0 && py < (stage == 1 ? 84.0f : 400.0f)) {
        dropThruTmr = 0.24f;
        onGround = false;
      } else {
        vy = -168.0f;
        onGround = false;
        ctx.cue(CueType::JUMP, (int)(px - camX), (int)(py - camY));
      }
    }

    vy += 380.0f * dt;
    float prevBot = py + 22.0f;
    py += vy * dt;
    onGround = false;

    // Platform collision + Stage 1 Bridge Sequential Destruction Trigger
    if (vy >= 0.0f && dropThruTmr <= 0.0f) {
      for (int i = 0; i < platCount; i++) {
        Plat& pl = plats[i];
        if (pl.destroyed) continue;
        if (stage == 1 && pl.bridge && px > pl.x + 28.0f && camX > 180.0f) {
          pl.destroyed = true;
          ctx.cue(CueType::EXPLODE, (int)(pl.x - camX + 40), (int)pl.y);
          continue;
        }
        if (px + 12.0f >= pl.x && px + 2.0f <= pl.x + pl.w && prevBot <= pl.y + 4.0f && py + 22.0f >= pl.y) {
          py = pl.y - 22.0f;
          vy = 0.0f;
          onGround = true;
          break;
        }
      }
    }

    // Pit Hazard: costs 1 life + clean respawn (no free safe teleport!)
    if ((stage == 1 && py > 112.0f) || (stage == 2 && py > camY + 114.0f)) {
      respawnPlayer(ctx);
      if (lives <= 0) { ctx.finishScore(score, 15); return AppResult::GAME_OVER; }
    }

    // Camera Scroll
    if (stage == 1) {
      float targetX = std::max(0.0f, std::min(655.0f, px - 54.0f));
      if (targetX > camX) camX = targetX; // classic forward scrolling lock!
      if (!bossActive && camX >= 640.0f) { bossActive = true; bossTmr = 0.8f; }
    } else {
      float targetY = constrain(py - 52.0f, 0.0f, 330.0f);
      if (targetY < camY) camY = targetY; // climbs strictly upward cleanly!
      if (!bossActive && camY <= 8.0f) { bossActive = true; bossTmr = 0.8f; }
    }

    // Weapon Fire (Hold or Press B)
    if (in.downB() && fireCooldown <= 0.0f) {
      fireCooldown = (weapon == W_RAPID) ? 0.11f : ((weapon == W_LASER) ? 0.24f : 0.18f);
      float aimX = (float)facing, aimY = 0.0f;
      if (jy < 0 && jx == 0) { aimX = 0.0f; aimY = -1.0f; }
      else if (jy < 0 && jx != 0) { aimX = 0.75f * facing; aimY = -0.75f; }
      float mx = px + 8.0f + aimX * 6.0f;
      float my = py + (prone ? 14.0f : 9.0f) + aimY * 6.0f;

      if (weapon == W_SPREAD) {
        for (int a = -1; a <= 1; a++) {
          float ang = atan2f(aimY, aimX) + a * 0.24f;
          spawnBullet(mx, my, cosf(ang) * 195.0f, sinf(ang) * 195.0f, false);
        }
      } else {
        float spd = (weapon == W_LASER) ? 240.0f : 185.0f;
        spawnBullet(mx, my, aimX * spd, aimY * spd, false, weapon == W_LASER);
      }
      ctx.cue(CueType::SHOOT, (int)(mx - camX), (int)(my - camY));
    }

    // Trigger Flying Weapon Pods consistently on Stage 1 (camX) & Stage 2 (camY)!
    static const float S1_POD_CAMX[3] = { 110.0f, 330.0f, 520.0f };
    static const float S2_POD_CAMY[2] = { 280.0f, 160.0f };
    for (int i = 0; i < (stage == 1 ? 3 : 2); i++) {
      if (!pods[i].active) {
        if ((stage == 1 && camX >= S1_POD_CAMX[i]) || (stage == 2 && camY <= S2_POD_CAMY[i])) {
          pods[i].active = true;
          pods[i].x = (stage == 1) ? (camX + 148.0f) : 148.0f;
          if (stage == 2) pods[i].y = camY + 26.0f;
        }
      } else {
        pods[i].x -= 36.0f * dt;
        if (fabsf(pods[i].x - px) < 12.0f && fabsf(pods[i].y - (py + 10.0f)) < 14.0f) {
          weapon = pods[i].w;
          pods[i].active = false;
          score += 150;
          ctx.cue(CueType::POWERUP, (int)(px - camX), (int)(py - camY));
        }
      }
    }

    // Update Bullets & Bounded Hitboxes
    for (int i = 0; i < MAX_BUL; i++) {
      Bullet& b = buls[i];
      if (!b.active) continue;
      b.x += b.vx * dt; b.y += b.vy * dt;
      if (b.x < camX - 10 || b.x > camX + 170 || b.y < camY - 10 || b.y > camY + 120) {
        b.active = false;
        continue;
      }
      if (b.enemy) {
        float hTop = prone ? (py + 10.0f) : py;
        if (invulnTmr <= 0.0f && b.x >= px + 2 && b.x <= px + 14 && b.y >= hTop && b.y <= py + 22) {
          b.active = false;
          respawnPlayer(ctx);
          if (lives <= 0) { ctx.finishScore(score, 15); return AppResult::GAME_OVER; }
        }
      } else {
        // Player bullets vs Enemies
        for (int e = 0; e < MAX_ENM; e++) {
          if (!enms[e].active) continue;
          if (b.x >= enms[e].x && b.x <= enms[e].x + 14 && b.y >= enms[e].y && b.y <= enms[e].y + 20) {
            if (!b.laser) b.active = false;
            enms[e].hp--;
            if (enms[e].hp <= 0) {
              enms[e].active = false;
              score += 100;
              ctx.cue(CueType::SCORE, (int)(enms[e].x - camX), (int)(enms[e].y - camY));
            }
            break;
          }
        }
        // Player bullets vs Active Stage Boss (bounded strictly on all 4 sides!)
        if (b.active && bossActive) {
          float bw = (stage == 1) ? 36.0f : 32.0f;
          float bh = (stage == 1) ? 58.0f : 28.0f;
          if (b.x >= bossX && b.x <= bossX + bw && b.y >= bossY && b.y <= bossY + bh) {
            b.active = false;
            bossHp -= (b.laser ? 2 : 1);
            ctx.juice.burst((int)((b.x - camX) * 2), (int)((b.y - camY) * 2), col::ORANGE, 3, 1.5f);
            if (stage == 1 && bossPhase == 1 && bossHp <= 28) {
              bossPhase = 2; // Phase 2 Wall Core exposed!
              ctx.cue(CueType::EXPLODE, (int)(bossX - camX), (int)(bossY - camY + 28));
            }
            if (bossHp <= 0) {
              score += 1000;
              ctx.cue(CueType::EXPLODE, (int)(bossX - camX), (int)(bossY - camY));
              if (stage == 1) {
                ContraSave sv{ 2, score, (uint8_t)std::max(0, lives), (uint8_t)weapon };
                ctx.store.saveBlobCrc("sv_contra", SAVE_MAGIC, 1, sv);
                ctx.awardTrophy(8); // JUNGLE COMMANDO
                setupStage(2);
                return AppResult::RUNNING;
              } else {
                ctx.store.clearBlob("sv_contra");
                score += lives * 40;
                ctx.finishScore(score, 50);
                return AppResult::GAME_OVER;
              }
            }
          }
        }
      }
    }

    // Enemies update & fire
    for (int e = 0; e < MAX_ENM; e++) {
      Enemy& em = enms[e];
      if (!em.active) continue;
      if (em.x < camX - 20 || em.x > camX + 180 || em.y < camY - 20 || em.y > camY + 130) continue;
      if (em.kind == 0) em.x += em.vx * dt;
      em.shootTmr -= dt;
      if (em.shootTmr <= 0.0f) {
        em.shootTmr = 1.6f;
        float dx = px - em.x, dy = py - em.y;
        float dist = sqrtf(dx * dx + dy * dy);
        if (dist > 4.0f) {
          spawnBullet(em.x + 6, em.y + 6, (dx / dist) * 95.0f, (dy / dist) * 95.0f, true);
        }
      }
    }

    // Boss fire
    if (bossActive) {
      bossTmr -= dt;
      if (bossTmr <= 0.0f) {
        bossTmr = (bossPhase == 2) ? 0.65f : 1.05f;
        float bx = bossX + 8.0f, by = bossY + ((stage == 1) ? (bossPhase == 2 ? 32.0f : 16.0f) : 24.0f);
        float dx = px - bx, dy = py - by;
        float d = sqrtf(dx * dx + dy * dy);
        if (d > 4.0f) spawnBullet(bx, by, (dx / d) * 105.0f, (dy / d) * 105.0f, true);
      }
    }
    return AppResult::RUNNING;
  }

  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.clearCfb(stage == 1 ? C_SKY : C_JUNGLE);

    if (stage == 1) {
      g.cfbRect(0, 50, hw::CFB_W, 58, C_JUNGLE);
      for (int i = 0; i < 14; i++) {
        int sx = ((i * 29 + 7) - (int)(camX * 0.20f)) % hw::CFB_W;
        if (sx < 0) sx += hw::CFB_W;
        g.cfbPixel(sx, 8 + (i * 11) % 34, (i & 1) ? C_BUL_LSR : 17);
      }
      g.cfbRect(0, 92, hw::CFB_W, 16, C_WATER);
      int wsh = ((int)(millis() / 90)) % 24;
      for (int k = 0; k < 14; k++) {
        int wx = ((k * 24 - wsh) % (hw::CFB_W + 16));
        if (wx < 0) wx += hw::CFB_W + 16;
        g.cfbRect(wx - 8, 95 + (k % 3) * 4, 7 + (k & 3), 1, 17);
      }
    } else {
      // Stage 2 Scrolling Waterfall Backdrop (- camY applied cleanly!)
      g.cfbRect(36, 0, 88, hw::CFB_H, C_WATER);
      int anim = ((int)(millis() / 80)) & 7;
      for (int y = anim; y < hw::CFB_H; y += 8) {
        g.cfbRect(48, y, 8, 3, 17);
        g.cfbRect(102, y, 6, 3, 17);
      }
    }

    // Platforms (using - camX and - camY consistently!)
    for (int i = 0; i < platCount; i++) {
      if (plats[i].destroyed) continue;
      int sx = (int)(plats[i].x - camX);
      int sy = (int)(plats[i].y - camY);
      int sw = (int)plats[i].w;
      if (sx + sw < 0 || sx >= hw::CFB_W || sy < -4 || sy >= hw::CFB_H) continue;
      g.cfbRect(sx, sy, sw, 6, plats[i].bridge ? C_FIRE : C_ROCK);
      g.cfbRect(sx, sy, sw, 2, plats[i].bridge ? C_BUL_PLY : 6);
    }

    // Weapon Pods (- camX & - camY)
    for (int i = 0; i < (stage == 1 ? 3 : 2); i++) {
      if (!pods[i].active) continue;
      g.cfbSprite((int)(pods[i].x - camX), (int)(pods[i].y - camY),
                  CSPR_POD, CSPR_POD_W, CSPR_POD_H, CONTRA_TRANSPARENT, 1);
    }

    // Enemies (- camX & - camY)
    for (int e = 0; e < MAX_ENM; e++) {
      if (!enms[e].active) continue;
      int ex = (int)(enms[e].x - camX), ey = (int)(enms[e].y - camY);
      if (ex < -16 || ex > hw::CFB_W || ey < -22 || ey > hw::CFB_H) continue;
      if (enms[e].kind == 1) {
        g.cfbSprite(ex, ey, CSPR_TURRET, CSPR_TURRET_W, CSPR_TURRET_H, CONTRA_TRANSPARENT, 1);
      } else {
        const uint8_t* sp = ((millis() / 160) & 1) ? CSPR_TROOPER_A : CSPR_TROOPER_B;
        g.cfbSprite(ex, ey, sp, CSPR_TROOPER_A_W, CSPR_TROOPER_A_H, CONTRA_TRANSPARENT, 1, enms[e].vx < 0);
      }
    }

    // Stage Boss (- camX & - camY)
    if (bossActive) {
      int bx = (int)(bossX - camX), by = (int)(bossY - camY);
      g.cfbSprite(bx, by, CSPR_BOSS, CSPR_BOSS_W, CSPR_BOSS_H, CONTRA_TRANSPARENT, 1);
      bool pulse = ((millis() / 85) & 1) == 0;
      int rx = bx + ((stage == 1) ? 14 : 15), ry = by + ((stage == 1 && bossPhase == 2) ? 28 : 14);
      g.cfbRect(rx, ry, 5, 5, pulse ? C_BUL_LSR : C_FIRE);
      g.cfbFrame(108, 99, 46, 5, 14);
      g.cfbRect(109, 100, (bossHp * 44) / (stage == 1 ? 55 : 70), 3, C_BUL_ENM);
    }

    // Player Hero (- camX & - camY!)
    bool showHero = (invulnTmr <= 0.0f) || (((int)(millis() / 60) & 1) == 0);
    if (showHero) {
      int hx = (int)(px - camX), hy = (int)(py - camY);
      const uint8_t* hSpr = CSPR_HERO_RUN_A;
      uint8_t hwS = CSPR_HERO_RUN_A_W, hhS = CSPR_HERO_RUN_A_H;
      if (!onGround) { hSpr = CSPR_HERO_JUMP; hwS = CSPR_HERO_JUMP_W; hhS = CSPR_HERO_JUMP_H; }
      else if (prone) { hSpr = CSPR_HERO_PRONE; hwS = CSPR_HERO_PRONE_W; hhS = CSPR_HERO_PRONE_H; hy += 10; }
      else if (((millis() / 120) & 1) != 0 && fabsf(vx) > 5.0f) { hSpr = CSPR_HERO_RUN_B; }
      g.cfbSprite(hx, hy, hSpr, hwS, hhS, CONTRA_TRANSPARENT, 1, facing < 0);
    }

    // Bullets (- camX & - camY)
    for (int i = 0; i < MAX_BUL; i++) {
      if (!buls[i].active) continue;
      int bx = (int)(buls[i].x - camX), by = (int)(buls[i].y - camY);
      g.cfbRect(bx, by, buls[i].laser ? 5 : 2, 2,
                buls[i].enemy ? C_BUL_ENM : (buls[i].laser ? C_BUL_LSR : C_BUL_PLY));
    }

    static const char* const WCH[4] = { "N", "S", "L", "R" };
    char hudL[24], hudR[24];
    snprintf(hudL, sizeof(hudL), "STG %u  [%s]", (unsigned)stage, WCH[weapon]);
    snprintf(hudR, sizeof(hudR), "%ld", (long)score);
    g.flushCfb(pal, 48, hudL, hudR, &ctx.juice,
               ctx.in.downA() && ctx.in.downB(), 0,
               nullptr, 0, lives);
  }
};

IApp* createContraHdGame() { return new ContraHdGame(); }
