#pragma once
#include <stdint.h>
#include "../core/types.h"
#include "../core/storage.h"
#include "../hw/input.h"
#include "../hw/display.h"
#include "../hw/haptic.h"
#include "../gfx/juice.h"

struct ShellAction {
  enum Type : uint8_t { NONE = 0, LAUNCH_GAME, LAUNCH_APP };
  Type    type  = NONE;
  uint8_t index = 0;
};

class StudioOS {
public:
  enum class Screen : uint8_t {
    HOME = 0,
    GAMES,
    APPS,
    STATS,
    SETTINGS,
    SHOP,
    CALIB
  };

  void        begin(Storage& store);
  void        openCalibration();
  ShellAction update(Input& in, Storage& store, Display& gfx, Juice& juice, Haptic* haptic, float dt);
  void        render(const Input& in, Storage& store, Display& gfx, const Juice& juice);

private:
  void rebuildFilteredGames(const Storage& store);

  Screen  screen = Screen::HOME;

  // Home screen state
  int8_t  homeIdx     = 0;     // 0=Games, 1=Apps, 2=Trophies, 3=Settings
  float   homeAnimPos = 0.0f;  // 60 FPS smooth spring position
  bool    homeOnRecent= false;
  int8_t  recentCur   = 0;

  // Games browser state
  GameCat gCat        = GameCat::ALL;
  uint8_t filtered[64]= {};
  uint8_t filtCount   = 0;
  int16_t gCur        = 0;
  int16_t gScroll     = 0;
  uint32_t swHoldStart= 0;
  bool    swHoldConsumed = false;

  // Apps browser state
  int16_t aCur        = 0;
  int16_t aScroll     = 0;

  // Stats/Trophies state
  int16_t tCur        = 0;

  // Settings & Shop state
  int8_t  setCur      = 0;
  bool    wipeConfirm = false;
  int8_t  shopCur     = 0;

  // Interactive Calibration Wizard state
  uint8_t calStep     = 0;     // 0=Center, 1=Bounds Sweep, 2=Orientation & IPS Color Check
  uint8_t calOptCur   = 0;
  JoyCalib calWork    = {};
  bool    calBoundsSeen = false;
};
