// SPDX-License-Identifier: GPL-2.0-or-later

#include "mapGenerator/Scenery.h"
#include "RttrForeachPt.h"
#include "mapGenerator/Map.h"
#include "mapGenerator/RandomUtility.h"
#include "mapGenerator/TextureHelper.h"
#include <algorithm>
#include <array>

namespace rttr::mapGenerator {
namespace {
enum class Habitat { None, Meadow, Dry, Shore, Rock };

Habitat habitat(const TextureMap& terrain, MapPoint pt)
{
    if(terrain.all(pt, isWater) || terrain.any(pt, isSnowOrLava))
        return Habitat::None;
    if(terrain.any(pt, isWater))
        return Habitat::Shore;
    if(terrain.any(pt, isMinableMountain) || terrain.any(pt, isBuildableMountain))
        return Habitat::Rock;
    if(terrain.any(pt, isCoastTerrain))
        return Habitat::Dry;
    return terrain.all(pt, isBuildableLand) ? Habitat::Meadow : Habitat::None;
}

// Index groups follow the terrain associations used by the shipped SWD maps.
// Never use the blocking water rock (0x0B), structures or mission decorations.
uint8_t chooseObject(Habitat area, RandomUtility& rnd)
{
    static constexpr std::array<uint8_t, 12> meadow{0, 1, 2, 3, 4, 9, 10, 16, 17, 18, 34, 34};
    static constexpr std::array<uint8_t, 6> dry{5, 6, 7, 8, 12, 13};
    static constexpr std::array<uint8_t, 4> shore{14, 15, 19, 20};
    static constexpr std::array<uint8_t, 3> rock{37, 38, 39};
    switch(area)
    {
        case Habitat::Meadow: return meadow[rnd.index(meadow.size())];
        case Habitat::Dry: return dry[rnd.index(dry.size())];
        case Habitat::Shore: return shore[rnd.index(shore.size())];
        case Habitat::Rock: return rock[rnd.index(rock.size())];
        case Habitat::None: break;
    }
    return 0;
}
} // namespace

void addScenery(Map& map, RandomUtility& rnd, unsigned density)
{
    if(!density)
        return;

    NodeMapBase<uint8_t> reserved;
    reserved.resize(map.size, 0);
    const auto reserve = [&](MapPoint center, unsigned radius) {
        for(const auto pt : map.z.getPointsInRadiusWithCenter(center, radius))
            reserved[pt] = 1;
    };
    for(const auto hq : map.hqPositions)
        reserve(hq, 3);
    for(const auto& port : map.harbors)
        reserve(port.position, 2);
    for(const auto site : map.mountainPasses)
        reserve(site, 2);

    const auto free = [&](MapPoint pt) {
        return !reserved[pt] && map.objectTypes[pt] == libsiedler2::OT_Empty
               && map.animals[pt] == libsiedler2::Animal::None;
    };
    const auto place = [&](MapPoint pt, Habitat area) {
        map.objectTypes[pt] = 0xC8;
        map.objectInfos[pt] = chooseObject(area, rnd);
    };

    // Isolated accents and occasional small groups. Even at full density
    // only one in ten open nodes starts a group, keeping routes legible.
    density = std::min(density, 100u);
    RTTR_FOREACH_PT(MapPoint, map.size)
    {
        if(!free(pt) || rnd.randomValue(1u, 1000u) > density)
            continue;
        const auto area = habitat(map.textureMap, pt);
        if(area == Habitat::None)
            continue;
        place(pt, area);
        if(rnd.byChance(35))
        {
            const auto neighbors = map.z.getNeighbours(pt);
            for(const auto next : neighbors)
                if(free(next) && rnd.byChance(25) && habitat(map.textureMap, next) == area)
                    place(next, area);
        }
    }
}

} // namespace rttr::mapGenerator
