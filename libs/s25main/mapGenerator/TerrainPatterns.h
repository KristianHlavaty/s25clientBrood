// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

namespace rttr::mapGenerator {

class Map;
struct MapSettings;
class RandomUtility;

/// Build wrapped terrain and return the altitude where mining terrain starts.
unsigned shapeTerrain(Map& map, RandomUtility& rnd, const MapSettings& settings);
/// Spread starts over viable mainland and navigable islands.
void placePatternStarts(Map& map, const MapSettings& settings);

} // namespace rttr::mapGenerator
