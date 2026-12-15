#pragma once
#include <Arduino.h>
#include <stdint.h>
#include <vector>
#include "pins.h"
#include "../gfx/colors.h"
#include "../gfx/assets.h"
#include "../gfx/juice.h"
#ifndef HOST_TFT_EMU
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "esp_heap_caps.h"
#endif

// Backward-friendly font IDs for classic 128x64 games (rendered AA at 320x216!)
enum TftFontId : int {
  FONT_ID_MICRO    = 1, // ~4x6 / 5x7 crisp micro
  FONT_ID_SMALL    = 2, // 5x7
  FONT_ID_UI       = 3, // 6x10 -> FONT_UI
  FONT_ID_HEAD     = 4, // helvB08 -> FONT_UI
  FONT_ID_SUBHEAD  = 5, // helvB10 -> FONT_DISPLAY
  FONT_ID_TITLE    = 6, // helvB12 -> FONT_DISPLAY
  FONT_ID_BIG_NUM  = 7, // logisoso22 -> FONT_HERO
  FONT_ID_HERO_NUM = 8, // logisoso28 -> FONT_HERO
  FONT_ID_HERO     = 9
};

#ifndef U8G2_DRAW_UPPER_RIGHT
#define U8G2_DRAW_UPPER_RIGHT 0x01
#define U8G2_DRAW_UPPER_LEFT  0x02
#define U8G2_DRAW_LOWER_LEFT  0x04
#define U8G2_DRAW_LOWER_RIGHT 0x08
#define U8G2_DRAW_ALL (U8G2_DRAW_UPPER_RIGHT | U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_LOWER_RIGHT | U8G2_DRAW_LOWER_LEFT)
#endif

// Compatibility aliases so migrated classic code doesn't need raw magic numbers
static constexpr int u8g2_font_4x6_tf       = FONT_ID_MICRO;
static constexpr int u8g2_font_5x7_tf       = FONT_ID_SMALL;
static constexpr int u8g2_font_6x10_tf      = FONT_ID_UI;
static constexpr int u8g2_font_helvB08_tr   = FONT_ID_HEAD;
static constexpr int u8g2_font_helvB10_tr   = FONT_ID_SUBHEAD;
static constexpr int u8g2_font_helvB12_tr   = FONT_ID_TITLE;
static constexpr int u8g2_font_logisoso22_tn= FONT_ID_BIG_NUM;
static constexpr int u8g2_font_logisoso28_tn= FONT_ID_HERO_NUM;
static constexpr int u8g2_font_logisoso28_tr= FONT_ID_HERO;

#ifdef HOST_TFT_EMU
extern void (*g_on_tft_flush)(const uint16_t fb[240][320]);
extern uint32_t g_spi_bytes_pushed;
extern void (*g_on_spi_wire_bytes)(int x, int y, int w, int h, const uint8_t* wire, uint32_t bytes);
#endif

struct HdTextItem {
  int16_t px, py;
  uint8_t fontIdx;
  uint8_t colIdx;
  char    txt[32];
};

enum HdCmdType : uint8_t {
  HD_RECT = 0,
  HD_RRECT,
  HD_FRAME,
  HD_HLINE,
  HD_VLINE,
  HD_TEXT,
  HD_DISC,
  HD_SPR,
  HD_UIART
};

struct HdCmd {
  HdCmdType       type = HD_RECT;
  int16_t         x = 0, y = 0, w = 0, h = 0, r = 0;
  uint16_t        col = 0;
  uint8_t         fontIdx = 2;
  bool            center = false;
  bool            shadow = true;
  char            txt[48] = "";
  const uint8_t*  sprData = nullptr;
  const uint16_t* sprPal  = nullptr;
  const UiArtAsset* uiArt = nullptr;
  uint8_t         sprScale = 1;
};

class Display {
public:
  // Shared classic (128x64) & HD color (160x108) framebuffers
  uint8_t  lfb[hw::LFB_H][hw::LFB_W]      = {};
  uint8_t  prevLfb[hw::LFB_H][hw::LFB_W]  = {};
  uint8_t  cfb[hw::CFB_H][hw::CFB_W]      = {};
  uint32_t hdRowHash[hw::LFB_H]           = {};
  uint32_t prevHdHash[hw::LFB_H]          = {};

  std::vector<HdTextItem> hdTexts;
  std::vector<HdCmd>      hdCmds;

  // Theme, top-bar HUD state, backdrop & status indicators
  ColorTheme theme = themeById(0);
  const GameBackdrop* activeBg = nullptr;
  bool     scanlines = false;
  bool     ipsInvert = false;
  uint8_t  spiMHz    = 40;
  uint8_t  lastBrightness = 220;

  char     bannerTitle[28] = "GAME BOX S3";
  char     bannerSub[24]   = "v11.5";
  uint32_t hudCoins        = 80;
  bool     hudBtnA         = false;
  bool     hudBtnB         = false;
  bool     hudP2Active     = false;
  bool     hudApActive     = false;
  bool     hudBatPresent   = false;
  uint8_t  hudBatPct       = 100;
  bool     chromeDirty     = true;
  bool     serialDumping   = false;

  uint32_t toastUntil      = 0;
  char     toastText[32]   = "";

  uint16_t hdBgTop = col::BG_DARK;
  uint16_t hdBgBot = col::BG_VOID;

  bool begin();
  void setSpiMHz(uint8_t mhz);
  void setContrast(uint8_t val);
  void sleepDisplay();
  void setIpsInvert(bool inv);
  void showToast(const char* txt, uint32_t ms = 2400);
  void setBackdrop(const GameBackdrop* bg);
  void setTheme(const ColorTheme& t, const char* title = nullptr, const char* sub = nullptr);
  void setHudStatus(uint32_t coins, bool btnA, bool btnB, bool p2Active, bool apActive);
  void setBatStatus(bool present, uint8_t pct);
  void forceFullRedraw();
  void beginSerialDump();
  void finishSerialDump();
  bool isSerialDumping() const { return serialDumping; }

  // AA Font helpers
  static int measureAA(const TftFont& f, const char* s);
  static const TftFont& fontByIdx(uint8_t idx);

  // Classic 128x64 drawing API (fast & sharp on 320x216 + juice + AA overlay)
  void clearBuffer();
  void setDrawColor(uint8_t c) { drawCol = c; }
  void setFont(int f) { fontId = f; }
  void drawPixel(int x, int y);
  void drawHLine(int x, int y, int w);
  void drawVLine(int x, int y, int h);
  void drawBox(int x, int y, int w, int h);
  void drawFrame(int x, int y, int w, int h);
  void drawRFrame(int x, int y, int w, int h, int r);
  void drawLine(int x0, int y0, int x1, int y1);
  void drawCircle(int x0, int y0, int rad, uint8_t opt = U8G2_DRAW_ALL);
  void drawDisc(int x0, int y0, int rad, uint8_t opt = U8G2_DRAW_ALL);
  void drawSprite(int x, int y, int w, int h, const uint8_t* data, bool flipX = false);
  int  drawStr(int x, int y, const char* s);
  void drawTextAligned(int x, int y, const char* s, bool rightAlign = false);
  int  getStrWidth(const char* s) const;
  void sendBuffer(const Juice* juice = nullptr, bool dualBar = false, uint32_t dualHeldMs = 0);

  // Unified 160x108 -> 320x216 HD color pipeline (exact 2x2 integer scale)
  void clearCfb(uint8_t colIdx = 0);
  void cfbPixel(int x, int y, uint8_t colIdx);
  void cfbRect(int x, int y, int w, int h, uint8_t colIdx);
  void cfbFrame(int x, int y, int w, int h, uint8_t colIdx);
  void cfbLine(int x0, int y0, int x1, int y1, uint8_t colIdx);
  void cfbDisc(int cx, int cy, int r, uint8_t colIdx);
  void cfbSprite(int x, int y, const uint8_t* spr, uint8_t w, uint8_t h,
                 uint8_t transIdx = 0xFF, uint8_t scale = 1, bool flipX = false);
  void flushCfb(const uint16_t* pal, uint8_t palLen,
                const char* hudL, const char* hudR,
                const Juice* juice = nullptr,
                bool dualBarActive = false, uint32_t dualHeldMs = 0,
                const char* badgeTxt = nullptr, uint16_t badgeBg = 0,
                int livesBadge = -1);

  // Native 320x240 Studio HD Command Pipeline (OS UI / Pause / Calibration / Portal)
  void hdClear(uint16_t topCol = col::BG_DARK, uint16_t botCol = col::BG_VOID);
  void hdRect(int x, int y, int w, int h, uint16_t col565);
  void hdRoundRect(int x, int y, int w, int h, int r, uint16_t col565);
  void hdFrame(int x, int y, int w, int h, int r, uint16_t col565);
  void hdHLine(int x, int y, int w, uint16_t col565);
  void hdVLine(int x, int y, int h, uint16_t col565);
  void hdDisc(int cx, int cy, int r, uint16_t col565);
  void hdText(int x, int y, uint8_t fontIdx, uint16_t col565, const char* s, bool center = false, bool shadow = true);
  void hdSprite(int x, int y, int w, int h, const uint8_t* data, const uint16_t* pal, uint8_t scale = 2);
  void hdUiArt(int x, int y, const UiArtAsset& art, uint8_t scale = 1);
  void hdFlush(bool withTopBar = true, const Juice* juice = nullptr);

#ifdef HOST_TFT_EMU
  uint16_t tft[hw::TFT_H][hw::TFT_W] = {};
  uint16_t dmaBufStorage[2][hw::TFT_W * hw::TFT_STRIP_H] = {};
#endif

private:
  static inline uint16_t toSpi(uint16_t c) { return (uint16_t)((c >> 8) | (c << 8)); }
  static inline uint16_t fromSpi(uint16_t s) { return (uint16_t)((s >> 8) | (s << 8)); }

  void waitDma();
  void sendCmd(uint8_t cmd);
  void sendDataByte(uint8_t b);
  void sendDataBuf(const uint8_t* data, size_t len);
  void pushWindow(int x, int y, int w, int h, const uint16_t* spiPixels);
  void setupBacklightPwm(bool attach);

  void stripFillRect(int sw, int sh, int x, int y, int w, int h, uint16_t col565);
  void stripRoundRect(int sw, int sh, int x, int y, int w, int h, int r, uint16_t col565);
  void stripRoundFrame(int sw, int sh, int x, int y, int w, int h, int r, uint16_t col565);
  void stripDisc(int sw, int sh, int cx, int cy, int r, uint16_t col565);
  void stripTextAA(int sw, int sh, int x, int baseY, const TftFont& f, const char* s, uint16_t fg565, bool shadow);
  void drawTopBar(bool force = false);
  void renderJuiceStripOverlay(int byTft, int sh, const Juice* juice, bool applyScan);

  void drawCircleSection(int x, int y, int x0, int y0, uint8_t opt);
  void drawDiscSection(int x, int y, int x0, int y0, uint8_t opt);
  void renderLfbStripRow(int tileRow, uint16_t* dstRowBuf, int shakeX);

  uint16_t* dmaBuf[2]  = { nullptr, nullptr };
  uint16_t* stripBuf   = nullptr;
  uint8_t   dmaIdx     = 0;
  bool      dmaPending = false;
  bool      spiReady   = false;
  bool      blAttached = false;
#ifndef HOST_TFT_EMU
  spi_device_handle_t spiDev   = nullptr;
  spi_transaction_t   dmaTrans = {};
#endif

  uint8_t  drawCol   = 1;
  int      fontId    = FONT_ID_UI;
  uint32_t lastCoins = 0xFFFFFFFFUL;
  bool     lastA = false, lastB = false, lastP2 = false, lastAp = false;
  bool     lastBatPresent = false;
  uint8_t  lastBatPct = 255;

  uint32_t prevCfbStripHash[9]  = {};
  bool     prevCfbStripValid[9] = {};
  uint32_t prevHdStripHash[10]  = {};
  bool     prevHdStripValid[10] = {};
};
