// SPDX-License-Identifier: GPL-2.0-or-later

#include "RttrForeachPt.h"
#include "mapGenFixtures.h"
#include "mapGenerator/RandomUtility.h"
#include "mapGenerator/Scenery.h"
#include "mapGenerator/Terrain.h"
#include "mapGenerator/TextureHelper.h"
#include <boost/test/unit_test.hpp>
#include <algorithm>
#include <set>

using namespace rttr::mapGenerator;

BOOST_FIXTURE_TEST_CASE(Scenery_preserves_access_and_planting, MapGenFixture)
{
    BOOST_TEST(!isScenery(0xC8, 0x0B));
    BOOST_TEST(!isScenery(0xC8, 0x15));
    BOOST_TEST(!isScenery(0xC8, 0x2F));
    for(unsigned biome = 0; biome < 3; ++biome)
    {
        landscape = DescIdx<LandscapeDesc>(biome);
        auto map = createMap(MapExtent(64, 48));
        const auto meadow = map.textureMap.find(isBuildableLand);
        const auto water = map.textureMap.find(isShipableWater);
        const auto rock = map.textureMap.find(isMinableMountain);
        RTTR_FOREACH_PT(MapPoint, map.size)
            map.getTextures()[pt] = TexturePair(pt.x < 10 ? water : pt.x > 50 ? rock : meadow);

        const MapPoint hq(22, 16), port(11, 12), pass(58, 38), tree(35, 40);
        map.hqPositions.push_back(hq);
        map.harbors.emplace_back(true, port);
        map.mountainPasses.push_back(pass);
        map.objectTypes[tree] = libsiedler2::OT_TreeOrPalm;
        const auto fields = getArableLand(map);
        RandomUtility rnd(3801), reference(3801);
        addScenery(map, rnd, 0);
        BOOST_TEST(std::count(map.objectTypes.begin(), map.objectTypes.end(), 0xC8) == 0);
        BOOST_TEST(rnd.index(10000) == reference.index(10000));
        addScenery(map, rnd, 100);
        BOOST_CHECK(fields == getArableLand(map));
        BOOST_CHECK(map.objectTypes[tree] == libsiedler2::OT_TreeOrPalm);
        std::set<uint8_t> kinds;
        RTTR_FOREACH_PT(MapPoint, map.size)
        {
            if(map.objectTypes[pt] != 0xC8)
                continue;
            kinds.insert(map.objectInfos[pt]);
            BOOST_TEST(isScenery(map.objectTypes[pt], map.objectInfos[pt]));
            BOOST_TEST(!map.textureMap.all(pt, isWater));
            BOOST_TEST(map.z.calcDistance(pt, hq) > 3u);
            BOOST_TEST(map.z.calcDistance(pt, port) > 2u);
            BOOST_TEST(map.z.calcDistance(pt, pass) > 2u);
        }
        BOOST_TEST(kinds.size() >= 10u);
    }
}
