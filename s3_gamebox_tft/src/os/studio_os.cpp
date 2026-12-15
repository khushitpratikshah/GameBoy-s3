#include "studio_os.h"
#include "../games/registry.h"
#include "../apps/registry.h"
#include "../net/wifi_portal.h"
#include "../gfx/colors.h"
#include <Arduino.h>
#include <algorithm>
#include <stdio.h>
#include <string.h>

static const char* const GCAT_LABELS[7] = {
  "ALL", "SHOOT", "CLASS", "PUZZL", "3D", "ACTN", "FAV"
};

static const UiArtAsset* catMiniArt(GameCat c) {
  switch (c) {
    case GameCat::SHOOT:   return &UI_MINI_SHOOT;
    case GameCat::CLASSIC: return &UI_MINI_CLASSIC;
    case GameCat::PUZZLE:  return &UI_MINI_PUZZLE;
    case GameCat::RETRO3D: return &UI_MINI_3D;
    default:               return &UI_MINI_ACTION;
  }
}

static int popcount32u(uint32_t v) {
  int c = 0;
  while (v) { c += (int)(v & 1U); v >>= 1; }
  return c;
}

void StudioOS::begin(Storage& store) {
  screen = Screen::HOME;
  homeIdx = 0;
  homeAnimPos = 0.0f;
  homeOnRecent = false;
  rebuildFilteredGames(store);
}

void StudioOS::openCalibration() {
  calStep = 0;
  calOptCur = 0;
  calBoundsSeen = false;
  screen = Screen::CALIB;
}

void StudioOS::rebuildFilteredGames(const Storage& store) {
  filtCount = 0;
  uint8_t total = games::count();
  for (uint8_t i = 0; i < total; i++) {
    const GameMeta& m = games::at(i).meta;
    if (gCat == GameCat::ALL) {
      filtered[filtCount++] = i;
    } else if (gCat == GameCat::FAV) {
      if (store.isFav(i)) filtered[filtCount++] = i;
    } else if (m.cat == gCat) {
      filtered[filtCount++] = i;
    }
  }
  if (filtCount == 0) {
    gCur = 0;
    gScroll = 0;
  } else {
    if (gCur >= filtCount) gCur = filtCount - 1;
    if (gScroll > gCur) gScroll = gCur;
  }
}

ShellAction StudioOS::update(Input& in, Storage& store, Display& gfx, Juice& juice, Haptic* haptic, float dt) {
  ShellAction act;
  uint32_t now = millis();
  auto cueMenu = [&](CueType c) {
    juice.trigger(c);
    if (haptic) haptic->cue(c);
  };
  (void)cueMenu;

  if (screen == Screen::HOME) {
    float diff = (float)homeIdx - homeAnimPos;
    homeAnimPos += diff * std::min(1.0f, dt * 16.0f);

    if (in.dirPressedY() > 0) {
      homeOnRecent = true;
      cueMenu(CueType::MOVE);
    } else if (in.dirPressedY() < 0) {
      homeOnRecent = false;
      cueMenu(CueType::MOVE);
    }

    if (!homeOnRecent) {
      if (in.dirPressedX() > 0 || in.repX(1)) {
        homeIdx = (int8_t)((homeIdx + 1) % 4);
        cueMenu(CueType::MOVE);
      } else if (in.dirPressedX() < 0 || in.repX(-1)) {
        homeIdx = (int8_t)((homeIdx + 3) % 4);
        cueMenu(CueType::MOVE);
      }
      if (in.pressedA()) {
        cueMenu(CueType::SELECT);
        if (homeIdx == 0) { rebuildFilteredGames(store); screen = Screen::GAMES; }
        else if (homeIdx == 1) { screen = Screen::APPS; }
        else if (homeIdx == 2) { tCur = 0; screen = Screen::STATS; }
        else { setCur = 0; wipeConfirm = false; screen = Screen::SETTINGS; }
      }
    } else {
      if (in.pressedB()) {
        homeOnRecent = false;
        cueMenu(CueType::BACK);
      } else if (in.dirPressedX() > 0 || in.repX(1)) {
        recentCur = (int8_t)((recentCur + 1) % 4);
        cueMenu(CueType::MOVE);
      } else if (in.dirPressedX() < 0 || in.repX(-1)) {
        recentCur = (int8_t)((recentCur + 3) % 4);
        cueMenu(CueType::MOVE);
      }
      if (in.pressedA()) {
        uint8_t gid = store.stats.recentIds[recentCur];
        if (gid < games::count()) {
          homeOnRecent = false;
          cueMenu(CueType::SELECT);
          act.type = ShellAction::LAUNCH_GAME;
          act.index = gid;
          return act;
        }
      }
    }
    if (in.pressedSW()) {
      act.type = ShellAction::LAUNCH_APP;
      act.index = apps::APP_PORTAL;
      return act;
    }
    return act;
  }

  if (screen == Screen::GAMES) {
    if (in.pressedB()) {
      swHoldStart = 0;
      screen = Screen::HOME;
      cueMenu(CueType::BACK);
      return act;
    }

    // Debounced SW short-tap cycles filter tabs cleanly; long-hold (~420ms) toggles Favorite!
    if (in.downSW()) {
      if (swHoldStart == 0) {
        swHoldStart = now;
        swHoldConsumed = false;
      } else if (!swHoldConsumed && (now - swHoldStart) >= 420) {
        swHoldConsumed = true;
        if (filtCount > 0) {
          store.toggleFav(filtered[gCur]);
          gfx.showToast(store.isFav(filtered[gCur]) ? "FAVORITE ADDED" : "FAVORITE REMOVED", 1400);
          cueMenu(CueType::SCORE);
          if (gCat == GameCat::FAV) rebuildFilteredGames(store);
        }
      }
    } else if (swHoldStart != 0) {
      if (!swHoldConsumed) {
        gCat = (GameCat)(((int)gCat + 1) % 7);
        gCur = 0; gScroll = 0;
        rebuildFilteredGames(store);
        cueMenu(CueType::MOVE);
      }
      swHoldStart = 0;
      swHoldConsumed = false;
    }

    if (in.dirPressedY() > 0 || in.repY(1)) {
      if (filtCount > 0) {
        gCur = (int16_t)((gCur + 1) % filtCount);
        cueMenu(CueType::MOVE);
      }
    } else if (in.dirPressedY() < 0 || in.repY(-1)) {
      if (filtCount > 0) {
        gCur = (int16_t)((gCur + filtCount - 1) % filtCount);
        cueMenu(CueType::MOVE);
      }
    } else if (in.dirPressedX() > 0 || in.repX(1)) {
      if (filtCount > 0) {
        gCur = (int16_t)std::min((int)filtCount - 1, (int)gCur + 5);
        cueMenu(CueType::MOVE);
      }
    } else if (in.dirPressedX() < 0 || in.repX(-1)) {
      if (filtCount > 0) {
        gCur = (int16_t)std::max(0, (int)gCur - 5);
        cueMenu(CueType::MOVE);
      }
    }

    if (gCur < gScroll) gScroll = gCur;
    if (gCur >= gScroll + 5) gScroll = gCur - 4;

    if (in.pressedA() && filtCount > 0) {
      act.type = ShellAction::LAUNCH_GAME;
      act.index = filtered[gCur];
      return act;
    }
    return act;
  }

  if (screen == Screen::APPS) {
    uint8_t total = apps::count();
    if (in.pressedB()) {
      screen = Screen::HOME;
      cueMenu(CueType::BACK);
      return act;
    }
    if (in.dirPressedY() > 0 || in.repY(1)) {
      aCur = (int16_t)((aCur + 1) % total);
      cueMenu(CueType::MOVE);
    } else if (in.dirPressedY() < 0 || in.repY(-1)) {
      aCur = (int16_t)((aCur + total - 1) % total);
      cueMenu(CueType::MOVE);
    } else if (in.dirPressedX() > 0 || in.repX(1)) {
      aCur = (int16_t)std::min((int)total - 1, (int)aCur + 5);
      cueMenu(CueType::MOVE);
    } else if (in.dirPressedX() < 0 || in.repX(-1)) {
      aCur = (int16_t)std::max(0, (int)aCur - 5);
      cueMenu(CueType::MOVE);
    }
    if (aCur < aScroll) aScroll = aCur;
    if (aCur >= aScroll + 5) aScroll = aCur - 4;

    if (in.pressedA()) {
      act.type = ShellAction::LAUNCH_APP;
      act.index = (uint8_t)aCur;
      return act;
    }
    return act;
  }

  if (screen == Screen::STATS) {
    if (in.pressedB()) { screen = Screen::HOME; cueMenu(CueType::BACK); return act; }
    if (in.dirPressedY() > 0 || in.repY(1)) { tCur = (int16_t)((tCur + 1) % NUM_TROPHIES); cueMenu(CueType::MOVE); }
    if (in.dirPressedY() < 0 || in.repY(-1)) { tCur = (int16_t)((tCur + NUM_TROPHIES - 1) % NUM_TROPHIES); cueMenu(CueType::MOVE); }
    return act;
  }

  if (screen == Screen::SHOP) {
    if (in.pressedB()) { screen = Screen::SETTINGS; cueMenu(CueType::BACK); return act; }
    if (in.dirPressedY() > 0 || in.repY(1)) { shopCur = (int8_t)((shopCur + 1) % 6); cueMenu(CueType::MOVE); }
    if (in.dirPressedY() < 0 || in.repY(-1)) { shopCur = (int8_t)((shopCur + 5) % 6); cueMenu(CueType::MOVE); }
    if (in.pressedA()) {
      static const uint16_t PRICES[6] = { 0, 40, 60, 80, 50, 35 };
      if (shopCur < 4) {
        if (store.stats.shopOwnedMask & (1UL << shopCur) || shopCur == 0) {
          store.cfg.themeId = (uint8_t)shopCur;
          store.saveSettings();
          gfx.setTheme(themeById(store.cfg.themeId), "GAME BOX S3", "v11.5");
          cueMenu(CueType::SELECT);
        } else if (store.stats.coins >= PRICES[shopCur]) {
          store.stats.coins -= PRICES[shopCur];
          store.stats.shopOwnedMask |= (1UL << shopCur);
          store.cfg.themeId = (uint8_t)shopCur;
          store.saveStats();
          store.saveSettings();
          gfx.setTheme(themeById(store.cfg.themeId), "GAME BOX S3", "v11.5");
          cueMenu(CueType::POWERUP);
        } else {
          cueMenu(CueType::HIT);
        }
      } else if (shopCur == 4) { // Feed + Boost Pet
        if (store.stats.coins >= PRICES[4]) {
          store.stats.coins -= PRICES[4];
          store.stats.petHunger = 100;
          store.stats.petHappy = 100;
          store.saveStats();
          gfx.showToast("PET BOOSTED TO 100%", 1500);
          cueMenu(CueType::POWERUP);
        }
      } else if (shopCur == 5) { // Scanline Frame Unlock (free cosmetic toggle)
        store.cfg.scanlines = !store.cfg.scanlines;
        gfx.scanlines = store.cfg.scanlines;
        store.saveSettings();
        cueMenu(CueType::SELECT);
      }
    }
    return act;
  }

  if (screen == Screen::SETTINGS) {
    static constexpr int SET_COUNT = 15;
    if (in.pressedB()) {
      wipeConfirm = false;
      screen = Screen::HOME;
      cueMenu(CueType::BACK);
      return act;
    }
    if (in.dirPressedY() > 0 || in.repY(1)) { setCur = (int8_t)((setCur + 1) % SET_COUNT); wipeConfirm = false; }
    if (in.dirPressedY() < 0 || in.repY(-1)) { setCur = (int8_t)((setCur + SET_COUNT - 1) % SET_COUNT); wipeConfirm = false; }

    int8_t lr = in.dirPressedX();
    if (lr == 0 && in.repX(1)) lr = 1;
    if (lr == 0 && in.repX(-1)) lr = -1;
    bool pressA = in.pressedA();

    switch (setCur) {
      case 0: // Calibration Wizard
        if (pressA) {
          calWork = store.cfg.joy;
          openCalibration();
          cueMenu(CueType::SELECT);
        }
        break;
      case 1: // Brightness
        if (lr != 0 || pressA) {
          int b = (int)store.cfg.brightness + ((lr < 0) ? -32 : 32);
          if (b > 255) b = (pressA ? 64 : 255);
          if (b < 48) b = 48;
          store.cfg.brightness = (uint8_t)b;
          gfx.setContrast(store.cfg.brightness);
          store.saveSettings();
          cueMenu(CueType::SELECT);
        }
        break;
      case 2: // SPI Clock (40 or 80 MHz)
        if (lr != 0 || pressA) {
          store.cfg.spiMHz = (store.cfg.spiMHz >= 80) ? 40 : 80;
          gfx.setSpiMHz(store.cfg.spiMHz);
          store.saveSettings();
          gfx.showToast(store.cfg.spiMHz >= 80 ? "SPI OVERDRIVE: 80 MHz" : "SPI SAFE MODE: 40 MHz", 1600);
          cueMenu(CueType::SELECT);
        }
        break;
      case 3: // Haptic Vibration Motor Strength
        if (lr != 0 || pressA) {
          store.cfg.hapticLevel = (uint8_t)((store.cfg.hapticLevel + (lr < 0 ? 3 : 1)) & 3);
          if (haptic) haptic->setLevel(store.cfg.hapticLevel);
          store.saveSettings();
          cueMenu(CueType::POWERUP);
        }
        break;
      case 4: // Battery ADC Monitor Mode
        if (lr != 0 || pressA) {
          store.cfg.batMode = (uint8_t)((store.cfg.batMode + (lr < 0 ? 2 : 1)) % 3);
          store.saveSettings();
          cueMenu(CueType::SELECT);
        }
        break;
      case 5: // Battery Voltage Divider Trim (80..120%)
        if (lr != 0 || pressA) {
          int c = (int)store.cfg.batCalPct + ((lr < 0) ? -2 : 2);
          if (c > 120) c = 80;
          if (c < 80) c = 120;
          store.cfg.batCalPct = (uint8_t)c;
          store.saveSettings();
          cueMenu(CueType::MOVE);
        }
        break;
      case 6: // IPS Inversion
        if (lr != 0 || pressA) {
          store.cfg.ipsInvert = !store.cfg.ipsInvert;
          gfx.setIpsInvert(store.cfg.ipsInvert);
          store.saveSettings();
          cueMenu(CueType::SELECT);
        }
        break;
      case 7: // Theme
        if (lr != 0 || pressA) {
          store.cfg.themeId = (uint8_t)((store.cfg.themeId + (lr < 0 ? 3 : 1)) & 3);
          gfx.setTheme(themeById(store.cfg.themeId), "GAME BOX S3", "v11.5");
          store.saveSettings();
          cueMenu(CueType::SELECT);
        }
        break;
      case 8: // CRT Scanlines
        if (lr != 0 || pressA) {
          store.cfg.scanlines = !store.cfg.scanlines;
          gfx.scanlines = store.cfg.scanlines;
          store.saveSettings();
          cueMenu(CueType::SELECT);
        }
        break;
      case 9: // Default Backdrop
        if (lr != 0 || pressA) {
          int8_t v = (int8_t)(store.cfg.bgOverride + (lr < 0 ? -1 : 1));
          if (v >= BG_COUNT) v = -1;
          if (v < -1) v = BG_COUNT - 1;
          store.cfg.bgOverride = v;
          store.saveSettings();
          cueMenu(CueType::SELECT);
        }
        break;
      case 10: { // Auto-Sleep
        static const uint8_t MINS[6] = { 0, 1, 2, 3, 5, 10 };
        if (lr != 0 || pressA) {
          int idx = 3;
          for (int i = 0; i < 6; i++) if (MINS[i] == store.cfg.sleepMins) idx = i;
          idx = (idx + (lr < 0 ? 5 : 1)) % 6;
          store.cfg.sleepMins = MINS[idx];
          store.saveSettings();
          cueMenu(CueType::SELECT);
        }
        break;
      }
      case 11: // Auto-Connect Home Wi-Fi at Boot
        if (lr != 0 || pressA) {
          store.cfg.autoWifi = !store.cfg.autoWifi;
          store.saveSettings();
          cueMenu(CueType::SELECT);
        }
        break;
      case 12: // Wi-Fi AP / 2P Toggle
        if (pressA || lr != 0) {
          if (portal::isApActive()) {
            portal::stopPortal();
            cueMenu(CueType::BACK);
          } else {
            act.type = ShellAction::LAUNCH_APP;
            act.index = apps::APP_PORTAL;
            return act;
          }
        }
        break;
      case 13: // Coin Shop
        if (pressA) { shopCur = 0; screen = Screen::SHOP; cueMenu(CueType::SELECT); }
        break;
      case 14: // Reset Factory Defaults
        if (pressA) {
          if (!wipeConfirm) {
            wipeConfirm = true;
            cueMenu(CueType::HIT);
          } else {
            store.wipeAll();
            gfx.ipsInvert = store.cfg.ipsInvert;
            gfx.setIpsInvert(store.cfg.ipsInvert);
            gfx.setSpiMHz(store.cfg.spiMHz);
            gfx.setContrast(store.cfg.brightness);
            if (haptic) haptic->setLevel(store.cfg.hapticLevel);
            gfx.setTheme(themeById(store.cfg.themeId), "GAME BOX S3", "v11.5");
            wipeConfirm = false;
            gfx.showToast("FACTORY RESET OK", 1800);
            cueMenu(CueType::EXPLODE);
          }
        }
        break;
    }
    return act;
  }

  if (screen == Screen::CALIB) {
    if (in.pressedB()) {
      if (calStep > 0) {
        calStep--;
        cueMenu(CueType::BACK);
      } else {
        gfx.setIpsInvert(store.cfg.ipsInvert);
        screen = Screen::SETTINGS;
        cueMenu(CueType::BACK);
      }
      return act;
    }

    if (calStep == 0) { // Capture neutral resting center
      if (in.pressedA()) {
        calWork = store.cfg.joy;
        calWork.centerX = in.rawAdcX();
        calWork.centerY = in.rawAdcY();
        calWork.minX = calWork.centerX;
        calWork.maxX = calWork.centerX;
        calWork.minY = calWork.centerY;
        calWork.maxY = calWork.centerY;
        calBoundsSeen = false;
        calStep = 1;
        cueMenu(CueType::SELECT);
      }
    } else if (calStep == 1) { // Swirl extremes to measure true pots span
      uint16_t rx = in.rawAdcX();
      uint16_t ry = in.rawAdcY();
      if (!in.stickSuspect()) {
        if (rx < calWork.minX) calWork.minX = rx;
        if (rx > calWork.maxX) calWork.maxX = rx;
        if (ry < calWork.minY) calWork.minY = ry;
        if (ry > calWork.maxY) calWork.maxY = ry;
        if ((calWork.maxX - calWork.minX) > 1200 && (calWork.maxY - calWork.minY) > 1200) {
          calBoundsSeen = true;
        }
      }
      if (in.pressedA()) {
        if (calWork.maxX < calWork.centerX + 400) calWork.maxX = std::min<uint16_t>(4095, calWork.centerX + 1600);
        if (calWork.minX + 400 > calWork.centerX) calWork.minX = (calWork.centerX > 1600) ? (uint16_t)(calWork.centerX - 1600) : 0;
        if (calWork.maxY < calWork.centerY + 400) calWork.maxY = std::min<uint16_t>(4095, calWork.centerY + 1600);
        if (calWork.minY + 400 > calWork.centerY) calWork.minY = (calWork.centerY > 1600) ? (uint16_t)(calWork.centerY - 1600) : 0;
        calOptCur = 0;
        calStep = 2;
        cueMenu(CueType::SELECT);
      }
    } else { // Step 2: Live orientation, deadzone & IPS panel test
      if (in.dirPressedY() > 0) { calOptCur = (uint8_t)((calOptCur + 1) % 6); cueMenu(CueType::MOVE); }
      if (in.dirPressedY() < 0) { calOptCur = (uint8_t)((calOptCur + 5) % 6); cueMenu(CueType::MOVE); }

      if (in.pressedA() || in.dirPressedX() != 0) {
        if (calOptCur == 0) calWork.swapXY = !calWork.swapXY;
        else if (calOptCur == 1) calWork.invertX = !calWork.invertX;
        else if (calOptCur == 2) calWork.invertY = !calWork.invertY;
        else if (calOptCur == 3) {
          int dz = (int)calWork.deadzone + ((in.dirPressedX() < 0) ? -60 : 60);
          if (dz > 900) dz = 160;
          if (dz < 160) dz = 900;
          calWork.deadzone = (uint16_t)dz;
        } else if (calOptCur == 4) {
          store.cfg.ipsInvert = !store.cfg.ipsInvert;
          gfx.setIpsInvert(store.cfg.ipsInvert);
        } else if (calOptCur == 5 && in.pressedA()) {
          store.cfg.joy = calWork;
          store.saveSettings();
          gfx.showToast("CALIBRATION SAVED", 1800);
          cueMenu(CueType::WIN);
          screen = Screen::SETTINGS;
          return act;
        }
        cueMenu(CueType::MOVE);
      }
    }
  }

  return act;
}

static void drawGlassCard(Display& gfx, int x, int y, int w, int h, int r, bool focused, uint16_t accent = col::CYAN) {
  gfx.hdRoundRect(x + 1, y + 2, w - 2, h, r, col::SHADOW);
  gfx.hdRoundRect(x, y, w, h, r, focused ? col::CARD : col::SURFACE);
  gfx.hdHLine(x + r, y + 1, std::max(4, w - r * 2), focused ? col::RIM_CYAN : col::RIM_DIM);
  gfx.hdFrame(x, y, w, h, r, focused ? accent : col::BORDER);
}

static void drawScrollbar(Display& gfx, int y, int h, int startIdx, int visCount, int totalCount, uint16_t accent = col::CYAN) {
  if (totalCount <= visCount || visCount <= 0) return;
  gfx.hdRoundRect(313, y, 3, h, 1, col::SURFACE);
  int thumbH = std::max(14, (h * visCount) / totalCount);
  int maxStart = std::max(1, totalCount - visCount);
  int clamped = std::min(std::max(0, startIdx), maxStart);
  int thumbY = y + ((h - thumbH) * clamped) / maxStart;
  gfx.hdRoundRect(313, thumbY, 3, thumbH, 1, accent);
}

void StudioOS::render(const Input& in, Storage& store, Display& gfx, const Juice& juice) {
  gfx.hdClear(col::BG_DARK, col::BG_VOID);

  if (screen == Screen::HOME) {
    static const char* const NAMES[4] = { "ARCADE", "APPS LAB", "TROPHIES", "SETTINGS" };
    static const char* const SUBS[4]  = { "53 Games - Classics & HD", "16 Offline & Wi-Fi Tools", "Records, Rank & Badges", "Calib, IPS, Sleep & Shop" };
    static const UiArtAsset* const ICONS[4] = { &UI_CAT_GAMES, &UI_CAT_APPS, &UI_CAT_STATS, &UI_CAT_SETTINGS };

    // Animated 3D Milled-Glass Carousel Cards
    for (int i = 0; i < 4; i++) {
      float dx = (float)i - homeAnimPos;
      int cx = 160 + (int)(dx * 118.0f);
      if (cx < -64 || cx > 384) continue;
      bool center = (!homeOnRecent && i == homeIdx);
      int cw = center ? 108 : 84;
      int ch = center ? 106 : 86;
      int cy = center ? 34 : 44;
      int rx = cx - cw / 2;

      drawGlassCard(gfx, rx, cy, cw, ch, 12, center);
      if (center) gfx.hdDisc(cx, cy + 42, 29, col::HALO_CYAN);
      int iconSc = center ? 2 : 1;
      int iconSize = 32 * iconSc;
      gfx.hdUiArt(cx - iconSize / 2, cy + (center ? 10 : 16), *ICONS[i], (uint8_t)iconSc);
      gfx.hdText(cx, cy + ch - 11, center ? 1 : 0, center ? col::WHITE : col::MUTED, NAMES[i], true, center);
    }

    // Page indicator pills + crisp subtitle
    for (int i = 0; i < 4; i++) {
      bool act = (!homeOnRecent && i == homeIdx);
      int dx = 138 + i * 13;
      gfx.hdRoundRect(dx, 146, act ? 10 : 5, 4, 2, act ? col::CYAN : col::BORDER);
    }
    if (!homeOnRecent) {
      gfx.hdText(160, 165, 0, col::MUTED, SUBS[homeIdx], true);
    } else {
      gfx.hdText(160, 165, 0, col::CYAN, "QUICK RESUME", true);
    }

    // Bottom Quick Resume strip with specular highlights
    gfx.hdHLine(16, 174, 288, col::BORDER);
    for (int r = 0; r < 4; r++) {
      uint8_t gid = store.stats.recentIds[r];
      const char* lbl = (gid < games::count()) ? games::at(gid).meta.name : "---";
      bool sel = (homeOnRecent && recentCur == r);
      int bx = 12 + r * 75;
      drawGlassCard(gfx, bx, 182, 71, 30, 6, sel);
      if (sel) gfx.hdRoundRect(bx + 3, 187, 3, 20, 1, col::CYAN);
      char shortNm[13];
      strncpy(shortNm, lbl, 12);
      shortNm[12] = 0;
      for (int k = (int)strlen(shortNm) - 1; k >= 0 && shortNm[k] == ' '; k--) shortNm[k] = 0;
      gfx.hdText(bx + 35, 201, 0, sel ? col::CYAN : col::WHITE, shortNm, true, true);
    }

    gfx.hdText(160, 231, 0, col::MUTED, "A:Open  Down:Quick Resume  SW:Portal", true);
    gfx.hdFlush(true, &juice);
    return;
  }

  if (screen == Screen::GAMES) {
    // Filter tab pills
    int tx = 6;
    for (int c = 0; c < 7; c++) {
      bool act = ((int)gCat == c);
      int pw = 42;
      gfx.hdRoundRect(tx, 30, pw, 16, 4, act ? col::CYAN : col::SURFACE);
      gfx.hdText(tx + pw / 2, 42, 0, act ? col::BG_VOID : col::MUTED, GCAT_LABELS[c], true, false);
      tx += 44;
    }

    if (filtCount == 0) {
      gfx.hdRoundRect(24, 70, 272, 92, 8, col::SURFACE);
      gfx.hdText(160, 114, 1, col::MUTED, "No Favorites Yet", true);
      gfx.hdText(160, 134, 0, col::CYAN, "Hold SW on any game to star it!", true);
    } else {
      for (int row = 0; row < 5; row++) {
        int idx = gScroll + row;
        if (idx >= filtCount) break;
        uint8_t gid = filtered[idx];
        const GameMeta& m = games::at(gid).meta;
        bool sel = (idx == gCur);
        int y = 52 + row * 31;

        drawGlassCard(gfx, 8, y, 300, 28, 6, sel);
        if (sel) gfx.hdRoundRect(11, y + 5, 4, 18, 2, col::CYAN);
        gfx.hdUiArt(18, y + 6, *catMiniArt(m.cat), 1);

        gfx.hdText(40, y + 17, 1, sel ? col::WHITE : col::MUTED, m.name, false, sel);

        int32_t hi = store.getHigh(gid);
        char rhs[24];
        if (hi > 0) snprintf(rhs, sizeof(rhs), "%s %ld", store.isFav(gid) ? "*" : "", (long)hi);
        else snprintf(rhs, sizeof(rhs), "%s%s", store.isFav(gid) ? "* " : "", m.isHD ? "HD" : (m.is2P ? "2P" : ""));
        gfx.hdText(300 - Display::measureAA(FONT_MICRO, rhs), y + 17, 0, col::GOLD, rhs, false, sel);
      }
      drawScrollbar(gfx, 52, 152, gScroll, 5, filtCount);
    }

    const char* hintStr = (filtCount > 0) ? games::at(filtered[gCur]).meta.hint : "SW:Tabs  B:Home";
    gfx.hdRect(0, 210, 320, 30, col::SURFACE);
    gfx.hdHLine(0, 210, 320, col::BORDER);
    gfx.hdText(160, 223, 0, col::CYAN, hintStr, true);
    gfx.hdText(160, 236, 0, col::MUTED, "A:Play  SW:Tab  Hold SW:Fav  B:Back", true);
    gfx.hdFlush(true, &juice);
    return;
  }

  if (screen == Screen::APPS) {
    gfx.hdText(14, 44, 2, col::CYAN, "STUDIO TOOLS & LABS", false);
    gfx.hdHLine(12, 50, 296, col::BORDER);
    uint8_t total = apps::count();
    for (int row = 0; row < 5; row++) {
      int idx = aScroll + row;
      if (idx >= total) break;
      const AppMeta& m = apps::at((uint8_t)idx).meta;
      bool sel = (idx == aCur);
      int y = 56 + row * 31;
      drawGlassCard(gfx, 8, y, 300, 28, 6, sel);
      if (sel) gfx.hdRoundRect(11, y + 5, 4, 18, 2, col::CYAN);
      gfx.hdUiArt(18, y + 6, UI_MINI_APP, 1);
      gfx.hdText(40, y + 17, 1, sel ? col::WHITE : col::MUTED, m.name, false, sel);
      gfx.hdText(300 - Display::measureAA(FONT_MICRO, m.sub), y + 17, 0, col::CYAN, m.sub, false, sel);
    }
    drawScrollbar(gfx, 56, 152, aScroll, 5, total);
    gfx.hdRect(0, 214, 320, 26, col::SURFACE);
    gfx.hdText(160, 231, 0, col::MUTED, "A:Launch App  B:Home  16 Silent Tools", true);
    gfx.hdFlush(true, &juice);
    return;
  }

  if (screen == Screen::STATS) {
    int unlocked = popcount32u(store.stats.trophiesMask);
    char hdr[48];
    snprintf(hdr, sizeof(hdr), "PLAYS %lu   MINUTES %lu   %d/16",
             (unsigned long)store.stats.totalPlayed,
             (unsigned long)store.stats.totalMins, unlocked);
    drawGlassCard(gfx, 10, 30, 300, 24, 6, false);
    gfx.hdText(160, 46, 0, col::GOLD, hdr, true);

    int start = (tCur / 4) * 4;
    for (int row = 0; row < 4; row++) {
      int i = start + row;
      if (i >= NUM_TROPHIES) break;
      bool got = store.hasTrophy((uint8_t)i);
      bool sel = (i == tCur);
      int y = 60 + row * 40;
      uint16_t acc = got ? col::GOLD : col::CYAN;
      drawGlassCard(gfx, 10, y, 298, 36, 6, sel, acc);
      if (sel) gfx.hdRoundRect(13, y + 6, 4, 24, 2, acc);
      if (got) gfx.hdUiArt(20, y + 6, UI_TROPHY_WIN, 1);
      else {
        gfx.hdDisc(32, y + 18, 9, col::BG_VOID);
        gfx.hdFrame(23, y + 9, 18, 18, 9, col::BORDER);
      }
      gfx.hdText(48, y + 15, 1, got ? col::GOLD : (sel ? col::WHITE : col::MUTED), TROPHIES[i].title, false);
      gfx.hdText(48, y + 30, 0, col::MUTED, TROPHIES[i].desc, false);
      char rw[10]; snprintf(rw, sizeof(rw), "+$%u", TROPHIES[i].rewardCoins);
      gfx.hdText(300 - Display::measureAA(FONT_MICRO, rw), y + 16, 0, got ? col::GREEN : col::CYAN, rw, false);
    }
    drawScrollbar(gfx, 60, 156, start, 4, NUM_TROPHIES, col::GOLD);
    char foot[32]; snprintf(foot, sizeof(foot), "Page %d/%d   B:Home", (tCur / 4) + 1, (NUM_TROPHIES + 3) / 4);
    gfx.hdText(160, 232, 0, col::MUTED, foot, true);
    gfx.hdFlush(true, &juice);
    return;
  }

  if (screen == Screen::SHOP) {
    gfx.hdText(16, 44, 2, col::GOLD, "STUDIO COIN SHOP", false);
    static const char* const ITEMS[6] = {
      "Theme: Studio Cyan (Free)",
      "Theme: Gold Luxe ($40)",
      "Theme: Emerald Matrix ($60)",
      "Theme: Crimson OLED ($80)",
      "Pet Super Treat -> 100% ($50)",
      "Toggle CRT Scanline Shader"
    };
    for (int i = 0; i < 6; i++) {
      int y = 56 + i * 26;
      bool sel = (i == shopCur);
      drawGlassCard(gfx, 12, y, 296, 22, 5, sel, col::GOLD);
      if (sel) gfx.hdRoundRect(15, y + 4, 3, 14, 1, col::GOLD);
      bool own = (i == 0) || (i < 4 && (store.stats.shopOwnedMask & (1UL << i)));
      gfx.hdText(24, y + 15, 1, sel ? col::WHITE : col::MUTED, ITEMS[i], false, sel);
      if (i < 4 && own) {
        gfx.hdText(298 - 28, y + 15, 0, col::GREEN,
                   (store.cfg.themeId == i) ? "ON" : "OWN", false, false);
      }
    }
    gfx.hdFlush(true, &juice);
    return;
  }

  if (screen == Screen::SETTINGS) {
    static const char* const TH[4]   = { "CYAN", "GOLD", "EMERALD", "CRIMSON" };
    static const char* const BGN[9]  = { "AUTO", "SPACE", "CITY", "SYNTH", "DUNGEON", "ALPINE", "OCEAN", "DESERT", "TABLE" };
    static const char* const HAPT[4] = { "OFF", "LOW", "MED", "HIGH" };
    static const char* const BATM[3] = { "OFF", "AUTO-DETECT", "FORCE ON" };
    char rows[15][46];
    snprintf(rows[0],  46, "Input & Display Calibration Wizard  >");
    snprintf(rows[1],  46, "Backlight PWM:  %d%%", (int)((store.cfg.brightness * 100) / 255));
    snprintf(rows[2],  46, "SPI Bus Speed:  %u MHz", (unsigned)store.cfg.spiMHz);
    snprintf(rows[3],  46, "Haptic Motor:   %s", HAPT[store.cfg.hapticLevel & 3]);
    snprintf(rows[4],  46, "Battery Sense:  %s", BATM[store.cfg.batMode % 3]);
    snprintf(rows[5],  46, "Battery Trim:   %u%%", (unsigned)store.cfg.batCalPct);
    snprintf(rows[6],  46, "Panel Mode:     %s", store.cfg.ipsInvert ? "IPS Inv (0x21)" : "Normal (0x20)");
    snprintf(rows[7],  46, "Studio Theme:   %s", TH[store.cfg.themeId & 3]);
    snprintf(rows[8],  46, "CRT Scanlines:  %s", store.cfg.scanlines ? "ON" : "OFF");
    snprintf(rows[9],  46, "Backdrop Mode:  %s", BGN[store.cfg.bgOverride + 1]);
    if (store.cfg.sleepMins == 0) snprintf(rows[10], 46, "Auto-Sleep:     OFF");
    else snprintf(rows[10], 46, "Auto-Sleep:     %u min", store.cfg.sleepMins);
    snprintf(rows[11], 46, "Auto Home Wi-Fi: %s", store.cfg.autoWifi ? "ON" : "OFF");
    snprintf(rows[12], 46, "Wi-Fi AP / 2P:  %s", portal::isApActive() ? "STOP AP (Free RAM)" : "Start Portal");
    snprintf(rows[13], 46, "Studio Coin Shop  ($%lu)  >", (unsigned long)store.stats.coins);
    snprintf(rows[14], 46, "%s", wipeConfirm ? "CONFIRM FACTORY RESET? (Press A)" : "Factory Reset NVS Saves");

    int start = (setCur / 6) * 6;
    for (int i = 0; i < 6; i++) {
      int idx = start + i;
      if (idx >= 15) break;
      int y = 34 + i * 31;
      bool sel = (idx == setCur);
      uint16_t acc = (sel && idx == 14 && wipeConfirm) ? col::RED : col::CYAN;
      drawGlassCard(gfx, 10, y, 298, 27, 6, sel, acc);
      if (sel) gfx.hdRoundRect(13, y + 5, 4, 17, 2, acc);
      gfx.hdText(24, y + 18, 1, sel ? col::WHITE : col::MUTED, rows[idx], false, sel);
    }
    drawScrollbar(gfx, 34, 182, start, 6, 15);
    char foot[40]; snprintf(foot, sizeof(foot), "Pg %d/3   A/L/R:Edit   B:Home", (setCur / 6) + 1);
    gfx.hdText(160, 232, 0, col::MUTED, foot, true);
    gfx.hdFlush(true, &juice);
    return;
  }

  if (screen == Screen::CALIB) {
    gfx.hdRoundRect(10, 30, 300, 198, 8, col::SURFACE);
    gfx.hdFrame(10, 30, 300, 198, 8, col::CYAN);
    char hdr[32];
    snprintf(hdr, sizeof(hdr), "CALIBRATION (%u/3)", (unsigned)(calStep + 1));
    gfx.hdText(160, 48, 2, col::CYAN, hdr, true);

    if (calStep == 0) {
      gfx.hdText(160, 72, 1, col::WHITE, "Release stick at neutral center", true);
      char adcBuf[48];
      snprintf(adcBuf, sizeof(adcBuf), "ADC X:%u (sp:%u)  Y:%u (sp:%u)",
               (unsigned)in.rawAdcX(), (unsigned)in.adcSpreadX(),
               (unsigned)in.rawAdcY(), (unsigned)in.adcSpreadY());
      gfx.hdRoundRect(24, 84, 272, 74, 6, col::CARD);
      gfx.hdText(160, 104, 1, col::CYAN, adcBuf, true);
      gfx.hdText(160, 124, 1, in.stickSuspect() ? col::RED : col::GREEN,
                 in.stickSuspect() ? "FLOATING PIN GUARD: ACTIVE" : "Stick Signal Stable", true);
      gfx.hdText(160, 144, 0, col::MUTED, "Unplugged noisy wires won't drift menus", true);
      gfx.hdText(160, 188, 1, col::CYAN, "Press [A] to Capture Center", true);
      gfx.hdText(160, 212, 0, col::MUTED, "Press [B] to Cancel", true);
    } else if (calStep == 1) {
      gfx.hdText(160, 72, 1, col::WHITE, "Swirl stick in FULL circles", true);
      char b1[44], b2[44];
      snprintf(b1, sizeof(b1), "X Span: %u .. %u", calWork.minX, calWork.maxX);
      snprintf(b2, sizeof(b2), "Y Span: %u .. %u", calWork.minY, calWork.maxY);
      gfx.hdRoundRect(24, 84, 272, 70, 6, col::CARD);
      gfx.hdText(160, 110, 1, col::CYAN, b1, true);
      gfx.hdText(160, 134, 1, col::GOLD, b2, true);
      gfx.hdText(160, 184, 1, calBoundsSeen ? col::GREEN : col::ORANGE,
                 calBoundsSeen ? "Full Span OK -> Press [A]" : "Keep swirling -> or [A] Confirm", true);
      gfx.hdText(160, 212, 0, col::MUTED, "Press [B] Previous", true);
    } else {
      // Orientation + Live Reticle + RGB Swatch Panel Test
      gfx.hdRect(226, 62, 22, 16, col::RED);
      gfx.hdRect(250, 62, 22, 16, col::GREEN);
      gfx.hdRect(274, 62, 22, 16, col::CYAN);
      gfx.hdText(261, 92, 0, col::WHITE, "RGB Check", true);
      // Live reticle preview reflecting current swapXY / invertX / invertY
      gfx.hdRoundRect(231, 102, 60, 60, 6, col::CARD);
      gfx.hdFrame(231, 102, 60, 60, 6, col::BORDER);
      gfx.hdHLine(235, 132, 52, col::BORDER);
      gfx.hdVLine(261, 106, 52, col::BORDER);
      int rx = 261 + (int)(in.axisX() * 24.0f);
      int ry = 132 + (int)(in.axisY() * 24.0f);
      gfx.hdDisc(rx, ry, 4, col::CYAN);

      char l0[32], l1[32], l2[32], l3[32], l4[32], l5[32];
      snprintf(l0, sizeof(l0), "Swap X/Y:    %s", calWork.swapXY ? "YES" : "NO");
      snprintf(l1, sizeof(l1), "Invert X:    %s", calWork.invertX ? "YES" : "NO");
      snprintf(l2, sizeof(l2), "Invert Y:    %s", calWork.invertY ? "YES" : "NO");
      snprintf(l3, sizeof(l3), "Deadzone:    %u", calWork.deadzone);
      snprintf(l4, sizeof(l4), "IPS Invert:  %s", store.cfg.ipsInvert ? "ON(0x21)" : "OFF(0x20)");
      snprintf(l5, sizeof(l5), "SAVE CALIBRATION TO NVS");
      const char* opt[6] = { l0, l1, l2, l3, l4, l5 };
      for (int i = 0; i < 6; i++) {
        int y = 60 + i * 24;
        bool sel = (i == calOptCur);
        gfx.hdRoundRect(20, y, 198, 21, 4, sel ? ((i == 5) ? col::GREEN : col::CYAN) : col::CARD);
        gfx.hdText(28, y + 15, 0, sel ? col::BG_VOID : col::WHITE, opt[i], false, !sel);
      }
    }
    gfx.hdFlush(true, &juice);
  }
}
