#pragma once
#include <stdint.h>

static constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((uint16_t)(r & 0xF8) << 8) | ((uint16_t)(g & 0xFC) << 3) | (b >> 3));
}

// Legacy/Classic 16-color indexed palette indices preserved for classic sprite rendering
enum PalIdx : uint8_t {
  C_BG = 0, C_FG = 1, C_WHITE = 2, C_RED = 3, C_GREEN = 4, C_BLUE = 5,
  C_YELLOW = 6, C_CYAN = 7, C_MAGENTA = 8, C_ORANGE = 9, C_GRAY = 10,
  C_DKGRAY = 11, C_LIME = 12, C_GOLD = 13, C_SKY = 14, C_BROWN = 15,
  C_XOR = 255
};

static constexpr uint16_t PAL16[16] = {
  0, 0,
  rgb565(242, 246, 252), rgb565(255,  72, 104), rgb565( 42, 226, 154), rgb565( 56, 152, 255),
  rgb565(255, 212,  92), rgb565(  0, 212, 255), rgb565(218, 102, 255), rgb565(255, 142,  48),
  rgb565(138, 154, 182), rgb565( 32,  40,  58), rgb565(156, 255,  68), rgb565(255, 196,  48),
  rgb565(108, 198, 255), rgb565(198, 120,  72)
};

// Studio OS IPS-Tuned Dark Depth + Specular Mach-Band Design Tokens
namespace col {
static constexpr uint16_t BLACK      = 0x0000;
static constexpr uint16_t SHADOW     = rgb565(  3,   4,   8); // Soft elevation drop-shadow
static constexpr uint16_t BG_VOID    = rgb565(  5,   7,  13); // Deep midnight (masks IPS bleed)
static constexpr uint16_t BG_DARK    = rgb565( 13,  20,  35); // Atmospheric indigo-slate top
static constexpr uint16_t SURFACE    = rgb565( 18,  25,  42); // Resting glass card
static constexpr uint16_t CARD       = rgb565( 27,  38,  62); // Elevated / focused glass card
static constexpr uint16_t BORDER     = rgb565( 44,  60,  90); // Soft non-vibrating hairline
static constexpr uint16_t RIM_DIM    = rgb565( 64,  86, 124); // Specular top-bevel (resting)
static constexpr uint16_t RIM_CYAN   = rgb565(124, 236, 255); // Specular top-bevel (focused)
static constexpr uint16_t HALO_CYAN  = rgb565( 16,  42,  66); // Ambient glow behind focused icon
static constexpr uint16_t CYAN       = rgb565(  0, 212, 255); // #00D4FF
static constexpr uint16_t CYAN_DIM   = rgb565(  0,  96, 124);
static constexpr uint16_t WHITE      = rgb565(238, 244, 255); // Anti-halation cool ivory
static constexpr uint16_t MUTED      = rgb565(146, 164, 196);
static constexpr uint16_t GOLD       = rgb565(255, 206,  64);
static constexpr uint16_t GREEN      = rgb565( 42, 226, 154);
static constexpr uint16_t RED        = rgb565(255,  72, 104);
static constexpr uint16_t ORANGE     = rgb565(255, 142,  48);
}

struct ColorTheme {
  uint16_t frameBg;
  uint16_t scrBg;
  uint16_t fg;
  uint16_t accent;
  uint16_t dim;
};

static inline ColorTheme themeById(uint8_t id) {
  switch (id & 3) {
    case 1:  return { rgb565(16, 12, 26), rgb565(8, 8, 12),   col::WHITE, PAL16[C_GOLD],    rgb565(46, 36, 68) };
    case 2:  return { rgb565(10, 20, 20), rgb565(6, 10, 10),  col::WHITE, PAL16[C_GREEN],   rgb565(26, 54, 48) };
    case 3:  return { rgb565(24, 12, 18), rgb565(10, 6, 10),  col::WHITE, PAL16[C_RED],     rgb565(62, 28, 40) };
    default: return { col::SURFACE,       col::BG_VOID,       col::WHITE, col::CYAN,        col::BORDER };
  }
}

static inline uint16_t blend565(uint16_t bg, uint16_t fg, uint8_t lvl2) {
  if (lvl2 == 0) return bg;
  if (lvl2 >= 3) return fg;
  uint32_t rb = (bg >> 11) & 0x1F, gb = (bg >> 5) & 0x3F, bb = bg & 0x1F;
  uint32_t rf = (fg >> 11) & 0x1F, gf = (fg >> 5) & 0x3F, bf = fg & 0x1F;
  uint32_t a = (lvl2 == 1) ? 85 : 170;
  return (uint16_t)((((rb * (255 - a) + rf * a) / 255) << 11) |
                    (((gb * (255 - a) + gf * a) / 255) << 5) |
                     ((bb * (255 - a) + bf * a) / 255));
}

static inline uint16_t lerp565(uint16_t a, uint16_t b, int step, int maxStep) {
  if (maxStep <= 0) return a;
  if (step <= 0) return a;
  if (step >= maxStep) return b;
  int r = ((a >> 11) & 0x1F) + ((((int)((b >> 11) & 0x1F) - (int)((a >> 11) & 0x1F)) * step) / maxStep);
  int g = ((a >> 5)  & 0x3F) + ((((int)((b >> 5)  & 0x3F) - (int)((a >> 5)  & 0x3F)) * step) / maxStep);
  int bl = (a & 0x1F)        + ((((int)(b & 0x1F)         - (int)(a & 0x1F))         * step) / maxStep);
  return (uint16_t)((r << 11) | (g << 5) | bl);
}

static inline uint16_t shade565(uint16_t c, int delta) {
  int r = (int)((c >> 11) & 0x1F) * 8 + delta;
  int g = (int)((c >> 5)  & 0x3F) * 4 + delta;
  int b = (int)(c & 0x1F)         * 8 + delta;
  if (r < 0) r = 0; else if (r > 255) r = 255;
  if (g < 0) g = 0; else if (g > 255) g = 255;
  if (b < 0) b = 0; else if (b > 255) b = 255;
  return rgb565((uint8_t)r, (uint8_t)g, (uint8_t)b);
}
