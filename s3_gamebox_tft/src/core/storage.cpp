#include "storage.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const TrophyDef TROPHIES[NUM_TROPHIES] = {
  { "FIRST_RUN",  "FIRST BOOT",      "Play any game to completion",    15 },
  { "FLAPPY_10",  "SKY ACE",         "Score 10+ in Flappy Bird",       25 },
  { "SNAKE_15",   "NEONVIPER",       "Reach 15+ length in Snake",      25 },
  { "TETRIS_1K",  "STACK MASTER",    "Score 1000+ in Tetris",          35 },
  { "DINO_500",   "JURASSIC RUN",    "Score 500+ in Dino Runner",      25 },
  { "PONG_WIN",   "NET ACE",         "Beat AI in Pong",                20 },
  { "F1_LAP",     "APEX RACER",      "Score 2500+ in Horizon F1",      40 },
  { "PO_CHAMPS",  "WORLD BELT",      "Defeat a Pocket Punch-Out boss", 40 },
  { "CONTRA_CLR", "JUNGLE COMMANDO", "Beat Stage 1 Boss in Contra HD", 50 },
  { "DOOM_EXIT",  "SLAYER",          "Clear a DOOM-Lite sector",       45 },
  { "WORDLE_WIN", "LEXICON",         "Solve an Online Wordle puzzle",  35 },
  { "BOSS_SLAY",  "BULLET DANCER",   "Defeat 3 waves in Boss Rush",    40 },
  { "2048_512",   "POWER OF TWO",    "Merge a 512 tile in 2048",       30 },
  { "SUDOKU_CLR", "LOGIC SOLVER",    "Solve a 6x6 Sudoku board",       30 },
  { "COLLECT_10", "ARCADE FAN",      "Play 10 total rounds",           25 },
  { "WIFI_SYNC",  "CONNECTED",       "Save home Wi-Fi via Portal",     20 }
};

uint32_t Storage::crc32(const void* data, size_t len) {
  const uint8_t* p = (const uint8_t*)data;
  uint32_t c = 0xFFFFFFFFUL;
  for (size_t i = 0; i < len; i++) {
    c ^= p[i];
    for (int b = 0; b < 8; b++) {
      c = (c >> 1) ^ (0xEDB88320UL & (uint32_t)(-(int32_t)(c & 1)));
    }
  }
  return ~c;
}

void Storage::resetSettingsDefaults() {
  Settings def;
  cfg = def;
  cfg.crc32 = crc32(&cfg, offsetof(Settings, crc32));
}

void Storage::loadAll() {
  resetSettingsDefaults();
  Preferences p;
  if (p.begin("gbs3", true)) {
    size_t clen = p.getBytesLength("cfg");
    if (clen == sizeof(Settings)) {
      Settings tmp;
      if (p.getBytes("cfg", &tmp, sizeof(tmp)) == sizeof(tmp) &&
          tmp.magic == 0x47425333UL && tmp.version == 115 &&
          tmp.crc32 == crc32(&tmp, offsetof(Settings, crc32))) {
        tmp.wifiSsid[32] = 0;
        tmp.wifiPass[64] = 0;
        if (tmp.spiMHz != 40 && tmp.spiMHz != 80) tmp.spiMHz = 40;
        if (tmp.hapticLevel > 3) tmp.hapticLevel = 2;
        if (tmp.batMode > 2) tmp.batMode = 1;
        if (tmp.batCalPct < 80 || tmp.batCalPct > 120) tmp.batCalPct = 100;
        if (tmp.joy.maxX < tmp.joy.centerX + 200) tmp.joy.maxX = 3840;
        if (tmp.joy.minX + 200 > tmp.joy.centerX) tmp.joy.minX = 260;
        if (tmp.joy.maxY < tmp.joy.centerY + 200) tmp.joy.maxY = 3840;
        if (tmp.joy.minY + 200 > tmp.joy.centerY) tmp.joy.minY = 260;
        cfg = tmp;
      }
    }
    size_t slen = p.getBytesLength("stats");
    if (slen == sizeof(PlayerStats)) {
      PlayerStats st;
      if (p.getBytes("stats", &st, sizeof(st)) == sizeof(st)) {
        st.petName[11] = 0;
        stats = st;
      }
    }
    p.end();
  }
}

void Storage::saveSettings() {
  cfg.magic = 0x47425333UL;
  cfg.version = 115;
  cfg.crc32 = crc32(&cfg, offsetof(Settings, crc32));
  Preferences p;
  if (p.begin("gbs3", false)) {
    p.putBytes("cfg", &cfg, sizeof(cfg));
    p.end();
  }
}

void Storage::saveStats() {
  Preferences p;
  if (p.begin("gbs3", false)) {
    p.putBytes("stats", &stats, sizeof(stats));
    p.end();
  }
}

void Storage::wipeAll() {
  {
    Preferences p;
    if (p.begin("gbs3", false)) { p.clear(); p.end(); }
  }
  {
    Preferences p;
    if (p.begin("gbs3_sav", false)) { p.clear(); p.end(); }
  }
  resetSettingsDefaults();
  stats = PlayerStats{};
  saveSettings();
  saveStats();
}

int32_t Storage::getHigh(uint8_t gameId) {
  char k[10];
  snprintf(k, sizeof(k), "hs_%u", (unsigned)gameId);
  Preferences p;
  if (!p.begin("gbs3", true)) return 0;
  int32_t v = p.getInt(k, 0);
  p.end();
  return v;
}

void Storage::getTop3(uint8_t gameId, int32_t out3[3]) {
  out3[0] = out3[1] = out3[2] = 0;
  Preferences p;
  if (!p.begin("gbs3", true)) return;
  char k1[10], k2[12], k3[12];
  snprintf(k1, sizeof(k1), "hs_%u",  (unsigned)gameId);
  snprintf(k2, sizeof(k2), "hs2_%u", (unsigned)gameId);
  snprintf(k3, sizeof(k3), "hs3_%u", (unsigned)gameId);
  out3[0] = p.getInt(k1, 0);
  out3[1] = p.getInt(k2, 0);
  out3[2] = p.getInt(k3, 0);
  p.end();
}

bool Storage::recordScore(uint8_t gameId, int32_t score, uint16_t bonusCoins, uint8_t /*maxGames*/) {
  bool newRec = false;
  if (score > 0) {
    int32_t top[3] = {};
    getTop3(gameId, top);
    if (score > top[0]) newRec = true;
    int pos = -1;
    for (int i = 0; i < 3; i++) {
      if (score > top[i]) { pos = i; break; }
    }
    if (pos >= 0) {
      for (int i = 2; i > pos; i--) top[i] = top[i - 1];
      top[pos] = score;
      Preferences p;
      if (p.begin("gbs3", false)) {
        char k1[10], k2[12], k3[12];
        snprintf(k1, sizeof(k1), "hs_%u",  (unsigned)gameId);
        snprintf(k2, sizeof(k2), "hs2_%u", (unsigned)gameId);
        snprintf(k3, sizeof(k3), "hs3_%u", (unsigned)gameId);
        p.putInt(k1, top[0]);
        if (top[1] > 0) p.putInt(k2, top[1]);
        if (top[2] > 0) p.putInt(k3, top[2]);
        p.end();
      }
    }
  }
  stats.totalPlayed++;
  stats.coins += bonusCoins + (newRec ? 10U : 2U);
  pushRecent(gameId);
  saveStats();
  return newRec;
}

uint32_t Storage::getBestF1LapMs() {
  Preferences p;
  if (!p.begin("gbs3", true)) return 0;
  uint32_t v = p.getUInt("f1_lap", 0);
  p.end();
  return v;
}

void Storage::saveBestF1LapMs(uint32_t lapMs) {
  if (lapMs == 0) return;
  uint32_t cur = getBestF1LapMs();
  if (cur == 0 || lapMs < cur) {
    Preferences p;
    if (p.begin("gbs3", false)) { p.putUInt("f1_lap", lapMs); p.end(); }
  }
}

bool Storage::isFav(uint8_t gameId) const {
  if (gameId < 32) return (stats.favMaskLo & (1UL << gameId)) != 0;
  if (gameId < 64) return (stats.favMaskHi & (1UL << (gameId - 32))) != 0;
  return false;
}

void Storage::toggleFav(uint8_t gameId) {
  if (gameId < 32) stats.favMaskLo ^= (1UL << gameId);
  else if (gameId < 64) stats.favMaskHi ^= (1UL << (gameId - 32));
  saveStats();
}

void Storage::pushRecent(uint8_t gameId) {
  int pos = 3;
  for (int i = 0; i < 4; i++) {
    if (stats.recentIds[i] == gameId) { pos = i; break; }
  }
  for (int i = pos; i > 0; i--) stats.recentIds[i] = stats.recentIds[i - 1];
  stats.recentIds[0] = gameId;
}

bool Storage::hasTrophy(uint8_t bitIdx) const {
  if (bitIdx >= NUM_TROPHIES) return false;
  return (stats.trophiesMask & (1UL << bitIdx)) != 0;
}

bool Storage::awardTrophy(uint8_t bitIdx, const char** outTitle) {
  if (bitIdx >= NUM_TROPHIES) return false;
  uint32_t mask = 1UL << bitIdx;
  if (stats.trophiesMask & mask) return false;
  stats.trophiesMask |= mask;
  stats.coins += TROPHIES[bitIdx].rewardCoins;
  saveStats();
  if (outTitle) *outTitle = TROPHIES[bitIdx].title;
  return true;
}

bool Storage::getCachedWord(uint32_t dayBucket, char outWord[6]) {
  Preferences p;
  if (!p.begin("gbs3_sav", true)) return false;
  uint32_t savedDay = p.getUInt("w_day", 0);
  size_t len = p.getBytesLength("w_txt");
  if (savedDay == dayBucket && len == 6) {
    p.getBytes("w_txt", outWord, 6);
    outWord[5] = 0;
    p.end();
    return true;
  }
  p.end();
  return false;
}

void Storage::setCachedWord(uint32_t dayBucket, const char* word) {
  if (!word || strlen(word) != 5) return;
  char w[6];
  memcpy(w, word, 5);
  w[5] = 0;
  Preferences p;
  if (p.begin("gbs3_sav", false)) {
    p.putUInt("w_day", dayBucket);
    p.putBytes("w_txt", w, 6);
    p.end();
  }
}

void Storage::clearBlob(const char* key) {
  Preferences p;
  if (p.begin("gbs3_sav", false)) {
    p.remove(key);
    p.end();
  }
}

void Storage::exportJson(String& out, uint8_t gameCount) {
  out = "{\"v\":110,\"coins\":";
  out += String((unsigned long)stats.coins);
  out += ",\"played\":";
  out += String((unsigned long)stats.totalPlayed);
  out += ",\"trophies\":";
  out += String((unsigned long)stats.trophiesMask);
  out += ",\"favLo\":";
  out += String((unsigned long)stats.favMaskLo);
  out += ",\"favHi\":";
  out += String((unsigned long)stats.favMaskHi);
  out += ",\"theme\":";
  out += String((int)cfg.themeId);
  out += ",\"bright\":";
  out += String((int)cfg.brightness);
  out += ",\"ips\":";
  out += String(cfg.ipsInvert ? 1 : 0);
  out += ",\"scan\":";
  out += String(cfg.scanlines ? 1 : 0);
  out += ",\"sleep\":";
  out += String((int)cfg.sleepMins);
  out += ",\"tz\":";
  out += String((int)cfg.tzOffsetMin);
  out += ",\"hs\":[";
  for (uint8_t i = 0; i < gameCount; i++) {
    if (i) out += ",";
    out += String((long)getHigh(i));
  }
  out += "]}";
}

static bool extractJsonNum(const String& json, const char* key, long& outVal) {
  String pat = String("\"") + key + "\":";
  int pos = json.indexOf(pat);
  if (pos < 0) return false;
  pos += pat.length();
  while (pos < (int)json.length() && (json[pos] == ' ' || json[pos] == '\t')) pos++;
  outVal = strtol(json.c_str() + pos, nullptr, 10);
  return true;
}

bool Storage::importJson(const String& json, uint8_t gameCount) {
  long v = 0;
  if (!extractJsonNum(json, "v", v) || v < 100) return false;
  if (extractJsonNum(json, "coins", v) && v >= 0) stats.coins = (uint32_t)v;
  if (extractJsonNum(json, "played", v) && v >= 0) stats.totalPlayed = (uint32_t)v;
  if (extractJsonNum(json, "trophies", v)) stats.trophiesMask = (uint32_t)v;
  if (extractJsonNum(json, "favLo", v)) stats.favMaskLo = (uint32_t)v;
  if (extractJsonNum(json, "favHi", v)) stats.favMaskHi = (uint32_t)v;
  if (extractJsonNum(json, "theme", v)) cfg.themeId = (uint8_t)(v & 3);
  if (extractJsonNum(json, "bright", v) && v >= 32 && v <= 255) cfg.brightness = (uint8_t)v;
  if (extractJsonNum(json, "ips", v)) cfg.ipsInvert = (v != 0);
  if (extractJsonNum(json, "scan", v)) cfg.scanlines = (v != 0);
  if (extractJsonNum(json, "sleep", v) && v >= 0 && v <= 15) cfg.sleepMins = (uint8_t)v;
  if (extractJsonNum(json, "tz", v)) cfg.tzOffsetMin = (int16_t)v;

  int hsPos = json.indexOf("\"hs\":[");
  if (hsPos >= 0) {
    const char* p = json.c_str() + hsPos + 6;
    Preferences prefs;
    if (prefs.begin("gbs3", false)) {
      for (uint8_t i = 0; i < gameCount && *p && *p != ']'; i++) {
        char* endPtr = nullptr;
        long sc = strtol(p, &endPtr, 10);
        if (endPtr == p) break;
        if (sc > 0) {
          char k[10];
          snprintf(k, sizeof(k), "hs_%u", (unsigned)i);
          prefs.putInt(k, (int32_t)sc);
        }
        p = endPtr;
        while (*p == ',' || *p == ' ') p++;
      }
      prefs.end();
    }
  }
  saveSettings();
  saveStats();
  return true;
}
