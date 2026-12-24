// SPDX-License-Identifier: GPL-2.0-or-later

#include "mapGenerator/RiverNetworks.h"
#include "mapGenerator/Algorithms.h"
#include "mapGenerator/TextureHelper.h"
#include "helpers/EnumRange.h"
#include <algorithm>

namespace rttr::mapGenerator {
namespace {
void channel(Map& map, River& river, MapPoint pt, Direction dir, DescIdx<TerrainDesc> water)
{
    for(const auto& triangle : getTriangles(pt, map.size, dir))
    {
        map.textureMap.set(triangle, water);
        for(const auto edge : getTriangleEdges(triangle, map.size))
            river.insert(edge);
    }
}

// Allow one sideways step only if the next downstream step still makes
// progress. This bounds the route even on a wrapping map.
MapPoint bendChannel(Map& map, River& river, MapPoint pt, Direction dir, const NodeMapBase<unsigned>& depth,
                     RandomUtility& bends, DescIdx<TerrainDesc> water)
{
    const auto side = bends.byChance(50) ? 1u : 5u;
    for(const auto offset : {side, 6u - side})
    {
        const auto corner = map.z.getNeighbour(pt, dir + offset);
        if(depth[corner] == depth[pt] && depth[map.z.getNeighbour(corner, dir)] < depth[pt])
        {
            channel(map, river, pt, dir + offset, water);
            return corner;
        }
    }
    return pt;
}

void route(Map& map, RandomUtility& rnd, MapPoint pt, const NodeMapBase<unsigned>& depth,
           RiverStyle style, River& river)
{
    const auto water = map.textureMap.find(isWater);
    const auto length = depth[pt];
    // Bends do not consume additional draws from the map generator.
    RandomUtility bends(map.z.getIdx(pt) + 1u);
    unsigned run = 0;
    Direction previous = Direction::East;
    unsigned bendAfter = bends.randomValue(3u, 6u);
    for(unsigned step = 0; step < length; ++step)
    {
        Direction best = Direction::East;
        unsigned score = 0;
        for(const auto dir : helpers::EnumRange<Direction>{})
        {
            const auto next = map.z.getNeighbour(pt, dir);
            if(depth[next] >= depth[pt])
                continue;
            const unsigned candidate = rnd.randomValue(1u, 32u);
            if(candidate > score)
            {
                best = dir;
                score = candidate;
            }
        }
        run = step && previous == best ? run + 1 : 0;
        if(run >= bendAfter && depth[pt] > 2)
        {
            const auto corner = bendChannel(map, river, pt, best, depth, bends, water);
            if(corner != pt)
            {
                pt = corner;
                run = 0;
                bendAfter = bends.randomValue(3u, 6u);
            }
        }
        // Straight steps touch only at a vertex. The two missing triangles
        // use vertices already included in the incoming and outgoing edges.
        if(run)
            map.textureMap.set(pt, water);
        channel(map, river, pt, best, water);
        previous = best;
        if(step == length / 3 && length >= 5)
        {
            // Trace tributaries upstream from the main stem. Braided rivers
            // split downstream from a shared source instead.
            const auto side = rnd.byChance(50) ? 1 : 5;
            const auto branch = style == RiverStyle::Tributaries ? best + 3 + side : best + side;
            const unsigned span = style == RiverStyle::Tributaries ? length / 2 : length;
            const auto fork = createStream(rnd, map, pt, branch, span);
            river.insert(fork.begin(), fork.end());
        }
        pt = map.z.getNeighbour(pt, best);
    }
}
} // namespace

std::vector<River> createRiverNetwork(Map& map, RandomUtility& rnd, const MapSettings& settings)
{
    if(!settings.rivers)
        return {};
    const auto depth = distancesTo(map.size, [&](MapPoint pt) { return map.z[pt] == map.height.minimum; });
    const auto sources = selectPoints([&](MapPoint pt) {
        return depth[pt] >= 3 && depth[pt] <= unsigned(map.size.x + map.size.y);
    }, map.size);
    if(sources.empty())
        return {};

    // Scale by area, with a ceiling for large boards. Sample a handful of
    // candidates per drainage basin instead of sorting every inland node.
    const unsigned area = map.size.x * map.size.y;
    const unsigned maximum = std::clamp(area / 2304, 1u, 256u);
    const unsigned count = (maximum * std::min<unsigned>(settings.rivers, 100) + 99) / 100;
    std::vector<River> rivers(count);
    for(auto& river : rivers)
    {
        auto source = rnd.randomItem(sources);
        for(unsigned i = 0; i < 5; ++i)
        {
            const auto other = rnd.randomItem(sources);
            if(depth[other] > depth[source])
                source = other;
        }
        route(map, rnd, source, depth, settings.riverStyle, river);
    }
    return rivers;
}

} // namespace rttr::mapGenerator
