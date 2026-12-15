#include "engine.h"
#include "../hw/pins.h"
#include "../games/registry.h"
#include "../apps/registry.h"
#include "../net/wifi_portal.h"
#include "../net/net_client.h"
#include <Arduino.h>
#include <WiFi.h>
#include <stdio.h>
#ifndef HOST_TFT_EMU
#include "esp_sleep.h"
#include "driver/rtc_io.h"
#endif

void AppContext::cue(CueType c, int x, int y) {
  juice.trigger(c, x, y);
  haptic.cue(c);
}

void AppContext::finishScore(int32_t sc, uint16_t bonusCoins) {
  lastScore = sc;
  if (isGame && !scoreRecorded) {
    scoreRecorded = true;
    isNewRecord = store.recordScore(activeId, sc, bonusCoins, games::count());
    if (sc > 0) {
      const char* tr = nullptr;
      if (store.awardTrophy(0, &tr) && tr) gfx.showToast(tr);
      if (store.stats.totalPlayed >= 10 && store.awardTrophy(14, &tr) && tr) gfx.showToast(tr);
    }
    CueType ct = isNewRecord ? CueType::WIN : CueType::SCORE;
    juice.trigger(ct, 160, 100);
    haptic.cue(ct);
  }
}

void AppContext::awardTrophy(uint8_t bitIdx) {
  const char* title = nullptr;
  if (store.awardTrophy(bitIdx, &title) && title) {
    gfx.showToast(title);
    juice.trigger(CueType::WIN, 160, 40);
    haptic.cue(CueType::WIN);
  }
}

Engine::Engine() : ctx{gfx, in, store, juice, haptic, &bat} {}

bool Engine::begin() {
  store.loadAll();
  in.begin();
  bat.begin();
  haptic.begin();
  haptic.setLevel(store.cfg.hapticLevel);

  gfx.ipsInvert = store.cfg.ipsInvert;
  gfx.scanlines = store.cfg.scanlines;
  gfx.lastBrightness = store.cfg.brightness;
  gfx.spiMHz = store.cfg.spiMHz;
  gfx.setTheme(themeById(store.cfg.themeId), "GAME BOX S3", "v11.5");
  gfx.setHudStatus(store.stats.coins, false, false, false, false);

  if (!gfx.begin()) return false;

  randomSeed((unsigned long)(micros() ^ analogRead(hw::PIN_JOY_X)));
  juice.reset();
  os.begin(store);

  if (store.cfg.autoWifi && net::isWifiConfigured(store.cfg)) {
    net::beginConnect(store.cfg);
  }

  haptic.cue(CueType::SELECT);
  bootStartMs = millis();
  lastTickMs = bootStartMs;
  state = ShellState::BOOT;
#ifndef HOST_TFT_EMU
  Serial.println("\n[GAME BOX S3 v11.5] Serial Controls: WASD=Move | J/Space/1=A | K/B/2=B | P/3=SW | X/0=Exit | ?=Status");
#endif
  return true;
}

void Engine::applyBackdropForActive(BgId bg) {
  int8_t ov = store.cfg.bgOverride;
  if (ov >= 0 && ov < BG_COUNT) {
    gfx.setBackdrop(&GAME_BGS[ov]);
  } else if (bg >= 0 && bg < BG_COUNT) {
    gfx.setBackdrop(&GAME_BGS[bg]);
  } else {
    gfx.setBackdrop(nullptr);
  }
}

void Engine::closeActiveApp() {
  if (activeApp) {
    activeApp->cleanup(ctx);
    delete activeApp;
    activeApp = nullptr;
  }
  haptic.off();
  dualHoldStart = 0;
  if (!portal::isApActive() && !store.cfg.autoWifi && WiFi.getMode() != WIFI_OFF) {
#ifndef HOST_TFT_EMU
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
#endif
  }
  gfx.setTheme(themeById(store.cfg.themeId), "GAME BOX S3", "v11.5");
  gfx.setBackdrop(nullptr);
  gfx.forceFullRedraw();
}

void Engine::launchGame(uint8_t idx) {
  if (idx >= games::count()) return;
  closeActiveApp();
  const GameEntry& ge = games::at(idx);
  activeIsGame = true;
  activeIdx = idx;
  activeDefaultBg = ge.meta.bg;
  activeTitle = ge.meta.name;
  activeHint = ge.meta.hint;
  activeIsHD = ge.meta.isHD;

  ctx.lastScore = 0;
  ctx.scoreRecorded = false;
  ctx.isNewRecord = false;
  ctx.activeId = idx;
  ctx.isGame = true;
  ctx.controlHint = ge.meta.hint;

  juice.reset();
  in.clearAllEdges();
  gfx.setTheme(themeById(store.cfg.themeId), ge.meta.name, ge.meta.sub);
  applyBackdropForActive(ge.meta.bg);

  activeApp = games::createByIndex(idx);
  if (!activeApp) {
    state = ShellState::SHELL;
    return;
  }
  appStartMs = millis();
  activeApp->init(ctx);
  gfx.clearBuffer();
  state = ShellState::APP;
}

void Engine::launchApp(uint8_t idx) {
  if (idx >= apps::count()) return;
  closeActiveApp();
  const AppEntry& ae = apps::at(idx);
  activeIsGame = false;
  activeIdx = idx;
  activeDefaultBg = ae.meta.bg;
  activeTitle = ae.meta.name;
  activeHint = ae.meta.hint;
  activeIsHD = false;

  ctx.lastScore = 0;
  ctx.scoreRecorded = false;
  ctx.isNewRecord = false;
  ctx.activeId = idx;
  ctx.isGame = false;
  ctx.controlHint = ae.meta.hint;

  juice.reset();
  in.clearAllEdges();
  gfx.setTheme(themeById(store.cfg.themeId), ae.meta.name, ae.meta.sub);
  applyBackdropForActive(ae.meta.bg);

  activeApp = apps::createByIndex(idx);
  if (!activeApp) {
    state = ShellState::SHELL;
    return;
  }
  appStartMs = millis();
  activeApp->init(ctx);
  gfx.clearBuffer();
  state = ShellState::APP;
}

void Engine::launchCalib() {
  os.openCalibration();
  state = ShellState::SHELL;
}

void Engine::enterSleep() {
  haptic.off();
  portal::stopPortal();
  gfx.hdClear(col::BG_VOID, col::BG_VOID);
  gfx.hdText(160, 118, 2, col::CYAN, "ENTERING SLEEP", true);
  gfx.hdText(160, 144, 1, col::MUTED, "Press A button to wake", true);
  gfx.hdFlush(false);
  delay(450);
  gfx.sleepDisplay();

#ifndef HOST_TFT_EMU
  rtc_gpio_init((gpio_num_t)hw::PIN_BTN_A);
  rtc_gpio_set_direction((gpio_num_t)hw::PIN_BTN_A, RTC_GPIO_MODE_INPUT_ONLY);
  rtc_gpio_pullup_en((gpio_num_t)hw::PIN_BTN_A);
  rtc_gpio_pulldown_dis((gpio_num_t)hw::PIN_BTN_A);
  esp_sleep_enable_ext0_wakeup((gpio_num_t)hw::PIN_BTN_A, 0);
  esp_deep_sleep_start();
#endif
}

void Engine::updatePauseOverlay() {
  if (in.pressedSW() || in.pressedB()) {
    in.touchActivity(millis());
    pauseShowHint = false;
    gfx.forceFullRedraw();
    state = ShellState::APP;
    return;
  }
  if (pauseShowHint) {
    if (in.pressedA()) { pauseShowHint = false; juice.trigger(CueType::BACK); haptic.cue(CueType::BACK); }
    return;
  }

  int maxOpt = portal::isApActive() ? 5 : 4;
  if (in.dirPressedY() > 0 || in.repY(1)) {
    pauseCur = (int8_t)((pauseCur + 1) % (maxOpt + 1));
    juice.trigger(CueType::MOVE);
  } else if (in.dirPressedY() < 0 || in.repY(-1)) {
    pauseCur = (int8_t)((pauseCur + maxOpt) % (maxOpt + 1));
    juice.trigger(CueType::MOVE);
  }

  int exitSlot = maxOpt;
  if (in.pressedA() || (pauseCur == 1 && (in.dirPressedX() != 0))) {
    if (pauseCur == 0) {
      in.touchActivity(millis());
      gfx.forceFullRedraw();
      state = ShellState::APP;
      return;
    } else if (pauseCur == 1) {
      int8_t dir = (in.dirPressedX() < 0) ? -1 : 1;
      int8_t v = (int8_t)(store.cfg.bgOverride + dir);
      if (v >= BG_COUNT) v = -1;
      if (v < -1) v = BG_COUNT - 1;
      store.cfg.bgOverride = v;
      store.saveSettings();
      applyBackdropForActive(activeDefaultBg);
      ctx.cue(CueType::SELECT);
    } else if (pauseCur == 2) {
      store.cfg.scanlines = !store.cfg.scanlines;
      gfx.scanlines = store.cfg.scanlines;
      store.saveSettings();
      ctx.cue(CueType::SELECT);
    } else if (pauseCur == 3) {
      pauseShowHint = true;
      ctx.cue(CueType::SELECT);
    } else if (portal::isApActive() && pauseCur == 4) {
      portal::stopPortal();
      pauseCur = 0;
      ctx.cue(CueType::BACK);
    } else if (pauseCur == exitSlot) {
      closeActiveApp();
      state = ShellState::SHELL;
      ctx.cue(CueType::BACK);
      return;
    }
  }
}

void Engine::renderPauseOverlay() {
  static const char* const BG_NAMES[9] = {
    "AUTO", "SPACE", "CITY", "SYNTH", "DUNGEON", "ALPINE", "OCEAN", "DESERT", "TABLE"
  };

  gfx.hdClear(col::BG_DARK, col::BG_VOID);
  gfx.hdRoundRect(27, 36, 266, 196, 10, col::SHADOW);
  gfx.hdRoundRect(26, 34, 268, 196, 10, col::SURFACE);
  gfx.hdHLine(36, 35, 248, col::RIM_CYAN);
  gfx.hdFrame(26, 34, 268, 196, 10, col::CYAN);
  gfx.hdText(160, 56, 2, col::CYAN, "PAUSED", true);
  gfx.hdHLine(40, 62, 240, col::BORDER);

  if (pauseShowHint) {
    gfx.hdText(160, 88, 2, col::WHITE, activeTitle, true);
    gfx.hdRoundRect(40, 104, 240, 62, 6, col::CARD);
    gfx.hdFrame(40, 104, 240, 62, 6, col::BORDER);
    gfx.hdText(160, 138, 1, col::GOLD, activeHint[0] ? activeHint : "Stick:Move  A:Act  B:Alt", true);
    gfx.hdText(160, 210, 0, col::MUTED, "Press A or B to return", true);
    gfx.hdFlush(true, &juice);
    return;
  }

  char bgLine[32];
  snprintf(bgLine, sizeof(bgLine), "Backdrop: < %s >", BG_NAMES[store.cfg.bgOverride + 1]);
  char scanLine[28];
  snprintf(scanLine, sizeof(scanLine), "CRT Scanlines: %s", store.cfg.scanlines ? "ON" : "OFF");

  const char* labels[6];
  int n = 0;
  labels[n++] = "Resume";
  labels[n++] = bgLine;
  labels[n++] = scanLine;
  labels[n++] = "Controls Guide";
  if (portal::isApActive()) labels[n++] = "Stop Wi-Fi AP (Reclaim RAM)";
  labels[n++] = activeIsGame ? "Exit Game" : "Exit App";

  for (int i = 0; i < n; i++) {
    int y = 72 + i * 24;
    bool sel = (i == pauseCur);
    gfx.hdRoundRect(41, y + 2, 238, 20, 5, col::SHADOW);
    gfx.hdRoundRect(40, y, 240, 20, 5, sel ? col::CARD : col::SURFACE);
    gfx.hdHLine(45, y + 1, 230, sel ? col::RIM_CYAN : col::RIM_DIM);
    gfx.hdFrame(40, y, 240, 20, 5, sel ? col::CYAN : col::BORDER);
    if (sel) gfx.hdRoundRect(43, y + 4, 3, 12, 1, col::CYAN);
    gfx.hdText(54, y + 14, 1, sel ? col::WHITE : col::MUTED, labels[i], false, sel);
  }
  gfx.hdFlush(true, &juice);
}

void Engine::updateResultOverlay() {
  if (in.dirPressedX() != 0 || in.dirPressedY() != 0) {
    resultCur ^= 1;
    ctx.cue(CueType::MOVE);
  }
  if (in.pressedB()) {
    state = ShellState::SHELL;
    ctx.cue(CueType::BACK);
    return;
  }
  if (in.pressedA()) {
    if (resultCur == 0) {
      if (activeIsGame) launchGame(activeIdx);
      else launchApp(activeIdx);
    } else {
      state = ShellState::SHELL;
    }
  }
}

void Engine::renderResultOverlay() {
  gfx.hdClear(col::BG_DARK, col::BG_VOID);
  gfx.hdRoundRect(21, 34, 278, 198, 10, col::SHADOW);
  gfx.hdRoundRect(20, 32, 280, 198, 10, col::SURFACE);
  gfx.hdHLine(30, 33, 260, ctx.isNewRecord ? col::GOLD : col::RIM_CYAN);
  gfx.hdFrame(20, 32, 280, 198, 10, ctx.isNewRecord ? col::GOLD : col::CYAN);

  if (ctx.isNewRecord) {
    gfx.hdUiArt(36, 42, UI_TROPHY_WIN, 1);
    gfx.hdText(176, 58, 2, col::GOLD, "NEW RECORD!", true);
  } else {
    gfx.hdUiArt(36, 42, UI_SKULL_OVER, 1);
    gfx.hdText(176, 58, 2, col::WHITE, activeTitle, true);
  }

  gfx.hdHLine(34, 72, 252, col::BORDER);

  char sb[32], tLine[48];
  snprintf(sb, sizeof(sb), "SCORE: %ld", (long)ctx.lastScore);
  int32_t top3[3] = {};
  store.getTop3(activeIdx, top3);
  snprintf(tLine, sizeof(tLine), "TOP: #1 %ld  #2 %ld  #3 %ld", (long)top3[0], (long)top3[1], (long)top3[2]);
  gfx.hdText(160, 102, 3, col::CYAN, sb, true);
  gfx.hdText(160, 130, 0, col::GOLD, tLine, true);

  if (activeIdx == 0) {
    uint32_t lapMs = store.getBestF1LapMs();
    if (lapMs > 0) {
      char lb[28];
      snprintf(lb, sizeof(lb), "BEST LAP: %.2fs", (double)lapMs / 1000.0);
      gfx.hdText(160, 148, 0, col::GREEN, lb, true);
    }
  }

  for (int i = 0; i < 2; i++) {
    int bx = (i == 0) ? 44 : 168;
    bool sel = (resultCur == i);
    gfx.hdRoundRect(bx + 1, 174, 106, 30, 6, col::SHADOW);
    gfx.hdRoundRect(bx, 172, 108, 30, 6, sel ? col::CARD : col::SURFACE);
    gfx.hdHLine(bx + 6, 173, 96, sel ? col::RIM_CYAN : col::RIM_DIM);
    gfx.hdFrame(bx, 172, 108, 30, 6, sel ? col::CYAN : col::BORDER);
    if (sel) gfx.hdRoundRect(bx + 4, 178, 3, 18, 1, col::CYAN);
    gfx.hdText(bx + 54, 192, 1, sel ? col::WHITE : col::MUTED,
               (i == 0) ? "PLAY AGAIN" : "MAIN MENU", true, sel);
  }
  gfx.hdFlush(true, &juice);
}

void Engine::tick() {
  uint32_t now = millis();
  float dt = (float)(now - lastTickMs) / 1000.0f;
  if (dt < 0.0f || dt > 0.1f) dt = 0.016f;
  lastTickMs = now;

  portal::pollPortal();
  if (store.cfg.autoWifi) net::pollConnect(6000);

  in.sampleHardware(store.cfg.joy, now);
  in.beginFrame(now);
  if (in.serialDumpRequested()) gfx.beginSerialDump();
  bat.sample(store.cfg.batMode, store.cfg.batCalPct, now);
#ifndef HOST_TFT_EMU
  if (in.serialHelpRequested()) {
    Serial.printf("[GBS3 v11.5] state=%d heap=%lu psram=%lu bat=%u%%(%umV) spi=%uMHz joy=(%u,%u) float=%d\n",
                  (int)state, (unsigned long)ESP.getFreeHeap(),
                  (unsigned long)(psramFound() ? ESP.getFreePsram() : 0),
                  (unsigned)bat.percent(), (unsigned)bat.millivolts(),
                  (unsigned)gfx.spiMHz, (unsigned)in.rawAdcX(), (unsigned)in.rawAdcY(),
                  in.stickSuspect() ? 1 : 0);
    Serial.println("[Controls] WASD=Stick | J/Space/1=BtnA | K/B/2=BtnB | P/3=SW(Pause) | X/0=Hold A+B(Exit) | ?=Status");
  }
#endif
  haptic.update(now);
  juice.step(now);

  if (bat.isLow() && !lowBatWarned) {
    lowBatWarned = true;
    gfx.showToast("LOW BATTERY!", 3000);
    haptic.cue(CueType::HIT);
  } else if (!bat.isLow()) {
    lowBatWarned = false;
  }

  gfx.setHudStatus(store.stats.coins, in.downA(), in.downB(), in.p2.active, portal::isApActive());
  gfx.setBatStatus(bat.isPresent(), bat.percent());

  if (store.cfg.sleepMins > 0 && state != ShellState::BOOT) {
    uint32_t idleLimit = (uint32_t)store.cfg.sleepMins * 60000UL;
    if ((now - in.lastActivityMs()) >= idleLimit) {
      enterSleep();
      in.touchActivity(millis());
      return;
    }
  }

  switch (state) {
    case ShellState::BOOT: {
      bool skip = in.pressedA() || in.pressedB() || in.pressedSW();
      gfx.hdClear(col::BG_DARK, col::BG_VOID);
      gfx.hdUiArt(80, 48, UI_SPLASH_HERO, 2);
      gfx.hdText(160, 162, 3, col::CYAN, "GAME BOX S3", true);
      gfx.hdText(160, 184, 1, col::WHITE, "POCKET STUDIO OS  v11.5", true);
      gfx.hdText(160, 212, 0, col::MUTED, "ESP32-S3  ILI9341 DMA", true);
      gfx.hdFlush(false, nullptr);
      if (skip || (now - bootStartMs) >= 750) {
        gfx.forceFullRedraw();
        state = ShellState::SHELL;
      }
      break;
    }

    case ShellState::SHELL: {
      ShellAction act = os.update(in, store, gfx, juice, &haptic, dt);
      if (act.type == ShellAction::LAUNCH_GAME) {
        launchGame(act.index);
        break;
      }
      if (act.type == ShellAction::LAUNCH_APP) {
        launchApp(act.index);
        break;
      }
      os.render(in, store, gfx, juice);
      break;
    }

    case ShellState::APP: {
      if (!activeApp) { state = ShellState::SHELL; break; }

      if (in.pressedSW()) {
        pauseCur = 0;
        pauseShowHint = false;
        in.touchActivity(now);
        ctx.cue(CueType::SELECT);
        state = ShellState::PAUSE;
        break;
      }

      bool dualHeld = in.downA() && in.downB();
      uint32_t heldMs = 0;
      if (dualHeld) {
        if (dualHoldStart == 0) dualHoldStart = now;
        heldMs = now - dualHoldStart;
        if (heldMs >= 700) {
          closeActiveApp();
          state = ShellState::SHELL;
          ctx.cue(CueType::BACK);
          break;
        }
      } else {
        dualHoldStart = 0;
      }

      AppResult res = AppResult::RUNNING;
      if (!juice.inHitStop()) {
        res = activeApp->update(ctx, dt);
      }

      if (res == AppResult::EXIT) {
        closeActiveApp();
        state = ShellState::SHELL;
        break;
      }
      if (res == AppResult::GAME_OVER) {
        uint32_t playedMins = (now - appStartMs) / 60000UL;
        if (playedMins > 0) { store.stats.totalMins += playedMins; store.saveStats(); }
        if (!ctx.scoreRecorded && activeIsGame) ctx.finishScore(ctx.lastScore, 0);
        closeActiveApp();
        resultCur = 0;
        state = ShellState::RESULT;
        break;
      }

      activeApp->render(ctx);
      (void)dualHeld;
      break;
    }

    case ShellState::PAUSE:
      in.touchActivity(now);
      updatePauseOverlay();
      if (state == ShellState::PAUSE) renderPauseOverlay();
      break;

    case ShellState::RESULT:
      updateResultOverlay();
      if (state == ShellState::RESULT) renderResultOverlay();
      break;
  }
  if (gfx.isSerialDumping()) gfx.finishSerialDump();
}
