#pragma once
#include <stdint.h>
#include "../core/types.h"

namespace games {

static constexpr uint8_t TOTAL_GAMES = 53;

uint8_t          count();
const GameEntry& at(uint8_t idx);
IApp*            createByIndex(uint8_t idx);

} // namespace games
