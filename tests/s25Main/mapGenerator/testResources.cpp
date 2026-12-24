// Copyright (C) 2005 - 2021 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "RttrForeachPt.h"
#include "mapGenFixtures.h"
#include "mapGenerator/Resources.h"
#include "mapGenerator/TextureHelper.h"
#include <boost/test/unit_test.hpp>

using namespace rttr::mapGenerator;
using namespace libsiedler2;

struct ResourceTestFixture : MapGenFixture
{
    MapExtent size = MapExtent(16, 16);
    Map map;

    ResourceTestFixture() : map(createMap(size))
    {
        auto mountain = map.textureMap.find(isMinableMountain);
        auto water = map.textureMap.find(isWater);
        auto land = map.textureMap.find(isBuildableCoast);

        /*
         * ========== Test Map ===========
         * W = water / L = land / M = mountain
         *
         * W W L L L L M M M M L L L L W W
         * W W L L L L M M M M L L L L W W
         * W W L L L L M M M M L L L L W W
         * W W L L L L M M M M L L L L W W
         *              ....
         * W W L L L L M M M M L L L L W W
         * W W L L L L M M M M L L L L W W
         * W W L L L L M M M M L L L L W W
         * W W L L L L M M M M L L L L W W
         * W W L L L L M M M M L L L L W W
         * W W L L L L M M M M L L L L W W
         */
        auto& textureTriangles = map.getTextures();
        for(unsigned y = 0; y < map.size.y; y++)
        {
            for(unsigned x = 0; x < 2; x++)
                textureTriangles[MapPoint(x, y)] = TexturePair(water);

            for(unsigned x = 2; x < 6; x++)
                textureTriangles[MapPoint(x, y)] = TexturePair(land);

            for(unsigned x = 6; x < 10; x++)
                textureTriangles[MapPoint(x, y)] = TexturePair(mountain);

            for(unsigned x = 10; x < 14; x++)
                textureTriangles[MapPoint(x, y)] = TexturePair(land);

            for(unsigned x = 14; x < 16; x++)
                textureTriangles[MapPoint(x, y)] = TexturePair(water);
        }
    }
};

BOOST_FIXTURE_TEST_SUITE(ResourcesTests, ResourceTestFixture)

BOOST_AUTO_TEST_CASE(AddObjects_keeps_area_around_hqs_empty)
{
    RandomUtility rnd(0);
    MapSettings settings;
    MapPoint hq(3, 3);
    map.hqPositions.push_back(hq);

    addObjects(map, rnd, settings);

    auto& objectTypes = map.objectTypes;
    auto& objectInfos = map.objectInfos;
    auto forbiddenArea = objectTypes.getPointsInRadius(hq, 5);
    for(const MapPoint& pt : forbiddenArea)
    {
        BOOST_TEST_REQUIRE(objectTypes[pt] == OT_Empty);
        BOOST_TEST_REQUIRE(objectInfos[pt] == OI_Empty);
    }
}

BOOST_AUTO_TEST_CASE(AddObjects_keeps_area_around_harbors_empty)
{
    RandomUtility rnd(0);
    MapSettings settings;
    MapPoint harbor(3, 3);
    map.harbors.push_back(Triangle(true, harbor));

    addObjects(map, rnd, settings);

    auto& objectTypes = map.objectTypes;
    auto& objectInfos = map.objectInfos;
    auto forbiddenArea = objectTypes.getPointsInRadius(harbor, 5);
    for(const MapPoint& pt : forbiddenArea)
    {
        BOOST_TEST_REQUIRE(objectTypes[pt] == OT_Empty);
        BOOST_TEST_REQUIRE(objectInfos[pt] == OI_Empty);
    }
}

BOOST_AUTO_TEST_CASE(AddObjects_adds_objects_to_the_map)
{
    RandomUtility rnd(0);
    MapSettings settings;

    auto countObjects = [this]() {
        return helpers::countIf(map.objectTypes, [](const auto o) { return o != OT_Empty; });
    };

    const unsigned objectsBefore = countObjects();

    addObjects(map, rnd, settings);

    const unsigned objectsAfter = countObjects();

    BOOST_TEST(objectsAfter > objectsBefore);
}

BOOST_AUTO_TEST_CASE(Mountain_cover_respects_the_switch)
{
    for(const auto challenge : {MapChallenge::Normal, MapChallenge::BlackForest, MapChallenge::StoneSiege})
    {
        for(const bool cover : {false, true})
        {
            auto region = createMap(MapExtent(32, 32));
            region.getTextures().resize(region.size, TexturePair(region.textureMap.find(isMinableMountain)));
            RandomUtility rnd(13);
            MapSettings settings;
            settings.mountainCover = cover;
            settings.challenge = challenge;
            settings.stonePiles = 100;
            addObjects(region, rnd, settings);
            const auto count = std::count_if(region.objectTypes.begin(), region.objectTypes.end(),
                                             [](uint8_t type) { return type != OT_Empty; });
            BOOST_TEST((count > 0) == cover);
        }
    }
}

BOOST_AUTO_TEST_CASE(Challenges_preserve_clearings_mines_and_accessible_wildlife)
{
    for(const auto challenge : {MapChallenge::BlackForest, MapChallenge::StoneSiege, MapChallenge::Mosaic})
    {
        auto region = createMap(MapExtent(96, 80));
        region.getTextures().resize(region.size, TexturePair(region.textureMap.find(isBuildableLand)));
        const MapPoint hq(1, 1), harbor(43, 35), pass(64, 15), mine(27, 21);
        region.hqPositions.push_back(hq);
        region.harbors.emplace_back(true, harbor);
        region.mountainPasses.push_back(pass);
        region.textureMap.set(mine, region.textureMap.find(isMinableMountain));

        RandomUtility rnd(317);
        MapSettings settings;
        settings.challenge = challenge;
        settings.mountainCover = false;
        settings.clearingRadius = 7;
        addObjects(region, rnd, settings);
        addAnimals(region, rnd, true);

        const auto empty = [&](MapPoint pt) { return region.objectTypes[pt] == OT_Empty; };
        for(const auto pt : region.z.getPointsInRadiusWithCenter(hq, 7))
            BOOST_CHECK(empty(pt));
        for(const auto pt : region.z.getPointsInRadiusWithCenter(harbor, 5))
            BOOST_CHECK(empty(pt));
        for(const auto pt : region.z.getPointsInRadiusWithCenter(pass, 2))
            BOOST_CHECK(empty(pt));
        BOOST_CHECK(empty(mine));

        unsigned trees = 0, stones = 0;
        RTTR_FOREACH_PT(MapPoint, region.size)
        {
            if(region.animals[pt] != Animal::None)
            {
                BOOST_CHECK(empty(pt));
                BOOST_CHECK(helpers::containsIf(region.z.getNeighbours(pt), empty));
            }
            const auto type = region.objectTypes[pt];
            if(type == OT_Stone1 || type == OT_Stone2)
                ++stones;
            else if(!empty(pt))
            {
                ++trees;
                const auto info = region.objectInfos[pt];
                BOOST_CHECK(type != OT_Palm || info < OI_Tree1_Begin || info > OI_Tree1_End);
            }
        }
        if(challenge == MapChallenge::BlackForest)
            BOOST_TEST(trees > 5000u);
        else if(challenge == MapChallenge::StoneSiege)
            BOOST_TEST(stones > 4000u);
        else
        {
            BOOST_TEST(trees > 300u);
            BOOST_TEST(stones > 300u);
            BOOST_TEST(trees + stones < 5000u);
        }
    }
}

BOOST_AUTO_TEST_CASE(AddResources_updates_resources_according_to_textures)
{
    RandomUtility rnd(0);
    MapSettings settings;

    addResources(map, rnd, settings);

    unsigned numMountainWithRes = 0;
    unsigned numMountainWithoutRes = 0;
    RTTR_FOREACH_PT(MapPoint, map.size)
    {
        if(map.textureMap.all(pt, isMinableMountain))
        {
            if(map.resources[pt] == R_None)
                numMountainWithoutRes++; // LCOV_EXCL_LINE
            else
            {
                BOOST_TEST((map.resources[pt] & 7) != 0);
                numMountainWithRes++;
            }
        } else if(map.textureMap.all(pt, isWater))
            BOOST_TEST_REQUIRE(map.resources[pt] == R_Fish);
        else
            BOOST_TEST_REQUIRE(map.resources[pt] == R_Water);
    }
    BOOST_TEST(numMountainWithRes > 0u);
    // TODO: How much do we actually want?
    BOOST_TEST(numMountainWithRes > 4u * numMountainWithoutRes);
}

BOOST_AUTO_TEST_CASE(AddAnimals_updates_animals_according_to_textures)
{
    RandomUtility rnd(0);

    addAnimals(map, rnd);

    RTTR_FOREACH_PT(MapPoint, map.size)
    {
        if(map.textureMap.all(pt, isWater))
        {
            BOOST_TEST_REQUIRE(
              (map.animals[pt] == Animal::None || map.animals[pt] == Animal::Duck || map.animals[pt] == Animal::Duck2));
        } else
            BOOST_TEST_REQUIRE((map.animals[pt] != Animal::Duck && map.animals[pt] != Animal::Duck2));
    }
}

BOOST_AUTO_TEST_SUITE_END()
