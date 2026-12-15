#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <stdint.h>
#include "types.h"

struct SaveEnvelopeHdr {
  uint32_t magic;
  uint16_t version;
  uint16_t payloadSize;
  uint32_t crc;
};

static constexpr int NUM_TROPHIES = 16;
extern const TrophyDef TROPHIES[NUM_TROPHIES];

class Storage {
public:
  Settings    cfg;
  PlayerStats stats;

  static uint32_t crc32(const void* data, size_t len);

  void loadAll();
  void resetSettingsDefaults();
  void saveSettings();
  void saveStats();
  void wipeAll();

  int32_t getHigh(uint8_t gameId);
  void    getTop3(uint8_t gameId, int32_t out3[3]);
  bool    recordScore(uint8_t gameId, int32_t score, uint16_t bonusCoins, uint8_t maxGames = 60);
  uint32_t getBestF1LapMs();
  void     saveBestF1LapMs(uint32_t lapMs);

  bool isFav(uint8_t gameId) const;
  void toggleFav(uint8_t gameId);
  void pushRecent(uint8_t gameId);

  bool hasTrophy(uint8_t bitIdx) const;
  bool awardTrophy(uint8_t bitIdx, const char** outTitle = nullptr);

  bool getCachedWord(uint32_t dayBucket, char outWord[6]);
  void setCachedWord(uint32_t dayBucket, const char* word);

  void exportJson(String& out, uint8_t gameCount);
  bool importJson(const String& json, uint8_t gameCount);

  template <typename T>
  bool saveBlobCrc(const char* key, uint32_t magic, uint16_t ver, const T& payload) {
    uint8_t buf[sizeof(SaveEnvelopeHdr) + sizeof(T)];
    SaveEnvelopeHdr hdr{ magic, ver, (uint16_t)sizeof(T), crc32(&payload, sizeof(T)) };
    memcpy(buf, &hdr, sizeof(hdr));
    memcpy(buf + sizeof(hdr), &payload, sizeof(T));
    Preferences p;
    if (!p.begin("gbs3_sav", false)) return false;
    size_t w = p.putBytes(key, buf, sizeof(buf));
    p.end();
    return w == sizeof(buf);
  }

  template <typename T>
  bool loadBlobCrc(const char* key, uint32_t magic, uint16_t ver, T& outPayload) {
    Preferences p;
    if (!p.begin("gbs3_sav", true)) return false;
    size_t len = p.getBytesLength(key);
    if (len != sizeof(SaveEnvelopeHdr) + sizeof(T)) {
      p.end();
      return false;
    }
    uint8_t buf[sizeof(SaveEnvelopeHdr) + sizeof(T)];
    size_t r = p.getBytes(key, buf, sizeof(buf));
    p.end();
    if (r != sizeof(buf)) return false;
    SaveEnvelopeHdr hdr{};
    memcpy(&hdr, buf, sizeof(hdr));
    if (hdr.magic != magic || hdr.version != ver || hdr.payloadSize != sizeof(T)) return false;
    if (crc32(buf + sizeof(hdr), sizeof(T)) != hdr.crc) return false;
    memcpy(&outPayload, buf + sizeof(hdr), sizeof(T));
    return true;
  }

  void clearBlob(const char* key);
};
