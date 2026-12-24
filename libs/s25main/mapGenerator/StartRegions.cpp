// SPDX-License-Identifier: GPL-2.0-or-later

#include "mapGenerator/StartRegions.h"
#include "helpers/EnumRange.h"
#include "mapGenerator/Map.h"
#include "mapGenerator/TextureHelper.h"
#include <vector>

namespace rttr::mapGenerator {
namespace {
enum class Surface : uint8_t { Blocked, Land, Sea };

bool walkable(const TerrainDesc& t)
{
    return t.is(ETerrain::Walkable);
}

Surface surfaceAt(const Map& map, MapPoint pt)
{
    if(map.textureMap.all(pt, isShipableWater))
        return Surface::Sea;
    if(map.textureMap.any(pt, [](const TerrainDesc& t) { return t.is(ETerrain::Unreachable); }))
        return Surface::Blocked;
    return map.textureMap.any(pt, walkable) ? Surface::Land : Surface::Blocked;
}

bool walkableEdge(const Map& map, MapPoint from, Direction dir)
{
    const auto edge = getTriangles(from, map.size, dir);
    return map.textureMap.check(edge[0], walkable) || map.textureMap.check(edge[1], walkable);
}

struct Region
{
    unsigned size = 0;
    std::vector<unsigned> connections;
};
} // namespace

NodeMapBase<unsigned> startRoutes(const Map& map, const NodeMapBase<unsigned>& regions, MapPoint origin,
                                  unsigned limit)
{
    NodeMapBase<unsigned> steps;
    steps.resize(map.size, limit + 1);
    steps[origin] = 0;
    std::vector<MapPoint> pending{origin};
    for(size_t i = 0; i < pending.size(); ++i)
    {
        const auto from = pending[i];
        if(steps[from] == limit)
            break;
        for(const auto dir : helpers::EnumRange<Direction>{})
        {
            const auto next = map.z.getNeighbour(from, dir);
            if(regions[next] != regions[origin] || steps[next] <= limit || !walkableEdge(map, from, dir))
                continue;
            steps[next] = steps[from] + 1;
            pending.push_back(next);
        }
    }
    return steps;
}

NodeMapBase<unsigned> startRegions(const Map& map)
{
    NodeMapBase<Surface> surface;
    surface.resize(map.size);
    RTTR_FOREACH_PT(MapPoint, map.size)
        surface[pt] = surfaceAt(map, pt);

    // Label both land and seas. Shore nodes across a thin channel must not
    // connect on foot unless one of the shared triangles is walkable.
    NodeMapBase<unsigned> labels;
    labels.resize(map.size, 0);
    std::vector<Region> regions(1);
    std::vector<MapPoint> pending;
    unsigned mainland = 0;
    RTTR_FOREACH_PT(MapPoint, map.size)
    {
        const auto kind = surface[pt];
        if(kind == Surface::Blocked || labels[pt])
            continue;
        const unsigned id = static_cast<unsigned>(regions.size());
        regions.emplace_back();
        labels[pt] = id;
        pending.assign(1, pt);
        for(size_t i = 0; i < pending.size(); ++i)
        {
            const auto from = pending[i];
            for(const auto dir : helpers::EnumRange<Direction>{})
            {
                const auto next = map.z.getNeighbour(from, dir);
                if(labels[next] || surface[next] != kind)
                    continue;
                if(kind == Surface::Land && !walkableEdge(map, from, dir))
                    continue;
                labels[next] = id;
                pending.push_back(next);
            }
        }
        regions[id].size = static_cast<unsigned>(pending.size());
        if(kind == Surface::Land && regions[id].size > regions[mainland].size)
            mainland = id;
    }

    // Mirror the coastal point selection in MapLoader and World. A port
    // on an isolated inland lake cannot connect an island to the mainland.
    for(const auto& harbor : map.harbors)
    {
        if(!harbor.rsu || surface[harbor.position] != Surface::Land)
            continue;
        const unsigned land = labels[harbor.position];
        for(const auto dir : helpers::EnumRange<Direction>{})
        {
            if(dir == Direction::NorthWest)
                continue;
            const auto coast = map.z.getNeighbour(harbor.position, dir);
            if(map.textureMap.all(coast, isWater))
                continue;
            for(const auto neighbor : map.z.getNeighbours(coast))
            {
                const unsigned sea = labels[neighbor];
                if(surface[neighbor] == Surface::Sea && regions[sea].size > 20)
                {
                    regions[land].connections.push_back(sea);
                    regions[sea].connections.push_back(land);
                    break;
                }
            }
        }
    }

    std::vector<bool> reachable(regions.size(), false);
    std::vector<unsigned> queue{mainland};
    reachable[mainland] = true;
    for(size_t i = 0; i < queue.size(); ++i)
        for(const auto next : regions[queue[i]].connections)
            if(!reachable[next])
            {
                reachable[next] = true;
                queue.push_back(next);
            }

    RTTR_FOREACH_PT(MapPoint, map.size)
    {
        const auto id = labels[pt];
        if(surface[pt] != Surface::Land || !reachable[id] || (id != mainland && regions[id].size < 180))
            labels[pt] = 0;
    }
    return labels;
}

} // namespace rttr::mapGenerator
