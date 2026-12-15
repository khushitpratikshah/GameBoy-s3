#pragma once
#include "../core/types.h"
#include "../core/storage.h"
#include "../hw/display.h"
#include "../hw/input.h"
#include "../hw/battery.h"
#include "../hw/haptic.h"
#include "../gfx/juice.h"
#include "../os/studio_os.h"

enum class ShellState : uint8_t {
  BOOT = 0,
  SHELL,
  APP,
  PAUSE,
  RESULT
};

class Engine {
public:
  Engine();
  bool begin();
  void tick();

  void launchGame(uint8_t idx);
  void launchApp(uint8_t idx);
  void launchCalib();

private:
  void enterSleep();
  void applyBackdropForActive(BgId bg);
  void closeActiveApp();
  void renderPauseOverlay();
  void updatePauseOverlay();
  void renderResultOverlay();
  void updateResultOverlay();

  Display  gfx;
  Input    in;
  Storage  store;
  Juice    juice;
  Haptic   haptic;
  Battery  bat;
  AppContext ctx;
  StudioOS os;

  ShellState state       = ShellState::BOOT;
  uint32_t   bootStartMs = 0;
  uint32_t   lastTickMs  = 0;
  uint32_t   appStartMs  = 0;
  bool       lowBatWarned = false;

  IApp*    activeApp     = nullptr;
  bool     activeIsGame  = true;
  uint8_t  activeIdx     = 0;
  BgId     activeDefaultBg = BG_SPACE;
  const char* activeTitle = "";
  const char* activeHint  = "";
  bool     activeIsHD    = false;

  uint32_t dualHoldStart = 0;
  int8_t   pauseCur      = 0;
  bool     pauseShowHint = false;
  int8_t   resultCur     = 0;
};
