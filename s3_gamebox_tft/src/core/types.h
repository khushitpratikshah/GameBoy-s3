#pragma once
#include <stdint.h>
#include "../gfx/assets.h"

class Display;
class Input;
class Storage;
class Juice;
class Haptic;
class Battery;

enum class AppResult : uint8_t {
  RUNNING = 0,
  EXIT,
  GAME_OVER
};

enum class GameCat : uint8_t {
  ALL = 0,
  SHOOT,
  CLASSIC,
  PUZZLE,
  RETRO3D,
  ACTION,
  FAV
};

enum class AppCat : uint8_t {
  TIME_NET = 0,
  LAB_SIM,
  TOOLS
};

enum class CueType : uint8_t {
  MOVE = 0,
  SELECT,
  BACK,
  JUMP,
  SHOOT,
  HIT,
  SCORE,
  POWERUP,
  EXPLODE,
  WIN,
  OVER
};

struct TrophyDef {
  const char* id;
  const char* title;
  const char* desc;
  uint16_t    rewardCoins;
};

struct JoyCalib {
  uint16_t minX     = 260;
  uint16_t centerX  = 2048;
  uint16_t maxX     = 3840;
  uint16_t minY     = 260;
  uint16_t centerY  = 2048;
  uint16_t maxY     = 3840;
  uint16_t deadzone = 360;
  bool     swapXY   = true;
  bool     invertX  = false;
  bool     invertY  = true;
};

struct Settings {
  uint32_t magic       = 0x47425333UL; // 'GBS3'
  uint16_t version     = 115;
  uint8_t  themeId     = 0;
  uint8_t  brightness  = 220;
  uint8_t  spiMHz      = 40;           // 40 or 80 MHz (80 MHz great for <=4cm short wires)
  uint8_t  hapticLevel = 2;            // 0=OFF, 1=LOW, 2=MED, 3=HIGH
  uint8_t  batMode     = 1;            // 0=OFF, 1=AUTO-DETECT, 2=FORCE ON
  uint8_t  batCalPct   = 100;          // 80..120% divider trim
  bool     ipsInvert   = false;
  bool     scanlines   = false;
  bool     autoWifi    = false;
  uint8_t  sleepMins   = 3;
  int8_t   bgOverride  = -1;           // -1 = Auto per-game backdrop
  int16_t  tzOffsetMin = 0;            // Offset from UTC in minutes
  char     wifiSsid[33] = "";
  char     wifiPass[65] = "";
  JoyCalib joy;
  uint32_t crc32       = 0;
};

struct PlayerStats {
  uint32_t coins         = 80;
  uint32_t totalPlayed   = 0;
  uint32_t totalMins     = 0;
  uint32_t trophiesMask  = 0;
  uint32_t favMaskLo     = 0;
  uint32_t favMaskHi     = 0;
  uint32_t shopOwnedMask = 0;
  uint8_t  recentIds[4]  = { 0, 1, 2, 3 };
  char     petName[12]   = "NOVA";
  uint8_t  petHunger     = 80;
  uint8_t  petHappy      = 85;
};

struct GameMeta {
  uint8_t     id;
  const char* name;
  const char* sub;
  GameCat     cat;
  BgId        bg;
  const char* hint;
  bool        isHD;
  bool        is2P;
};

struct AppMeta {
  uint8_t     id;
  const char* name;
  const char* sub;
  AppCat      cat;
  BgId        bg;
  const char* hint;
};

struct AppContext {
  Display& gfx;
  Input&   in;
  Storage& store;
  Juice&   juice;
  Haptic&  haptic;
  Battery* bat = nullptr;

  // Run outcome filled by game/app before returning GAME_OVER
  int32_t lastScore     = 0;
  bool    scoreRecorded = false;
  bool    isNewRecord   = false;
  uint8_t activeId      = 0;
  bool    isGame        = true;
  const char* controlHint = "";

  // Shared helpers
  void cue(CueType c, int x = 160, int y = 120);
  void finishScore(int32_t sc, uint16_t bonusCoins = 0);
  void awardTrophy(uint8_t bitIdx);
};

class IApp {
public:
  virtual ~IApp() = default;
  virtual void      init(AppContext& ctx) = 0;
  virtual AppResult update(AppContext& ctx, float dt) = 0;
  virtual void      render(AppContext& ctx) = 0;
  virtual void      cleanup(AppContext& /*ctx*/) {}
};

struct GameEntry {
  GameMeta meta;
  IApp* (*create)();
};

struct AppEntry {
  AppMeta meta;
  IApp* (*create)();
};
