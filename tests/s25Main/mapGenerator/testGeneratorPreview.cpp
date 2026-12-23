// SPDX-License-Identifier: GPL-2.0-or-later

#include "controls/ctrlGeneratorPreview.h"
#include "libsiedler2/ArchivItem_Map.h"
#include "libsiedler2/ArchivItem_Map_Header.h"
#include <boost/test/unit_test.hpp>

BOOST_AUTO_TEST_CASE(GeneratorPreviewMatchesSavedLayers)
{
    using namespace libsiedler2;
    using L = GeneratorLayers;
    ArchivItem_Map map;
    auto header = std::make_unique<ArchivItem_Map_Header>();
    header->setWidth(8);
    header->setHeight(16);
    map.init(std::move(header));

    // Use a non-square map with overlapping deposits, wildlife and objects.
    auto& resources = map.getLayer(MapLayer::Resources);
    for(unsigned base = 0x40; base < 0x60; base += 8)
    {
        for(unsigned i = 0; i < 8; ++i)
            resources[base + i] = static_cast<uint8_t>(base + i);
    }
    resources[0] = R_Water;
    resources[1] = R_Fish;
    auto& objects = map.getLayer(MapLayer::ObjectType);
    objects[0] = OT_Stone1;
    objects[2] = OT_Stone2;
    objects[3] = OT_TreeOrPalm;
    objects[4] = OT_Palm;
    objects[5] = OT_HeadquarterMask;
    map.getLayer(MapLayer::Animals)[1] = static_cast<uint8_t>(Animal::Duck);
    map.getLayer(MapLayer::Terrain1)[4] = HARBOR_MASK;

    const GeneratorLayers layers(map, {MapPoint(6, 9)});
    const auto& points = layers.points;
    BOOST_TEST(points[L::Normal].empty());
    BOOST_TEST(points[L::Water].size() == 1u);
    BOOST_TEST(points[L::Fish].size() == 1u);
    BOOST_TEST(points[L::Trees].size() == 2u);
    BOOST_TEST(points[L::Stones].size() == 2u);
    BOOST_TEST(points[L::Wildlife].size() == 1u);
    BOOST_TEST(points[L::Starts].size() == 1u);
    BOOST_REQUIRE_EQUAL(points[L::Harbors].size(), 1u);
    BOOST_CHECK(points[L::Harbors].front() == MapPoint(6, 9));

    unsigned y = 8;
    for(const auto layer : {L::Coal, L::Iron, L::Gold, L::Granite})
    {
        BOOST_REQUIRE_EQUAL(points[layer].size(), 7u);
        BOOST_TEST(layers.totals[layer] == 28u);
        for(unsigned n = 1; n <= 7; ++n)
        {
            BOOST_TEST(layers.amounts[y * 8 + n] == n);
            BOOST_TEST(L::oreColor(layer, n) > L::oreColor(layer, n - 1));
        }
        for(unsigned x = 1; x <= 7; ++x)
            BOOST_CHECK(points[layer][x - 1] == MapPoint(x, y));
        ++y;
    }
}
