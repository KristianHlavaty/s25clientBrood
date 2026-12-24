// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdint>

namespace rttr::mapGenerator {

class Map;
class RandomUtility;

/// SWD nature entries that MapLoader turns into nonblocking noEnvObject instances.
constexpr bool isScenery(uint8_t type, uint8_t index)
{
    return type == 0xC8 && ((index <= 0x14 && index != 0x0B) || (index >= 0x22 && index <= 0x2B));
}

/// Decorate an otherwise complete map. Zero leaves the map and RNG unchanged.
void addScenery(Map& map, RandomUtility& rnd, unsigned density);

} // namespace rttr::mapGenerator
