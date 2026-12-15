#pragma once
#include <Arduino.h>
#include "../core/types.h"

namespace net {

enum class WifiConnState : uint8_t {
  IDLE = 0,
  CONNECTING,
  CONNECTED,
  FAILED
};

bool isWifiConfigured(const Settings& cfg);
bool isClockSynced();
void applyClockEpoch(uint32_t utcEpoch, int16_t tzOffsetMin);

// Non-blocking async Wi-Fi connection state machine (60 FPS UI safe!)
void          beginConnect(const Settings& cfg);
WifiConnState pollConnect(uint32_t timeoutMs = 6000);
void          cancelConnect();

// Blocking helper still kept for simple call sites with abort hook
bool connectHomeWifi(const Settings& cfg, uint32_t timeoutMs,
                     bool (*abortFn)(void* user) = nullptr, void* user = nullptr);

bool syncNtpTime(const Settings& cfg, uint32_t timeoutMs = 4500);
bool httpsGet(const char* url, String& outBody, uint16_t timeoutMs = 5000);

} // namespace net
