// SPDX-License-Identifier: GPL-2.0-or-later

#include "mapGenFixtures.h"
#include "mapGenerator/GeneratedMapIO.h"
#include "mapGenerator/RandomMap.h"
#include "gameData/MaxPlayers.h"
#include "libsiedler2/ArchivItem_Map.h"
#include "libsiedler2/ArchivItem_Map_Header.h"
#include "libsiedler2/prototypen.h"
#include "rttr/test/TmpFolder.hpp"
#include <boost/filesystem/operations.hpp>
#include <boost/test/unit_test.hpp>

using namespace rttr::mapGenerator;

BOOST_AUTO_TEST_SUITE(GeneratedMapIOTests)

BOOST_FIXTURE_TEST_CASE(Named_map_preserves_preview_and_earlier_saves, MapGenFixture)
{
    rttr::test::TmpFolder tmp;
    const auto directory = tmp.get() / "WORLDS";
    RandomUtility rnd(1234);
    MapSettings settings;
    settings.size = MapExtent(96, 128);
    settings.numPlayers = MAX_PLAYERS;
    settings.style = MapStyle::Land;
    const auto preview = generateRandomMap(rnd, worldDesc, settings).createArchiv();
    const auto& original = dynamic_cast<const libsiedler2::ArchivItem_Map&>(*preview[0]);
    const auto originalName = original.getHeader().getName();

    const std::string name = "Northern Sea 1234567890";
    const auto first = saveGeneratedMap(directory, preview, name);
    const auto second = saveGeneratedMap(directory, preview, name);
    BOOST_TEST(first.parent_path() == directory);
    BOOST_TEST(first.extension().string() == ".swd");
    BOOST_TEST(first != second);
    BOOST_TEST(boost::filesystem::is_regular_file(second));
    BOOST_TEST(original.getHeader().getName() == originalName);

    libsiedler2::Archiv saved;
    BOOST_REQUIRE_EQUAL(libsiedler2::loader::loadMAP(first, saved), 0);
    const auto& map = dynamic_cast<const libsiedler2::ArchivItem_Map&>(*saved[0]);
    BOOST_TEST(map.getHeader().getName() == name);
    BOOST_TEST(map.getHeader().getNumPlayers() == MAX_PLAYERS);
    for(unsigned i = 0; i < libsiedler2::ArchivItem_Map::NUM_SWD_LAYERS; ++i)
    {
        const auto layer = static_cast<libsiedler2::MapLayer>(i);
        BOOST_CHECK(map.getLayer(layer) == original.getLayer(layer));
    }
}

BOOST_AUTO_TEST_CASE(Invalid_names_and_missing_previews_leave_no_files)
{
    rttr::test::TmpFolder tmp;
    libsiedler2::Archiv archive;
    auto header = std::make_unique<libsiedler2::ArchivItem_Map_Header>();
    header->setWidth(16);
    header->setHeight(16);
    auto map = std::make_unique<libsiedler2::ArchivItem_Map>();
    map->init(std::move(header));
    archive.push(std::move(map));
    const auto directory = tmp.get() / "WORLDS";
    for(const auto* name : {"", " ", " untrimmed", "end ", "../bad", "sub\\dir", "C:bad", "123456789012345678901234"})
        BOOST_CHECK_THROW(saveGeneratedMap(directory, archive, name), std::runtime_error);
    BOOST_CHECK_THROW(saveGeneratedMap(directory, {}, "Good name"), std::runtime_error);
    BOOST_TEST(!boost::filesystem::exists(directory));
}

BOOST_AUTO_TEST_SUITE_END()
