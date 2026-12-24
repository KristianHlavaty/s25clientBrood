// Copyright (C) 2005 - 2021 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "mapGenerator/Terrain.h"
#include "mapGenerator/Scenery.h"
#include "mapGenerator/Algorithms.h"
#include "mapGenerator/TextureHelper.h"

#include <algorithm>
#include <stdexcept>

namespace rttr::mapGenerator {

void restructure(Map& map, const std::function<bool(const MapPoint&)>& predicate, double weight)
{
    auto& z = map.z;
    const MapExtent& size = map.size;
    const auto distances = distancesTo(size, predicate);
    const auto maximum = *std::max_element(distances.begin(), distances.end());

    RTTR_FOREACH_PT(MapPoint, size)
    {
        // value between 0 and 1 - depending on the distance to focused area
        auto value = static_cast<double>(maximum - distances[pt]) / maximum;

        // combine weight, value and actual z-value
        z[pt] = static_cast<uint8_t>(round(std::pow(value, weight) * z[pt]));
    }

    scale(z, map.height.minimum, map.height.maximum);
}

void resetSeaLevel(Map& map, RandomUtility& rnd, unsigned seaLevel)
{
    auto& z = map.z;

    RTTR_FOREACH_PT(MapPoint, map.size)
    {
        if(z[pt] <= seaLevel)
        {
            z[pt] = map.height.minimum;
        } else
        {
            z[pt] -= seaLevel;
        }
    }

    const auto isCoast = [&z, &map](const MapPoint& pt) { return z[pt] == map.height.minimum; };
    auto coastDistance = distancesTo(map.size, isCoast);
    auto minimum = static_cast<unsigned>(map.height.minimum);
    auto maximum = *std::max_element(coastDistance.begin(), coastDistance.end());

    if(maximum > map.height.maximum)
    {
        maximum = map.height.maximum;
        scale(coastDistance, minimum, maximum);
    }

    RTTR_FOREACH_PT(MapPoint, map.size)
    {
        if(coastDistance[pt] > minimum)
        {
            const unsigned base = coastDistance[pt];

            z[pt] = rnd.randomValue(std::max(minimum + 1, base), std::min(maximum, base + 1));
        }
    }
}

void createMountainPasses(Map& map)
{
    // Territory already crosses mountains. Replace blocked peaks with walkable
    // rock and make room for military buildings inside wide mining regions.
    auto& terrain = map.textureMap;
    const auto rock = terrain.find(isMinableMountain);
    // The native mountain meadow has a rocky fringe and supports buildings
    // without adding farmland. Winter uses buildable snow for the same ID.
    const auto terrace = terrain.find([](const TerrainDesc& t) {
        return t.s2Id == 0x12 && t.is(ETerrain::Buildable);
    });
    RTTR_FOREACH_PT(MapPoint, map.size)
    {
        for(const bool rsu : {true, false})
        {
            const Triangle triangle(rsu, pt);
            if(terrain.check(triangle, isSnowOrLava))
                terrain.set(triangle, rock);
        }
    }

    const auto depth = distancesTo(map.size, [&](MapPoint pt) { return !terrain.all(pt, isMinableMountain); });
    auto candidates = selectPoints([&](MapPoint pt) { return depth[pt] >= 2; }, map.size);
    std::stable_sort(candidates.begin(), candidates.end(),
                     [&](MapPoint a, MapPoint b) { return depth[a] > depth[b]; });

    NodeMapBase<uint8_t> reserved;
    reserved.resize(map.size, 0);
    const auto reserve = [&](MapPoint center, unsigned radius) {
        for(const auto pt : map.z.getPointsInRadiusWithCenter(center, radius))
            reserved[pt] = 1;
    };
    for(const auto pt : map.hqPositions)
        reserve(pt, 5);
    for(const auto& harbor : map.harbors)
        reserve(harbor.position, 5);

    for(const auto pt : candidates)
    {
        if(reserved[pt])
            continue;
        flattenForCastleBuilding(map.z, pt);
        // Only the center gets six buildable triangles. The mixed rim can
        // carry roads and a flag without creating extra building plots.
        terrain.set(pt, terrace);
        map.mountainPasses.push_back(pt);
        // Nine nodes leave room for a flag and border inside a fortress's
        // eleven-node claim while keeping the rest of the ridge mineable.
        reserve(pt, 8);
    }
}

std::vector<MapPoint> getArableLand(const Map& map)
{
    // Match nofFarmer::getNewFieldPointQuality before roads or fields are placed.
    NodeMapBase<uint8_t> blocked;
    blocked.resize(map.size, 0);
    for(const auto hq : map.hqPositions)
    {
        blocked[hq] = 1;
        for(const auto neighbor : map.z.getNeighbours(hq))
            blocked[neighbor] = 1;
    }
    return selectPoints([&](MapPoint pt) {
        return !blocked[pt] && (map.objectTypes[pt] == libsiedler2::OT_Empty
                               || isScenery(map.objectTypes[pt], map.objectInfos[pt]))
               && map.textureMap.all(pt, [](const TerrainDesc& terrain) { return terrain.isVital(); });
    }, map.size);
}

} // namespace rttr::mapGenerator
