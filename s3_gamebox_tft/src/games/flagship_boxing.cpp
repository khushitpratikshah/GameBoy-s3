#include "flagship_games.h"
#include "../hw/display.h"
#include "../hw/input.h"
#include "../core/storage.h"
#include "../gfx/colors.h"
#include "../gfx/assets.h"
#include <Arduino.h>
#include <algorithm>
#include <stdio.h>
#include <string.h>

class PocketPunchOutGame : public IApp {
public:
  uint16_t pal[48] = {};
  static constexpr uint8_t C_RING_MAT = 32;
  static constexpr uint8_t C_RING_ROPE= 33;
  static constexpr uint8_t C_CROWD    = 34;
  static constexpr uint8_t C_HP_GREEN = 35;
  static constexpr uint8_t C_HP_RED   = 36;
  static constexpr uint8_t C_CYAN     = 37;
  static constexpr uint8_t C_GOLD     = 38;
  static constexpr uint8_t C_WHITE    = 39;

  struct BoxerProfile {
    const char* name;
    int maxHp;
    float tellDur;
    float swingRate;
    uint16_t trimCol;
  };

  static constexpr int NUM_BOSSES = 3;
  const BoxerProfile BOSSES[NUM_BOSSES] = {
    { "GLASS JOE",  70, 0.56f, 1.85f, rgb565( 64, 200, 255) },
    { "PISTON KID", 95, 0.44f, 1.35f, rgb565(255, 162,  48) },
    { "IRON TITAN",125, 0.36f, 0.98f, rgb565(255,  52,  92) }
  };

  int bossIdx = 0;
  int pHp = 100, oHp = 70;
  float stamina = 1.0f; // 0..1 (prevents mindless mashing; regenerates smoothly)
  int stars = 1;        // up to 3 Stars for B-button Star Uppercut
  int32_t score = 0;

  // Player state
  enum PState : uint8_t { P_IDLE = 0, P_JAB_L, P_JAB_R, P_HEAVY, P_UPPER, P_DODGE_L, P_DODGE_R, P_GUARD, P_HURT, P_TIRED };
  PState pAct = P_IDLE;
  float  pTmr = 0.0f;
  float  counterWindow = 0.0f; // Clean-dodge opening for bonus counter stun!

  // Buffered attack inputs (fixed: NEVER dropped when pAct != P_IDLE!)
  bool qJab = false, qUpper = false, qHeavy = false;

  // Opponent state
  enum OState : uint8_t { O_GUARD = 0, O_OPEN, O_TELL_L, O_TELL_R, O_PUNCH, O_HIT, O_STUN, O_KO };
  OState oState = O_GUARD;
  float  oTmr   = 1.2f;
  int8_t oPunchSide = 0; // -1=left, +1=right
  float  koPause = 0.0f;

  void buildPalette() {
    for (int i = 0; i < 32; i++) pal[i] = pgm_read_word(&BOX_PAL[i]);
    pal[C_RING_MAT]  = rgb565( 24,  48,  96);
    pal[C_RING_ROPE] = rgb565(216,  52,  76);
    pal[C_CROWD]     = rgb565( 12,  14,  24);
    pal[C_HP_GREEN]  = rgb565( 42, 226, 154);
    pal[C_HP_RED]    = rgb565(255,  64,  96);
    pal[C_CYAN]      = rgb565(  0, 212, 255);
    pal[C_GOLD]      = rgb565(255, 206,  64);
    pal[C_WHITE]     = rgb565(248, 250, 255);
    for (int i = 40; i < 48; i++) pal[i] = col::BLACK;
  }

  void loadBoss(int idx) {
    bossIdx = idx;
    pHp = std::min(100, pHp + 35);
    oHp = BOSSES[bossIdx].maxHp;
    stamina = 1.0f;
    pAct = P_IDLE; pTmr = 0.0f;
    qJab = qUpper = qHeavy = false;
    oState = O_GUARD;
    oTmr = BOSSES[bossIdx].swingRate;
    koPause = 0.0f;
    pal[C_RING_ROPE] = BOSSES[bossIdx].trimCol;
  }

  void init(AppContext& /*ctx*/) override {
    buildPalette();
    pHp = 100;
    stars = 1;
    score = 0;
    counterWindow = 0.0f;
    loadBoss(0);
  }

  void resolvePlayerPunch(AppContext& ctx, bool heavy, bool starUpper) {
    int dmg = 0;
    if (starUpper && stars > 0) {
      stars--;
      dmg = 26;
      oState = O_STUN;
      oTmr = 1.4f;
      score += 220;
      ctx.cue(CueType::POWERUP, 80, 42);
      ctx.juice.addHitStop(45);
    } else if (oState == O_GUARD) {
      if (heavy || counterWindow > 0.0f) {
        // Guard-break heavy punch cracks opponent defense open!
        dmg = heavy ? 12 : 9;
        oState = O_STUN;
        oTmr = 1.25f;
        score += 90;
        ctx.cue(CueType::HIT, 80, 46);
      } else {
        // Blocked by active guard -> drains extra stamina!
        stamina = std::max(0.0f, stamina - 0.16f);
        ctx.juice.burst(160, 100, col::WHITE, 4, 1.4f);
        ctx.cue(CueType::BACK);
      }
    } else if (oState == O_OPEN || oState == O_STUN || oState == O_TELL_L || oState == O_TELL_R) {
      bool bonus = (counterWindow > 0.0f || oState == O_TELL_L || oState == O_TELL_R);
      dmg = (heavy ? 18 : 11) + (bonus ? 6 : 0);
      oState = O_HIT;
      oTmr = bonus ? 0.55f : 0.34f;
      if (bonus && stars < 3 && random(0, 3) == 0) stars++;
      counterWindow = 0.0f;
      score += bonus ? 150 : 75;
      ctx.cue(bonus ? CueType::POWERUP : CueType::SCORE, 80, 44);
    }

    if (dmg > 0) {
      oHp -= dmg;
      if (oHp <= 0) {
        oHp = 0;
        oState = O_KO;
        koPause = 1.5f;
        score += 400 + bossIdx * 200;
        ctx.cue(CueType::EXPLODE, 80, 48);
      }
    }
  }

  AppResult update(AppContext& ctx, float dt) override {
    Input& in = ctx.in;

    // Handle KO victory banner pause cleanly before advancing or finishing
    if (oState == O_KO) {
      koPause -= dt;
      if (koPause <= 0.0f) {
        if (bossIdx + 1 < NUM_BOSSES) {
          loadBoss(bossIdx + 1);
          ctx.cue(CueType::SELECT, 80, 50);
        } else {
          ctx.awardTrophy(7); // WORLD BELT
          ctx.finishScore(score + pHp * 10, 40);
          return AppResult::GAME_OVER;
        }
      }
      return AppResult::RUNNING;
    }

    // Queue taps so punches never get eaten during recovery!
    if (in.pressedA()) {
      if (in.joyY() < 0) qHeavy = true;
      else qJab = true;
    }
    if (in.pressedB() && stars > 0) {
      qUpper = true;
    }

    if (counterWindow > 0.0f) counterWindow = std::max(0.0f, counterWindow - dt);

    // Stamina regen (faster while guarding cleanly / idle)
    float regen = (pAct == P_GUARD || pAct == P_IDLE) ? 0.36f : 0.08f;
    stamina = std::min(1.0f, stamina + regen * dt);
    if (pAct == P_TIRED && stamina > 0.45f) pAct = P_IDLE;

    // Player action state machine (Dodge ALWAYS takes priority over Guard!)
    if (pTmr > 0.0f) {
      pTmr -= dt;
      if (pTmr <= 0.0f && pAct != P_TIRED) {
        pAct = P_IDLE;
      }
    }

    if (pAct == P_IDLE || pAct == P_GUARD) {
      int8_t jx = in.joyX();
      int8_t jy = in.joyY();
      if (jx != 0) {
        pAct = (jx < 0) ? P_DODGE_L : P_DODGE_R;
        pTmr = 0.28f;
      } else if (qUpper && stars > 0) {
        qUpper = false;
        pAct = P_UPPER; pTmr = 0.36f;
        resolvePlayerPunch(ctx, true, true);
      } else if ((qHeavy || qJab) && stamina > 0.14f) {
        bool heavy = qHeavy;
        qHeavy = qJab = false;
        stamina = std::max(0.0f, stamina - (heavy ? 0.28f : 0.15f));
        pAct = heavy ? P_HEAVY : ((random(0, 2) == 0) ? P_JAB_L : P_JAB_R);
        pTmr = heavy ? 0.32f : 0.20f;
        resolvePlayerPunch(ctx, heavy, false);
        if (stamina <= 0.05f) {
          pAct = P_TIRED;
          pTmr = 0.65f;
          ctx.juice.addFlash(col::ORANGE, 120, 2);
        }
      } else if (jy > 0) {
        pAct = P_GUARD;
      } else {
        pAct = P_IDLE;
      }
    }

    // Opponent AI state machine
    oTmr -= dt;
    switch (oState) {
      case O_GUARD:
        if (oTmr <= 0.0f) {
          // Alternate between brief opening taunts and directional tells
          if (random(0, 3) == 0) {
            oState = O_OPEN;
            oTmr = 0.72f;
          } else {
            oPunchSide = (random(0, 2) == 0) ? -1 : 1;
            oState = (oPunchSide < 0) ? O_TELL_L : O_TELL_R;
            oTmr = BOSSES[bossIdx].tellDur;
          }
        }
        break;
      case O_OPEN:
      case O_HIT:
      case O_STUN:
        if (oTmr <= 0.0f) {
          oState = O_GUARD;
          oTmr = BOSSES[bossIdx].swingRate * (0.75f + 0.4f * (float)random(0, 100) / 100.0f);
        }
        break;
      case O_TELL_L:
      case O_TELL_R:
        if (oTmr <= 0.0f) {
          oState = O_PUNCH;
          oTmr = 0.22f;
          // Resolve strike against player dodge/guard
          bool dodgedClean = (oPunchSide < 0 && pAct == P_DODGE_R) || (oPunchSide > 0 && pAct == P_DODGE_L) ||
                             (pAct == P_DODGE_L || pAct == P_DODGE_R);
          if (dodgedClean) {
            counterWindow = 0.75f;
            oState = O_OPEN;
            oTmr = 0.70f;
            score += 50;
            ctx.cue(CueType::SCORE, 80, 62);
          } else if (pAct == P_GUARD) {
            pHp -= 4;
            stamina = std::max(0.0f, stamina - 0.14f);
            ctx.juice.addShake(2, 60);
          } else {
            pHp -= (16 + bossIdx * 4);
            pAct = P_HURT; pTmr = 0.30f;
            ctx.cue(CueType::HIT, 80, 82);
          }
        }
        break;
      case O_PUNCH:
        if (oTmr <= 0.0f) {
          oState = O_OPEN;
          oTmr = 0.65f;
        }
        break;
      case O_KO:
        break;
    }

    if (pHp <= 0) {
      pHp = 0;
      ctx.finishScore(score, 10);
      return AppResult::GAME_OVER;
    }
    return AppResult::RUNNING;
  }

  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    // Arena backdrop
    g.cfbRect(0, 0, hw::CFB_W, 52, C_CROWD);
    g.cfbRect(0, 52, hw::CFB_W, hw::CFB_H - 52, C_RING_MAT);
    // Ring ropes
    g.cfbRect(0, 38, hw::CFB_W, 2, C_RING_ROPE);
    g.cfbRect(0, 50, hw::CFB_W, 2, C_WHITE);
    g.cfbRect(0, 62, hw::CFB_W, 2, C_RING_ROPE);

    // Opponent sprite & animated tells
    const uint8_t* oSpr = BOX_OPP_IDLE;
    int ox = 58, oy = 18;
    bool flipO = false;
    if (oState == O_TELL_L || oState == O_TELL_R) {
      oSpr = BOX_OPP_TELL;
      ox += (oPunchSide * 6);
      flipO = (oPunchSide > 0);
      // Crisp directional flash tell
      g.cfbDisc(ox + (oPunchSide < 0 ? 6 : 38), oy + 16, 4, C_GOLD);
    } else if (oState == O_PUNCH) {
      oSpr = BOX_OPP_PUNCH;
      oy += 5;
      flipO = (oPunchSide > 0);
    } else if (oState == O_HIT || oState == O_STUN || oState == O_KO) {
      oSpr = BOX_OPP_HIT;
      oy += (oState == O_KO) ? 18 : 2;
      if (oState == O_STUN) g.cfbDisc(74 + (int)(6 * sinf(millis() * 0.02f)), oy - 2, 2, C_GOLD);
    }
    g.cfbSprite(ox, oy, oSpr, BOX_OPP_IDLE_W, BOX_OPP_IDLE_H, BOX_PAL_TRANSPARENT, 1, flipO);

    // Guard shield indicator when opponent is actively blocking
    if (oState == O_GUARD) {
      g.cfbFrame(ox + 10, oy + 14, 24, 14, C_CYAN);
    } else if (counterWindow > 0.0f) {
      g.cfbFrame(ox + 8, oy + 8, 28, 22, C_GOLD);
    }

    // Player boxer foreground
    const uint8_t* pSpr = BOX_PLY_IDLE;
    int px = 62, py = 64;
    bool flipP = false;
    if (pAct == P_JAB_L || pAct == P_JAB_R) { pSpr = BOX_PLY_JAB; flipP = (pAct == P_JAB_R); py -= 4; }
    else if (pAct == P_HEAVY || pAct == P_UPPER) { pSpr = BOX_PLY_UPPER; py -= 7; }
    else if (pAct == P_DODGE_L) { pSpr = BOX_PLY_DODGE; px -= 16; }
    else if (pAct == P_DODGE_R) { pSpr = BOX_PLY_DODGE; px += 16; flipP = true; }
    else if (pAct == P_GUARD)   { py += 4; g.cfbRect(px + 6, py + 2, 24, 4, C_CYAN); }
    else if (pAct == P_TIRED)   { py += 6; }
    g.cfbSprite(px, py, pSpr, BOX_PLY_IDLE_W, BOX_PLY_IDLE_H, BOX_PAL_TRANSPARENT, 1, flipP);

    // HUD: Player HP (left), Boss HP (right) placed cleanly below AA HUD text (y=12..18)
    g.cfbFrame(5, 12, 54, 6, C_WHITE);
    g.cfbRect(6, 13, (pHp * 52) / 100, 4, (pHp > 30) ? C_HP_GREEN : C_HP_RED);

    g.cfbFrame(101, 12, 54, 6, C_WHITE);
    int ohW = (oHp * 52) / BOSSES[bossIdx].maxHp;
    g.cfbRect(102, 13, ohW, 4, C_HP_RED);

    // Stamina bar bottom-left
    g.cfbFrame(6, 98, 48, 5, C_WHITE);
    g.cfbRect(7, 99, (int)(stamina * 46.0f), 3, (pAct == P_TIRED) ? C_HP_RED : C_CYAN);

    // Star Uppercut pips bottom-right
    for (int s = 0; s < stars; s++) {
      g.cfbRect(130 + s * 8, 97, 5, 5, C_GOLD);
    }

    char hudL[24], hudR[24];
    snprintf(hudL, sizeof(hudL), "%s  STARS:%d", BOSSES[bossIdx].name, stars);
    snprintf(hudR, sizeof(hudR), "%ld", (long)score);
    g.flushCfb(pal, 48, hudL, hudR, &ctx.juice,
               ctx.in.downA() && ctx.in.downB(), 0,
               (oState == O_KO) ? "K.O.!" : (counterWindow > 0.0f ? "COUNTER!" : nullptr),
               rgb565(64, 48, 12));
  }
};

IApp* createPunchOutGame() { return new PocketPunchOutGame(); }
