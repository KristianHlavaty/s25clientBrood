// Copyright (C) 2005 - 2021 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "mapGenerator/Resources.h"
#include "RttrForeachPt.h"
#include "helpers/containerUtils.h"
#include "helpers/make_array.h"
#include "mapGenerator/Algorithms.h"
#include "mapGenerator/Terrain.h"
#include "mapGenerator/TextureHelper.h"
#include <algorithm>

namespace rttr::mapGenerator {

std::vector<Tree> createTrees(const TextureMap& textures)
{
    const auto landscapeId = textures.getLandscapeId();

    Tree pineApple(libsiedler2::OT_Palm, libsiedler2::OI_Tree1_Begin);
    Tree palm1(libsiedler2::OT_TreeOrPalm, libsiedler2::OI_Palm_Begin);
    Tree palm2(libsiedler2::OT_Palm, libsiedler2::OI_TreeOrPalm_Begin);
    Tree fir(libsiedler2::OT_Palm + 1, libsiedler2::OI_TreeOrPalm_Begin);
    Tree oak(libsiedler2::OT_TreeOrPalm, libsiedler2::OI_Tree2_Begin);
    Tree birch(libsiedler2::OT_TreeOrPalm, libsiedler2::OI_Tree1_Begin);
    Tree cherry(libsiedler2::OT_Palm, libsiedler2::OI_Palm_Begin);
    Tree pine(libsiedler2::OT_TreeOrPalm, libsiedler2::OI_TreeOrPalm_Begin);
    Tree cypress(libsiedler2::OT_Palm, libsiedler2::OI_Tree2_Begin);

    if(landscapeId == 0x0) // greenland
    {
        return {pineApple, palm1,  palm2, cypress, oak,  birch, oak,  cherry, oak,
                birch,     cherry, oak,   birch,   pine, birch, pine, fir};
    }

    if(landscapeId == 0x1) // wasteland
    {
        return {pineApple, palm1,  palm2, cypress, oak,  birch, oak,  cherry, oak,
                birch,     cherry, oak,   birch,   pine, birch, pine, fir};
    }

    if(landscapeId == 0x2) // winter
    {
        return {fir, oak, birch, cherry, pine, oak, birch, cherry, pine};
    }

    throw std::invalid_argument("invalid landscape type");
}

namespace {
// Interpolate a coarse, wrapped grid so districts flow across both map seams.
// Only the small grid of control points needs storage, even for large maps.
class Districts
{
    const MapExtent size;
    const unsigned cols, rows;
    std::vector<int> values;

public:
    Districts(MapExtent size, RandomUtility& rnd)
        : size(size), cols(std::max(3u, size.x / 16u)), rows(std::max(3u, size.y / 16u)), values(cols * rows)
    {
        for(auto& value : values)
            value = rnd.randomValue(-100, 100);
    }

    int sample(MapPoint pt) const
    {
        const int x = pt.x * cols, y = pt.y * rows;
        const int width = size.x, height = size.y;
        const unsigned col = x / width, row = y / height;
        const auto across = [&](unsigned r) {
            const int a = values[r * cols + col], b = values[r * cols + (col + 1) % cols];
            return a + (b - a) * (x % width) / width;
        };
        const int upper = across(row), lower = across((row + 1) % rows);
        return upper + (lower - upper) * (y % height) / height;
    }
};

struct Cover
{
    int trees;
    int stones;
};

Cover challengeCover(const MapSettings& settings, int district)
{
    const int trees = settings.trees, stones = settings.stonePiles;
    // Keep an obstacle belt even with the default low stone slider. In
    // Mosaic, the extremes are quarry and woodland, with open ground between.
    switch(settings.challenge)
    {
        case MapChallenge::BlackForest: return {80 + trees / 5 + district / 8, stones};
        case MapChallenge::StoneSiege: return {trees / 4, 68 + stones * 32 / 100 + district / 6};
        case MapChallenge::Mosaic:
            if(district < -20)
                return {trees / 6, stones ? 40 + stones / 2 : 0};
            if(district > 15)
                return {trees ? 45 + trees / 2 : 0, stones / 4};
            return {trees / 8, stones / 5};
        case MapChallenge::Normal: break;
    }
    return {};
}

void addChallengeObjects(Map& map, RandomUtility& rnd, const MapSettings& settings)
{
    NodeMapBase<uint8_t> reserved;
    reserved.resize(map.size, 0);
    const auto reserve = [&](MapPoint center, unsigned radius) {
        for(const auto pt : map.z.getPointsInRadiusWithCenter(center, radius))
            reserved[pt] = 1;
    };
    for(const auto hq : map.hqPositions)
        reserve(hq, std::clamp(settings.clearingRadius, 4u, 9u));
    for(const auto& harbor : map.harbors)
        reserve(harbor.position, 5);
    for(const auto site : map.mountainPasses)
        reserve(site, 2);

    auto trees = createTrees(map.textureMap);
    // A pineapple (tree 5) cannot be cleared by a woodcutter.
    trees.erase(std::remove_if(trees.begin(), trees.end(), [](const Tree& tree) {
        return tree.type == libsiedler2::OT_Palm && tree.index == libsiedler2::OI_Tree1_Begin;
    }), trees.end());

    const Districts districts(map.size, rnd);
    RTTR_FOREACH_PT(MapPoint, map.size)
    {
        if(reserved[pt] || !map.textureMap.all(pt, [&](const TerrainDesc& t) {
               return (isLand(t) && t.is(ETerrain::Walkable)) || (settings.mountainCover && isMinableMountain(t));
           }))
            continue;

        const auto cover = challengeCover(settings, districts.sample(pt));
        const int roll = rnd.randomValue(1, 100);
        // Give the primary obstacle priority. The secondary uses a share
        // of the remaining gaps, so it cannot replace the challenge.
        const bool forest = settings.challenge == MapChallenge::BlackForest;
        const bool stone = forest ? (roll > cover.trees && rnd.byChance(cover.stones)) : roll <= cover.stones;
        if(stone)
        {
            map.objectTypes[pt] = rnd.byChance(50) ? libsiedler2::OT_Stone1 : libsiedler2::OT_Stone2;
            map.objectInfos[pt] = rnd.randomValue(1, 6);
        } else if(forest ? roll <= cover.trees : rnd.byChance(cover.trees))
        {
            const auto tree = rnd.randomItem(trees);
            map.objectTypes[pt] = tree.type;
            map.objectInfos[pt] = tree.index + rnd.randomValue(0, 7);
        }
    }
}
} // namespace

void addObjects(Map& map, RandomUtility& rnd, const MapSettings& settings)
{
    if(settings.challenge != MapChallenge::Normal)
        return addChallengeObjects(map, rnd, settings);

    std::set<MapPoint, MapPointLess> excludedArea;
    NodeMapBase<unsigned> probabilities;
    probabilities.resize(map.size, 0u);

    // Do not allow to place trees/stone piles nearby head quarters or
    // harbor positions to avoid inaccessible harbors or invalid player positions.

    const auto protect = [&](MapPoint center) {
        const auto area = map.z.getPointsInRadiusWithCenter(center, 5);
        excludedArea.insert(area.begin(), area.end());
    };
    for(const auto pt : map.hqPositions)
        protect(pt);
    for(const auto& harbor : map.harbors)
        protect(harbor.position);
    RTTR_FOREACH_PT(MapPoint, map.size)
    {
        if(map.textureMap.any(pt, isSnowOrLava))
            excludedArea.insert(pt);
    }

    for(const MapPoint site : map.mountainPasses)
    {
        const auto clearing = map.z.getPointsInRadiusWithCenter(site, 2);
        excludedArea.insert(clearing.begin(), clearing.end());
    }

    const auto distanceToExcludedArea = distancesTo(excludedArea, map.size);

    // 1) compute maximum water distance until mountain area
    // 2) probabilities
    // 2a) non-mountains: distance to water
    // 2b) mountains: max prob - distance to non-mountain
    // 2c) forbidden area: 0
    // 3) tree type
    // 3a) non-mountains: distance to water
    // 3b) mountains: last element of trees

    auto& textureMap = map.textureMap;
    const auto mountain = [&textureMap](const MapPoint& pt) { return textureMap.any(pt, isMountainOrSnowOrLava); };
    const auto mountainDistance = distancesTo(map.size, mountain);

    const auto water = [&textureMap](const MapPoint& pt) { return textureMap.any(pt, isWater); };
    auto waterDistance = distancesTo(map.size, water);

    RTTR_FOREACH_PT(MapPoint, map.size)
    {
        // work around to avoid mountains to be considered for the total range of
        // distance-to-water values
        if(waterDistance[pt] > 0 && mountainDistance[pt] == 0)
        {
            waterDistance[pt] = 1;
        }
    }

    const auto range = getRange(waterDistance);
    const auto probRange = ValueRange<unsigned>(settings.trees / 2, settings.trees);
    const unsigned probDiff = probRange.getDifference();

    const auto mountainFoot = [&map](const MapPoint& pt) { return !map.textureMap.all(pt, isMountainOrSnowOrLava); };
    const auto mountainDepth = distancesTo(map.size, mountainFoot);
    const auto mountainRange = getRange(mountainDepth);

    RTTR_FOREACH_PT(MapPoint, map.size)
    {
        if(waterDistance[pt] > 0 && distanceToExcludedArea[pt] > 0)
        {
            if(mountainDistance[pt] > 0)
            {
                const unsigned prob = probDiff ? mapValueToIndex(waterDistance[pt], range, probDiff) : 0;
                probabilities[pt] = prob + probRange.minimum;
            } else
            {
                const unsigned diff = mountainRange.maximum - mountainDepth[pt];
                const unsigned prob = probDiff ? mapValueToIndex(diff, mountainRange, probDiff) : 0;
                probabilities[pt] = prob + probRange.minimum;
            }
        } else
        {
            probabilities[pt] = 0;
        }
    }

    const auto trees = createTrees(map.textureMap);
    const auto treeForPoint = [&mountainDistance, &waterDistance, &range, &trees](const MapPoint& pt) {
        if(mountainDistance[pt] == 0)
        {
            return trees.back();
        }
        auto index = mapValueToIndex(waterDistance[pt], range, trees.size());
        return trees[index];
    };

    RTTR_FOREACH_PT(MapPoint, map.size)
    {
        if(!settings.mountainCover && mountainDistance[pt] == 0)
            continue;
        const bool canPlaceStonePile = waterDistance[pt] > 0 && distanceToExcludedArea[pt] > 0;
        if(canPlaceStonePile && rnd.byChance(settings.stonePiles))
        {
            map.objectTypes[pt] = rnd.byChance(50) ? 0xCC : 0xCD;
            map.objectInfos[pt] = rnd.randomValue(1, 6);
            continue;
        }

        const auto treeProb = probabilities[pt];
        if(treeProb > 0 && rnd.byChance(treeProb))
        {
            auto tree = treeForPoint(pt);

            map.objectTypes[pt] = tree.type;
            map.objectInfos[pt] = tree.index + rnd.randomValue(0, 7);
        }
    }
}

namespace {
unsigned oreAmount(RandomUtility& rnd, OreRichness richness)
{
    // Always consume the same roll, even for Full. Changing richness must
    // preserve ore locations, ore types and subsequent wildlife rolls.
    const unsigned amount = rnd.randomValue(1, 7);
    switch(richness)
    {
        case OreRichness::Low: return 1 + amount / 3;
        case OreRichness::Rich: return 5 + amount / 3;
        case OreRichness::Full: return 7;
        case OreRichness::Mixed: return amount;
    }
    return amount;
}
} // namespace

void addResources(Map& map, RandomUtility& rnd, const MapSettings& settings)
{
    const auto& textures = map.textureMap;
    auto& resources = map.resources;
    struct MineableResourceInfo
    {
        // The current "budget", that is, how many many are we over, or under, compared to the desired distribution.
        int budget = 0;
        // The ratio is the user defined ratio for this resource.
        int ratio;
        // The resource encoding
        libsiedler2::Resource resource;
        MineableResourceInfo(int ratio, libsiedler2::Resource resource) : ratio(ratio), resource(resource) {}
    };
    auto mRIs = helpers::makeArray(MineableResourceInfo(settings.ratioCoal, libsiedler2::R_Coal),
                                   MineableResourceInfo(settings.ratioGold, libsiedler2::R_Gold),
                                   MineableResourceInfo(settings.ratioIron, libsiedler2::R_Iron),
                                   MineableResourceInfo(settings.ratioGranite, libsiedler2::R_Granite));
    const int total = settings.ratioCoal + settings.ratioGold + settings.ratioIron + settings.ratioGranite;

    // Helper to pick an index [0,4) into the mRIs array that identifies a randomly selected resource we should
    // place. Note that we do not perform budget adjustments and checks here.
    auto resourcePicker = [&]() {
        int ratio = 0;
        int randomNumber = rnd.randomValue(1, std::max(1, total));
        for(unsigned i = 0; i < mRIs.size(); ++i)
        {
            ratio += mRIs[i].ratio;
            if(randomNumber <= ratio)
                return i;
        }
        RTTR_Assert_Msg(0, "Expected to pick a resource!");
        return 0u;
    };

    RTTR_FOREACH_PT(MapPoint, map.size)
    {
        if(textures.all(pt, isMinableMountain))
        {
            // No mineable resources wanted.
            if(total == 0)
                continue;

            // Pick a random resource
            unsigned randomMRIindex = resourcePicker();
            auto& mRI = mRIs[randomMRIindex];

            // Adjust and check the budget, if we are over we will not place the resource because we have already in
            // the past.
            ++mRI.budget;
            if(mRI.budget <= 0)
                continue;

            // Budget is positive so we want to place resources, however, we avoid overwriting existing clusters as
            // this results in sprinkles. If we have a resource on this field we keep the budget and place a cluster
            // later.
            if(resources[pt])
                continue;

            // Cluster the resource around the map point.
            for(int xd = -4; xd <= 4; ++xd)
            {
                for(int yd = -4; yd <= 4; ++yd)
                {
                    const MapPoint ptD = resources.makeMapPoint(pt + Position(xd, yd));
                    // Only place it on mines that have no resource yet, adjust the budget for each placed
                    // resource.
                    if(!resources[ptD] && textures.all(ptD, isMinableMountain))
                    {
                        --mRI.budget;
                        // The loader reserves the zero quantity at each eight-value boundary.
                        resources[ptD] = mRI.resource + oreAmount(rnd, settings.oreRichness);
                    }
                }
            }
        } else if(textures.all(pt, isWater))
        {
            resources[pt] = libsiedler2::R_Fish;
        } else
        {
            resources[pt] = libsiedler2::R_Water;
        }
    }
}

void removeUnusableDeposits(Map& map)
{
    // Match MapLoader::placeAndFixWater and removeUnusableFishResources.
    const auto water = [&map](MapPoint pt) { return map.textureMap.all(pt, isWater); };
    RTTR_FOREACH_PT(MapPoint, map.size)
    {
        auto& deposit = map.resources[pt];
        if(deposit == libsiedler2::R_Water)
        {
            // Minimum humidity across the six triangles must give at least one unit after rounding.
            if(map.textureMap.any(pt, [](const TerrainDesc& t) { return t.humidity * 7 < 50; }))
                deposit = libsiedler2::R_None;
        } else if(deposit == libsiedler2::R_Fish && (!water(pt) || !helpers::containsIf(map.z.getNeighbours(pt), water)))
            deposit = libsiedler2::R_None;
    }
}

void addAnimals(Map& map, RandomUtility& rnd, bool requireOpenGround)
{
    std::vector<libsiedler2::Animal> landAnimals{libsiedler2::Animal::Rabbit, libsiedler2::Animal::Fox,
                                                 libsiedler2::Animal::Stag, libsiedler2::Animal::Deer,
                                                 libsiedler2::Animal::Sheep};
    const auto& textures = map.textureMap;
    RTTR_FOREACH_PT(MapPoint, map.size)
    {
        if(rnd.byChance(3))
        {
            if(textures.all(pt, isWater))
            {
                map.animals[pt] = libsiedler2::Animal::Duck;
            } else if(textures.all(pt, isLand))
            {
                if(requireOpenGround)
                {
                    const auto open = [&](MapPoint p) {
                        return map.objectTypes[p] == libsiedler2::OT_Empty && textures.all(p, isBuildableLand);
                    };
                    if(!open(pt) || !helpers::containsIf(map.z.getNeighbours(pt), open))
                        continue;
                }
                map.animals[pt] = rnd.randomItem(landAnimals);
            }
        }
    }
}

} // namespace rttr::mapGenerator
