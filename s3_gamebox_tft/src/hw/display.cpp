#include "display.h"
#include <algorithm>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifdef HOST_TFT_EMU
void (*g_on_tft_flush)(const uint16_t fb[240][320]) = nullptr;
uint32_t g_spi_bytes_pushed = 0;
void (*g_on_spi_wire_bytes)(int x, int y, int w, int h, const uint8_t* wire, uint32_t bytes) = nullptr;
#endif

static uint32_t hashStripWords(const uint16_t* p, size_t pixels) {
  const uint32_t* w = (const uint32_t*)p;
  size_t nw = pixels >> 1;
  uint32_t h = 2166136261UL;
  for (size_t i = 0; i < nw; i++) {
    h ^= w[i];
    h *= 16777619UL;
  }
  return h;
}

static uint32_t hashRow64(const uint8_t* p, size_t n) {
  uint32_t h = 2166136261UL;
  for (size_t i = 0; i < n; i++) {
    h ^= p[i];
    h *= 16777619UL;
  }
  return h;
}

const TftFont& Display::fontByIdx(uint8_t idx) {
  switch (idx) {
    case 0:  return FONT_MICRO;
    case 1:  return FONT_UI;
    case 2:  return FONT_DISPLAY;
    default: return FONT_HERO;
  }
}

int Display::measureAA(const TftFont& f, const char* s) {
  if (!s) return 0;
  int w = 0;
  for (const char* p = s; *p; p++) {
    unsigned char ch = (unsigned char)*p;
    if (ch < f.first || ch > f.last) ch = '?';
    TftGlyph g;
    memcpy_P(&g, &f.glyphs[ch - f.first], sizeof(g));
    w += g.adv;
  }
  return w;
}

void Display::setupBacklightPwm(bool attach) {
#ifdef HOST_TFT_EMU
  blAttached = attach;
#else
  if (attach && !blAttached) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
    ledcAttach(hw::PIN_TFT_BL, 20000, 8);
#else
    ledcSetup(0, 20000, 8);
    ledcAttachPin(hw::PIN_TFT_BL, 0);
#endif
    blAttached = true;
  } else if (!attach && blAttached) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
    ledcDetach(hw::PIN_TFT_BL);
#else
    ledcDetachPin(hw::PIN_TFT_BL);
#endif
    pinMode(hw::PIN_TFT_BL, OUTPUT);
    blAttached = false;
  }
#endif
}

void Display::waitDma() {
  if (!dmaPending) return;
#ifndef HOST_TFT_EMU
  spi_transaction_t* ret = nullptr;
  spi_device_get_trans_result(spiDev, &ret, portMAX_DELAY);
  digitalWrite(hw::PIN_TFT_CS, HIGH);
#endif
  dmaPending = false;
}

void Display::sendCmd(uint8_t cmd) {
  waitDma();
#ifndef HOST_TFT_EMU
  digitalWrite(hw::PIN_TFT_CS, LOW);
  digitalWrite(hw::PIN_TFT_DC, LOW);
  spi_transaction_t t = {};
  t.length = 8;
  t.flags = SPI_TRANS_USE_TXDATA;
  t.tx_data[0] = cmd;
  spi_device_polling_transmit(spiDev, &t);
  digitalWrite(hw::PIN_TFT_CS, HIGH);
#else
  (void)cmd;
#endif
}

void Display::sendDataByte(uint8_t b) {
  waitDma();
#ifndef HOST_TFT_EMU
  digitalWrite(hw::PIN_TFT_CS, LOW);
  digitalWrite(hw::PIN_TFT_DC, HIGH);
  spi_transaction_t t = {};
  t.length = 8;
  t.flags = SPI_TRANS_USE_TXDATA;
  t.tx_data[0] = b;
  spi_device_polling_transmit(spiDev, &t);
  digitalWrite(hw::PIN_TFT_CS, HIGH);
#else
  (void)b;
#endif
}

void Display::sendDataBuf(const uint8_t* data, size_t len) {
  if (!data || !len) return;
  waitDma();
#ifndef HOST_TFT_EMU
  digitalWrite(hw::PIN_TFT_CS, LOW);
  digitalWrite(hw::PIN_TFT_DC, HIGH);
  spi_transaction_t t = {};
  t.length = len * 8;
  t.tx_buffer = data;
  spi_device_polling_transmit(spiDev, &t);
  digitalWrite(hw::PIN_TFT_CS, HIGH);
#else
  (void)data; (void)len;
#endif
}

void Display::pushWindow(int x, int y, int w, int h, const uint16_t* spiPixels) {
  if (!spiPixels || w <= 0 || h <= 0) return;
#ifndef HOST_TFT_EMU
  if (serialDumping) {
    uint8_t sh[10] = {
      'S', 'T',
      (uint8_t)(x & 0xFF), (uint8_t)(x >> 8),
      (uint8_t)(y & 0xFF), (uint8_t)(y >> 8),
      (uint8_t)(w & 0xFF), (uint8_t)(w >> 8),
      (uint8_t)(h & 0xFF), (uint8_t)(h >> 8)
    };
    Serial.write(sh, 10);
    size_t n = (size_t)w * (size_t)h;
    size_t i = 0;
    while (i < n) {
      uint16_t c = spiPixels[i];
      uint8_t run = 1;
      while (run < 255 && (i + run) < n && spiPixels[i + run] == c) run++;
      uint8_t pkt[3] = { run, (uint8_t)(c & 0xFF), (uint8_t)(c >> 8) };
      Serial.write(pkt, 3);
      i += run;
    }
  }
#endif
#ifdef HOST_TFT_EMU
  uint32_t bytes = (uint32_t)w * (uint32_t)h * 2U;
  g_spi_bytes_pushed += bytes;
  if (g_on_spi_wire_bytes) {
    g_on_spi_wire_bytes(x, y, w, h, (const uint8_t*)spiPixels, bytes);
  }
  for (int row = 0; row < h; row++) {
    int py = y + row;
    if (py < 0 || py >= hw::TFT_H) continue;
    for (int col = 0; col < w; col++) {
      int px = x + col;
      if (px < 0 || px >= hw::TFT_W) continue;
      tft[py][px] = fromSpi(spiPixels[row * w + col]);
    }
  }
  if (spiPixels == stripBuf) {
    dmaIdx ^= 1;
    stripBuf = dmaBuf[dmaIdx];
  }
#else
  if (!spiReady || !spiDev) return;
  waitDma();
  digitalWrite(hw::PIN_TFT_CS, LOW);

  // Column Address Set (0x2A)
  digitalWrite(hw::PIN_TFT_DC, LOW);
  spi_transaction_t tc = {};
  tc.length = 8;
  tc.flags = SPI_TRANS_USE_TXDATA;
  tc.tx_data[0] = 0x2A;
  spi_device_polling_transmit(spiDev, &tc);

  digitalWrite(hw::PIN_TFT_DC, HIGH);
  spi_transaction_t td = {};
  td.length = 32;
  td.flags = SPI_TRANS_USE_TXDATA;
  td.tx_data[0] = (uint8_t)((x) >> 8);
  td.tx_data[1] = (uint8_t)((x) & 0xFF);
  td.tx_data[2] = (uint8_t)((x + w - 1) >> 8);
  td.tx_data[3] = (uint8_t)((x + w - 1) & 0xFF);
  spi_device_polling_transmit(spiDev, &td);

  // Page Address Set (0x2B)
  digitalWrite(hw::PIN_TFT_DC, LOW);
  tc.tx_data[0] = 0x2B;
  spi_device_polling_transmit(spiDev, &tc);

  digitalWrite(hw::PIN_TFT_DC, HIGH);
  td.tx_data[0] = (uint8_t)((y) >> 8);
  td.tx_data[1] = (uint8_t)((y) & 0xFF);
  td.tx_data[2] = (uint8_t)((y + h - 1) >> 8);
  td.tx_data[3] = (uint8_t)((y + h - 1) & 0xFF);
  spi_device_polling_transmit(spiDev, &td);

  // Memory Write (0x2C) + Async Double-Buffered DMA Pixel Payload
  digitalWrite(hw::PIN_TFT_DC, LOW);
  tc.tx_data[0] = 0x2C;
  spi_device_polling_transmit(spiDev, &tc);

  digitalWrite(hw::PIN_TFT_DC, HIGH);
  memset(&dmaTrans, 0, sizeof(dmaTrans));
  dmaTrans.length = (size_t)w * (size_t)h * 16U;
  dmaTrans.tx_buffer = spiPixels;
  if (spi_device_queue_trans(spiDev, &dmaTrans, portMAX_DELAY) == ESP_OK) {
    dmaPending = true;
  } else {
    digitalWrite(hw::PIN_TFT_CS, HIGH);
  }

  if (spiPixels == stripBuf) {
    dmaIdx ^= 1;
    stripBuf = dmaBuf[dmaIdx];
  }
#endif
}

bool Display::begin() {
  pinMode(hw::PIN_TFT_CS, OUTPUT);  digitalWrite(hw::PIN_TFT_CS, HIGH);
  pinMode(hw::PIN_TFT_DC, OUTPUT);  digitalWrite(hw::PIN_TFT_DC, HIGH);
  pinMode(hw::PIN_TFT_RST, OUTPUT); digitalWrite(hw::PIN_TFT_RST, HIGH);
  pinMode(hw::PIN_TFT_BL, OUTPUT);  digitalWrite(hw::PIN_TFT_BL, LOW);

#ifdef HOST_TFT_EMU
  dmaBuf[0] = dmaBufStorage[0];
  dmaBuf[1] = dmaBufStorage[1];
  memset(tft, 0, sizeof(tft));
#else
  if (!dmaBuf[0]) {
    dmaBuf[0] = (uint16_t*)heap_caps_malloc(hw::TFT_W * hw::TFT_STRIP_H * sizeof(uint16_t),
                                            MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  }
  if (!dmaBuf[1]) {
    dmaBuf[1] = (uint16_t*)heap_caps_malloc(hw::TFT_W * hw::TFT_STRIP_H * sizeof(uint16_t),
                                            MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  }
  if (!dmaBuf[0] || !dmaBuf[1]) return false;

  if (!spiReady) {
    spi_bus_config_t buscfg = {};
    buscfg.mosi_io_num = hw::PIN_TFT_MOSI;
    buscfg.miso_io_num = -1;
    buscfg.sclk_io_num = hw::PIN_TFT_SCK;
    buscfg.quadwp_io_num = -1;
    buscfg.quadhd_io_num = -1;
    buscfg.max_transfer_sz = hw::TFT_W * hw::TFT_STRIP_H * 2 + 64;
    if (spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO) != ESP_OK) {
      return false;
    }
    spi_device_interface_config_t devcfg = {};
    devcfg.clock_speed_hz = (int)spiMHz * 1000000;
    devcfg.mode = 0;
    devcfg.spics_io_num = -1;
    devcfg.queue_size = 4;
    devcfg.flags = SPI_DEVICE_NO_DUMMY;
    if (spi_bus_add_device(SPI2_HOST, &devcfg, &spiDev) != ESP_OK) {
      return false;
    }
    spiReady = true;
  }
#endif

  dmaIdx = 0;
  stripBuf = dmaBuf[0];
  memset(dmaBuf[0], 0, hw::TFT_W * hw::TFT_STRIP_H * sizeof(uint16_t));
  memset(dmaBuf[1], 0, hw::TFT_W * hw::TFT_STRIP_H * sizeof(uint16_t));

  // Hardware reset
  digitalWrite(hw::PIN_TFT_RST, HIGH); delay(5);
  digitalWrite(hw::PIN_TFT_RST, LOW);  delay(20);
  digitalWrite(hw::PIN_TFT_RST, HIGH); delay(120);

  // Full ILI9341 / ILI9341V Initialization Sequence (stable gamma, VCOM & frame timing)
  sendCmd(0x01); delay(120); // SWRESET

  static const uint8_t dCF[3]  = { 0x00, 0xC1, 0x30 };
  static const uint8_t dED[4]  = { 0x64, 0x03, 0x12, 0x81 };
  static const uint8_t dE8[3]  = { 0x85, 0x00, 0x78 };
  static const uint8_t dCB[5]  = { 0x39, 0x2C, 0x00, 0x34, 0x02 };
  static const uint8_t dEA[2]  = { 0x00, 0x00 };
  static const uint8_t dB1[2]  = { 0x00, 0x18 }; // ~79 Hz frame rate
  static const uint8_t dB6[3]  = { 0x08, 0x82, 0x27 };
  static const uint8_t dC5[2]  = { 0x3E, 0x28 };
  static const uint8_t dE0[15] = { 0x0F,0x31,0x2B,0x0C,0x0E,0x08,0x4E,0xF1,0x37,0x07,0x10,0x03,0x0E,0x09,0x00 };
  static const uint8_t dE1[15] = { 0x00,0x0E,0x14,0x03,0x11,0x07,0x31,0xC1,0x48,0x08,0x0F,0x0C,0x31,0x36,0x0F };

  sendCmd(0xCF); sendDataBuf(dCF, sizeof(dCF)); // Power Control B
  sendCmd(0xED); sendDataBuf(dED, sizeof(dED)); // Power-On Sequence
  sendCmd(0xE8); sendDataBuf(dE8, sizeof(dE8)); // Driver Timing A
  sendCmd(0xCB); sendDataBuf(dCB, sizeof(dCB)); // Power Control A
  sendCmd(0xF7); sendDataByte(0x20);            // Pump Ratio Control
  sendCmd(0xEA); sendDataBuf(dEA, sizeof(dEA)); // Driver Timing B
  sendCmd(0xC0); sendDataByte(0x23);            // Power Control 1
  sendCmd(0xC1); sendDataByte(0x10);            // Power Control 2
  sendCmd(0xC5); sendDataBuf(dC5, sizeof(dC5)); // VCOM Control 1
  sendCmd(0xC7); sendDataByte(0x86);            // VCOM Control 2
  sendCmd(0x36); sendDataByte(0x28);            // MADCTL = 0x28 verified landscape
  sendCmd(0x3A); sendDataByte(0x55);            // RGB565 16-bit/px
  sendCmd(0xB1); sendDataBuf(dB1, sizeof(dB1)); // Frame Rate Control
  sendCmd(0xB6); sendDataBuf(dB6, sizeof(dB6)); // Display Function Control
  sendCmd(0xF2); sendDataByte(0x00);            // 3Gamma Disable
  sendCmd(0x26); sendDataByte(0x01);            // Gamma Curve 1
  sendCmd(0xE0); sendDataBuf(dE0, sizeof(dE0)); // Positive Gamma
  sendCmd(0xE1); sendDataBuf(dE1, sizeof(dE1)); // Negative Gamma
  sendCmd(ipsInvert ? 0x21 : 0x20);             // Explicit Inversion Control
  sendCmd(0x11); delay(120);                    // Sleep Out
  sendCmd(0x29); delay(20);                     // Display ON

  forceFullRedraw();
  setContrast(lastBrightness);
  return true;
}

void Display::setContrast(uint8_t val) {
  lastBrightness = val;
  if (val == 0) {
    setupBacklightPwm(false);
    digitalWrite(hw::PIN_TFT_BL, LOW);
    return;
  }
  if (val >= 255) {
    setupBacklightPwm(false);
    digitalWrite(hw::PIN_TFT_BL, HIGH);
    return;
  }
  setupBacklightPwm(true);
#ifndef HOST_TFT_EMU
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
  ledcWrite(hw::PIN_TFT_BL, val);
#else
  ledcWrite(0, val);
#endif
#endif
}

void Display::sleepDisplay() {
  setContrast(0);
  sendCmd(0x28);
  sendCmd(0x10);
  delay(20);
}

void Display::setIpsInvert(bool inv) {
  if (ipsInvert != inv) {
    ipsInvert = inv;
    sendCmd(inv ? 0x21 : 0x20);
  }
}

void Display::showToast(const char* txt, uint32_t ms) {
  if (!txt) return;
  strncpy(toastText, txt, sizeof(toastText) - 1);
  toastText[sizeof(toastText) - 1] = 0;
  toastUntil = millis() + ms;
  chromeDirty = true;
}

void Display::setBackdrop(const GameBackdrop* bg) {
  if (activeBg != bg) {
    activeBg = bg;
    forceFullRedraw();
  }
}

void Display::setTheme(const ColorTheme& t, const char* title, const char* sub) {
  bool changed = (memcmp(&theme, &t, sizeof(ColorTheme)) != 0);
  if (title && strncmp(bannerTitle, title, sizeof(bannerTitle) - 1) != 0) changed = true;
  if (sub && strncmp(bannerSub, sub, sizeof(bannerSub) - 1) != 0) changed = true;
  theme = t;
  if (title) {
    strncpy(bannerTitle, title, sizeof(bannerTitle) - 1);
    bannerTitle[sizeof(bannerTitle) - 1] = 0;
  }
  if (sub) {
    strncpy(bannerSub, sub, sizeof(bannerSub) - 1);
    bannerSub[sizeof(bannerSub) - 1] = 0;
  }
  if (changed) chromeDirty = true;
}

void Display::setSpiMHz(uint8_t mhz) {
  uint8_t target = (mhz >= 80) ? 80 : 40;
  if (spiMHz == target) return;
  spiMHz = target;
#ifndef HOST_TFT_EMU
  if (spiReady && spiDev) {
    waitDma();
    spi_bus_remove_device(spiDev);
    spiDev = nullptr;
    spi_device_interface_config_t devcfg = {};
    devcfg.clock_speed_hz = (int)spiMHz * 1000000;
    devcfg.mode = 0;
    devcfg.spics_io_num = -1;
    devcfg.queue_size = 4;
    devcfg.flags = SPI_DEVICE_NO_DUMMY;
    spi_bus_add_device(SPI2_HOST, &devcfg, &spiDev);
  }
#endif
}

void Display::setBatStatus(bool present, uint8_t pct) {
  hudBatPresent = present;
  hudBatPct = pct;
}

void Display::setHudStatus(uint32_t coins, bool btnA, bool btnB, bool p2Active, bool apActive) {
  hudCoins = coins;
  hudBtnA = btnA;
  hudBtnB = btnB;
  hudP2Active = p2Active;
  hudApActive = apActive;
}

void Display::forceFullRedraw() {
  chromeDirty = true;
  memset(prevLfb, 0xFF, sizeof(prevLfb));
  memset(prevHdHash, 0xFF, sizeof(prevHdHash));
  memset(prevCfbStripValid, 0, sizeof(prevCfbStripValid));
  memset(prevHdStripValid, 0, sizeof(prevHdStripValid));
}

void Display::beginSerialDump() {
  serialDumping = true;
  forceFullRedraw();
#ifndef HOST_TFT_EMU
  Serial.write("\xAA\x55GBF0", 6);
#endif
}

void Display::finishSerialDump() {
  if (!serialDumping) return;
  serialDumping = false;
#ifndef HOST_TFT_EMU
  Serial.write("END!", 4);
  Serial.flush();
#endif
}

// =====================================================================
//  STRIP HELPERS (RGB565 WIRE-ORDER BUFFER)
// =====================================================================

void Display::stripFillRect(int sw, int sh, int x, int y, int w, int h, uint16_t col565) {
  int x0 = std::max(0, x), x1 = std::min(sw, x + w);
  int y0 = std::max(0, y), y1 = std::min(sh, y + h);
  if (x0 >= x1 || y0 >= y1) return;
  uint16_t s = toSpi(col565);
  for (int j = y0; j < y1; j++) {
    uint16_t* row = stripBuf + j * sw;
    for (int i = x0; i < x1; i++) row[i] = s;
  }
}

void Display::stripRoundRect(int sw, int sh, int x, int y, int w, int h, int r, uint16_t col565) {
  if (w <= 0 || h <= 0) return;
  if (r * 2 > w) r = w / 2;
  if (r * 2 > h) r = h / 2;
  if (r <= 0) { stripFillRect(sw, sh, x, y, w, h, col565); return; }
  uint16_t s = toSpi(col565);
  int y0 = std::max(0, y), y1 = std::min(sh, y + h);
  for (int j = y0; j < y1; j++) {
    int inset = 0;
    if (j < y + r) {
      int dy = (y + r) - j;
      inset = r - (int)sqrtf((float)(r * r - dy * dy) + 0.5f);
    } else if (j >= y + h - r) {
      int dy = j - (y + h - r - 1);
      inset = r - (int)sqrtf((float)(r * r - dy * dy) + 0.5f);
    }
    int x0 = std::max(0, x + inset), x1 = std::min(sw, x + w - inset);
    uint16_t* row = stripBuf + j * sw;
    for (int i = x0; i < x1; i++) row[i] = s;
  }
}

void Display::stripRoundFrame(int sw, int sh, int x, int y, int w, int h, int r, uint16_t col565) {
  if (w <= 0 || h <= 0) return;
  if (r * 2 > w) r = w / 2;
  if (r * 2 > h) r = h / 2;
  uint16_t s = toSpi(col565);
  int y0 = std::max(0, y), y1 = std::min(sh, y + h);
  for (int j = y0; j < y1; j++) {
    int inset = 0;
    if (r > 0) {
      if (j < y + r) {
        int dy = (y + r) - j;
        inset = r - (int)sqrtf((float)(r * r - dy * dy) + 0.5f);
      } else if (j >= y + h - r) {
        int dy = j - (y + h - r - 1);
        inset = r - (int)sqrtf((float)(r * r - dy * dy) + 0.5f);
      }
    }
    int lx = x + inset, rx = x + w - inset - 1;
    uint16_t* row = stripBuf + j * sw;
    if (j == y || j == y + h - 1) {
      for (int i = std::max(0, lx); i <= std::min(sw - 1, rx); i++) row[i] = s;
    } else {
      if (lx >= 0 && lx < sw) row[lx] = s;
      if (rx >= 0 && rx < sw) row[rx] = s;
    }
  }
}

void Display::stripDisc(int sw, int sh, int cx, int cy, int r, uint16_t col565) {
  if (r < 0) return;
  uint16_t s = toSpi(col565);
  int y0 = std::max(0, cy - r), y1 = std::min(sh - 1, cy + r);
  for (int j = y0; j <= y1; j++) {
    int dy = j - cy;
    int dx = (int)sqrtf((float)(r * r - dy * dy) + 0.5f);
    int x0 = std::max(0, cx - dx), x1 = std::min(sw - 1, cx + dx);
    uint16_t* row = stripBuf + j * sw;
    for (int i = x0; i <= x1; i++) row[i] = s;
  }
}

void Display::stripTextAA(int sw, int sh, int x, int baseY, const TftFont& f, const char* s, uint16_t fg565, bool shadow) {
  if (!s) return;
  int cx = x;
  uint16_t shCol = rgb565(4, 6, 12);
  for (const char* p = s; *p; p++) {
    unsigned char ch = (unsigned char)*p;
    if (ch < f.first || ch > f.last) ch = '?';
    TftGlyph g;
    memcpy_P(&g, &f.glyphs[ch - f.first], sizeof(g));
    int bitIdx = 0;
    for (int j = 0; j < g.h; j++) {
      int py = baseY + g.yo + j;
      bool inRow = (py >= 0 && py < sh);
      bool inSh = (py + 1 >= 0 && py + 1 < sh);
      for (int i = 0; i < g.w; i++) {
        uint8_t a = (pgm_read_byte(&f.data[g.off + (bitIdx >> 2)]) >> (6 - (bitIdx & 3) * 2)) & 3;
        bitIdx++;
        if (a) {
          int px = cx + g.xo + i;
          if (shadow && a >= 2 && inSh && px + 1 >= 0 && px + 1 < sw) {
            uint16_t bg = fromSpi(stripBuf[(py + 1) * sw + (px + 1)]);
            stripBuf[(py + 1) * sw + (px + 1)] = toSpi(blend565(bg, shCol, 2));
          }
          if (inRow && px >= 0 && px < sw) {
            if (a == 3) stripBuf[py * sw + px] = toSpi(fg565);
            else stripBuf[py * sw + px] = toSpi(blend565(fromSpi(stripBuf[py * sw + px]), fg565, a));
          }
        }
      }
    }
    cx += g.adv;
  }
}

void Display::drawTopBar(bool force) {
  uint32_t now = millis();
  bool toastOn = (toastUntil > 0 && (int32_t)(toastUntil - now) > 0);
  if (toastUntil > 0 && !toastOn) {
    toastUntil = 0;
    chromeDirty = true;
  }
  bool hudChanged = (hudCoins != lastCoins) || (hudBtnA != lastA) || (hudBtnB != lastB) ||
                    (hudP2Active != lastP2) || (hudApActive != lastAp) ||
                    (hudBatPresent != lastBatPresent) || (hudBatPresent && hudBatPct != lastBatPct);
  if (!force && !chromeDirty && !hudChanged && !toastOn) return;

  uint16_t hdrTop = rgb565(22, 32, 54), hdrBot = rgb565(10, 14, 24);
  for (int r = 0; r < 22; r++) {
    uint16_t c = toSpi((r == 0) ? rgb565(42, 62, 98) : lerp565(hdrTop, hdrBot, r, 21));
    uint16_t* dst = stripBuf + r * hw::TFT_W;
    for (int x = 0; x < hw::TFT_W; x++) dst[x] = c;
  }

  uint16_t lineCol = toastOn ? col::GOLD : theme.accent;
  stripFillRect(hw::TFT_W, hw::TFT_TOP_H, 0, 22, hw::TFT_W, 1, lineCol);
  stripFillRect(hw::TFT_W, hw::TFT_TOP_H, 0, 23, hw::TFT_W, 1, col::SHADOW);

  if (toastOn) {
    stripRoundRect(hw::TFT_W, hw::TFT_TOP_H, 16, 2, 288, 18, 6, rgb565(50, 38, 10));
    stripRoundFrame(hw::TFT_W, hw::TFT_TOP_H, 16, 2, 288, 18, 6, col::GOLD);
    char tb[42];
    snprintf(tb, sizeof(tb), "TROPHY: %s", toastText);
    stripTextAA(hw::TFT_W, hw::TFT_TOP_H, 160 - measureAA(FONT_UI, tb) / 2, 15, FONT_UI, tb, col::GOLD, true);
  } else {
    stripTextAA(hw::TFT_W, hw::TFT_TOP_H, 8, 16, FONT_DISPLAY, bannerTitle, theme.accent, true);

    uint16_t aBg = hudBtnA ? theme.accent : col::SURFACE;
    uint16_t aFg = hudBtnA ? col::BG_VOID : col::WHITE;
    stripRoundRect(hw::TFT_W, hw::TFT_TOP_H, 274, 4, 18, 14, 4, aBg);
    if (!hudBtnA) stripRoundFrame(hw::TFT_W, hw::TFT_TOP_H, 274, 4, 18, 14, 4, col::BORDER);
    stripTextAA(hw::TFT_W, hw::TFT_TOP_H, 279, 15, FONT_UI, "A", aFg, false);

    uint16_t bBg = hudBtnB ? col::RED : rgb565(34, 18, 28);
    uint16_t bFg = hudBtnB ? col::BG_VOID : rgb565(248, 168, 184);
    stripRoundRect(hw::TFT_W, hw::TFT_TOP_H, 296, 4, 18, 14, 4, bBg);
    if (!hudBtnB) stripRoundFrame(hw::TFT_W, hw::TFT_TOP_H, 296, 4, 18, 14, 4, rgb565(82, 42, 60));
    stripTextAA(hw::TFT_W, hw::TFT_TOP_H, 301, 15, FONT_UI, "B", bFg, false);

    char cbuf[32];
    snprintf(cbuf, sizeof(cbuf), "%lu", (unsigned long)hudCoins);
    int tw = measureAA(FONT_UI, cbuf);
    int pw = tw + 18;
    int px = 268 - pw;
    stripRoundRect(hw::TFT_W, hw::TFT_TOP_H, px, 4, pw, 14, 4, col::SURFACE);
    stripRoundFrame(hw::TFT_W, hw::TFT_TOP_H, px, 4, pw, 14, 4, col::BORDER);
    stripDisc(hw::TFT_W, hw::TFT_TOP_H, px + 7, 11, 3, col::GOLD);
    stripTextAA(hw::TFT_W, hw::TFT_TOP_H, px + 13, 15, FONT_UI, cbuf, col::WHITE, false);
    int cxTxt = px - 2;

    int leftEdge = cxTxt;
    if (hudBatPresent && leftEdge > 152) {
      int bx = leftEdge - 24;
      uint16_t bc = (hudBatPct <= 15) ? col::RED : ((hudBatPct <= 30) ? col::GOLD : ((hudBatPct >= 75) ? col::GREEN : col::CYAN));
      stripRoundFrame(hw::TFT_W, hw::TFT_TOP_H, bx, 6, 18, 10, 2, col::MUTED);
      stripFillRect(hw::TFT_W, hw::TFT_TOP_H, bx + 18, 9, 2, 4, col::MUTED);
      int fw = std::max(1, (int)(hudBatPct * 14) / 100);
      stripFillRect(hw::TFT_W, hw::TFT_TOP_H, bx + 2, 8, fw, 6, bc);
      leftEdge = bx - 4;
    }

    if ((hudP2Active || hudApActive) && leftEdge > 152) {
      const char* tag = hudP2Active ? "2P" : "AP";
      uint16_t tBg = hudP2Active ? rgb565(12, 58, 40) : rgb565(12, 48, 66);
      uint16_t tFg = hudP2Active ? col::GREEN : col::CYAN;
      int bx = leftEdge - 22;
      stripRoundRect(hw::TFT_W, hw::TFT_TOP_H, bx, 5, 20, 12, 3, tBg);
      stripTextAA(hw::TFT_W, hw::TFT_TOP_H, bx + 3, 14, FONT_MICRO, tag, tFg, false);
    }
  }

  pushWindow(0, 0, hw::TFT_W, hw::TFT_TOP_H, stripBuf);
  lastCoins = hudCoins;
  lastA = hudBtnA;
  lastB = hudBtnB;
  lastP2 = hudP2Active;
  lastAp = hudApActive;
  lastBatPresent = hudBatPresent;
  lastBatPct = hudBatPct;
  chromeDirty = false;
}

void Display::renderJuiceStripOverlay(int byTft, int sh, const Juice* juice, bool applyScan) {
  // CRT Scanline pass (subtle scanline on every 3rd TFT row inside playfield)
  if (applyScan && scanlines) {
    for (int r = 0; r < sh; r++) {
      if (((byTft + r) % 3) == 2) {
        uint16_t* row = stripBuf + r * hw::TFT_W;
        for (int x = 0; x < hw::TFT_W; x++) {
          uint16_t raw = fromSpi(row[x]);
          uint16_t r5 = (uint16_t)(((raw >> 11) & 0x1F) * 13 / 16);
          uint16_t g6 = (uint16_t)(((raw >> 5)  & 0x3F) * 13 / 16);
          uint16_t b5 = (uint16_t)((raw & 0x1F) * 13 / 16);
          row[x] = toSpi((uint16_t)((r5 << 11) | (g6 << 5) | b5));
        }
      }
    }
  }

  if (!juice) return;

  // Render particle bursts in strip coordinates (playfield origin: y = TFT_TOP_H)
  const JuiceSpark* sp = juice->sparks();
  for (int i = 0; i < Juice::MAX_SPARKS; i++) {
    if (sp[i].life == 0) continue;
    int px = (int)sp[i].x;
    int py = hw::TFT_TOP_H + (int)sp[i].y - byTft;
    if (px < 1 || px >= hw::TFT_W - 1 || py < -1 || py > sh) continue;
    uint16_t s = toSpi(sp[i].col);
    for (int dy = 0; dy < 2; dy++) {
      int ry = py + dy;
      if (ry < 0 || ry >= sh) continue;
      stripBuf[ry * hw::TFT_W + px] = s;
      if (px + 1 < hw::TFT_W) stripBuf[ry * hw::TFT_W + px + 1] = s;
    }
  }

  // Non-destructive screen-edge color flash border around the 320x216 playfield
  if (juice->flashActive()) {
    int fw = juice->flashWidth();
    uint16_t fc = juice->flashColor();
    int pfTop = hw::TFT_TOP_H;
    int pfBot = hw::TFT_H;
    if (byTft < pfTop + fw && byTft + sh > pfTop) {
      stripFillRect(hw::TFT_W, sh, 0, pfTop - byTft, hw::TFT_W, fw, fc);
    }
    if (byTft + sh > pfBot - fw) {
      stripFillRect(hw::TFT_W, sh, 0, (pfBot - fw) - byTft, hw::TFT_W, fw, fc);
    }
    stripFillRect(hw::TFT_W, sh, 0, 0, fw, sh, fc);
    stripFillRect(hw::TFT_W, sh, hw::TFT_W - fw, 0, fw, sh, fc);
  }
}

// =====================================================================
//  CLASSIC 128x64 -> 320x216 PIPELINE (WITH BEVEL & JUICE OVERLAY)
// =====================================================================

void Display::clearBuffer() {
  memset(lfb, 0, sizeof(lfb));
  hdTexts.clear();
  drawCol = 1;
}

void Display::drawPixel(int x, int y) {
  if (x < 0 || x >= hw::LFB_W || y < 0 || y >= hw::LFB_H) return;
  if (drawCol == C_XOR) lfb[y][x] = lfb[y][x] ? 0 : 1;
  else lfb[y][x] = (uint8_t)(drawCol & 0x0F);
}

void Display::drawHLine(int x, int y, int w) {
  for (int i = 0; i < w; i++) drawPixel(x + i, y);
}

void Display::drawVLine(int x, int y, int h) {
  for (int i = 0; i < h; i++) drawPixel(x, y + i);
}

void Display::drawBox(int x, int y, int w, int h) {
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++)
      drawPixel(x + i, y + j);
}

void Display::drawFrame(int x, int y, int w, int h) {
  if (w <= 0 || h <= 0) return;
  drawHLine(x, y, w);
  drawHLine(x, y + h - 1, w);
  drawVLine(x, y, h);
  drawVLine(x + w - 1, y, h);
}

void Display::drawRFrame(int x, int y, int w, int h, int r) {
  if (w <= 0 || h <= 0) return;
  if (r * 2 > w) r = w / 2;
  if (r * 2 > h) r = h / 2;
  int xl = x + r, xu = x + w - r - 1, yl = y + r, yu = y + h - r - 1;
  drawCircle(xl, yl, r, U8G2_DRAW_UPPER_LEFT);
  drawCircle(xu, yl, r, U8G2_DRAW_UPPER_RIGHT);
  drawCircle(xl, yu, r, U8G2_DRAW_LOWER_LEFT);
  drawCircle(xu, yu, r, U8G2_DRAW_LOWER_RIGHT);
  int ww = w - 2 * r, hh = h - 2 * r;
  if (ww > 0) { drawHLine(xl, y, ww); drawHLine(xl, y + h - 1, ww); }
  if (hh > 0) { drawVLine(x, yl, hh); drawVLine(x + w - 1, yl, hh); }
}

void Display::drawLine(int x0, int y0, int x1, int y1) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  while (true) {
    drawPixel(x0, y0);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

void Display::drawCircleSection(int x, int y, int x0, int y0, uint8_t opt) {
  if (opt & U8G2_DRAW_UPPER_RIGHT) { drawPixel(x0 + x, y0 - y); drawPixel(x0 + y, y0 - x); }
  if (opt & U8G2_DRAW_UPPER_LEFT)  { drawPixel(x0 - x, y0 - y); drawPixel(x0 - y, y0 - x); }
  if (opt & U8G2_DRAW_LOWER_RIGHT) { drawPixel(x0 + x, y0 + y); drawPixel(x0 + y, y0 + x); }
  if (opt & U8G2_DRAW_LOWER_LEFT)  { drawPixel(x0 - x, y0 + y); drawPixel(x0 - y, y0 + x); }
}

void Display::drawCircle(int x0, int y0, int rad, uint8_t opt) {
  int f = 1 - rad, ddFx = 1, ddFy = -2 * rad, x = 0, y = rad;
  drawCircleSection(x, y, x0, y0, opt);
  while (x < y) {
    if (f >= 0) { y--; ddFy += 2; f += ddFy; }
    x++; ddFx += 2; f += ddFx;
    drawCircleSection(x, y, x0, y0, opt);
  }
}

void Display::drawDiscSection(int x, int y, int x0, int y0, uint8_t opt) {
  if (opt & U8G2_DRAW_UPPER_RIGHT) { drawVLine(x0 + x, y0 - y, y + 1); drawVLine(x0 + y, y0 - x, x + 1); }
  if (opt & U8G2_DRAW_UPPER_LEFT)  { drawVLine(x0 - x, y0 - y, y + 1); drawVLine(x0 - y, y0 - x, x + 1); }
  if (opt & U8G2_DRAW_LOWER_RIGHT) { drawVLine(x0 + x, y0, y + 1);     drawVLine(x0 + y, y0, x + 1); }
  if (opt & U8G2_DRAW_LOWER_LEFT)  { drawVLine(x0 - x, y0, y + 1);     drawVLine(x0 - y, y0, x + 1); }
}

void Display::drawDisc(int x0, int y0, int rad, uint8_t opt) {
  if (rad <= 0) { drawPixel(x0, y0); return; }
  int f = 1 - rad, ddFx = 1, ddFy = -2 * rad, x = 0, y = rad;
  drawDiscSection(x, y, x0, y0, opt);
  while (x < y) {
    if (f >= 0) { y--; ddFy += 2; f += ddFy; }
    x++; ddFx += 2; f += ddFx;
    drawDiscSection(x, y, x0, y0, opt);
  }
}

void Display::drawSprite(int x, int y, int w, int h, const uint8_t* data, bool flipX) {
  if (!data) return;
  for (int j = 0; j < h; j++) {
    int py = y + j;
    if (py < 0 || py >= hw::LFB_H) continue;
    for (int i = 0; i < w; i++) {
      uint8_t c = pgm_read_byte(&data[j * w + (flipX ? (w - 1 - i) : i)]);
      if (c) {
        int px = x + i;
        if (px >= 0 && px < hw::LFB_W) lfb[py][px] = (c == 1) ? (drawCol & 0x0F) : (c & 0x0F);
      }
    }
  }
}

int Display::drawStr(int x, int y, const char* s) {
  if (!s) return 0;
  uint8_t fIdx = 0;
  if (fontId >= FONT_ID_BIG_NUM) fIdx = 3;
  else if (fontId >= FONT_ID_SUBHEAD) fIdx = 2;
  else if (fontId >= FONT_ID_UI) fIdx = 1;

  int px = (x * hw::TFT_W) / hw::LFB_W;
  int py = hw::TFT_TOP_H + ((y * hw::TFT_PLAY_H) / hw::LFB_H);
  HdTextItem item;
  item.px = (int16_t)px;
  item.py = (int16_t)py;
  item.fontIdx = fIdx;
  item.colIdx = (drawCol == C_XOR || drawCol == C_BG) ? C_WHITE : (drawCol & 0x0F);
  strncpy(item.txt, s, sizeof(item.txt) - 1);
  item.txt[sizeof(item.txt) - 1] = 0;
  hdTexts.push_back(item);
  return (int)strlen(s);
}

void Display::drawTextAligned(int x, int y, const char* s, bool rightAlign) {
  if (!s) return;
  if (!rightAlign) { drawStr(x, y, s); return; }
  uint8_t fIdx = 0;
  if (fontId >= FONT_ID_BIG_NUM) fIdx = 3;
  else if (fontId >= FONT_ID_SUBHEAD) fIdx = 2;
  else if (fontId >= FONT_ID_UI) fIdx = 1;
  int wTft = measureAA(fontByIdx(fIdx), s);
  int px = (x * hw::TFT_W) / hw::LFB_W - wTft;
  int py = hw::TFT_TOP_H + ((y * hw::TFT_PLAY_H) / hw::LFB_H);
  HdTextItem item;
  item.px = (int16_t)px;
  item.py = (int16_t)py;
  item.fontIdx = fIdx;
  item.colIdx = (drawCol == C_XOR || drawCol == C_BG) ? C_WHITE : (drawCol & 0x0F);
  strncpy(item.txt, s, sizeof(item.txt) - 1);
  item.txt[sizeof(item.txt) - 1] = 0;
  hdTexts.push_back(item);
}

int Display::getStrWidth(const char* s) const {
  if (!s) return 0;
  uint8_t fIdx = 0;
  if (fontId >= FONT_ID_BIG_NUM) fIdx = 3;
  else if (fontId >= FONT_ID_SUBHEAD) fIdx = 2;
  else if (fontId >= FONT_ID_UI) fIdx = 1;
  return (measureAA(fontByIdx(fIdx), s) * hw::LFB_W) / hw::TFT_W;
}

void Display::sendBuffer(const Juice* juice, bool dualBar, uint32_t dualHeldMs) {
  drawTopBar(false);

  int shakeX = juice ? juice->shakeX() : 0;
  int shakeY = juice ? juice->shakeY() : 0;
  bool forceAll = (shakeX != 0 || shakeY != 0 || (juice && (juice->flashActive() || dualBar)));

  memset(hdRowHash, 0, sizeof(hdRowHash));
  for (size_t i = 0; i < hdTexts.size(); i++) {
    int yMin = (hdTexts[i].py - hw::TFT_TOP_H - 18) * hw::LFB_H / hw::TFT_PLAY_H;
    int yMax = (hdTexts[i].py - hw::TFT_TOP_H + 4)  * hw::LFB_H / hw::TFT_PLAY_H;
    yMin = std::max(0, yMin);
    yMax = std::min(hw::LFB_H - 1, yMax);
    uint32_t h = hashRow64((const uint8_t*)hdTexts[i].txt, strlen(hdTexts[i].txt)) ^
                 ((uint32_t)hdTexts[i].px << 8) ^ hdTexts[i].colIdx;
    for (int r = yMin; r <= yMax; r++) hdRowHash[r] ^= h;
  }

  uint16_t spiPal[16];
  spiPal[0] = toSpi(theme.scrBg);
  spiPal[1] = toSpi(theme.accent);
  for (int i = 2; i < 16; i++) spiPal[i] = toSpi(PAL16[i]);

  // Process playfield in strip chunks aligned cleanly to TFT rows
  // We map each tile row y (0..63) -> integer heights (~3 or 4 TFT rows totaling 216).
  int curTftY = hw::TFT_TOP_H;
  for (int y = 0; y < hw::LFB_H; ) {
    // Group rows to fill up to TFT_STRIP_H TFT rows per SPI DMA flush
    int blockY = y;
    int blockTftY = curTftY;
    int blockTftH = 0;
    bool anyDirty = forceAll;
    int endY = y;
    while (endY < hw::LFB_H) {
      int rowTftH = ((endY + 1) * hw::TFT_PLAY_H / hw::LFB_H) - (endY * hw::TFT_PLAY_H / hw::LFB_H);
      if (blockTftH + rowTftH > hw::TFT_STRIP_H && blockTftH > 0) break;
      if (memcmp(lfb[endY], prevLfb[endY], hw::LFB_W) != 0 || hdRowHash[endY] != prevHdHash[endY]) {
        anyDirty = true;
      }
      blockTftH += rowTftH;
      endY++;
    }

    if (anyDirty) {
      int localTftY = 0;
      for (int ry = blockY; ry < endY; ry++) {
        int sy = std::min(hw::LFB_H - 1, std::max(0, ry + (shakeY / 3)));
        const uint8_t* srcRow = lfb[sy];
        int rowTftH = ((ry + 1) * hw::TFT_PLAY_H / hw::LFB_H) - (ry * hw::TFT_PLAY_H / hw::LFB_H);
        int bgRow = ((ry * BG_H) / hw::LFB_H);

        for (int sub = 0; sub < rowTftH; sub++) {
          uint16_t* dst = stripBuf + (localTftY + sub) * hw::TFT_W;
          for (int tx = 0; tx < hw::TFT_W; tx++) {
            int sx = ((tx - shakeX) * hw::LFB_W) / hw::TFT_W;
            uint8_t c = (sx >= 0 && sx < hw::LFB_W) ? srcRow[sx] : 0;
            if (c) {
              dst[tx] = spiPal[c & 15];
            } else if (activeBg) {
              int bx = tx >> 1;
              int byBg = std::min((int)BG_H - 1, bgRow + (sub >> 1));
              uint8_t packed = pgm_read_byte(&activeBg->data[byBg * 80 + (bx >> 1)]);
              uint8_t nib = (bx & 1) ? (packed & 0x0F) : (packed >> 4);
              dst[tx] = toSpi(pgm_read_word(&activeBg->pal[nib]));
            } else {
              dst[tx] = spiPal[0];
            }
          }
        }
        localTftY += rowTftH;
      }

      // Render HD AA texts overlapping this strip
      for (size_t i = 0; i < hdTexts.size(); i++) {
        const HdTextItem& ht = hdTexts[i];
        const TftFont& f = fontByIdx(ht.fontIdx);
        int relBaseY = ht.py - blockTftY;
        if (relBaseY + 6 >= 0 && relBaseY - (int)f.lineH <= blockTftH) {
          uint16_t fc = (ht.colIdx == 1) ? theme.accent : PAL16[ht.colIdx & 15];
          stripTextAA(hw::TFT_W, blockTftH, ht.px, relBaseY, f, ht.txt, fc, true);
        }
      }

      if (dualBar && dualHeldMs >= 180 && blockTftY == hw::TFT_TOP_H) {
        int barW = (int)std::min(320UL, (unsigned long)(dualHeldMs - 180) * 320UL / 520UL);
        stripFillRect(hw::TFT_W, blockTftH, 0, 0, barW, 4, col::RED);
      }

      renderJuiceStripOverlay(blockTftY, blockTftH, juice, true);
      pushWindow(0, blockTftY, hw::TFT_W, blockTftH, stripBuf);
    }

    curTftY += blockTftH;
    y = endY;
  }

  waitDma();
  memcpy(prevLfb, lfb, sizeof(lfb));
  memcpy(prevHdHash, hdRowHash, sizeof(hdRowHash));
  memset(prevCfbStripValid, 0, sizeof(prevCfbStripValid));
  memset(prevHdStripValid, 0, sizeof(prevHdStripValid));

#ifdef HOST_TFT_EMU
  if (g_on_tft_flush) g_on_tft_flush(tft);
#endif
}

// =====================================================================
//  UNIFIED 160x108 -> 320x216 INTEGER COLOR PIPELINE
// =====================================================================

void Display::clearCfb(uint8_t colIdx) {
  memset(cfb, colIdx, sizeof(cfb));
}

void Display::cfbPixel(int x, int y, uint8_t colIdx) {
  if (x >= 0 && x < hw::CFB_W && y >= 0 && y < hw::CFB_H) {
    cfb[y][x] = colIdx;
  }
}

void Display::cfbRect(int x, int y, int w, int h, uint8_t colIdx) {
  if (w <= 0 || h <= 0) return;
  int x0 = std::max(0, x), x1 = std::min(hw::CFB_W, x + w);
  int y0 = std::max(0, y), y1 = std::min(hw::CFB_H, y + h);
  if (x1 <= x0 || y1 <= y0) return;
  size_t span = (size_t)(x1 - x0);
  for (int j = y0; j < y1; j++) {
    memset(&cfb[j][x0], colIdx, span);
  }
}

void Display::cfbFrame(int x, int y, int w, int h, uint8_t colIdx) {
  if (w <= 0 || h <= 0) return;
  cfbRect(x, y, w, 1, colIdx);
  cfbRect(x, y + h - 1, w, 1, colIdx);
  cfbRect(x, y, 1, h, colIdx);
  cfbRect(x + w - 1, y, 1, h, colIdx);
}

void Display::cfbLine(int x0, int y0, int x1, int y1, uint8_t colIdx) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  while (true) {
    cfbPixel(x0, y0, colIdx);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

void Display::cfbDisc(int cx, int cy, int r, uint8_t colIdx) {
  if (r <= 0) { cfbPixel(cx, cy, colIdx); return; }
  for (int dy = -r; dy <= r; dy++) {
    int y = cy + dy;
    if (y < 0 || y >= hw::CFB_H) continue;
    int dxMax = (int)sqrtf((float)(r * r - dy * dy) + 0.5f);
    int x0 = std::max(0, cx - dxMax), x1 = std::min(hw::CFB_W - 1, cx + dxMax);
    for (int x = x0; x <= x1; x++) cfb[y][x] = colIdx;
  }
}

void Display::cfbSprite(int x, int y, const uint8_t* spr, uint8_t w, uint8_t h,
                        uint8_t transIdx, uint8_t scale, bool flipX) {
  if (!spr || scale == 0) return;
  for (uint8_t sy = 0; sy < h; sy++) {
    for (uint8_t sx = 0; sx < w; sx++) {
      uint8_t srcX = flipX ? (uint8_t)(w - 1 - sx) : sx;
      uint8_t idx = pgm_read_byte(&spr[sy * w + srcX]);
      if (idx == transIdx) continue;
      if (scale == 1) {
        cfbPixel(x + sx, y + sy, idx);
      } else {
        cfbRect(x + sx * scale, y + sy * scale, scale, scale, idx);
      }
    }
  }
}

void Display::flushCfb(const uint16_t* pal, uint8_t palLen,
                       const char* hudL, const char* hudR,
                       const Juice* juice,
                       bool dualBarActive, uint32_t dualHeldMs,
                       const char* badgeTxt, uint16_t badgeBg,
                       int livesBadge) {
  drawTopBar(false);
  uint16_t spiPal[64];
  uint8_t nPal = std::min<uint8_t>(palLen, 64);
  for (uint8_t i = 0; i < nPal; i++) {
    spiPal[i] = toSpi(pgm_read_word(&pal[i]));
  }
  for (uint8_t i = nPal; i < 64; i++) spiPal[i] = 0;

  int shakeX = juice ? (juice->shakeX() / 2) : 0;
  int shakeY = juice ? (juice->shakeY() / 2) : 0;

  for (int by = 0; by < hw::CFB_H; by += 12) {
    int rows = std::min(12, hw::CFB_H - by);
    int tftH = rows * 2;
    int tftY = hw::TFT_TOP_H + by * 2;

    for (int r = 0; r < rows; r++) {
      int sy = std::min(hw::CFB_H - 1, std::max(0, by + r + shakeY));
      const uint8_t* src = cfb[sy];
      uint16_t* dst0 = stripBuf + (r * 2) * hw::TFT_W;
      uint16_t* dst1 = dst0 + hw::TFT_W;
      for (int x = 0; x < hw::CFB_W; x++) {
        int sx = std::min(hw::CFB_W - 1, std::max(0, x + shakeX));
        uint16_t c = spiPal[src[sx] & 63];
        dst0[x * 2] = c;
        dst0[x * 2 + 1] = c;
      }
      memcpy(dst1, dst0, hw::TFT_W * sizeof(uint16_t));
    }

    if (by == 0) {
      if (hudL && hudL[0]) stripTextAA(hw::TFT_W, tftH, 8, 15, FONT_UI, hudL, col::WHITE, true);
      if (hudR && hudR[0]) {
        int rx = (livesBadge >= 0) ? (256 - measureAA(FONT_UI, hudR)) : (312 - measureAA(FONT_UI, hudR));
        stripTextAA(hw::TFT_W, tftH, rx, 15, FONT_UI, hudR, col::GOLD, true);
      }
      if (badgeTxt && badgeTxt[0]) {
        int bx = (livesBadge >= 0) ? 136 : 196;
        stripRoundRect(hw::TFT_W, tftH, bx, 4, 58, 14, 4, badgeBg);
        stripTextAA(hw::TFT_W, tftH, bx + 6, 14, FONT_MICRO, badgeTxt, col::GOLD, false);
      }
      if (livesBadge >= 0) {
        if (livesBadge > 3) {
          int hx = 266;
          stripDisc(hw::TFT_W, tftH, hx + 3, 9, 3, col::RED);
          stripDisc(hw::TFT_W, tftH, hx + 8, 9, 3, col::RED);
          stripFillRect(hw::TFT_W, tftH, hx + 2, 10, 7, 4, col::RED);
          stripFillRect(hw::TFT_W, tftH, hx + 4, 14, 3, 2, col::RED);
          char lb[16];
          snprintf(lb, sizeof(lb), "x%d", livesBadge);
          stripTextAA(hw::TFT_W, tftH, hx + 14, 15, FONT_UI, lb, col::GOLD, true);
        } else {
          for (int i = 0; i < livesBadge; i++) {
            int hx = 266 + i * 16;
            stripDisc(hw::TFT_W, tftH, hx + 3, 9, 3, col::RED);
            stripDisc(hw::TFT_W, tftH, hx + 8, 9, 3, col::RED);
            stripFillRect(hw::TFT_W, tftH, hx + 2, 10, 7, 4, col::RED);
            stripFillRect(hw::TFT_W, tftH, hx + 4, 14, 3, 2, col::RED);
          }
        }
      }
      if (dualBarActive && dualHeldMs >= 180) {
        uint32_t w = std::min(320UL, (unsigned long)(dualHeldMs - 180) * 320UL / 520UL);
        stripFillRect(hw::TFT_W, tftH, 0, 0, (int)w, 4, col::RED);
      }
    }

    renderJuiceStripOverlay(tftY, tftH, juice, true);
    int stripIdx = by / 12;
    uint32_t shash = hashStripWords(stripBuf, (size_t)hw::TFT_W * (size_t)tftH);
    if (!prevCfbStripValid[stripIdx] || prevCfbStripHash[stripIdx] != shash) {
      prevCfbStripHash[stripIdx] = shash;
      prevCfbStripValid[stripIdx] = true;
      pushWindow(0, tftY, hw::TFT_W, tftH, stripBuf);
    }
  }

  waitDma();
  memset(prevLfb, 0xFF, sizeof(prevLfb));
  memset(prevHdHash, 0xFF, sizeof(prevHdHash));
  memset(prevHdStripValid, 0, sizeof(prevHdStripValid));
#ifdef HOST_TFT_EMU
  if (g_on_tft_flush) g_on_tft_flush(tft);
#endif
}

// =====================================================================
//  NATIVE 320x240 HD STUDIO OS CANVAS PIPELINE
// =====================================================================

void Display::hdClear(uint16_t topCol, uint16_t botCol) {
  hdBgTop = topCol;
  hdBgBot = botCol;
  hdCmds.clear();
}

void Display::hdRect(int x, int y, int w, int h, uint16_t col565) {
  HdCmd c; c.type = HD_RECT; c.x = (int16_t)x; c.y = (int16_t)y; c.w = (int16_t)w; c.h = (int16_t)h; c.col = col565;
  hdCmds.push_back(c);
}

void Display::hdRoundRect(int x, int y, int w, int h, int r, uint16_t col565) {
  HdCmd c; c.type = HD_RRECT; c.x = (int16_t)x; c.y = (int16_t)y; c.w = (int16_t)w; c.h = (int16_t)h; c.r = (int16_t)r; c.col = col565;
  hdCmds.push_back(c);
}

void Display::hdFrame(int x, int y, int w, int h, int r, uint16_t col565) {
  HdCmd c; c.type = HD_FRAME; c.x = (int16_t)x; c.y = (int16_t)y; c.w = (int16_t)w; c.h = (int16_t)h; c.r = (int16_t)r; c.col = col565;
  hdCmds.push_back(c);
}

void Display::hdHLine(int x, int y, int w, uint16_t col565) {
  hdRect(x, y, w, 1, col565);
}

void Display::hdVLine(int x, int y, int h, uint16_t col565) {
  hdRect(x, y, 1, h, col565);
}

void Display::hdDisc(int cx, int cy, int r, uint16_t col565) {
  HdCmd c; c.type = HD_DISC; c.x = (int16_t)cx; c.y = (int16_t)cy; c.r = (int16_t)r; c.col = col565;
  hdCmds.push_back(c);
}

void Display::hdText(int x, int y, uint8_t fontIdx, uint16_t col565, const char* s, bool center, bool shadow) {
  if (!s) return;
  HdCmd c;
  c.type = HD_TEXT; c.x = (int16_t)x; c.y = (int16_t)y;
  c.fontIdx = fontIdx; c.col = col565; c.center = center; c.shadow = shadow;
  strncpy(c.txt, s, sizeof(c.txt) - 1);
  c.txt[sizeof(c.txt) - 1] = 0;
  hdCmds.push_back(c);
}

void Display::hdSprite(int x, int y, int w, int h, const uint8_t* data, const uint16_t* pal, uint8_t scale) {
  HdCmd c;
  c.type = HD_SPR; c.x = (int16_t)x; c.y = (int16_t)y; c.w = (int16_t)w; c.h = (int16_t)h;
  c.sprData = data; c.sprPal = pal; c.sprScale = scale;
  hdCmds.push_back(c);
}

void Display::hdUiArt(int x, int y, const UiArtAsset& art, uint8_t scale) {
  HdCmd c;
  c.type = HD_UIART; c.x = (int16_t)x; c.y = (int16_t)y;
  c.w = (int16_t)art.w; c.h = (int16_t)art.h;
  c.uiArt = &art; c.sprScale = scale;
  hdCmds.push_back(c);
}

void Display::hdFlush(bool withTopBar, const Juice* juice) {
  int yStart = 0;
  if (withTopBar) {
    drawTopBar(false);
    yStart = hw::TFT_TOP_H;
  }
  static const uint8_t BAYER2[2][2] = { { 0, 2 }, { 3, 1 } };
  int rTop = (hdBgTop >> 11) & 0x1F, gTop = (hdBgTop >> 5) & 0x3F, bTop = hdBgTop & 0x1F;
  int rBot = (hdBgBot >> 11) & 0x1F, gBot = (hdBgBot >> 5) & 0x3F, bBot = hdBgBot & 0x1F;
  int den = std::max(1, hw::TFT_H - 1);
  for (int by = yStart; by < hw::TFT_H; by += hw::TFT_STRIP_H) {
    int sh = std::min(hw::TFT_STRIP_H, hw::TFT_H - by);
    for (int r = 0; r < sh; r++) {
      int py = by + r;
      int r8 = ((rTop * (den - py) + rBot * py) * 8) / den;
      int g8 = ((gTop * (den - py) + gBot * py) * 4) / den;
      int b8 = ((bTop * (den - py) + bBot * py) * 8) / den;
      uint16_t* row = stripBuf + r * hw::TFT_W;
      const uint8_t* brow = BAYER2[py & 1];
      for (int x = 0; x < hw::TFT_W; x++) {
        uint8_t d = brow[x & 1];
        uint16_t r5 = (uint16_t)std::min(31, (r8 + d * 2) >> 3);
        uint16_t g6 = (uint16_t)std::min(63, (g8 + d) >> 2);
        uint16_t b5 = (uint16_t)std::min(31, (b8 + d * 2) >> 3);
        row[x] = toSpi((uint16_t)((r5 << 11) | (g6 << 5) | b5));
      }
    }

    for (size_t i = 0; i < hdCmds.size(); i++) {
      const HdCmd& c = hdCmds[i];
      if (c.type == HD_RECT) stripFillRect(hw::TFT_W, sh, c.x, c.y - by, c.w, c.h, c.col);
      else if (c.type == HD_RRECT) stripRoundRect(hw::TFT_W, sh, c.x, c.y - by, c.w, c.h, c.r, c.col);
      else if (c.type == HD_FRAME) stripRoundFrame(hw::TFT_W, sh, c.x, c.y - by, c.w, c.h, c.r, c.col);
      else if (c.type == HD_DISC)  stripDisc(hw::TFT_W, sh, c.x, c.y - by, c.r, c.col);
      else if (c.type == HD_SPR && c.sprData && c.sprPal) {
        int sc = c.sprScale;
        int y0 = std::max(0, (int)c.y - by);
        int y1 = std::min(sh, (int)c.y + c.h * sc - by);
        for (int dy = y0; dy < y1; dy++) {
          int sy = (by + dy - c.y) / sc;
          if (sy < 0 || sy >= c.h) continue;
          const uint8_t* srow = c.sprData + sy * c.w;
          uint16_t* drow = stripBuf + dy * hw::TFT_W;
          for (int sx = 0; sx < c.w; sx++) {
            uint8_t idx = pgm_read_byte(&srow[sx]);
            if (idx == 255) continue;
            uint16_t spiC = toSpi(pgm_read_word(&c.sprPal[idx]));
            int px0 = c.x + sx * sc;
            for (int k = 0; k < sc; k++) {
              int px = px0 + k;
              if (px >= 0 && px < hw::TFT_W) drow[px] = spiC;
            }
          }
        }
      } else if (c.type == HD_UIART && c.uiArt) {
        int sc = c.sprScale;
        const UiArtAsset& art = *c.uiArt;
        int y0 = std::max(0, (int)c.y - by);
        int y1 = std::min(sh, (int)c.y + art.h * sc - by);
        for (int dy = y0; dy < y1; dy++) {
          int sy = (by + dy - c.y) / sc;
          if (sy < 0 || sy >= art.h) continue;
          const uint8_t* srow = art.pix + sy * art.w;
          uint16_t* drow = stripBuf + dy * hw::TFT_W;
          for (int sx = 0; sx < art.w; sx++) {
            uint8_t idx = pgm_read_byte(&srow[sx]);
            if (idx == UI_ART_TRANSPARENT || idx >= art.palLen) continue;
            uint16_t spiC = toSpi(pgm_read_word(&art.pal[idx]));
            int px0 = c.x + sx * sc;
            for (int k = 0; k < sc; k++) {
              int px = px0 + k;
              if (px >= 0 && px < hw::TFT_W) drow[px] = spiC;
            }
          }
        }
      } else if (c.type == HD_TEXT) {
        const TftFont& f = fontByIdx(c.fontIdx);
        int tx = c.center ? (c.x - measureAA(f, c.txt) / 2) : c.x;
        bool darkText = (((c.col >> 11) & 0x1F) < 6 && ((c.col >> 5) & 0x3F) < 12);
        stripTextAA(hw::TFT_W, sh, tx, c.y - by, f, c.txt, c.col, c.shadow && !darkText);
      }
    }

    if (juice) renderJuiceStripOverlay(by, sh, juice, false);
    int stripIdx = by / hw::TFT_STRIP_H;
    uint32_t shash = hashStripWords(stripBuf, (size_t)hw::TFT_W * (size_t)sh);
    if (stripIdx >= 0 && stripIdx < 10) {
      if (!prevHdStripValid[stripIdx] || prevHdStripHash[stripIdx] != shash) {
        prevHdStripHash[stripIdx] = shash;
        prevHdStripValid[stripIdx] = true;
        pushWindow(0, by, hw::TFT_W, sh, stripBuf);
      }
    } else {
      pushWindow(0, by, hw::TFT_W, sh, stripBuf);
    }
  }

  waitDma();
  memset(prevLfb, 0xFF, sizeof(prevLfb));
  memset(prevHdHash, 0xFF, sizeof(prevHdHash));
  memset(prevCfbStripValid, 0, sizeof(prevCfbStripValid));
#ifdef HOST_TFT_EMU
  if (g_on_tft_flush) g_on_tft_flush(tft);
#endif
}
