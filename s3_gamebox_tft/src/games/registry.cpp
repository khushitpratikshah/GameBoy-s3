#include "registry.h"
#include "flagship_games.h"
#include "classics_all.h"

namespace games {

static const GameEntry GAME_TABLE[TOTAL_GAMES] = {
  { {  0, "HORIZON F1",   "160x108 GP",   GameCat::ACTION,  BG_CITY,    "Stick:Steer  Up:ERS  B:Brake",       true,  false }, createHorizonF1Game },
  { {  1, "PUNCH-OUT!!",  "160x108 Ring", GameCat::ACTION,  BG_SYNTH,   "A:Punch  Left/Right:Dodge  Dn:Guard", true,  false }, createPunchOutGame },
  { {  2, "CONTRA HD",    "Run & Gun",    GameCat::SHOOT,   BG_DUNGEON, "Stick:Aim  A:Jump  B:Fire",           true,  false }, createContraHdGame },
  { {  3, "DOOM-LITE",    "3D FPS",       GameCat::RETRO3D, BG_DUNGEON, "Stick:Move/Turn  A:Shoot  B:Strafe",   true,  false }, createDoomLiteGame },
  { {  4, "WORDLE",       "Online 5-Ltr", GameCat::PUZZLE,  BG_SPACE,   "Stick:Letter  A:Pick/Go  B:Del",      false, false }, createWordleGame },
  { {  5, "FLAPPY BIRD",  "160x108 HD",   GameCat::CLASSIC, BG_CITY,    "A/Up:Flap  Pass pipes",               true,  false }, createFlappyGame },
  { {  6, "NEON SNAKE",   "Arcade",       GameCat::CLASSIC, BG_SYNTH,   "Stick:Steer  Collect food",           false, false }, createSnakeGame },
  { {  7, "TETRIS",       "160x108 7Bag", GameCat::PUZZLE,  BG_SPACE,   "L/R:Move  Up:HardDrop  A:Rot  B:Hold", true,  false }, createTetrisGame },
  { {  8, "PONG PRO",     "1P / 2P",      GameCat::CLASSIC, BG_TABLE,   "Up/Dn:Paddle  2P Phone Ready",        false, true  }, createPongGame },
  { {  9, "BREAKOUT",     "160x108 HD",   GameCat::CLASSIC, BG_SYNTH,   "Left/Right:Paddle  Break armored",    true,  false }, createBreakoutGame },
  { { 10, "DINO RUN",     "160x108 HD",   GameCat::ACTION,  BG_DESERT,  "A/Up:Jump  Down:Duck Ptero",          true,  false }, createDinoRunGame },
  { { 11, "INVADERS",     "Wave Shooter", GameCat::SHOOT,   BG_SPACE,   "Left/Right:Move  A:Laser",            false, false }, createInvadersGame },
  { { 12, "STAR DODGER",  "Survival",     GameCat::ACTION,  BG_SPACE,   "Stick:Move  Avoid meteors",           false, false }, createDodgerGame },
  { { 13, "SIMON SAYS",   "Visual Mem",   GameCat::PUZZLE,  BG_SYNTH,   "Stick:Direction  Repeat flash",       false, false }, createSimonGame },
  { { 14, "WHACK MOLE",   "Reflexes",     GameCat::ACTION,  BG_ALPINE,  "Stick:Aim pit  A:Hammer",             false, false }, createWhackMoleGame },
  { { 15, "PAC-MAN",      "160x108 HD",   GameCat::CLASSIC, BG_DUNGEON, "Stick:Turn  Eat dots & ghosts",       true,  false }, createPacmanGame },
  { { 16, "2048",         "Auto-Save",    GameCat::PUZZLE,  BG_TABLE,   "Stick:Slide tiles  CRC Saved",        false, false }, create2048Game },
  { { 17, "ASTEROIDS",    "Vector Space", GameCat::SHOOT,   BG_SPACE,   "L/R:Turn  Up:Thrust  A:Fire",         false, false }, createAsteroidsGame },
  { { 18, "BOSS RUSH",    "160x108 EMP",  GameCat::SHOOT,   BG_DUNGEON, "Stick:Dodge  A:Shoot  B:EMP",         true,  false }, createBossRushGame },
  { { 19, "LUNAR LAND",   "Physics",      GameCat::ACTION,  BG_SPACE,   "A/Up:Thruster  L/R:Drift to Pad",     false, false }, createLunarLanderGame },
  { { 20, "MISSILE CMD",  "Air Defense",  GameCat::SHOOT,   BG_CITY,    "Stick:Crosshair  A:Detonate",         false, false }, createMissileCmdGame },
  { { 21, "FROGGER",      "Cross Road",   GameCat::CLASSIC, BG_OCEAN,   "Stick:Hop across logs",               false, false }, createFroggerGame },
  { { 22, "DEFENDER",     "Side Scroll",  GameCat::SHOOT,   BG_SPACE,   "Stick:Fly  A:Laser",                  false, false }, createDefenderGame },
  { { 23, "MINESWEEPER",  "Logic Grid",   GameCat::PUZZLE,  BG_TABLE,   "Stick:Cursor  A:Reveal  B:Flag",      false, false }, createMinesweeperGame },
  { { 24, "TEMPEST",      "Tube Blaster", GameCat::SHOOT,   BG_SYNTH,   "L/R:Rim  A:Shoot",                    false, false }, createTempestGame },
  { { 25, "15-PUZZLE",    "Auto-Save",    GameCat::PUZZLE,  BG_TABLE,   "Stick:Slide tile  CRC Saved",         false, false }, createPuzzle15Game },
  { { 26, "SUDOKU 6x6",   "Auto-Save",    GameCat::PUZZLE,  BG_TABLE,   "Stick:Cell  A:1-6  B:Clear",          false, false }, createSudoku6Game },
  { { 27, "GALAGA",       "Dive Swarm",   GameCat::SHOOT,   BG_SPACE,   "L/R:Ship  A:Fire",                    false, false }, createGalagaGame },
  { { 28, "HELI CAVE",    "Hold Thrust",  GameCat::ACTION,  BG_ALPINE,  "A:Climb  Thread cavern",              false, false }, createHeliCaveGame },
  { { 29, "TURBO ROAD",   "Lane Racer",   GameCat::ACTION,  BG_CITY,    "L/R:Steer  A:Nitro",                  false, false }, createTurboRoadGame },
  { { 30, "SOKOBAN",      "Auto-Save",    GameCat::PUZZLE,  BG_DUNGEON, "Stick:Push  B:Reset Level",           false, false }, createSokobanGame },
  { { 31, "CONNECT 4",    "AI / 2P",      GameCat::PUZZLE,  BG_TABLE,   "L/R:Col  A:Drop Disc  2P Ready",      false, true  }, createConnect4Game },
  { { 32, "MEMORY MATCH", "Card Pairs",   GameCat::PUZZLE,  BG_TABLE,   "Stick:Cursor  A:Flip Card",           false, false }, createMemoryMatchGame },
  { { 33, "TOWER DEF",    "3 Towers",     GameCat::PUZZLE,  BG_ALPINE,  "L/R:Slot  A:Build/Upg  B:Type",       false, false }, createTowerDefGame },
  { { 34, "ROGUELIKE",    "Dungeon RPG",  GameCat::RETRO3D, BG_DUNGEON, "Stick:Crawl & Strike  Loot Chests",   false, false }, createRoguelikeGame },
  { { 35, "CYBER TRON",   "Lightcycles",  GameCat::CLASSIC, BG_SYNTH,   "Stick:Turn  Trap Rival  2P",          false, true  }, createTronGame },
  { { 36, "BOWLING PRO",  "Hook & Spin",  GameCat::CLASSIC, BG_CITY,    "L/R:Aim/Spin  A:Power & Throw  2P",   false, true  }, createBowlingGame },
  { { 37, "SKI FREE",     "Slalom Run",   GameCat::ACTION,  BG_ALPINE,  "L/R:Carve  A:Boost",                  false, false }, createSkiFreeGame },
  { { 38, "SUB HUNT",     "Depth Charge", GameCat::SHOOT,   BG_OCEAN,   "L/R:Sail  A/B:Drop Charges",          false, false }, createSubHuntGame },
  { { 39, "MATH BLITZ",   "Speed Quiz",   GameCat::PUZZLE,  BG_SPACE,   "L/R:Pick Answer  A:Submit",           false, false }, createMathBlitzGame },
  { { 40, "GEO DASH",     "1-Tap Sync",   GameCat::ACTION,  BG_SYNTH,   "A/Up:Jump cleanly over spikes",       false, false }, createGeoDashGame },
  { { 41, "TANKS ARENA",  "1P / 2P",      GameCat::SHOOT,   BG_DESERT,  "Stick:Drive/Aim  A:Shell  2P",        false, true  }, createTanksGame },
  { { 42, "FISHING PRO",  "Tension Reel", GameCat::CLASSIC, BG_OCEAN,   "A:Cast & Feather Reel Bar",           false, false }, createFishingGame },
  { { 43, "BLACKJACK",    "Casino 21",    GameCat::PUZZLE,  BG_TABLE,   "A:Hit  B:Stand",                      false, false }, createBlackjackGame },
  { { 44, "NONOGRAM",     "Picross Grid", GameCat::PUZZLE,  BG_TABLE,   "Stick:Move  A:Fill  B:Cross",         false, false }, createNonogramGame },
  { { 45, "LODE RUNNER",  "Dig & Gold",   GameCat::ACTION,  BG_DUNGEON, "Stick:Run/Climb  A/B:Dig Facing",     false, false }, createLodeRunnerGame },
  { { 46, "AIR HOCKEY",   "1P / 2P",      GameCat::CLASSIC, BG_SYNTH,   "Stick:Mallet  Smash Puck  2P",        false, true  }, createAirHockeyGame },
  { { 47, "MINI GOLF",    "5 Holes",      GameCat::CLASSIC, BG_ALPINE,  "L/R:Aim  Hold A:Power  Release!",     false, false }, createMiniGolfGame },
  { { 48, "ARTILLERY",    "Wind Ballist", GameCat::SHOOT,   BG_DESERT,  "Stick:Angle/Pow  A:Fire  2P",         false, true  }, createArtilleryGame },
  { { 49, "OTHELLO",      "Reversi 2P",   GameCat::PUZZLE,  BG_TABLE,   "Stick:Cursor  A:Flip Discs  2P",      false, true  }, createOthelloGame },
  { { 50, "PIANO TILES",  "4-Lane Rush",  GameCat::ACTION,  BG_SYNTH,   "L/Dn/Up/R:Hit falling lanes",         false, false }, createPianoTilesGame },
  { { 51, "REACTION",     "Flash Reflex", GameCat::ACTION,  BG_SPACE,   "Wait for Cyan Flash -> Press A!",     false, false }, createReactionGame },
  { { 52, "BOMBERMAN",    "Blast Maze",   GameCat::CLASSIC, BG_DUNGEON, "Stick:Move  A:Drop Bomb",             false, false }, createBombermanGame }
};

uint8_t count() { return TOTAL_GAMES; }
const GameEntry& at(uint8_t idx) { return GAME_TABLE[idx < TOTAL_GAMES ? idx : 0]; }
IApp* createByIndex(uint8_t idx) { return GAME_TABLE[idx < TOTAL_GAMES ? idx : 0].create(); }

} // namespace games
