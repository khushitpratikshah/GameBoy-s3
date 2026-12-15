#include "apps_tools.h"
#include "../hw/display.h"
#include "../hw/input.h"
#include "../core/storage.h"
#include "../net/net_client.h"
#include "../gfx/colors.h"
#include "../gfx/assets.h"
#include <Arduino.h>
#include <WiFi.h>
#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

// =====================================================================
//  0. STUDIO CLOCK + NON-BLOCKING NVS NTP SYNC
// =====================================================================
class ClockApp : public IApp {
public:
  char statusMsg[36] = "RTC READY";
  bool syncPending = false;

  void init(AppContext& /*ctx*/) override {
    syncPending = false;
    if (net::isClockSynced()) snprintf(statusMsg, sizeof(statusMsg), "SYNCED OK");
    else snprintf(statusMsg, sizeof(statusMsg), "USE PORTAL OR [A] SYNC");
  }

  AppResult update(AppContext& ctx, float /*dt*/) override {
    if (ctx.in.pressedB()) {
      net::cancelConnect();
      syncPending = false;
      ctx.cue(CueType::BACK);
      return AppResult::EXIT;
    }
    if (ctx.in.pressedA() && !syncPending) {
      if (!net::isWifiConfigured(ctx.store.cfg)) {
        snprintf(statusMsg, sizeof(statusMsg), "SET WI-FI IN PORTAL FIRST");
        ctx.cue(CueType::HIT);
      } else {
        snprintf(statusMsg, sizeof(statusMsg), "CONNECTING WI-FI...");
        syncPending = true;
        net::beginConnect(ctx.store.cfg);
        ctx.cue(CueType::SELECT);
      }
    }
    if (syncPending) {
      net::WifiConnState st = net::pollConnect(5500);
      if (st == net::WifiConnState::CONNECTED) {
        syncPending = false;
        if (net::syncNtpTime(ctx.store.cfg, 3500)) {
          snprintf(statusMsg, sizeof(statusMsg), "NTP SYNCED OK!");
          ctx.cue(CueType::WIN);
        } else {
          snprintf(statusMsg, sizeof(statusMsg), "NTP TIMEOUT");
          ctx.cue(CueType::HIT);
        }
      } else if (st == net::WifiConnState::FAILED) {
        syncPending = false;
        snprintf(statusMsg, sizeof(statusMsg), "WI-FI CONNECT FAILED");
        ctx.cue(CueType::HIT);
      }
    }
    return AppResult::RUNNING;
  }

  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.hdClear(col::BG_DARK, col::BG_VOID);
    g.hdRoundRect(16, 34, 288, 192, 10, col::SURFACE);
    g.hdFrame(16, 34, 288, 192, 10, col::CYAN);

    time_t now = time(nullptr);
    struct tm tmv{};
#ifdef HOST_TFT_EMU
    now = 1733270400 + (time_t)(millis() / 1000);
#endif
    struct tm* lt = localtime(&now);
    if (lt) tmv = *lt;

    char tStr[16], dStr[48];
    snprintf(tStr, sizeof(tStr), "%02d:%02d:%02d", tmv.tm_hour, tmv.tm_min, tmv.tm_sec);
    char tzSign = (ctx.store.cfg.tzOffsetMin < 0) ? '-' : '+';
    int tzAbs = abs((int)ctx.store.cfg.tzOffsetMin);
    snprintf(dStr, sizeof(dStr), "%04d-%02d-%02d  UTC%c%d:%02d",
             tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday,
             tzSign, tzAbs / 60, tzAbs % 60);

    g.hdText(160, 106, 3, col::WHITE, tStr, true);
    g.hdText(160, 134, 1, col::CYAN, dStr, true);
    g.hdText(160, 166, 0, col::GOLD, statusMsg, true);
    g.hdText(160, 208, 0, col::MUTED, "[A] Sync via Home Wi-Fi  [B] Exit", true);
    g.hdFlush(true, &ctx.juice);
  }
};

// =====================================================================
//  1. PRECISION STOPWATCH + LAPS
// =====================================================================
class StopwatchApp : public IApp {
public:
  bool running = false;
  uint32_t elapsedMs = 0, lastMs = 0;
  uint32_t laps[5] = {};
  uint8_t lapCount = 0;

  void init(AppContext& /*ctx*/) override {
    running = false; elapsedMs = 0; lastMs = millis(); lapCount = 0;
  }

  AppResult update(AppContext& ctx, float /*dt*/) override {
    uint32_t now = millis();
    if (running) elapsedMs += (now - lastMs);
    lastMs = now;

    if (ctx.in.pressedB()) {
      if (!running && elapsedMs > 0) {
        elapsedMs = 0; lapCount = 0; ctx.cue(CueType::BACK);
      } else {
        return AppResult::EXIT;
      }
    }
    if (ctx.in.pressedA()) {
      running = !running;
      ctx.cue(CueType::SELECT);
    }
    if (ctx.in.dirPressedY() < 0 && running) {
      if (lapCount < 5) laps[lapCount++] = elapsedMs;
      else {
        for (int i = 0; i < 4; i++) laps[i] = laps[i + 1];
        laps[4] = elapsedMs;
      }
      ctx.cue(CueType::SCORE);
    }
    return AppResult::RUNNING;
  }

  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.hdClear(col::BG_DARK, col::BG_VOID);
    uint32_t sec = elapsedMs / 1000U, cs = (elapsedMs % 1000U) / 10U;
    char tb[20];
    snprintf(tb, sizeof(tb), "%02lu:%02lu.%02lu", (unsigned long)(sec / 60), (unsigned long)(sec % 60), (unsigned long)cs);
    g.hdRoundRect(20, 34, 280, 56, 8, col::SURFACE);
    g.hdFrame(20, 34, 280, 56, 8, running ? col::CYAN : col::BORDER);
    g.hdText(160, 72, 3, col::WHITE, tb, true);

    for (uint8_t i = 0; i < lapCount; i++) {
      uint32_t ls = laps[i] / 1000U, lcs = (laps[i] % 1000U) / 10U;
      char lb[28];
      snprintf(lb, sizeof(lb), "LAP %u    %02lu:%02lu.%02lu",
               (unsigned)(i + 1), (unsigned long)(ls / 60), (unsigned long)(ls % 60), (unsigned long)lcs);
      g.hdText(160, 114 + i * 19, 1, col::GOLD, lb, true);
    }
    g.hdText(160, 224, 0, col::MUTED, "A:Start/Stop  Up:Lap  B:Reset/Exit", true);
    g.hdFlush(true, &ctx.juice);
  }
};

// =====================================================================
//  2. POMODORO FOCUS TIMER
// =====================================================================
class PomodoroApp : public IApp {
public:
  bool running = false;
  bool breakMode = false;
  float remSec = 25.0f * 60.0f;

  void init(AppContext& /*ctx*/) override {
    running = false; breakMode = false; remSec = 25.0f * 60.0f;
  }

  AppResult update(AppContext& ctx, float dt) override {
    if (ctx.in.pressedB()) return AppResult::EXIT;
    if (ctx.in.pressedA()) { running = !running; ctx.cue(CueType::SELECT); }
    if (ctx.in.dirPressedY() != 0) {
      breakMode = !breakMode;
      running = false;
      remSec = breakMode ? (5.0f * 60.0f) : (25.0f * 60.0f);
      ctx.cue(CueType::MOVE);
    }
    if (running) {
      remSec -= dt;
      if (remSec <= 0.0f) {
        breakMode = !breakMode;
        remSec = breakMode ? (5.0f * 60.0f) : (25.0f * 60.0f);
        running = false;
        ctx.cue(CueType::WIN, 160, 120);
        ctx.gfx.showToast(breakMode ? "TAKE A 5M BREAK!" : "BACK TO FOCUS!", 2500);
      }
    }
    return AppResult::RUNNING;
  }

  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.hdClear(col::BG_DARK, col::BG_VOID);
    int total = (int)ceilf(remSec);
    char tb[16];
    snprintf(tb, sizeof(tb), "%02d:%02d", total / 60, total % 60);
    g.hdRoundRect(30, 42, 260, 146, 12, col::SURFACE);
    g.hdFrame(30, 42, 260, 146, 12, breakMode ? col::GREEN : col::CYAN);
    g.hdText(160, 72, 1, breakMode ? col::GREEN : col::CYAN,
             breakMode ? "SHORT BREAK (5m)" : "DEEP FOCUS (25m)", true);
    g.hdText(160, 126, 3, col::WHITE, tb, true);
    float maxT = breakMode ? 300.0f : 1500.0f;
    int barW = (int)(220.0f * (remSec / maxT));
    g.hdRoundRect(50, 152, 220, 10, 4, col::CARD);
    if (barW > 0) g.hdRoundRect(50, 152, barW, 10, 4, breakMode ? col::GREEN : col::CYAN);
    g.hdText(160, 222, 0, col::MUTED, "A:Start/Pause  Up:Switch Mode  B:Exit", true);
    g.hdFlush(true, &ctx.juice);
  }
};

// =====================================================================
//  3. WI-FI SCANNER + 2.4 GHZ CHANNEL CONGESTION GRAPH
// =====================================================================
class WifiScanApp : public IApp {
public:
  struct ApInfo { char ssid[20]; int rssi; int ch; bool open; };
  static constexpr int MAX_AP = 12;
  ApInfo aps[MAX_AP] = {};
  int count = 0;
  int chScore[14] = {}; // Ch 1..13 interference weight
  uint8_t view = 0;     // 0=Congestion Graph, 1=Network List
  int scroll = 0;

  void doScan(AppContext& ctx) {
    ctx.gfx.hdClear(col::BG_DARK, col::BG_VOID);
    ctx.gfx.hdText(160, 120, 2, col::CYAN, "SCANNING 2.4 GHz...", true);
    ctx.gfx.hdFlush(true);
    count = 0;
    memset(chScore, 0, sizeof(chScore));
#ifndef HOST_TFT_EMU
    WiFi.mode(WIFI_STA);
    int n = WiFi.scanNetworks();
    for (int i = 0; i < n && count < MAX_AP; i++) {
      strncpy(aps[count].ssid, WiFi.SSID(i).c_str(), 19);
      aps[count].ssid[19] = 0;
      aps[count].rssi = WiFi.RSSI(i);
      aps[count].ch = (int)WiFi.channel(i);
      aps[count].open = (WiFi.encryptionType(i) == WIFI_AUTH_OPEN);
      int ch = aps[count].ch;
      int w = std::max(5, 100 + aps[count].rssi);
      for (int c = 1; c <= 13; c++) {
        int d = abs(c - ch);
        if (d <= 2) chScore[c] += (w * (3 - d)) / 3;
      }
      count++;
    }
    WiFi.scanDelete();
#else
    count = 3;
    aps[0] = { "StudioNet_5G_24", -48, 1, false };
    aps[1] = { "Neighbor_AP",     -74, 6, false };
    aps[2] = { "CoffeeGuest",     -82, 11, true };
    chScore[1] = 52; chScore[2] = 35; chScore[6] = 28; chScore[11] = 20;
#endif
    ctx.cue(CueType::SCORE);
  }

  void init(AppContext& ctx) override { view = 0; scroll = 0; doScan(ctx); }

  AppResult update(AppContext& ctx, float /*dt*/) override {
    if (ctx.in.pressedB()) return AppResult::EXIT;
    if (ctx.in.pressedA()) doScan(ctx);
    if (ctx.in.dirPressedX() != 0) { view ^= 1; ctx.cue(CueType::MOVE); }
    if (view == 1) {
      if (ctx.in.dirPressedY() > 0 && scroll + 5 < count) scroll++;
      if (ctx.in.dirPressedY() < 0 && scroll > 0) scroll--;
    }
    return AppResult::RUNNING;
  }

  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.hdClear(col::BG_DARK, col::BG_VOID);

    if (view == 0) {
      g.hdText(14, 44, 1, col::CYAN, "2.4 GHz CHANNEL CONGESTION (Ch 1-13)", false);
      int bestCh = 1, bestVal = chScore[1];
      for (int c : { 1, 6, 11 }) {
        if (chScore[c] < bestVal) { bestVal = chScore[c]; bestCh = c; }
      }
      g.hdRoundRect(12, 54, 296, 134, 8, col::SURFACE);
      g.hdFrame(12, 54, 296, 134, 8, col::BORDER);
      for (int c = 1; c <= 13; c++) {
        int bx = 22 + (c - 1) * 21;
        int h = std::min(92, (chScore[c] * 90) / 100);
        uint16_t bc = (h > 60) ? col::RED : ((h > 30) ? col::GOLD : col::GREEN);
        g.hdRect(bx, 162 - h, 14, std::max(3, h), bc);
        char cl[4]; snprintf(cl, sizeof(cl), "%d", c);
        g.hdText(bx + 7, 178, 0, col::WHITE, cl, true);
      }
      char rec[36];
      snprintf(rec, sizeof(rec), "Best Non-Overlap: Ch %d  (%d APs)", bestCh, count);
      g.hdText(160, 206, 1, col::GOLD, rec, true);
    } else {
      g.hdText(14, 44, 1, col::CYAN, "NEARBY ACCESS POINTS", false);
      for (int r = 0; r < 5; r++) {
        int idx = scroll + r;
        if (idx >= count) break;
        int y = 54 + r * 30;
        g.hdRoundRect(10, y, 300, 26, 5, col::SURFACE);
        char line[42];
        snprintf(line, sizeof(line), "%-14s Ch%-2d %ddBm%s",
                 aps[idx].ssid, aps[idx].ch, aps[idx].rssi, aps[idx].open ? " *" : "");
        g.hdText(18, y + 17, 0, aps[idx].rssi > -65 ? col::GREEN : col::WHITE, line, false);
      }
    }
    g.hdText(160, 228, 0, col::MUTED, "A:Rescan  Left/Right:Graph/List  B:Exit", true);
    g.hdFlush(true, &ctx.juice);
  }
};

// =====================================================================
//  6. VISUAL METRONOME (Silent Flash Pulse)
// =====================================================================
class MetronomeApp : public IApp {
public:
  int bpm = 120;
  bool active = true;
  uint32_t nextBeatMs = 0;
  int beat = 0;

  void init(AppContext& /*ctx*/) override {
    bpm = 120; active = true; beat = 0; nextBeatMs = millis();
  }

  AppResult update(AppContext& ctx, float /*dt*/) override {
    if (ctx.in.pressedB()) return AppResult::EXIT;
    if (ctx.in.pressedA()) { active = !active; nextBeatMs = millis(); }
    if (ctx.in.dirPressedY() < 0 || ctx.in.repY(-1)) bpm = std::min(220, bpm + 4);
    if (ctx.in.dirPressedY() > 0 || ctx.in.repY(1))  bpm = std::max(40, bpm - 4);
    if (active && (int32_t)(millis() - nextBeatMs) >= 0) {
      uint32_t period = (uint32_t)(60000 / bpm);
      nextBeatMs = millis() + period;
      beat = (beat + 1) & 3;
      ctx.juice.addFlash(beat == 0 ? col::CYAN : col::WHITE, 85, beat == 0 ? 4 : 2);
      ctx.juice.burst(160, 120, beat == 0 ? col::CYAN : col::GOLD, 8, 2.0f);
    }
    return AppResult::RUNNING;
  }

  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.hdClear(col::BG_DARK, col::BG_VOID);
    char bs[16]; snprintf(bs, sizeof(bs), "%d BPM", bpm);
    g.hdText(160, 72, 3, col::CYAN, bs, true);
    for (int i = 0; i < 4; i++) {
      g.hdDisc(92 + i * 45, 134, (beat == i && active) ? 14 : 9,
               (beat == i && active) ? (i == 0 ? col::CYAN : col::GOLD) : col::CARD);
    }
    g.hdText(160, 194, 1, col::WHITE, active ? "VISUAL PULSE ON" : "PAUSED", true);
    g.hdText(160, 222, 0, col::MUTED, "Up/Down:BPM  A:Start/Stop  B:Exit", true);
    g.hdFlush(true, &ctx.juice);
  }
};

// =====================================================================
//  7. VISUAL MORSE FLASH TRAINER
// =====================================================================
class MorseApp : public IApp {
public:
  int chIdx = 0; // 'A'..'Z'
  bool keying = false;
  uint32_t keyDownAt = 0;
  char stream[20] = "";

  static const char* morseCode(char c) {
    static const char* const TBL[26] = {
      ".-","-...","-.-.","-..",".","..-.","--.","....","..",".---","-.-",".-..","--",
      "-.","---",".--.","--.-",".-.","...","-","..-","...-",".--","-..-","-.--","--.."
    };
    return (c >= 'A' && c <= 'Z') ? TBL[c - 'A'] : "...---...";
  }

  void init(AppContext& /*ctx*/) override { chIdx = 0; stream[0] = 0; keying = false; }

  AppResult update(AppContext& ctx, float /*dt*/) override {
    if (ctx.in.pressedB()) return AppResult::EXIT;
    if (ctx.in.dirPressedX() > 0 || ctx.in.repX(1)) chIdx = (chIdx + 1) % 26;
    if (ctx.in.dirPressedX() < 0 || ctx.in.repX(-1)) chIdx = (chIdx + 25) % 26;

    bool a = ctx.in.downA();
    if (a && !keying) { keying = true; keyDownAt = millis(); }
    else if (!a && keying) {
      keying = false;
      uint32_t dur = millis() - keyDownAt;
      size_t len = strlen(stream);
      if (len < 16) { stream[len] = (dur >= 180) ? '-' : '.'; stream[len + 1] = 0; }
      else { stream[0] = (dur >= 180) ? '-' : '.'; stream[1] = 0; }
    }
    if (ctx.in.dirPressedY() > 0) stream[0] = 0;
    return AppResult::RUNNING;
  }

  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.hdClear(keying ? col::CYAN_DIM : col::BG_DARK, col::BG_VOID);
    char ltr[4] = { (char)('A' + chIdx), 0, 0, 0 };
    g.hdText(160, 74, 3, col::CYAN, ltr, true);
    g.hdText(160, 108, 2, col::GOLD, morseCode((char)('A' + chIdx)), true);
    g.hdRoundRect(24, 130, 272, 40, 8, keying ? col::CYAN : col::SURFACE);
    g.hdText(160, 155, 2, keying ? col::BG_VOID : col::WHITE,
             stream[0] ? stream : "HOLD [A] FOR DASH / TAP FOR DOT", true, !keying);
    g.hdText(160, 222, 0, col::MUTED, "L/R:Reference  Down:Clear  B:Exit", true);
    g.hdFlush(true, &ctx.juice);
  }
};

// =====================================================================
//  8. POCKET PET ("NOVA")
// =====================================================================
class PetApp : public IApp {
public:
  float bob = 0.0f;
  void init(AppContext& /*ctx*/) override { bob = 0.0f; }
  AppResult update(AppContext& ctx, float dt) override {
    bob += dt * 4.5f;
    if (ctx.in.pressedB()) return AppResult::EXIT;
    if (ctx.in.pressedA()) {
      ctx.store.stats.petHunger = (uint8_t)std::min(100, (int)ctx.store.stats.petHunger + 15);
      ctx.store.saveStats();
      ctx.cue(CueType::SCORE, 160, 100);
    }
    if (ctx.in.dirPressedY() < 0) {
      ctx.store.stats.petHappy = (uint8_t)std::min(100, (int)ctx.store.stats.petHappy + 15);
      ctx.store.saveStats();
      ctx.cue(CueType::POWERUP, 160, 100);
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.hdClear(col::BG_DARK, col::BG_VOID);
    int py = 80 + (int)(sinf(bob) * 7.0f);
    g.hdSprite(132, py, SPR_SLIME_W, SPR_SLIME_H, SPR_SLIME, PAL16, 8);
    char s1[36], s2[36];
    snprintf(s1, sizeof(s1), "%s   HUNGER %u%%", ctx.store.stats.petName, (unsigned)ctx.store.stats.petHunger);
    snprintf(s2, sizeof(s2), "HAPPINESS %u%%", (unsigned)ctx.store.stats.petHappy);
    g.hdText(160, 168, 1, col::CYAN, s1, true);
    g.hdText(160, 188, 1, col::GOLD, s2, true);
    g.hdText(160, 222, 0, col::MUTED, "A:Feed  Up:Play  B:Exit", true);
    g.hdFlush(true, &ctx.juice);
  }
};

// =====================================================================
//  9. FALLING SAND LAB (160x108 COLOR SIMULATION)
// =====================================================================
class SandApp : public IApp {
public:
  uint16_t pal[16] = {};
  uint8_t grid[hw::CFB_H][hw::CFB_W] = {}; // 0=Empty, 1=Sand, 2=Water, 3=Stone, 4=Fire
  int cx = 80, cy = 24;
  uint8_t elem = 1;

  void init(AppContext& /*ctx*/) override {
    pal[0] = col::BG_VOID;
    pal[1] = rgb565(248, 206,  84); // Sand
    pal[2] = rgb565( 48, 162, 255); // Water
    pal[3] = rgb565(120, 134, 158); // Stone
    pal[4] = rgb565(255,  88,  38); // Fire
    pal[5] = col::WHITE;
    memset(grid, 0, sizeof(grid));
    for (int x = 0; x < hw::CFB_W; x++) grid[hw::CFB_H - 1][x] = 3;
    cx = 80; cy = 24; elem = 1;
  }

  AppResult update(AppContext& ctx, float /*dt*/) override {
    cx = constrain(cx + ctx.in.joyX() * 2, 2, hw::CFB_W - 3);
    cy = constrain(cy + ctx.in.joyY() * 2, 2, hw::CFB_H - 4);
    if (ctx.in.pressedB()) { elem = (uint8_t)((elem % 4) + 1); ctx.cue(CueType::MOVE); }
    if (ctx.in.downA()) {
      for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
          if (cy + dy >= 1 && cy + dy < hw::CFB_H - 1) grid[cy + dy][cx + dx] = elem;
    }

    // Bottom-up cellular automata update
    for (int y = hw::CFB_H - 2; y >= 1; y--) {
      bool ltr = ((y ^ (int)millis()) & 1) == 0;
      for (int k = 1; k < hw::CFB_W - 1; k++) {
        int x = ltr ? k : (hw::CFB_W - 1 - k);
        uint8_t v = grid[y][x];
        if (v == 1) { // Sand
          if (grid[y + 1][x] == 0 || grid[y + 1][x] == 2) { std::swap(grid[y][x], grid[y + 1][x]); }
          else if (grid[y + 1][x - 1] == 0) { grid[y + 1][x - 1] = 1; grid[y][x] = 0; }
          else if (grid[y + 1][x + 1] == 0) { grid[y + 1][x + 1] = 1; grid[y][x] = 0; }
        } else if (v == 2) { // Water
          if (grid[y + 1][x] == 0) { grid[y + 1][x] = 2; grid[y][x] = 0; }
          else if (grid[y][x - 1] == 0 && (random(0, 2) == 0)) { grid[y][x - 1] = 2; grid[y][x] = 0; }
          else if (grid[y][x + 1] == 0) { grid[y][x + 1] = 2; grid[y][x] = 0; }
        } else if (v == 4) { // Fire rises & fades
          if (random(0, 6) == 0) grid[y][x] = 0;
          else if (y > 2 && grid[y - 1][x] == 0) { grid[y - 1][x] = 4; grid[y][x] = 0; }
        }
      }
    }
    return AppResult::RUNNING;
  }

  void render(AppContext& ctx) override {
    static const char* const EN[5] = { "", "SAND", "WATER", "STONE", "FIRE" };
    memcpy(ctx.gfx.cfb, grid, sizeof(grid));
    ctx.gfx.cfbFrame(cx - 2, cy - 2, 5, 5, 5);
    ctx.gfx.flushCfb(pal, 16, EN[elem], "A:Pour  B:Elem", &ctx.juice);
  }
};

// =====================================================================
//  10. FRACTAL LAB HD (160x108 COLOR MANDELBROT ZOOM)
// =====================================================================
class FractalsApp : public IApp {
public:
  uint16_t pal[32] = {};
  double cenX = -0.55, cenY = 0.0, scale = 1.35;
  bool dirty = true;

  void init(AppContext& /*ctx*/) override {
    for (int i = 0; i < 31; i++) {
      uint8_t r = (uint8_t)((i * 22) & 255);
      uint8_t g = (uint8_t)((80 + i * 11) & 255);
      uint8_t b = (uint8_t)(255 - (i * 7));
      pal[i] = rgb565(r, g, b);
    }
    pal[31] = col::BG_VOID;
    cenX = -0.55; cenY = 0.0; scale = 1.35; dirty = true;
  }

  AppResult update(AppContext& ctx, float /*dt*/) override {
    if (ctx.in.pressedB()) { scale *= 1.65; dirty = true; ctx.cue(CueType::BACK); }
    if (ctx.in.pressedA()) { scale *= 0.58; dirty = true; ctx.cue(CueType::SELECT); }
    if (ctx.in.joyX() != 0 || ctx.in.joyY() != 0) {
      cenX += (double)ctx.in.joyX() * scale * 0.08;
      cenY += (double)ctx.in.joyY() * scale * 0.08;
      dirty = true;
    }
    if (dirty) {
      for (int y = 0; y < hw::CFB_H; y++) {
        double ci = cenY + ((double)y - 54.0) * (scale / 54.0);
        for (int x = 0; x < hw::CFB_W; x++) {
          double cr = cenX + ((double)x - 80.0) * (scale / 54.0);
          double zr = 0, zi = 0;
          int it = 0;
          while (zr * zr + zi * zi <= 4.0 && it < 30) {
            double t = zr * zr - zi * zi + cr;
            zi = 2.0 * zr * zi + ci;
            zr = t;
            it++;
          }
          ctx.gfx.cfb[y][x] = (it >= 30) ? 31 : (uint8_t)(it % 30);
        }
      }
      dirty = false;
    }
    return AppResult::RUNNING;
  }

  void render(AppContext& ctx) override {
    ctx.gfx.flushCfb(pal, 32, "MANDELBROT", "A:In  B:Out  SW:Menu", &ctx.juice);
  }
};

// =====================================================================
//  11. SKETCHPAD HD (160x108 PIXEL PAINTER)
// =====================================================================
class SketchpadApp : public IApp {
public:
  uint8_t canvas[hw::CFB_H][hw::CFB_W] = {};
  int cx = 80, cy = 54;
  uint8_t brushCol = 7;

  void init(AppContext& /*ctx*/) override {
    memset(canvas, 0, sizeof(canvas));
    cx = 80; cy = 54; brushCol = C_CYAN;
  }

  AppResult update(AppContext& ctx, float /*dt*/) override {
    cx = constrain(cx + ctx.in.joyX() * 2, 1, hw::CFB_W - 2);
    cy = constrain(cy + ctx.in.joyY() * 2, 1, hw::CFB_H - 12);
    if (ctx.in.pressedB()) { brushCol = (uint8_t)((brushCol + 1) & 15); if (brushCol == 0) brushCol = 2; }
    if (ctx.in.downA()) {
      canvas[cy][cx] = brushCol;
      canvas[cy + 1][cx] = brushCol;
      canvas[cy][cx + 1] = brushCol;
    }
    return AppResult::RUNNING;
  }

  void render(AppContext& ctx) override {
    memcpy(ctx.gfx.cfb, canvas, sizeof(canvas));
    for (int c = 2; c < 16; c++) {
      ctx.gfx.cfbRect(4 + (c - 2) * 11, 98, 9, 8, (uint8_t)c);
      if (c == brushCol) ctx.gfx.cfbFrame(3 + (c - 2) * 11, 97, 11, 10, C_WHITE);
    }
    ctx.gfx.cfbPixel(cx - 1, cy, C_WHITE); ctx.gfx.cfbPixel(cx + 2, cy, C_WHITE);
    ctx.gfx.flushCfb(PAL16, 16, "SKETCHPAD", "A:Draw  B:Color  SW:Exit", &ctx.juice);
  }
};

// =====================================================================
//  12. FLIPBOOK HD (PSRAM 16-FRAME 160x108 COLOR STUDIO + ONION SKIN)
// =====================================================================
class FlipbookApp : public IApp {
public:
  static constexpr int FW = 160, FH = 108, FSIZE = FW * FH;
  uint8_t* buf = nullptr;
  int maxFrames = 6;
  int curF = 0, cx = 80, cy = 54;
  uint8_t inkCol = C_CYAN;
  bool playing = false;
  uint32_t lastAnim = 0;

  void init(AppContext& /*ctx*/) override {
    maxFrames = 6;
#ifndef HOST_TFT_EMU
    if (psramFound()) {
      buf = (uint8_t*)ps_malloc((size_t)16 * FSIZE);
      if (buf) maxFrames = 16;
    }
#endif
    if (!buf) {
      maxFrames = 4;
      buf = (uint8_t*)malloc((size_t)maxFrames * FSIZE);
    }
    if (buf) memset(buf, 0, (size_t)maxFrames * FSIZE);
    curF = 0; cx = 80; cy = 54; inkCol = C_CYAN; playing = false;
  }
  void cleanup(AppContext& /*ctx*/) override {
    if (buf) { free(buf); buf = nullptr; }
  }
  AppResult update(AppContext& ctx, float /*dt*/) override {
    if (!buf) return AppResult::EXIT;
    if (ctx.in.pressedB()) {
      if (ctx.in.joyY() < 0) {
        playing = !playing;
        ctx.cue(CueType::SELECT);
      } else if (ctx.in.joyY() > 0) {
        inkCol = (uint8_t)((inkCol + 1) & 15);
        if (inkCol == 0) inkCol = 2;
        ctx.cue(CueType::MOVE);
      } else if (playing) {
        playing = false;
        ctx.cue(CueType::SELECT);
      } else {
        curF = (curF + 1) % maxFrames;
        ctx.cue(CueType::MOVE);
      }
    }
    if (playing) {
      if (millis() - lastAnim >= 130) { lastAnim = millis(); curF = (curF + 1) % maxFrames; }
      return AppResult::RUNNING;
    }
    cx = constrain(cx + ctx.in.joyX() * 2, 1, FW - 2);
    cy = constrain(cy + ctx.in.joyY() * 2, 10, FH - 2);
    if (ctx.in.downA()) {
      uint8_t* f = buf + curF * FSIZE;
      f[cy * FW + cx] = inkCol;
      f[cy * FW + cx + 1] = inkCol;
      f[(cy + 1) * FW + cx] = inkCol;
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.clearCfb(0);
    g.cfbFrame(0, 10, FW, FH - 17, C_DKGRAY);
    if (buf) {
      if (!playing && curF > 0) {
        const uint8_t* prev = buf + (curF - 1) * FSIZE;
        for (int i = 0; i < FSIZE; i++) if (prev[i]) g.cfb[i / FW][i % FW] = C_DKGRAY;
      }
      const uint8_t* cur = buf + curF * FSIZE;
      for (int i = 0; i < FSIZE; i++) if (cur[i]) g.cfb[i / FW][i % FW] = cur[i];
    }
    if (!playing) g.cfbFrame(cx - 1, cy - 1, 4, 4, C_WHITE);
    // Compact bottom timeline & ink palette bar
    for (int f = 0; f < maxFrames; f++) {
      int fx = 4 + f * 5;
      bool cur = (f == curF);
      g.cfbRect(fx, 103, 3, cur ? 4 : 2, cur ? C_CYAN : C_GRAY);
    }
    for (int c = 2; c < 16; c++) {
      int sx = 90 + (c - 2) * 5;
      g.cfbRect(sx, 103, 4, 4, (uint8_t)c);
      if (c == inkCol) g.cfbFrame(sx - 1, 102, 6, 6, C_WHITE);
    }
    char hdr[28];
    snprintf(hdr, sizeof(hdr), "F%d/%d %s", curF + 1, maxFrames, playing ? "PLAY" : "DRAW");
    g.flushCfb(PAL16, 16, hdr, "A:Drw B:F+ U/D+B:Ply/Col", &ctx.juice);
  }
};

// =====================================================================
//  13. CONWAY GAME OF LIFE (HEAP-SCOPED)
// =====================================================================
class LifeApp : public IApp {
public:
  static constexpr int GW = 32, GH = 20;
  uint8_t cur[GH][GW] = {}, nxt[GH][GW] = {};
  bool running = true;
  uint32_t lastStep = 0;

  void seedGliders() {
    memset(cur, 0, sizeof(cur));
    for (int y = 0; y < GH; y++)
      for (int x = 0; x < GW; x++)
        cur[y][x] = (random(0, 4) == 0) ? 1 : 0;
  }
  void init(AppContext& /*ctx*/) override { seedGliders(); running = true; lastStep = millis(); }
  AppResult update(AppContext& ctx, float /*dt*/) override {
    if (ctx.in.pressedB()) { seedGliders(); ctx.cue(CueType::SELECT); }
    if (ctx.in.pressedA()) { running = !running; }
    if (running && millis() - lastStep >= 110) {
      lastStep = millis();
      for (int y = 0; y < GH; y++) {
        for (int x = 0; x < GW; x++) {
          int nb = 0;
          for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
              if (dx || dy) nb += cur[(y + dy + GH) % GH][(x + dx + GW) % GW];
          nxt[y][x] = (nb == 3 || (cur[y][x] && nb == 2)) ? 1 : 0;
        }
      }
      memcpy(cur, nxt, sizeof(cur));
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.clearBuffer();
    for (int y = 0; y < GH; y++)
      for (int x = 0; x < GW; x++)
        if (cur[y][x]) { g.setDrawColor(C_GREEN); g.drawBox(x * 4, 8 + y * 3, 3, 2); }
    g.setDrawColor(C_WHITE); g.setFont(FONT_ID_UI);
    g.drawStr(2, 7, running ? "A:Pause  B:Seed" : "PAUSED  B:Seed");
    g.sendBuffer(&ctx.juice);
  }
};

// =====================================================================
//  14. DICE & COIN RNG STUDIO
// =====================================================================
class DiceApp : public IApp {
public:
  int mode = 1; // 0=Coin, 1=d6, 2=d20
  int val = 6;
  float rollAnim = 0.0f;

  void init(AppContext& /*ctx*/) override { mode = 1; val = 6; rollAnim = 0.0f; }
  AppResult update(AppContext& ctx, float dt) override {
    if (ctx.in.pressedB()) return AppResult::EXIT;
    if (ctx.in.dirPressedX() != 0) { mode = (mode + 1) % 3; ctx.cue(CueType::MOVE); }
    if (ctx.in.pressedA()) { rollAnim = 0.45f; ctx.cue(CueType::SELECT, 160, 120); }
    if (rollAnim > 0.0f) {
      rollAnim -= dt;
      val = (mode == 0) ? (int)random(0, 2) : (int)random(1, (mode == 1) ? 7 : 21);
      if (rollAnim <= 0.0f) ctx.cue(CueType::POWERUP, 160, 120);
    }
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.hdClear(col::BG_DARK, col::BG_VOID);
    static const char* const MN[3] = { "COIN FLIP", "6-SIDED DIE", "D20 ROLL" };
    g.hdText(160, 56, 2, col::CYAN, MN[mode], true);
    g.hdRoundRect(95, 76, 130, 96, 14, col::SURFACE);
    g.hdFrame(95, 76, 130, 96, 14, col::GOLD);
    char txt[16];
    if (mode == 0) snprintf(txt, sizeof(txt), "%s", val ? "HEADS" : "TAILS");
    else snprintf(txt, sizeof(txt), "%d", val);
    g.hdText(160, 134, 3, col::WHITE, txt, true);
    g.hdText(160, 214, 0, col::MUTED, "A:Roll  Left/Right:Mode  B:Exit", true);
    g.hdFlush(true, &ctx.juice);
  }
};

// =====================================================================
//  15. SCREEN TORCH (CLEAN CONTRAST RESTORE ON EXIT / PAUSE!)
// =====================================================================
class TorchApp : public IApp {
public:
  uint8_t colorIdx = 0;

  void init(AppContext& ctx) override {
    colorIdx = 0;
    ctx.gfx.setContrast(255); // Pulls pin BL HIGH cleanly with zero PWM flicker
  }
  AppResult update(AppContext& ctx, float /*dt*/) override {
    if (ctx.in.pressedB()) {
      ctx.gfx.setContrast(ctx.store.cfg.brightness);
      return AppResult::EXIT;
    }
    if (ctx.in.pressedA()) colorIdx = (uint8_t)((colorIdx + 1) % 3);
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    uint16_t c = (colorIdx == 0) ? col::WHITE : ((colorIdx == 1) ? col::RED : col::CYAN);
    ctx.gfx.hdClear(c, c);
    ctx.gfx.hdText(160, 224, 0, col::BG_VOID, "A:Color   B:Exit (Restores Brightness)", true, false);
    ctx.gfx.hdFlush(false, nullptr);
  }
  void cleanup(AppContext& ctx) override {
    ctx.gfx.setContrast(ctx.store.cfg.brightness);
  }
};

IApp* createClockApp()     { return new ClockApp(); }
IApp* createStopwatchApp() { return new StopwatchApp(); }
IApp* createPomodoroApp()  { return new PomodoroApp(); }
IApp* createWifiScanApp()  { return new WifiScanApp(); }
IApp* createMetronomeApp() { return new MetronomeApp(); }
IApp* createMorseApp()     { return new MorseApp(); }
IApp* createPetApp()       { return new PetApp(); }
IApp* createSandApp()      { return new SandApp(); }
IApp* createFractalsApp()  { return new FractalsApp(); }
IApp* createSketchpadApp() { return new SketchpadApp(); }
IApp* createFlipbookApp()  { return new FlipbookApp(); }
IApp* createLifeApp()      { return new LifeApp(); }
IApp* createDiceApp()      { return new DiceApp(); }
IApp* createTorchApp()     { return new TorchApp(); }
