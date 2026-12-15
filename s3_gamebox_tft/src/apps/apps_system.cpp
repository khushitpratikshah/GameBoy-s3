#include "apps_system.h"
#include "../hw/display.h"
#include "../hw/input.h"
#include "../hw/battery.h"
#include "../hw/haptic.h"
#include "../core/storage.h"
#include "../gfx/colors.h"
#include "../net/wifi_portal.h"
#include <Arduino.h>
#include <stdio.h>

class WifiPortalApp : public IApp {
public:
  bool exitReq = false;

  void init(AppContext& ctx) override {
    exitReq = false;
    portal::startPortal(ctx.store, ctx.in, 53);
    ctx.cue(CueType::SELECT);
  }

  AppResult update(AppContext& ctx, float /*dt*/) override {
    if (ctx.in.pressedB()) {
      ctx.cue(CueType::BACK);
      return AppResult::EXIT;
    }
    if (ctx.in.pressedA()) {
      if (portal::isApActive()) {
        portal::stopPortal();
        ctx.cue(CueType::BACK);
      } else {
        portal::startPortal(ctx.store, ctx.in, 53);
        ctx.cue(CueType::SELECT);
      }
    }
    return exitReq ? AppResult::EXIT : AppResult::RUNNING;
  }

  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    g.hdClear(col::BG_DARK, col::BG_VOID);
    g.hdRoundRect(12, 32, 296, 198, 8, col::SURFACE);
    g.hdFrame(12, 32, 296, 198, 8, portal::isApActive() ? col::CYAN : col::BORDER);

    g.hdText(160, 52, 2, portal::isApActive() ? col::CYAN : col::MUTED,
             portal::isApActive() ? "WI-FI PORTAL ONLINE" : "WI-FI PORTAL STOPPED", true);
    g.hdHLine(24, 58, 272, col::BORDER);

    char l1[40], l2[40], l3[40], l4[48];
    snprintf(l1, sizeof(l1), "SSID: %s   PASS: %s", portal::AP_SSID, portal::AP_PASS);
    snprintf(l2, sizeof(l2), "Open Browser -> http://%s", portal::ipString());
    snprintf(l3, sizeof(l3), "Stations: %u   2P Pad: %s",
             (unsigned)portal::clientCount(), ctx.in.p2.active ? "ACTIVE" : "Idle");
    snprintf(l4, sizeof(l4), "Event: %s", portal::lastEvent());

    g.hdRoundRect(24, 68, 272, 92, 6, col::CARD);
    g.hdText(34, 88,  1, col::WHITE, l1, false);
    g.hdText(34, 108, 1, col::CYAN,  l2, false);
    g.hdText(34, 128, 1, ctx.in.p2.active ? col::GREEN : col::GOLD, l3, false);
    g.hdText(34, 148, 0, col::MUTED, l4, false);

    g.hdText(160, 182, 0, col::WHITE,
             "[B] Back (keeps AP running for 2P)  |  [A] Toggle AP Off/On", true);
    g.hdText(160, 200, 0, col::MUTED,
             "Clock Sync - Home Wi-Fi NVS - JSON Backup - 2P Pad", true);
    g.hdFlush(true, &ctx.juice);
  }
};

class HwDiagnosticsApp : public IApp {
public:
  uint8_t page = 0;

  void init(AppContext& /*ctx*/) override { page = 0; }

  AppResult update(AppContext& ctx, float /*dt*/) override {
    if (ctx.in.pressedB()) {
      ctx.cue(CueType::BACK);
      return AppResult::EXIT;
    }
    if (ctx.in.pressedA() || ctx.in.dirPressedX() != 0) {
      page = (uint8_t)((page + 1) & 1);
      ctx.cue(CueType::SELECT);
    }
    if (ctx.in.dirPressedY() < 0) {
      ctx.haptic.pulse(255, 110, 40, 2);
      ctx.juice.addFlash(col::GOLD, 120, 3);
    }
    return AppResult::RUNNING;
  }

  void render(AppContext& ctx) override {
    Display& g = ctx.gfx;
    const Input& in = ctx.in;
    g.hdClear(col::BG_DARK, col::BG_VOID);

    if (page == 0) {
      g.hdRoundRect(10, 30, 300, 200, 8, col::SURFACE);
      g.hdFrame(10, 30, 300, 200, 8, col::CYAN);
      g.hdText(20, 48, 2, col::CYAN, "HARDWARE + HAPTIC + BAT", false);
      g.hdHLine(18, 54, 284, col::BORDER);

      char a1[48], a2[48], b1[48], n1[48], bat1[52];
      snprintf(a1, sizeof(a1), "RAW X:%4u  SPREAD:%4u", (unsigned)in.rawAdcX(), (unsigned)in.adcSpreadX());
      snprintf(a2, sizeof(a2), "RAW Y:%4u  SPREAD:%4u", (unsigned)in.rawAdcY(), (unsigned)in.adcSpreadY());
      snprintf(n1, sizeof(n1), "NORM (%+.2f, %+.2f)  DIR (%+d, %+d)",
               (double)in.axisX(), (double)in.axisY(), (int)in.joyX(), (int)in.joyY());
      snprintf(b1, sizeof(b1), "BTN A:%d B:%d SW:%d | SPI:%uMHz",
               in.downA() ? 1 : 0, in.downB() ? 1 : 0, in.downSW() ? 1 : 0, (unsigned)g.spiMHz);
      if (ctx.bat && ctx.bat->isPresent()) {
        snprintf(bat1, sizeof(bat1), "BAT GPIO1: %.2fV (%u%%)  sp:%umV",
                 (double)ctx.bat->millivolts() / 1000.0, (unsigned)ctx.bat->percent(), (unsigned)ctx.bat->spreadMv());
      } else {
        snprintf(bat1, sizeof(bat1), "BAT GPIO1: Not wired (ADC:%umV sp:%u)",
                 ctx.bat ? (unsigned)ctx.bat->rawAdcMv() : 0U, ctx.bat ? (unsigned)ctx.bat->spreadMv() : 0U);
      }

      g.hdText(20, 74,  1, col::WHITE, a1, false);
      g.hdText(20, 92,  1, col::WHITE, a2, false);
      g.hdText(20, 110, 1, col::CYAN,  n1, false);
      g.hdText(20, 128, 1, col::GOLD,  b1, false);
      g.hdText(20, 146, 0, (ctx.bat && ctx.bat->isPresent()) ? col::GREEN : col::MUTED, bat1, false);
      g.hdText(20, 166, 0, in.stickSuspect() ? col::RED : col::GREEN,
               in.stickSuspect() ? "STICK GUARD: FLOATING BLOCKED" : "STICK GUARD: CLEAN SIGNAL", false);

      // Visual crosshair with centered bullseye reference
      g.hdRoundRect(236, 62, 62, 62, 6, col::CARD);
      g.hdFrame(236, 62, 62, 62, 6, col::BORDER);
      g.hdHLine(241, 93, 52, col::BORDER);
      g.hdVLine(267, 67, 52, col::BORDER);
      g.hdFrame(261, 87, 12, 12, 6, col::BORDER);
      int dx = constrain((int)(in.axisX() * 24.0f), -24, 24);
      int dy = constrain((int)(in.axisY() * 24.0f), -24, 24);
      g.hdDisc(267 + dx, 93 + dy, 5, col::CYAN);

      g.hdText(160, 214, 0, col::CYAN, "[Up] Buzz Motor  [A] Panel RGB  [B] Exit", true);
    } else {
      // RGB565 Gradient & Primary Verification Screen (verify no double byte-swap bug!)
      for (int i = 0; i < 32; i++) {
        uint8_t v = (uint8_t)(i * 8);
        g.hdRect(16 + i * 9, 44, 9, 32, rgb565(v, 0, 0));
        g.hdRect(16 + i * 9, 80, 9, 32, rgb565(0, v, 0));
        g.hdRect(16 + i * 9, 116, 9, 32, rgb565(0, 0, v));
        g.hdRect(16 + i * 9, 152, 9, 32, rgb565(v, v, v));
      }
      g.hdText(160, 206, 1, col::WHITE, "Smooth R / G / B / Gray Gradients (Single Byte-Swap)", true);
      g.hdText(160, 224, 0, col::CYAN, "[A] Sensor Diag   [B] Exit", true);
    }
    g.hdFlush(true, &ctx.juice);
  }
};

class PlaceholderApp : public IApp {
public:
  const char* t;
  const char* n;
  PlaceholderApp(const char* title, const char* note) : t(title), n(note) {}
  void init(AppContext& /*ctx*/) override {}
  AppResult update(AppContext& ctx, float /*dt*/) override {
    if (ctx.in.pressedB() || ctx.in.pressedA()) return AppResult::EXIT;
    return AppResult::RUNNING;
  }
  void render(AppContext& ctx) override {
    ctx.gfx.hdClear(col::BG_DARK, col::BG_VOID);
    ctx.gfx.hdRoundRect(24, 54, 272, 132, 8, col::SURFACE);
    ctx.gfx.hdFrame(24, 54, 272, 132, 8, col::CYAN);
    ctx.gfx.hdText(160, 96, 2, col::CYAN, t, true);
    ctx.gfx.hdText(160, 128, 1, col::WHITE, n, true);
    ctx.gfx.hdText(160, 160, 0, col::MUTED, "Press A or B to return", true);
    ctx.gfx.hdFlush(true, &ctx.juice);
  }
};

IApp* createPortalApp()      { return new WifiPortalApp(); }
IApp* createDiagnosticsApp() { return new HwDiagnosticsApp(); }
IApp* createPlaceholderApp(const char* title, const char* note) {
  return new PlaceholderApp(title, note);
}
