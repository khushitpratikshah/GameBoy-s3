#pragma once
#include <Arduino.h>
#include <stdint.h>

#ifndef pgm_read_byte
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#endif
#ifndef pgm_read_word
#define pgm_read_word(p) (*(const uint16_t*)(p))
#endif
#ifndef memcpy_P
#define memcpy_P memcpy
#endif
#ifndef PROGMEM
#define PROGMEM
#endif

struct TftGlyph {
  uint16_t off;
  uint8_t  w;
  uint8_t  h;
  uint8_t  adv;
  int8_t   xo;
  int8_t   yo;
};

struct TftFont {
  const uint8_t*  data;
  const TftGlyph* glyphs;
  uint8_t         first;
  uint8_t         last;
  uint8_t         lineH;
};

struct UiArtAsset {
  uint8_t w;
  uint8_t h;
  uint8_t palLen;
  const uint16_t* pal;
  const uint8_t* pix;
};

struct GameBackdrop {
  const uint16_t* pal;
  const uint8_t* data;
};

enum BgId : int8_t {
  BG_NONE = -1,
  BG_SPACE = 0,
  BG_CITY,
  BG_SYNTH,
  BG_DUNGEON,
  BG_ALPINE,
  BG_OCEAN,
  BG_DESERT,
  BG_TABLE,
  BG_COUNT
};

// Fonts
extern const uint8_t FONT_HERO_BITMAP[4760];
extern const TftGlyph FONT_HERO_GLYPHS[95];
extern const TftFont FONT_HERO;
extern const uint8_t FONT_DISPLAY_BITMAP[2006];
extern const TftGlyph FONT_DISPLAY_GLYPHS[95];
extern const TftFont FONT_DISPLAY;
extern const uint8_t FONT_UI_BITMAP[1348];
extern const TftGlyph FONT_UI_GLYPHS[95];
extern const TftFont FONT_UI;
extern const uint8_t FONT_MICRO_BITMAP[831];
extern const TftGlyph FONT_MICRO_GLYPHS[95];
extern const TftFont FONT_MICRO;

// Backdrops
static constexpr uint16_t BG_W = 160;
static constexpr uint16_t BG_H = 108;
static constexpr uint16_t BG_BYTES = 8640;
extern const uint16_t BG_SPACE_PAL[16];
extern const uint8_t BG_SPACE_DATA[8640];
extern const uint16_t BG_CITY_PAL[16];
extern const uint8_t BG_CITY_DATA[8640];
extern const uint16_t BG_SYNTH_PAL[16];
extern const uint8_t BG_SYNTH_DATA[8640];
extern const uint16_t BG_DUNGEON_PAL[16];
extern const uint8_t BG_DUNGEON_DATA[8640];
extern const uint16_t BG_ALPINE_PAL[16];
extern const uint8_t BG_ALPINE_DATA[8640];
extern const uint16_t BG_OCEAN_PAL[16];
extern const uint8_t BG_OCEAN_DATA[8640];
extern const uint16_t BG_DESERT_PAL[16];
extern const uint8_t BG_DESERT_DATA[8640];
extern const uint16_t BG_TABLE_PAL[16];
extern const uint8_t BG_TABLE_DATA[8640];
extern const GameBackdrop GAME_BGS[BG_COUNT];

// Studio UI Icons
static constexpr uint8_t UI_ART_TRANSPARENT = 0xFF;
static constexpr uint8_t UI_SPLASH_HERO_W = 80;
static constexpr uint8_t UI_SPLASH_HERO_H = 44;
extern const uint16_t UI_SPLASH_HERO_PAL[60];
extern const uint8_t UI_SPLASH_HERO_PIX[3520];
extern const UiArtAsset UI_SPLASH_HERO;
static constexpr uint8_t UI_TROPHY_WIN_W = 24;
static constexpr uint8_t UI_TROPHY_WIN_H = 24;
extern const uint16_t UI_TROPHY_WIN_PAL[31];
extern const uint8_t UI_TROPHY_WIN_PIX[576];
extern const UiArtAsset UI_TROPHY_WIN;
static constexpr uint8_t UI_SKULL_OVER_W = 24;
static constexpr uint8_t UI_SKULL_OVER_H = 24;
extern const uint16_t UI_SKULL_OVER_PAL[31];
extern const uint8_t UI_SKULL_OVER_PIX[576];
extern const UiArtAsset UI_SKULL_OVER;
static constexpr uint8_t UI_CAT_GAMES_W = 32;
static constexpr uint8_t UI_CAT_GAMES_H = 32;
extern const uint16_t UI_CAT_GAMES_PAL[31];
extern const uint8_t UI_CAT_GAMES_PIX[1024];
extern const UiArtAsset UI_CAT_GAMES;
static constexpr uint8_t UI_CAT_APPS_W = 32;
static constexpr uint8_t UI_CAT_APPS_H = 32;
extern const uint16_t UI_CAT_APPS_PAL[32];
extern const uint8_t UI_CAT_APPS_PIX[1024];
extern const UiArtAsset UI_CAT_APPS;
static constexpr uint8_t UI_CAT_STATS_W = 32;
static constexpr uint8_t UI_CAT_STATS_H = 32;
extern const uint16_t UI_CAT_STATS_PAL[32];
extern const uint8_t UI_CAT_STATS_PIX[1024];
extern const UiArtAsset UI_CAT_STATS;
static constexpr uint8_t UI_CAT_SETTINGS_W = 32;
static constexpr uint8_t UI_CAT_SETTINGS_H = 32;
extern const uint16_t UI_CAT_SETTINGS_PAL[31];
extern const uint8_t UI_CAT_SETTINGS_PIX[1024];
extern const UiArtAsset UI_CAT_SETTINGS;
static constexpr uint8_t UI_MINI_SHOOT_W = 16;
static constexpr uint8_t UI_MINI_SHOOT_H = 16;
extern const uint16_t UI_MINI_SHOOT_PAL[32];
extern const uint8_t UI_MINI_SHOOT_PIX[256];
extern const UiArtAsset UI_MINI_SHOOT;
static constexpr uint8_t UI_MINI_CLASSIC_W = 16;
static constexpr uint8_t UI_MINI_CLASSIC_H = 16;
extern const uint16_t UI_MINI_CLASSIC_PAL[28];
extern const uint8_t UI_MINI_CLASSIC_PIX[256];
extern const UiArtAsset UI_MINI_CLASSIC;
static constexpr uint8_t UI_MINI_PUZZLE_W = 16;
static constexpr uint8_t UI_MINI_PUZZLE_H = 16;
extern const uint16_t UI_MINI_PUZZLE_PAL[32];
extern const uint8_t UI_MINI_PUZZLE_PIX[256];
extern const UiArtAsset UI_MINI_PUZZLE;
static constexpr uint8_t UI_MINI_3D_W = 16;
static constexpr uint8_t UI_MINI_3D_H = 16;
extern const uint16_t UI_MINI_3D_PAL[32];
extern const uint8_t UI_MINI_3D_PIX[256];
extern const UiArtAsset UI_MINI_3D;
static constexpr uint8_t UI_MINI_ACTION_W = 16;
static constexpr uint8_t UI_MINI_ACTION_H = 16;
extern const uint16_t UI_MINI_ACTION_PAL[32];
extern const uint8_t UI_MINI_ACTION_PIX[256];
extern const UiArtAsset UI_MINI_ACTION;
static constexpr uint8_t UI_MINI_APP_W = 16;
static constexpr uint8_t UI_MINI_APP_H = 16;
extern const uint16_t UI_MINI_APP_PAL[32];
extern const uint8_t UI_MINI_APP_PIX[256];
extern const UiArtAsset UI_MINI_APP;

// PAL16 Classic Sprites
static constexpr uint8_t SPR_HEART_W = 5;
static constexpr uint8_t SPR_HEART_H = 5;
extern const uint8_t SPR_HEART[25];
static constexpr uint8_t SPR_APPLE_W = 5;
static constexpr uint8_t SPR_APPLE_H = 5;
extern const uint8_t SPR_APPLE[25];
static constexpr uint8_t SPR_GHOST_W = 7;
static constexpr uint8_t SPR_GHOST_H = 7;
extern const uint8_t SPR_GHOST[49];
static constexpr uint8_t SPR_GHOST_B_W = 7;
static constexpr uint8_t SPR_GHOST_B_H = 7;
extern const uint8_t SPR_GHOST_B[49];
static constexpr uint8_t SPR_BIRD_UP_W = 9;
static constexpr uint8_t SPR_BIRD_UP_H = 7;
extern const uint8_t SPR_BIRD_UP[63];
static constexpr uint8_t SPR_BIRD_DN_W = 9;
static constexpr uint8_t SPR_BIRD_DN_H = 7;
extern const uint8_t SPR_BIRD_DN[63];
static constexpr uint8_t SPR_DINO_A_W = 9;
static constexpr uint8_t SPR_DINO_A_H = 10;
extern const uint8_t SPR_DINO_A[90];
static constexpr uint8_t SPR_DINO_B_W = 9;
static constexpr uint8_t SPR_DINO_B_H = 10;
extern const uint8_t SPR_DINO_B[90];
static constexpr uint8_t SPR_INV0_W = 9;
static constexpr uint8_t SPR_INV0_H = 6;
extern const uint8_t SPR_INV0[54];
static constexpr uint8_t SPR_INV0_B_W = 9;
static constexpr uint8_t SPR_INV0_B_H = 6;
extern const uint8_t SPR_INV0_B[54];
static constexpr uint8_t SPR_INV1_W = 9;
static constexpr uint8_t SPR_INV1_H = 6;
extern const uint8_t SPR_INV1[54];
static constexpr uint8_t SPR_INV1_B_W = 9;
static constexpr uint8_t SPR_INV1_B_H = 6;
extern const uint8_t SPR_INV1_B[54];
static constexpr uint8_t SPR_INV2_W = 9;
static constexpr uint8_t SPR_INV2_H = 6;
extern const uint8_t SPR_INV2[54];
static constexpr uint8_t SPR_INV2_B_W = 9;
static constexpr uint8_t SPR_INV2_B_H = 6;
extern const uint8_t SPR_INV2_B[54];
static constexpr uint8_t SPR_CANNON_W = 9;
static constexpr uint8_t SPR_CANNON_H = 6;
extern const uint8_t SPR_CANNON[54];
static constexpr uint8_t SPR_JET_W = 9;
static constexpr uint8_t SPR_JET_H = 7;
extern const uint8_t SPR_JET[63];
static constexpr uint8_t SPR_FROG_W = 7;
static constexpr uint8_t SPR_FROG_H = 7;
extern const uint8_t SPR_FROG[49];
static constexpr uint8_t SPR_BOMBER_W = 7;
static constexpr uint8_t SPR_BOMBER_H = 7;
extern const uint8_t SPR_BOMBER[49];
static constexpr uint8_t SPR_BOMB_W = 7;
static constexpr uint8_t SPR_BOMB_H = 6;
extern const uint8_t SPR_BOMB[42];
static constexpr uint8_t SPR_BOMB_B_W = 7;
static constexpr uint8_t SPR_BOMB_B_H = 6;
extern const uint8_t SPR_BOMB_B[42];
static constexpr uint8_t SPR_SLIME_W = 7;
static constexpr uint8_t SPR_SLIME_H = 6;
extern const uint8_t SPR_SLIME[42];
static constexpr uint8_t SPR_SLIME_B_W = 7;
static constexpr uint8_t SPR_SLIME_B_H = 6;
extern const uint8_t SPR_SLIME_B[42];
static constexpr uint8_t SPR_GALAGA_W = 9;
static constexpr uint8_t SPR_GALAGA_H = 6;
extern const uint8_t SPR_GALAGA[54];
static constexpr uint8_t SPR_GALAGA_B_W = 9;
static constexpr uint8_t SPR_GALAGA_B_H = 6;
extern const uint8_t SPR_GALAGA_B[54];
static constexpr uint8_t SPR_HELI_W = 11;
static constexpr uint8_t SPR_HELI_H = 6;
extern const uint8_t SPR_HELI[66];
static constexpr uint8_t SPR_RACER_W = 9;
static constexpr uint8_t SPR_RACER_H = 11;
extern const uint8_t SPR_RACER[99];
static constexpr uint8_t SPR_HERO_W = 7;
static constexpr uint8_t SPR_HERO_H = 7;
extern const uint8_t SPR_HERO[49];
static constexpr uint8_t SPR_CHEST_W = 7;
static constexpr uint8_t SPR_CHEST_H = 6;
extern const uint8_t SPR_CHEST[42];
static constexpr uint8_t SPR_GEM_W = 7;
static constexpr uint8_t SPR_GEM_H = 7;
extern const uint8_t SPR_GEM[49];
static constexpr uint8_t SPR_FISH_W = 9;
static constexpr uint8_t SPR_FISH_H = 6;
extern const uint8_t SPR_FISH[54];
static constexpr uint8_t SPR_SKIER_W = 7;
static constexpr uint8_t SPR_SKIER_H = 7;
extern const uint8_t SPR_SKIER[49];
static constexpr uint8_t SPR_TREE_W = 7;
static constexpr uint8_t SPR_TREE_H = 7;
extern const uint8_t SPR_TREE[49];
static constexpr uint8_t SPR_TANK_W = 9;
static constexpr uint8_t SPR_TANK_H = 7;
extern const uint8_t SPR_TANK[63];
static constexpr uint8_t SPR_GEOCUBE_W = 8;
static constexpr uint8_t SPR_GEOCUBE_H = 8;
extern const uint8_t SPR_GEOCUBE[64];
static constexpr uint8_t SPR_MOLE_W = 9;
static constexpr uint8_t SPR_MOLE_H = 7;
extern const uint8_t SPR_MOLE[63];
static constexpr uint8_t SPR_CRATE_W = 7;
static constexpr uint8_t SPR_CRATE_H = 7;
extern const uint8_t SPR_CRATE[49];
static constexpr uint8_t SPR_BOSS_W = 19;
static constexpr uint8_t SPR_BOSS_H = 9;
extern const uint8_t SPR_BOSS[171];
static constexpr uint8_t SPR_BOAT_W = 9;
static constexpr uint8_t SPR_BOAT_H = 7;
extern const uint8_t SPR_BOAT[63];

// Contra HD Sprites
static constexpr uint8_t CONTRA_TRANSPARENT = 0xFF;
extern const uint16_t CPAL[32];
static constexpr uint8_t CSPR_HERO_RUN_A_W = 16;
static constexpr uint8_t CSPR_HERO_RUN_A_H = 22;
extern const uint8_t CSPR_HERO_RUN_A[352];
static constexpr uint8_t CSPR_HERO_RUN_B_W = 16;
static constexpr uint8_t CSPR_HERO_RUN_B_H = 22;
extern const uint8_t CSPR_HERO_RUN_B[352];
static constexpr uint8_t CSPR_HERO_AIM_UP_W = 16;
static constexpr uint8_t CSPR_HERO_AIM_UP_H = 22;
extern const uint8_t CSPR_HERO_AIM_UP[352];
static constexpr uint8_t CSPR_HERO_AIM_DIAG_W = 16;
static constexpr uint8_t CSPR_HERO_AIM_DIAG_H = 22;
extern const uint8_t CSPR_HERO_AIM_DIAG[352];
static constexpr uint8_t CSPR_HERO_PRONE_W = 22;
static constexpr uint8_t CSPR_HERO_PRONE_H = 12;
extern const uint8_t CSPR_HERO_PRONE[264];
static constexpr uint8_t CSPR_HERO_JUMP_W = 14;
static constexpr uint8_t CSPR_HERO_JUMP_H = 14;
extern const uint8_t CSPR_HERO_JUMP[196];
static constexpr uint8_t CSPR_TROOPER_A_W = 14;
static constexpr uint8_t CSPR_TROOPER_A_H = 20;
extern const uint8_t CSPR_TROOPER_A[280];
static constexpr uint8_t CSPR_TROOPER_B_W = 14;
static constexpr uint8_t CSPR_TROOPER_B_H = 20;
extern const uint8_t CSPR_TROOPER_B[280];
static constexpr uint8_t CSPR_TURRET_W = 14;
static constexpr uint8_t CSPR_TURRET_H = 14;
extern const uint8_t CSPR_TURRET[196];
static constexpr uint8_t CSPR_POD_W = 12;
static constexpr uint8_t CSPR_POD_H = 9;
extern const uint8_t CSPR_POD[108];
static constexpr uint8_t CSPR_BOSS_W = 36;
static constexpr uint8_t CSPR_BOSS_H = 62;
extern const uint8_t CSPR_BOSS[2232];

// F1 Horizon Sprites
static constexpr uint8_t F1_PAL_TRANSPARENT = 0xFF;
extern const uint16_t F1_PAL[32];
static constexpr uint8_t F1_CAR_MID_W = 32;
static constexpr uint8_t F1_CAR_MID_H = 18;
extern const uint8_t F1_CAR_MID[576];
static constexpr uint8_t F1_CAR_L_W = 32;
static constexpr uint8_t F1_CAR_L_H = 18;
extern const uint8_t F1_CAR_L[576];
static constexpr uint8_t F1_CAR_R_W = 32;
static constexpr uint8_t F1_CAR_R_H = 18;
extern const uint8_t F1_CAR_R[576];
static constexpr uint8_t F1_RIVAL_RED_W = 28;
static constexpr uint8_t F1_RIVAL_RED_H = 16;
extern const uint8_t F1_RIVAL_RED[448];
static constexpr uint8_t F1_RIVAL_GOLD_W = 28;
static constexpr uint8_t F1_RIVAL_GOLD_H = 16;
extern const uint8_t F1_RIVAL_GOLD[448];
static constexpr uint8_t F1_PROP_TREE_W = 16;
static constexpr uint8_t F1_PROP_TREE_H = 22;
extern const uint8_t F1_PROP_TREE[352];

// Punch-Out Sprites
static constexpr uint8_t BOX_PAL_TRANSPARENT = 0xFF;
extern const uint16_t BOX_PAL[32];
static constexpr uint8_t BOX_OPP_IDLE_W = 44;
static constexpr uint8_t BOX_OPP_IDLE_H = 52;
extern const uint8_t BOX_OPP_IDLE[2288];
static constexpr uint8_t BOX_OPP_TELL_W = 44;
static constexpr uint8_t BOX_OPP_TELL_H = 52;
extern const uint8_t BOX_OPP_TELL[2288];
static constexpr uint8_t BOX_OPP_PUNCH_W = 44;
static constexpr uint8_t BOX_OPP_PUNCH_H = 52;
extern const uint8_t BOX_OPP_PUNCH[2288];
static constexpr uint8_t BOX_OPP_HIT_W = 44;
static constexpr uint8_t BOX_OPP_HIT_H = 52;
extern const uint8_t BOX_OPP_HIT[2288];
static constexpr uint8_t BOX_PLY_IDLE_W = 36;
static constexpr uint8_t BOX_PLY_IDLE_H = 34;
extern const uint8_t BOX_PLY_IDLE[1224];
static constexpr uint8_t BOX_PLY_JAB_W = 36;
static constexpr uint8_t BOX_PLY_JAB_H = 34;
extern const uint8_t BOX_PLY_JAB[1224];
static constexpr uint8_t BOX_PLY_UPPER_W = 36;
static constexpr uint8_t BOX_PLY_UPPER_H = 34;
extern const uint8_t BOX_PLY_UPPER[1224];
static constexpr uint8_t BOX_PLY_DODGE_W = 36;
static constexpr uint8_t BOX_PLY_DODGE_H = 34;
extern const uint8_t BOX_PLY_DODGE[1224];

// DOOM-Lite Sprites
static constexpr uint8_t DOOM_PAL_TRANSPARENT = 0xFF;
extern const uint16_t DOOM_PAL[32];
static constexpr uint8_t DOOM_GUN_IDLE_W = 44;
static constexpr uint8_t DOOM_GUN_IDLE_H = 30;
extern const uint8_t DOOM_GUN_IDLE[1320];
static constexpr uint8_t DOOM_GUN_FIRE_W = 44;
static constexpr uint8_t DOOM_GUN_FIRE_H = 30;
extern const uint8_t DOOM_GUN_FIRE[1320];
static constexpr uint8_t DOOM_DRONE_A_W = 20;
static constexpr uint8_t DOOM_DRONE_A_H = 20;
extern const uint8_t DOOM_DRONE_A[400];
static constexpr uint8_t DOOM_DRONE_B_W = 20;
static constexpr uint8_t DOOM_DRONE_B_H = 20;
extern const uint8_t DOOM_DRONE_B[400];
static constexpr uint8_t DOOM_MEDKIT_W = 14;
static constexpr uint8_t DOOM_MEDKIT_H = 14;
extern const uint8_t DOOM_MEDKIT[196];
static constexpr uint8_t DOOM_TEX_WALL_W = 16;
static constexpr uint8_t DOOM_TEX_WALL_H = 16;
extern const uint8_t DOOM_TEX_WALL[256];
