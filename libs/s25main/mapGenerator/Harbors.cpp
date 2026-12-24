// Copyright (C) 2005 - 2021 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "mapGenerator/Harbors.h"
#include "commonDefines.h"
#include "helpers/EnumRange.h"
#include "mapGenerator/Algorithms.h"
#include "mapGenerator/Islands.h"
#include "mapGenerator/TextureHelper.h"
#include <algorithm>
#include <queue>
#include <set>

namespace rttr::mapGenerator {

void placeHarborPosition(Map& map, const MapPoint& position)
{
    flattenForCastleBuilding(map.z, position);

    auto& textures = map.textureMap;

    auto harborTexture = textures.find(isBuildableCoast);
    auto triangles = getTriangles(position, map.size);

    auto isWaterTerrain = [&textures](const MapPoint& pt) { return textures.any(pt, isWater); };

    for(const Triangle& triangle : triangles)
    {
        textures.set(triangle, harborTexture);
    }

    for(const Triangle& triangle : triangles)
    {
        if(helpers::containsIf(getTriangleEdges(triangle, map.size), isWaterTerrain))
        {
            map.harbors.push_back(triangle);
        }
    }
}

std::vector<std::vector<MapPoint>> findCoastlines(const Map& map, const std::vector<River>& rivers)
{
    std::vector<std::vector<MapPoint>> coasts;
    std::set<MapPoint, MapPointLess> visited;

    const auto isCoast = [&map](const MapPoint& pt) {
        const auto allWater = [&map](const MapPoint& p) { return map.textureMap.all(p, isWater); };
        return map.textureMap.any(pt, isLand) && map.textureMap.any(pt, isWater)
               && helpers::containsIf(map.getTextures().getNeighbours(pt), allWater);
    };

    RTTR_FOREACH_PT(MapPoint, map.size)
    {
        if(visited.insert(pt).second)
        {
            if(isCoast(pt))
            {
                const auto coast = collect(map.getTextures(), pt, isCoast);
                coasts.push_back(coast);
                visited.insert(coast.begin(), coast.end());
            }
        }
    }

    const auto distanceToRiver = distancesTo(join(rivers), map.size);
    const auto closeToRiver = [&distanceToRiver](const MapPoint& pt) { return distanceToRiver[pt] < 5; };

    for(std::vector<MapPoint>& coast : coasts)
    {
        helpers::eraseIf(coast, closeToRiver);
    }

    return coasts;
}

namespace {
bool hasUsableCoast(const Map& map, MapPoint harbor);
} // namespace

void placeHarbors(Map& map, const std::vector<River>& rivers, int coastSize, int nodesPerHarbor)
{
    auto coasts = findCoastlines(map, rivers);
    // Each harbor requires a sea search when the world loads. On very large
    // maps spread a bounded budget across the longest eligible coasts.
    const bool large = unsigned(map.size.x) * map.size.y > 512u * 512u;
    if(large)
        std::stable_sort(coasts.begin(), coasts.end(), [](const auto& a, const auto& b) { return a.size() > b.size(); });
    std::vector<MapPoint> harbors;
    const unsigned maxPorts = unsigned(map.size.x) * map.size.y > 1024u * 1024u ? 64 : 128;
    const auto eligible = std::count_if(coasts.begin(), coasts.end(), [&](const auto& c) {
        return c.size() >= static_cast<unsigned>(coastSize);
    });
    unsigned remaining = std::min(maxPorts, static_cast<unsigned>(eligible));
    for(const std::vector<MapPoint>& coast : coasts)
    {
        if(coast.size() < static_cast<unsigned>(coastSize))
        {
            continue;
        }

        int numberOfHarborsForCoast = std::max(static_cast<int>(coast.size() / nodesPerHarbor), 1);
        if(large)
        {
            if(!remaining)
                break;
            --remaining;
            numberOfHarborsForCoast = std::min(numberOfHarborsForCoast, int(maxPorts - harbors.size() - remaining));
        }
        // A newly placed harbor can only decrease each candidate's nearest
        // distance. Preserve the original first-in-coast tie break.
        std::vector<unsigned> nearest(coast.size(), map.size.x * map.size.y);
        const auto accountFor = [&](MapPoint harbor) {
            for(size_t i = 0; i < coast.size(); ++i)
                nearest[i] = std::min(nearest[i], unsigned(map.z.calcDistance(coast[i], harbor)));
        };
        for(const auto harbor : harbors)
            accountFor(harbor);
        for(int i = 0; i < numberOfHarborsForCoast && !nearest.empty(); ++i)
        {
            const auto best = std::max_element(nearest.begin(), nearest.end());
            const auto harbor = coast[best - nearest.begin()];
            harbors.push_back(harbor);
            const auto previous = map.harbors.size();
            placeHarborPosition(map, harbor);
            if(large)
            {
                // A single flattened site can touch three distinct SWD
                // markers. Keep just one navigable marker per landing.
                MapPoint landing = MapPoint::invalid();
                while(map.harbors.size() > previous)
                {
                    const auto& marker = map.harbors.back();
                    if(marker.rsu && hasUsableCoast(map, marker.position))
                        landing = marker.position;
                    map.harbors.pop_back();
                }
                if(landing.isValid())
                    map.harbors.emplace_back(true, landing);
            }
            accountFor(harbor);
        }
    }
}

namespace {
bool hasNavigableSea(const Map& map, MapPoint start)
{
    // World::getSeaFromCoastalPoint only accepts seas with >20 nodes. Bound the
    // search at the threshold rather than flooding an entire ocean per harbor.
    if(!map.textureMap.all(start, isShipableWater))
        return false;
    std::set<MapPoint, MapPointLess> visited{start};
    std::queue<MapPoint> pending;
    pending.push(start);
    while(!pending.empty())
    {
        const auto pt = pending.front();
        pending.pop();
        for(const auto neighbor : map.z.getNeighbours(pt))
        {
            if(map.textureMap.all(neighbor, isShipableWater) && visited.insert(neighbor).second)
            {
                if(visited.size() > 20)
                    return true;
                pending.push(neighbor);
            }
        }
    }
    return false;
}

bool hasUsableCoast(const Map& map, MapPoint harbor)
{
    // As in MapLoader::initSeasAndHarbors, ignore the north-west approach.
    for(const auto dir : helpers::EnumRange<Direction>{})
    {
        if(dir == Direction::NorthWest)
            continue;
        const MapPoint coast = map.z.getNeighbour(harbor, dir);
        if(map.textureMap.all(coast, isWater))
            continue;
        for(const auto neighbor : map.z.getNeighbours(coast))
        {
            if(hasNavigableSea(map, neighbor))
                return true;
        }
    }
    return false;
}
} // namespace

std::vector<MapPoint> getUsableHarbors(const Map& map)
{
    // The archive stores bits in both layers, but MapLoader reads Terrain1 only.
    std::set<MapPoint, MapPointLess> markers;
    for(const Triangle& triangle : map.harbors)
    {
        if(triangle.rsu)
            markers.insert(triangle.position);
    }
    std::vector<MapPoint> result;
    for(const MapPoint pt : markers)
    {
        if(hasUsableCoast(map, pt))
            result.push_back(pt);
    }
    return result;
}

} // namespace rttr::mapGenerator
