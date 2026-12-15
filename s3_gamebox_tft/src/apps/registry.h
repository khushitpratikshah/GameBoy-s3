#pragma once
#include <stdint.h>
#include "../core/types.h"

namespace apps {

static constexpr uint8_t TOTAL_APPS = 16;

uint8_t         count();
const AppEntry& at(uint8_t idx);
IApp*           createByIndex(uint8_t idx);

// App indices used for quick launch from OS shortcuts
static constexpr uint8_t APP_CLOCK    = 0;
static constexpr uint8_t APP_PORTAL   = 4;
static constexpr uint8_t APP_DIAG     = 5;

} // namespace apps
