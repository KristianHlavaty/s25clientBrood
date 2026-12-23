// Copyright (C) 2005 - 2021 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "PointOutput.h"
#include "mapGenFixtures.h"
#include "mapGenerator/Map.h"
#include "mapGenerator/TextureHelper.h"
#include "libsiedler2/ArchivItem_Map.h"
#include "libsiedler2/enumTypes.h"
#include <boost/test/unit_test.hpp>

using namespace rttr::mapGenerator;

BOOST_FIXTURE_TEST_SUITE(MapTests, MapGenFixture)

BOOST_AUTO_TEST_CASE(Constructor_resizes_all_maps)
{
    const Map map = createMap(MapExtent(14, 6));
    BOOST_TEST(map.z.getSize() == map.size);
    BOOST_TEST(map.getTextures().getSize() == map.size);
    BOOST_TEST(map.objectTypes.getSize() == map.size);
    BOOST_TEST(map.objectInfos.getSize() == map.size);
    BOOST_TEST(map.resources.getSize() == map.size);
    BOOST_TEST(map.animals.getSize() == map.size);
}

BOOST_AUTO_TEST_CASE(Archive_preserves_harbor_coordinates_on_rectangular_maps)
{
    using libsiedler2::MapLayer;
    for(const MapExtent size : {MapExtent(16, 32), MapExtent(32, 16)})
    {
        Map map = createMap(size);
        map.hqPositions.emplace_back(3, 3);
        map.getTextures().resize(size, TexturePair(map.textureMap.find(isBuildableLand)));
        const MapPoint marker(size.x - 1, size.y - 1);
        map.harbors.emplace_back(true, marker);
        map.harbors.emplace_back(false, marker);
        const auto archive = map.createArchiv();
        const auto* saved = dynamic_cast<const libsiedler2::ArchivItem_Map*>(archive[0]);
        BOOST_REQUIRE(saved);
        for(const auto layer : {MapLayer::Terrain1, MapLayer::Terrain2})
            BOOST_TEST((saved->getMapDataAt(layer, marker.x, marker.y) & libsiedler2::HARBOR_MASK) != 0);
    }
}

BOOST_AUTO_TEST_CASE(Archive_rejects_overlapping_or_missing_starts)
{
    auto map = createMap(MapExtent(32, 32), 2);
    map.hqPositions.emplace_back(0, 0);
    for(const auto pt : {MapPoint(0, 0), MapPoint(31, 0), MapPoint::invalid()})
    {
        map.hqPositions.resize(1);
        map.hqPositions.push_back(pt);
        BOOST_CHECK_THROW(map.createArchiv(), std::runtime_error);
    }
}

BOOST_AUTO_TEST_SUITE_END()
