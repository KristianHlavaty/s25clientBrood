// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mapGenerator/Rivers.h"
#include "mapGenerator/MapSettings.h"

namespace rttr::mapGenerator {

/// Route the optional river networks before the land textures are filled.
std::vector<River> createRiverNetwork(Map& map, RandomUtility& rnd, const MapSettings& settings);

} // namespace rttr::mapGenerator
