#include "registry.h"
#include "apps_system.h"
#include "apps_tools.h"

namespace apps {

static const AppEntry APP_TABLE[TOTAL_APPS] = {
  { {  0, "CLOCK + NTP",    "RTC & Sync",   AppCat::TIME_NET, BG_SPACE,   "A:Sync Wi-Fi  B:Exit" }, createClockApp },
  { {  1, "STOPWATCH",      "Lap Timer",    AppCat::TIME_NET, BG_SYNTH,   "A:Start/Stop  Up:Lap" }, createStopwatchApp },
  { {  2, "POMODORO",       "25m Focus",    AppCat::TIME_NET, BG_CITY,    "A:Start/Pause  Up:Mode" }, createPomodoroApp },
  { {  3, "WI-FI SCAN",     "Ch 1-13 Map",  AppCat::TIME_NET, BG_SPACE,   "A:Scan  Left/Right:View" }, createWifiScanApp },
  { {  4, "WI-FI PORTAL",   "192.168.4.1",  AppCat::TIME_NET, BG_SYNTH,   "A:Toggle AP  B:Keep/Back" }, createPortalApp },
  { {  5, "HW DIAGNOSTICS", "ADC & Panel",  AppCat::TOOLS,    BG_SPACE,   "A:Panel  Up:Buzz  B:Back" }, createDiagnosticsApp },
  { {  6, "METRONOME",      "Visual BPM",   AppCat::TOOLS,    BG_SYNTH,   "A:Play  Up/Down:BPM" }, createMetronomeApp },
  { {  7, "MORSE FLASH",    "Visual Code",  AppCat::TOOLS,    BG_DUNGEON, "A:Tap/Hold  L/R:Ref" }, createMorseApp },
  { {  8, "POCKET PET",     "Nova Tamago",  AppCat::LAB_SIM,  BG_ALPINE,  "A:Feed  Up:Play  B:Back" }, createPetApp },
  { {  9, "FALLING SAND",   "160x108 Lab",  AppCat::LAB_SIM,  BG_DESERT,  "Stick:Move  A:Pour  B:Elem" }, createSandApp },
  { { 10, "FRACTAL LAB",    "160x108 Zoom", AppCat::LAB_SIM,  BG_SPACE,   "Stick:Pan  A:ZoomIn  B:Out" }, createFractalsApp },
  { { 11, "SKETCHPAD",      "160x108 Draw", AppCat::LAB_SIM,  BG_TABLE,   "Stick:Move  A:Draw  B:Color" }, createSketchpadApp },
  { { 12, "FLIPBOOK",       "16-Frame Anim", AppCat::LAB_SIM, BG_CITY,    "A:Draw  B:Nxt  Up+B:Play" }, createFlipbookApp },
  { { 13, "GAME OF LIFE",   "Conway Sim",   AppCat::LAB_SIM,  BG_DUNGEON, "A:Run/Pause  B:Seed" }, createLifeApp },
  { { 14, "DICE & COIN",    "RNG Tools",    AppCat::TOOLS,    BG_TABLE,   "A:Roll/Flip  L/R:Die" }, createDiceApp },
  { { 15, "SCREEN TORCH",   "Full Light",   AppCat::TOOLS,    BG_SPACE,   "A:Color  B:Exit & Restore" }, createTorchApp }
};

uint8_t count() { return TOTAL_APPS; }
const AppEntry& at(uint8_t idx) { return APP_TABLE[idx < TOTAL_APPS ? idx : 0]; }
IApp* createByIndex(uint8_t idx) { return APP_TABLE[idx < TOTAL_APPS ? idx : 0].create(); }

} // namespace apps
