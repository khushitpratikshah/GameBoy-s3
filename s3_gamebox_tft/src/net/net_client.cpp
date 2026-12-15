#include "net_client.h"
#include <WiFi.h>
#include <time.h>

#ifndef HOST_TFT_EMU
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <sys/time.h>
#endif

namespace net {

static WifiConnState g_connState = WifiConnState::IDLE;
static uint32_t      g_connStart = 0;

bool isWifiConfigured(const Settings& cfg) {
  return cfg.wifiSsid[0] != 0;
}

bool isClockSynced() {
  return time(nullptr) > 1700000000L;
}

void applyClockEpoch(uint32_t utcEpoch, int16_t tzOffsetMin) {
#ifndef HOST_TFT_EMU
  struct timeval tv;
  tv.tv_sec = (time_t)utcEpoch + (time_t)tzOffsetMin * 60;
  tv.tv_usec = 0;
  settimeofday(&tv, nullptr);
#else
  (void)utcEpoch; (void)tzOffsetMin;
#endif
}

void beginConnect(const Settings& cfg) {
  if (!isWifiConfigured(cfg)) {
    g_connState = WifiConnState::FAILED;
    return;
  }
  if (WiFi.status() == WL_CONNECTED) {
    g_connState = WifiConnState::CONNECTED;
    return;
  }
  g_connStart = millis();
  g_connState = WifiConnState::CONNECTING;
#ifndef HOST_TFT_EMU
  WiFi.mode(WIFI_STA);
  WiFi.begin(cfg.wifiSsid, cfg.wifiPass);
#endif
}

WifiConnState pollConnect(uint32_t timeoutMs) {
  if (g_connState != WifiConnState::CONNECTING) return g_connState;
  if (WiFi.status() == WL_CONNECTED) {
    g_connState = WifiConnState::CONNECTED;
    return g_connState;
  }
  if ((millis() - g_connStart) >= timeoutMs) {
    g_connState = WifiConnState::FAILED;
  }
  return g_connState;
}

void cancelConnect() {
  g_connState = WifiConnState::IDLE;
}

bool connectHomeWifi(const Settings& cfg, uint32_t timeoutMs,
                     bool (*abortFn)(void* user), void* user) {
  beginConnect(cfg);
  while (pollConnect(timeoutMs) == WifiConnState::CONNECTING) {
    if (abortFn && abortFn(user)) {
      cancelConnect();
      return false;
    }
    delay(20);
  }
  return g_connState == WifiConnState::CONNECTED;
}

bool syncNtpTime(const Settings& cfg, uint32_t timeoutMs) {
#ifndef HOST_TFT_EMU
  if (WiFi.status() != WL_CONNECTED) return false;
  configTime((long)cfg.tzOffsetMin * 60L, 0L, "pool.ntp.org", "time.nist.gov");
  uint32_t t0 = millis();
  while (!isClockSynced() && (millis() - t0) < timeoutMs) {
    delay(40);
  }
  return isClockSynced();
#else
  (void)cfg; (void)timeoutMs;
  return false;
#endif
}

bool httpsGet(const char* url, String& outBody, uint16_t timeoutMs) {
  outBody = "";
#ifndef HOST_TFT_EMU
  if (!url || WiFi.status() != WL_CONNECTED) return false;
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.setTimeout(timeoutMs);
  if (!http.begin(client, url)) return false;
  int code = http.GET();
  bool ok = (code == HTTP_CODE_OK);
  if (ok) outBody = http.getString();
  http.end();
  return ok;
#else
  (void)url; (void)timeoutMs;
  return false;
#endif
}

} // namespace net
