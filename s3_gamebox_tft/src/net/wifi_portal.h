#pragma once
#include <Arduino.h>
#include "../core/types.h"
#include "../core/storage.h"
#include "../hw/input.h"

namespace portal {

extern const char* const AP_SSID;
extern const char* const AP_PASS;

void startPortal(Storage& store, Input& input, uint8_t gameCount);
void stopPortal();
void pollPortal();
bool isApActive();
uint8_t clientCount();
const char* ipString();
const char* lastEvent();

} // namespace portal
