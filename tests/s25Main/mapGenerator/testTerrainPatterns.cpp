// SPDX-License-Identifier: GPL-2.0-or-later

#include "lua/GameDataLoader.h"
#include "mapGenerator/RandomMap.h"
#include "mapGenerator/RiverNetworks.h"
#include "mapGenerator/StartRegions.h"
#include "mapGenerator/TerrainPatterns.h"
#include "mapGenerator/TextureHelper.h"
#include <boost/test/unit_test.hpp>
#include <algorithm>
#include <vector>

using namespace rttr::mapGenerator;

namespace {
constexpr TerrainPattern patterns[] = {TerrainPattern::Caldera, TerrainPattern::Rift, TerrainPattern::Archipelago,
                                       TerrainPattern::Highlands, TerrainPattern::Labyrinth, TerrainPattern::Delta,
                                       TerrainPattern::Fjords, TerrainPattern::Crown};
}

BOOST_AUTO_TEST_SUITE(TerrainPatternTests)

BOOST_AUTO_TEST_CASE(Styles_and_variation_change_the_height_field)
{
    WorldDescription desc;
    loadGameData(desc);
    MapSettings settings;
    settings.size = MapExtent(96, 128);
    Map map(settings.size, 2, desc, settings.type);
    const auto generate = [&](MapStyle style, unsigned variation) {
        RandomUtility rnd(2468);
        settings.style = style;
        settings.variation = variation;
        shapeTerrain(map, rnd, settings);
        return std::vector<uint8_t>(map.z.begin(), map.z.end());
    };
    for(const auto pattern : patterns)
    {
        settings.pattern = pattern;
        const auto mixed = generate(MapStyle::Mixed, 50);
        BOOST_CHECK(mixed == generate(MapStyle::Mixed, 50));
        BOOST_CHECK(mixed != generate(MapStyle::Mixed, 0));
        BOOST_CHECK(mixed != generate(MapStyle::Mixed, 100));
        const auto land = generate(MapStyle::Land, 50);
        const auto water = generate(MapStyle::Water, 50);
        const auto sea = [](const auto& z) { return std::count(z.begin(), z.end(), 0); };
        BOOST_CHECK(sea(land) < sea(mixed));
        BOOST_CHECK(sea(mixed) < sea(water));
    }
}

BOOST_AUTO_TEST_CASE(Patterns_allow_distinct_buildable_starts)
{
    WorldDescription desc;
    loadGameData(desc);
    MapSettings settings;
    settings.size = MapExtent(128, 128);
    settings.numPlayers = 8;
    for(const auto pattern : patterns)
    {
        settings.pattern = pattern;
        for(unsigned landscape = 0; landscape < 3; ++landscape)
        {
            BOOST_TEST_CONTEXT("pattern " << unsigned(pattern) << " landscape " << landscape)
            {
                settings.type = DescIdx<LandscapeDesc>(landscape);
                settings.style = static_cast<MapStyle>(landscape);
                RandomUtility rnd(43137833);
                const auto map = generateRandomMap(rnd, desc, settings);
                BOOST_REQUIRE_EQUAL(map.hqPositions.size(), settings.numPlayers);
                for(const auto hq : map.hqPositions)
                {
                    BOOST_CHECK(map.textureMap.all(hq, [](const TerrainDesc& t) { return t.is(ETerrain::Buildable); }));
                    for(const auto& harbor : map.harbors)
                        BOOST_CHECK_GE(map.z.calcDistance(hq, harbor.position), 4u);
                    for(const auto other : map.hqPositions)
                        if(hq != other)
                            BOOST_CHECK_GE(map.z.calcDistance(hq, other), 5u);
                }
                BOOST_CHECK_NO_THROW(map.createArchiv());
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(Start_distance_orders_two_player_spacing_on_open_land)
{
    WorldDescription desc;
    loadGameData(desc);
    MapSettings settings;
    BOOST_CHECK(settings.startDistance == StartDistance::Normal);
    settings.size = MapExtent(256, 256);
    const auto separation = [&](StartDistance mode) {
        settings.startDistance = mode;
        Map map(settings.size, 2, desc, settings.type);
        map.getTextures().resize(map.size, TexturePair(map.textureMap.find(isBuildableLand)));
        placePatternStarts(map, settings);
        BOOST_REQUIRE_EQUAL(map.hqPositions.size(), 2u);
        return map.z.calcDistance(map.hqPositions[0], map.hqPositions[1]);
    };
    const auto close = separation(StartDistance::Close);
    const auto normal = separation(StartDistance::Normal);
    const auto distant = separation(StartDistance::Distant);
    const auto extreme = separation(StartDistance::Extreme);
    BOOST_CHECK_GE(close, 5u);
    BOOST_CHECK_LT(close, normal);
    BOOST_CHECK_EQUAL(normal, 64u); // Original capped distance on flat land
    BOOST_CHECK_LT(normal, distant);
    BOOST_CHECK_LT(distant, extreme);
}

BOOST_AUTO_TEST_CASE(Close_starts_give_every_player_a_neighbor)
{
    WorldDescription desc;
    loadGameData(desc);
    MapSettings settings;
    settings.startDistance = StartDistance::Close;
    settings.size = MapExtent(512, 512);
    settings.numPlayers = 8;
    const auto generate = [&] {
        Map map(settings.size, 8, desc, settings.type);
        map.getTextures().resize(map.size, TexturePair(map.textureMap.find(isBuildableLand)));
        placePatternStarts(map, settings);
        BOOST_REQUIRE_EQUAL(map.hqPositions.size(), settings.numPlayers);
        for(unsigned i = 0; i < map.players; ++i)
        {
            unsigned nearest = map.size.x + map.size.y;
            for(unsigned j = 0; j < map.players; ++j)
                if(i != j)
                    nearest = std::min(nearest, map.z.calcDistance(map.hqPositions[i], map.hqPositions[j]));
            BOOST_CHECK_GE(nearest, 5u);
            BOOST_CHECK_LT(nearest, 128u); // Closer than Normal on this map
        }
        return map.hqPositions;
    };
    const auto starts = generate();
    BOOST_CHECK(starts == generate());
}

BOOST_AUTO_TEST_CASE(Close_starts_leave_space_for_territory_on_small_maps)
{
    WorldDescription desc;
    loadGameData(desc);
    MapSettings settings;
    settings.startDistance = StartDistance::Close;
    Map map(MapExtent(64, 64), 3, desc, settings.type);
    map.getTextures().resize(map.size, TexturePair(map.textureMap.find(isBuildableLand)));
    placePatternStarts(map, settings);
    BOOST_REQUIRE_EQUAL(map.hqPositions.size(), 3u);
    for(const auto a : map.hqPositions)
        for(const auto b : map.hqPositions)
            if(a != b)
                BOOST_CHECK_GE(map.z.calcDistance(a, b), 20u);
}

BOOST_AUTO_TEST_CASE(Starts_require_harbors_on_the_same_sea)
{
    WorldDescription desc;
    loadGameData(desc);
    Map map(MapExtent(64, 32), 2, desc, DescIdx<LandscapeDesc>(0));
    const auto grass = map.textureMap.find(isBuildableLand);
    map.getTextures().resize(map.size, TexturePair(map.textureMap.find(isShipableWater)));
    // Two north-south strips split the wrapping map into two distinct seas.
    RTTR_FOREACH_PT(MapPoint, map.size)
        if((pt.x >= 4 && pt.x <= 20) || (pt.x >= 38 && pt.x <= 48))
            map.textureMap.set(pt, grass);

    const MapPoint mainland(10, 16), island(42, 16);
    map.harbors.emplace_back(true, MapPoint(20, 16));
    map.harbors.emplace_back(true, MapPoint(48, 16));
    const auto separate = startRegions(map);
    BOOST_CHECK_NE(separate[mainland], 0u);
    BOOST_CHECK_EQUAL(separate[island], 0u);
    map.harbors.emplace_back(true, MapPoint(38, 16));
    const auto connected = startRegions(map);
    BOOST_CHECK_NE(connected[island], 0u);
    // A ship connection is not a land route for a nearby opponent.
    const auto routes = startRoutes(map, connected, mainland, 40);
    BOOST_CHECK_EQUAL(routes[mainland], 0u);
    BOOST_CHECK_EQUAL(routes[MapPoint(14, 16)], 4u);
    BOOST_CHECK_GT(routes[island], 40u);
}

BOOST_AUTO_TEST_CASE(River_channels_share_edges_on_straight_reaches)
{
    WorldDescription desc;
    loadGameData(desc);
    MapSettings settings;
    settings.rivers = 100;
    for(const auto style : {RiverStyle::Tributaries, RiverStyle::Braided})
    {
        settings.riverStyle = style;
        Map map(MapExtent(64, 64), 2, desc, settings.type);
        map.z.resize(map.size, 5);
        RTTR_FOREACH_PT(MapPoint, map.size)
            if(pt.x < 8 || pt.x > 55)
                map.z[pt] = 0;
        RandomUtility rnd(75);
        const auto rivers = createRiverNetwork(map, rnd, settings);
        BOOST_REQUIRE_EQUAL(rivers.size(), 1u);
        const auto water = map.textureMap.find(isWater);

        // A point-connected chain of diamonds passes a node connectivity
        // check. Instead flood only through shared edges of water triangles.
        std::vector<Triangle> pending;
        unsigned total = 0;
        RTTR_FOREACH_PT(MapPoint, map.size)
        {
            for(const bool rsu : {false, true})
            {
                const Triangle t(rsu, pt);
                if(map.textureMap.get(t) == water)
                {
                    if(pending.empty())
                        pending.push_back(t);
                    ++total;
                }
            }
        }
        BOOST_REQUIRE_GT(total, 0u);
        const auto grass = map.textureMap.find(isBuildableLand);
        map.textureMap.set(pending.front(), grass);
        for(size_t i = 0; i < pending.size(); ++i)
        {
            for(const auto& t : getTriangleNeighbors(pending[i], map.size))
            {
                if(map.textureMap.get(t) == water)
                {
                    map.textureMap.set(t, grass);
                    pending.push_back(t);
                }
            }
        }
        BOOST_CHECK_EQUAL(pending.size(), total);
    }
}

BOOST_AUTO_TEST_CASE(River_network_density_and_reproducibility)
{
    WorldDescription desc;
    loadGameData(desc);
    MapSettings settings;
    settings.pattern = TerrainPattern::Delta;
    const auto generate = [&](RiverStyle style, unsigned density) {
        settings.riverStyle = style;
        settings.rivers = density;
        RandomUtility rnd(1234);
        Map map(settings.size, 2, desc, settings.type);
        shapeTerrain(map, rnd, settings);
        return createRiverNetwork(map, rnd, settings);
    };
    for(const auto style : {RiverStyle::Tributaries, RiverStyle::Braided})
    {
        BOOST_CHECK(generate(style, 0).empty());
        const auto sparse = generate(style, 15);
        BOOST_REQUIRE(!sparse.empty());
        BOOST_CHECK(sparse == generate(style, 15));
        BOOST_CHECK(sparse.size() < generate(style, 100).size());
        for(const auto& river : sparse)
            BOOST_CHECK(!river.empty());
    }
    BOOST_CHECK(generate(RiverStyle::Tributaries, 100) != generate(RiverStyle::Braided, 100));
}

BOOST_AUTO_TEST_SUITE_END()
