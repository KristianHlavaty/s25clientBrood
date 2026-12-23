// Copyright (C) 2005 - 2021 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "mapGenFixtures.h"
#include "mapGenerator/Resources.h"
#include "mapGenerator/Terrain.h"
#include "mapGenerator/TextureHelper.h"
#include "libsiedler2/enumTypes.h"
#include <boost/test/unit_test.hpp>

using namespace rttr::mapGenerator;

BOOST_FIXTURE_TEST_SUITE(TerrainTests, MapGenFixture)

BOOST_AUTO_TEST_CASE(Restructure_keeps_minimum_and_maximum_values_unchanged)
{
    Map map = createMap(MapExtent(6, 8));

    map.z.resize(map.size, 5); // default height
    auto predicate = [](const MapPoint& pt) noexcept { return pt.x == 3 && pt.y == 4; };

    restructure(map, predicate);

    RTTR_FOREACH_PT(MapPoint, map.size)
    {
        BOOST_TEST_REQUIRE(map.z[pt] <= map.height.maximum);
        BOOST_TEST_REQUIRE(map.z[pt] >= map.height.minimum);
    }
}

BOOST_AUTO_TEST_CASE(Restructure_increases_height_of_focus_area)
{
    Map map = createMap(MapExtent(6, 8));

    MapPoint focus(3, 4);
    auto predicate = [&focus](const MapPoint& pt) noexcept { return pt == focus; };
    const uint8_t heightBefore = 5;
    map.z.resize(map.size, heightBefore);

    restructure(map, predicate);

    const uint8_t heightAfter = map.z[focus];

    BOOST_TEST(heightAfter > heightBefore);
}

BOOST_AUTO_TEST_CASE(Restructure_increases_height_less_when_further_away_from_focus)
{
    Map map = createMap(MapExtent(6, 8));

    MapPoint focus(3, 4);
    auto predicate = [&focus](const MapPoint& pt) noexcept { return pt == focus; };
    MapPoint nonFocus(0, 3);

    const uint8_t heightBefore = 5;
    map.z.resize(map.size, heightBefore);

    restructure(map, predicate);

    const int diffFocus = map.z[focus] - heightBefore;
    const int diffNonFocus = map.z[nonFocus] - heightBefore;

    BOOST_TEST(diffFocus > diffNonFocus);
}

BOOST_AUTO_TEST_CASE(Mountain_passes_create_clear_buildable_sites_without_disturbing_coasts_or_starts)
{
    MapSettings settings;
    BOOST_TEST(!settings.mountainPasses);
    settings.mountainPasses = true;
    settings.stonePiles = 100;
    for(uint8_t i = 0; i < 3; ++i)
    {
        Map map(MapExtent(32, 24), 1, worldDesc, DescIdx<LandscapeDesc>(i));
        map.getTextures().resize(map.size, TexturePair(map.textureMap.find(isBuildableLand)));
        const MapPoint summit(16, 12);
        const auto rock = map.textureMap.find(isMinableMountain);
        for(const auto pt : map.z.getPointsInRadiusWithCenter(summit, 9))
            map.textureMap.set(pt, rock);
        map.textureMap.set(summit, map.textureMap.find(isSnowOrLava));
        map.z[summit] = 4;
        map.hqPositions.emplace_back(8, 12);
        map.harbors.emplace_back(true, MapPoint(24, 12));
        map.textureMap.set(MapPoint(26, 12), map.textureMap.find(isShipableWater));

        createMountainPasses(map);
        BOOST_REQUIRE(!map.mountainPasses.empty());
        // Winter has both impassable snow and walkable, buildable snow.
        BOOST_TEST(map.textureMap.all(summit, [](const TerrainDesc& t) { return t.is(ETerrain::Walkable); }));
        BOOST_TEST(map.textureMap.all(MapPoint(26, 12), isShipableWater));
        RandomUtility rnd(12);
        addObjects(map, rnd, settings);
        for(const auto pt : map.mountainPasses)
        {
            BOOST_TEST(map.z.calcDistance(pt, map.hqPositions.front()) > 5u);
            BOOST_TEST(map.z.calcDistance(pt, map.harbors.front().position) > 5u);
            const auto ridge = [](const TerrainDesc& t) {
                return t.s2Id == 0x12 && t.is(ETerrain::Buildable) && !t.isVital();
            };
            BOOST_TEST(map.textureMap.all(pt, ridge));
            for(const auto other : map.mountainPasses)
                if(pt != other)
                    BOOST_TEST(map.z.calcDistance(pt, other) >= 9u);
            for(const auto neighbor : map.z.getNeighbours(pt))
            {
                BOOST_TEST(!map.textureMap.all(neighbor, ridge));
                BOOST_TEST(map.z[neighbor] == map.z[pt]);
            }
            for(const auto p : map.z.getPointsInRadiusWithCenter(pt, 2))
                BOOST_TEST(map.objectTypes[p] == libsiedler2::OT_Empty);
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()
