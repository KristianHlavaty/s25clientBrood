// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "world/NodeMapBase.h"

namespace rttr::mapGenerator {

class Map;

/// Nonzero labels identify land regions reachable from the largest landmass.
NodeMapBase<unsigned> startRegions(const Map& map);

/// Shortest walkable terrain routes up to the limit. Unvisited nodes exceed the limit.
NodeMapBase<unsigned> startRoutes(const Map& map, const NodeMapBase<unsigned>& regions, MapPoint origin,
                                  unsigned limit);

} // namespace rttr::mapGenerator
