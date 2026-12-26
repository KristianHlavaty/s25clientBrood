// SPDX-License-Identifier: GPL-2.0-or-later

#include "GamePlayer.h"
#include "NodalObjectTypes.h"
#include "figures/nofFarmer.h"
#include "mapGenerator/Terrain.h"
#include "nodeObjs/noBase.h"
#include "controls/ctrlGeneratorPreview.h"
#include "mapGenerator/Resources.h"
#include "RttrForeachPt.h"
#include "PointOutput.h"
#include "lua/GameDataLoader.h"
#include "mapGenerator/GeneratedMapIO.h"
#include "mapGenerator/Harbors.h"
#include "mapGenerator/RandomMap.h"
#include "worldFixtures/WorldFixture.h"
#include "world/MapLoader.h"
#include "gameTypes/GameTypesOutput.h"
#include "rttr/test/TmpFolder.hpp"
#include <boost/test/unit_test.hpp>

BOOST_AUTO_TEST_CASE(GeneratedMapPreviewMatchesLoadedWorld)
{
    using namespace rttr::mapGenerator;
    rttr::test::TmpFolder tmp;
    WorldDescription description;
    loadGameData(description);

    for(const unsigned seed : {1234u, 43137833u})
    {
        for(unsigned landscape = 0; landscape < 3; ++landscape)
        {
            BOOST_TEST_CONTEXT("Landscape " << landscape << " seed " << seed)
            {
                MapSettings settings;
                if(seed == 1234)
                    settings.size = MapExtent(128, 160);
                else
                    settings.numPlayers = 8;
                settings.type = DescIdx<LandscapeDesc>(landscape);
                settings.style = MapStyle::Mixed;
                settings.mountainPasses = true;
                settings.scenery = 60;
                RandomUtility rnd(seed);
                auto map = generateRandomMap(rnd, description, settings);
                removeUnusableDeposits(map);
                const auto harbors = getUsableHarbors(map);
                BOOST_REQUIRE(!harbors.empty());
                BOOST_REQUIRE(!map.mountainPasses.empty());

                const auto archive = map.createArchiv();
                const auto file = saveGeneratedMap(tmp.get(), archive, "Mountain Coast");
                WorldFixtureBase fixture(settings.numPlayers);
                fixture.ggs.randomStartPosition = false;
                auto& world = fixture.world;
                MapLoader loader(world);
                BOOST_REQUIRE(loader.load(file));
                for(unsigned i = 0; i < settings.numPlayers; ++i)
                {
                    BOOST_TEST(loader.getOriginalHQPos(i) == map.hqPositions[i]);
                    BOOST_TEST(world.getPlayer(i).getHQPos() == map.hqPositions[i]);
                }

                BOOST_TEST(world.getNumHarborPoints() == harbors.size());
                for(const auto pt : harbors)
                    BOOST_CHECK_MESSAGE(world.getHarborPointID(pt).isValid(), "Missing harbor point at " << pt);

                MapLoader::setupResources(world);
                using L = GeneratorLayers;
                const L layers(dynamic_cast<const libsiedler2::ArchivItem_Map&>(*archive[0]), harbors);
                const auto verifyLayer = [&](L::Layer layer, ResourceType type) {
                    std::vector<MapPoint> expected;
                    RTTR_FOREACH_PT(MapPoint, settings.size)
                    {
                        if(world.getNode(pt).resources.has(type))
                        {
                            expected.push_back(pt);
                            if(L::isOre(layer))
                                BOOST_TEST(layers.amounts[map.z.getIdx(pt)] == world.getNode(pt).resources.getAmount());
                        }
                    }
                    BOOST_CHECK(layers.points[layer] == expected);
                };
                verifyLayer(L::Water, ResourceType::Water);
                verifyLayer(L::Fish, ResourceType::Fish);
                verifyLayer(L::Coal, ResourceType::Coal);
                verifyLayer(L::Iron, ResourceType::Iron);
                verifyLayer(L::Gold, ResourceType::Gold);
                verifyLayer(L::Granite, ResourceType::Granite);

                std::vector<MapPoint> fields;
                RTTR_FOREACH_PT(MapPoint, settings.size)
                {
                    if(nofFarmer::getNewFieldPointQuality(world, pt) != nofFarmhand::PointQuality::NotPossible)
                        fields.push_back(pt);
                }
                BOOST_CHECK(fields == getArableLand(map));

                // Simulate an established border including the site's flag position.
                // Use the real placement command with its territory and spacing checks.
                for(const auto pt : map.mountainPasses)
                {
                    for(const auto owned : map.z.getPointsInRadiusWithCenter(pt, 3))
                        world.setOwner(owned, 1);
                    world.recalcBQ(pt);
                    BOOST_TEST(world.getBQ(pt, 0) == BuildingQuality::Castle, "Cannot build fortress at " << pt);
                    world.SetBuildingSite(BuildingType::Fortress, pt, 0);
                    BOOST_CHECK_MESSAGE(world.getNO(pt)->getType() == NodalObjectType::Buildingsite, "Rejected at " << pt);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(GeneratedMapChallengeStartsSupportIndustry)
{
    using namespace rttr::mapGenerator;
    rttr::test::TmpFolder tmp;
    WorldDescription description;
    loadGameData(description);
    MapSettings settings;
    settings.numPlayers = 8;
    settings.clearingRadius = 4;
    for(const auto pattern : {TerrainPattern::Caldera, TerrainPattern::Rift, TerrainPattern::Archipelago,
                              TerrainPattern::Highlands, TerrainPattern::Labyrinth})
    {
        settings.pattern = pattern;
        settings.size = pattern == TerrainPattern::Archipelago ? MapExtent(512, 512) : MapExtent(128, 128);
        settings.challenge = pattern == TerrainPattern::Highlands ? MapChallenge::StoneSiege : MapChallenge::BlackForest;
        RandomUtility rnd(43137833);
        const auto map = generateRandomMap(rnd, description, settings);
        const auto path = saveGeneratedMap(tmp.get(), map.createArchiv(), "Expansion");
        WorldFixtureBase fixture(settings.numPlayers);
        fixture.ggs.randomStartPosition = false;
        auto& world = fixture.world;
        MapLoader loader(world);
        BOOST_REQUIRE(loader.load(path));
        BOOST_TEST(world.getNumHarborPoints() == getUsableHarbors(map).size());
        for(unsigned char player = 0; player < settings.numPlayers; ++player)
        {
            const auto hq = world.getPlayer(player).getHQPos();
            BOOST_TEST(hq == map.hqPositions[player]);
            unsigned plots = 0;
            for(const auto pt : map.z.getPointsInRadius(hq, settings.clearingRadius))
                if(world.getBQ(pt, player) >= BuildingQuality::Hut)
                    ++plots;
            BOOST_CHECK_MESSAGE(plots >= 2, "Insufficient worker plots at " << hq << " on pattern " << unsigned(pattern));
        }
    }
}

BOOST_AUTO_TEST_CASE(GeneratedMapsWithoutHarbors)
{
    using namespace rttr::mapGenerator;
    rttr::test::TmpFolder tmp;
    WorldDescription description;
    loadGameData(description);
    MapSettings settings;
    BOOST_TEST(settings.generateHarbors);
    settings.generateHarbors = false;
    for(const auto pattern : {TerrainPattern::Classic, TerrainPattern::Fjords})
    {
        settings.pattern = pattern;
        for(const auto style : {MapStyle::Water, MapStyle::Mixed, MapStyle::Land})
        {
            settings.style = style;
            RandomUtility rnd(43137833);
            const auto map = generateRandomMap(rnd, description, settings);
            BOOST_CHECK(map.harbors.empty());
            BOOST_CHECK(getUsableHarbors(map).empty());
            const auto path = saveGeneratedMap(tmp.get(), map.createArchiv(), "No ports");
            WorldFixtureBase fixture(settings.numPlayers);
            MapLoader loader(fixture.world);
            BOOST_REQUIRE(loader.load(path));
            BOOST_TEST(fixture.world.getNumHarborPoints() == 0u);
        }
    }
}
