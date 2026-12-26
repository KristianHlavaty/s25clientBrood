// Copyright (C) 2026 Settlers Freaks
// SPDX-License-Identifier: GPL-2.0-or-later
#include "Loader.h"
#include "PreviewMinimap.h"
#include "libsiedler2/ArchivItem_Map.h"
#include "libsiedler2/ArchivItem_Map_Header.h"
#include "figures/BroodCatapultAnimation.h"
#include "figures/BroodMillAnimation.h"
#include "gameData/EnvironmentStyle.h"
#include "gameData/Wildlife.h"
#include "gameData/PortraitConsts.h"
#include "WorkerWorkRanges.h"
#include "Settings.h"
#include "gameData/MilitaryConsts.h"
#include "gameData/BuildingProperties.h"
#include "addons/const_addons.h"
#include "helpers/EnumRange.h"
#include "ogl/glArchivItem_Bob.h"
#include "ogl/glArchivItem_Bitmap.h"
#include "ogl/glArchivItem_Bitmap_Player.h"
#include "rttr/test/ConfigOverride.hpp"
#include "uiHelper/uiHelpers.hpp"
#include <boost/filesystem.hpp>
#include <boost/test/unit_test.hpp>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <array>
#include <set>
#include "libsiedler2/PixelBufferBGRA.h"

BOOST_AUTO_TEST_CASE(ZerusQuarryRegions)
{
    std::array<unsigned, Loader::zerusQuarryCount> counts{};
    unsigned matchingNeighbors = 0;
    for(unsigned y = 0; y < 256; ++y)
        for(unsigned x = 0; x < 256; ++x)
        {
            const unsigned style = Loader::zerusQuarryRow(x, y);
            ++counts.at(style);
            matchingNeighbors += style == Loader::zerusQuarryRow(x + 1, y);
            matchingNeighbors += style == Loader::zerusQuarryRow(x, y + 1);
        }

    // Reject both independent per-tile noise and rigid single-style blocks.
    constexpr unsigned tiles = 256 * 256;
    BOOST_TEST(matchingNeighbors > tiles);
    BOOST_TEST(matchingNeighbors < tiles * 2 * 4 / 5);
    for(const auto count : counts)
    {
        BOOST_TEST(count > tiles / 12);
        BOOST_TEST(count < tiles / 4);
    }
}

// Opt-in because original Settlers II graphics cannot be included in the test repository.
BOOST_AUTO_TEST_CASE(BroodSwarmRuntimeAssets)
{
    const char* rootValue = std::getenv("RTTR_BROOD_TEST_ROOT");
    if(!rootValue)
    {
        BOOST_TEST_MESSAGE("Skipped real asset test: set RTTR_BROOD_TEST_ROOT to a staged installation.");
        return;
    }
    const boost::filesystem::path root(rootValue);
    const std::vector<Nation> nations(PLAYABLE_NATIONS.begin(), PLAYABLE_NATIONS.end());
    rttr::test::ConfigOverride gamePath("GAME", root);
    rttr::test::ConfigOverride rttrPath("RTTR", root / "RTTR");
    uiHelper::initGUITests();
    // Real GUI archives must not leak into later mock-renderer window tests.
    // Their fixtures intentionally retain the global loader between cases.
    struct RestoreGuiArchives
    {
        std::array<ResourceId, 3> ids{ResourceId("resource"), ResourceId("io"), ResourceId("io_new")};
        std::array<libsiedler2::Archiv, 3> archives;
        RestoreGuiArchives()
        {
            for(unsigned i = 0; i < ids.size(); ++i) archives[i] = LOADER.getArchive(ids[i]);
        }
        ~RestoreGuiArchives()
        {
            for(unsigned i = 0; i < ids.size(); ++i) LOADER.getArchive(ids[i]) = std::move(archives[i]);
        }
    } restoreGui;
    struct RestoreTextureSetting
    {
        bool old = SETTINGS.video.sharedTextures;
        ~RestoreTextureSetting() { SETTINGS.video.sharedTextures = old; }
    } restore;
    SETTINGS.video.sharedTextures = false;
    LOADER.initResourceFolders();
    std::cerr << "Brood resources: loading startup files\n" << std::flush;
    BOOST_REQUIRE(LOADER.loadFilesAtStart());
    std::cerr << "Brood resources: startup loaded\n" << std::flush;

    // Exercise the same in-memory preview used when the lobby receives settings.
    {
        struct TestPreview : PreviewMinimap
        {
            using PreviewMinimap::PreviewMinimap;
            using PreviewMinimap::calcPixelColor;
        };
        using libsiedler2::MapLayer;
        libsiedler2::ArchivItem_Map sample;
        auto header = std::make_unique<libsiedler2::ArchivItem_Map_Header>();
        header->setWidth(2);
        header->setHeight(2);
        header->setGfxSet(1);
        sample.init(std::move(header));
        sample.getLayer(MapLayer::Shadows).assign(4, 64);
        sample.getLayer(MapLayer::Terrain1) = {8, 1, 0x10, 0};
        sample.getLayer(MapLayer::Terrain2) = {5, 0x48, 0, 0};
        sample.getLayer(MapLayer::ObjectType)[3] = 0xC4;
        TestPreview preview(&sample);
        BOOST_TEST(preview.calcPixelColor(MapPoint(0, 0), 0) == 0xFF5C5840u);
        preview.setBroodEnvironment(true);
        BOOST_TEST(preview.calcPixelColor(MapPoint(0, 0), 0) == 0xFF862D23u);
        BOOST_TEST(preview.calcPixelColor(MapPoint(0, 0), 1) == 0xFF355354u);
        BOOST_TEST(preview.calcPixelColor(MapPoint(1, 0), 0) == 0xFF362A32u);
        BOOST_TEST(preview.calcPixelColor(MapPoint(1, 0), 1) == 0xFF862D23u);
        BOOST_TEST(preview.calcPixelColor(MapPoint(0, 1), 0) == 0xFFC32020u);
        BOOST_TEST(getRed(preview.calcPixelColor(MapPoint(1, 1), 0)) > 0);
        preview.setBroodEnvironment(false);
        BOOST_TEST(preview.calcPixelColor(MapPoint(0, 0), 0) == 0xFF5C5840u);
        BOOST_TEST(getRed(preview.calcPixelColor(MapPoint(1, 1), 0)) == 0);
        preview.setBroodEnvironment(true);
        header = std::make_unique<libsiedler2::ArchivItem_Map_Header>();
        header->setWidth(2);
        header->setHeight(2);
        header->setGfxSet(2);
        sample.init(std::move(header));
        sample.getLayer(MapLayer::Shadows).assign(4, 64);
        sample.getLayer(MapLayer::Terrain1) = {8, 1, 0x10, 4};
        sample.getLayer(MapLayer::Terrain2) = {5, 0x48, 0x12, 3};
        preview.setMap(sample);
        BOOST_TEST(preview.calcPixelColor(MapPoint(0, 0), 0) == 0xFFB0A494u);
        preview.setBroodEnvironment(true);
        BOOST_TEST(preview.calcPixelColor(MapPoint(0, 0), 0) == 0xFFBDAEBFu);
        BOOST_TEST(preview.calcPixelColor(MapPoint(1, 0), 1) == 0xFFBDAEBFu);
        BOOST_TEST(preview.calcPixelColor(MapPoint(0, 0), 1) == 0xFF233F63u);
        BOOST_TEST(preview.calcPixelColor(MapPoint(1, 0), 0) == 0xFF645970u);
        BOOST_TEST(preview.calcPixelColor(MapPoint(0, 1), 0) == 0xFFC02020u);
        BOOST_TEST(preview.calcPixelColor(MapPoint(1, 1), 0) == 0xFF93BFD1u);
        preview.setBroodEnvironment(environment::zerus); // Winter has no Zerus artwork
        BOOST_TEST(preview.calcPixelColor(MapPoint(0, 0), 0) == 0xFFB0A494u);
        header = std::make_unique<libsiedler2::ArchivItem_Map_Header>();
        header->setWidth(2);
        header->setHeight(2);
        header->setGfxSet(0);
        sample.init(std::move(header));
        sample.getLayer(MapLayer::Shadows).assign(4, 64);
        sample.getLayer(MapLayer::Terrain1) = {8, 1, 0, 0};
        sample.getLayer(MapLayer::Terrain2) = {5, 0x48, 0, 0};
        sample.getLayer(MapLayer::ObjectType) = {0, 0, 0xC4, 0xCC};
        preview.setMap(sample);
        BOOST_TEST(preview.calcPixelColor(MapPoint(1, 0), 0) == 0xFF9C8058u);
        preview.setBroodEnvironment(true);
        BOOST_TEST(preview.calcPixelColor(MapPoint(0, 0), 0) == 0xFF965F87u);
        BOOST_TEST(preview.calcPixelColor(MapPoint(0, 0), 1) == 0xFF0D586Fu);
        BOOST_TEST(preview.calcPixelColor(MapPoint(1, 0), 0) == 0xFF747693u);
        BOOST_TEST(preview.calcPixelColor(MapPoint(1, 0), 1) == 0xFF965F87u);
        const auto tree = preview.calcPixelColor(MapPoint(0, 1), 0);
        const auto granite = preview.calcPixelColor(MapPoint(1, 1), 0);
        BOOST_TEST(getBlue(tree) > getGreen(tree));
        BOOST_TEST(getBlue(granite) > getGreen(granite));
        preview.setBroodEnvironment(environment::zerus);
        BOOST_TEST(preview.calcPixelColor(MapPoint(0, 0), 0) == 0xFF579445u);
        BOOST_TEST(preview.calcPixelColor(MapPoint(0, 0), 1) == 0xFF086477u);
        BOOST_TEST(preview.calcPixelColor(MapPoint(1, 0), 0) == 0xFF655E50u);
        BOOST_TEST(preview.calcPixelColor(MapPoint(1, 0), 1) == 0xFF579445u); // harbor flag
        const auto zerusTree = preview.calcPixelColor(MapPoint(0, 1), 0);
        const auto zerusGranite = preview.calcPixelColor(MapPoint(1, 1), 0);
        BOOST_TEST(getGreen(zerusTree) > getBlue(zerusTree));
        BOOST_TEST(getGreen(zerusGranite) > getBlue(zerusGranite));
        preview.setBroodEnvironment(environment::brood);
        BOOST_TEST(preview.calcPixelColor(MapPoint(0, 0), 0) == 0xFF965F87u);
        preview.setBroodEnvironment(false);
        BOOST_TEST(preview.calcPixelColor(MapPoint(1, 0), 0) == 0xFF9C8058u);
        BOOST_TEST(getRed(preview.calcPixelColor(MapPoint(0, 1), 0)) == 0);

        sample.getLayer(MapLayer::ObjectType).assign(4, 0);
        sample.getLayer(MapLayer::Terrain1) = {8, 9, 10, 8};
        sample.getLayer(MapLayer::Terrain2) = {1, 11, 12, 13};
        preview.setMap(sample);
        preview.setBroodEnvironment(environment::zerus);
        std::set<unsigned> meadowColors, mountainColors;
        for(unsigned i = 0; i < 4; ++i)
        {
            const MapPoint pt(i % 2, i / 2);
            meadowColors.insert(preview.calcPixelColor(pt, 0));
            mountainColors.insert(preview.calcPixelColor(pt, 1));
        }
        BOOST_TEST(meadowColors.size() == 3u);
        BOOST_TEST(mountainColors.size() == 4u);
    }
    BOOST_REQUIRE_EQUAL(Portraits.size(), 16u);
    for(unsigned i = 13; i < Portraits.size(); ++i)
    {
        const auto& portrait = Portraits[i];
        auto* bmp = LOADER.getImageN(portrait.resourceId, portrait.resourceIndex);
        BOOST_REQUIRE(bmp);
        BOOST_TEST(bmp->getWidth() == 34u);
        BOOST_TEST(bmp->getHeight() == 47u);
    }
    // Exercise the runtime path before the normal fixture reloads the standard assets and caches.
    for(const ResourceId& id : std::array<ResourceId, 19>{"bro_grass", "bro_sav", "bro_step", "bro_sand", "bro_rock",
                                                           "ch_coil", "ch_bloom", "ch_crust", "ch_ash", "ch_dune",
                                                           "ch_ridge", "ch_plate", "ch_alp", "ch_coil2", "ch_coil3",
                                                           "ch_dune2", "ch_ridge2", "ch_ridge3", "ch_ridge4"})
    {
        BOOST_TEST_CONTEXT("Brood terrain " << id)
        {
            BOOST_REQUIRE(LOADER.load(id));
            const auto* tile = LOADER.getImageN(id, 0);
            BOOST_REQUIRE(tile);
            BOOST_TEST(tile->getWidth() > 0u);
            BOOST_TEST(tile->getHeight() > 0u);
        }
    }
    for(unsigned set = 0; set < wildlife::setCount; ++set)
    {
        for(const auto species : helpers::EnumRange<Species>{})
        {
            for(unsigned frame = 0; frame < ANIMAL_MAX_ANIMATION_STEPS; ++frame)
            {
                const auto* preview = LOADER.getWildlifePreview(set, species, frame);
                BOOST_REQUIRE(preview);
                BOOST_TEST(preview->getSize().x > 0u);
                BOOST_TEST(preview->getSize().y > 0u);
            }
        }
    }
    LOADER.clearWildlifePreviews();

    const auto checkWildlife = [](const std::string& prefix, unsigned set = wildlife::setCount) {
        if(set == wildlife::setCount)
            BOOST_REQUIRE_EQUAL(LOADER.usesBroodWildlife(), !prefix.empty());
        for(const auto species : helpers::EnumRange<Species>{})
        {
            if(prefix.empty())
            {
                BOOST_TEST(LOADER.getDeadAnimalSprite(species, Direction::West, 0, set).empty() == (species == Species::Duck));
                BOOST_TEST(LOADER.getAnimalSprite(species, Direction::East, ANIMAL_MAX_ANIMATION_STEPS, set).empty());
                continue;
            }
            const auto* sheet = LOADER.getImageN(ResourceId(prefix + std::to_string(rttr::enumCast(species))), 0);
            BOOST_REQUIRE(sheet);
            for(const auto dir : helpers::EnumRange<Direction>{})
            {
                for(unsigned col = 0; col < 12; ++col)
                {
                    BOOST_TEST_CONTEXT("Animal " << +rttr::enumCast(species) << " direction " << +rttr::enumCast(dir)
                                                 << " frame " << col)
                    {
                        const auto& sprite = col < 8 ? LOADER.getAnimalSprite(species, dir, col, set)
                                                     : LOADER.getDeadAnimalSprite(species, dir, col - 8, set);
                        BOOST_REQUIRE(!sprite.empty());
                        const auto origin = sprite.getOrigin();
                        libsiedler2::PixelBufferBGRA rendered(64, 64), expected(64, 64);
                        sprite.drawTo(rendered, Extent(32 - origin.x, 48 - origin.y));
                        BOOST_REQUIRE_EQUAL(sheet->print(expected, nullptr, 0, 0, col * 64, rttr::enumCast(dir) * 64,
                                                         64, 64), 0);
                        unsigned visible = 0, mismatches = 0;
                        for(unsigned i = 0; i < rendered.size(); ++i)
                        {
                            const auto a = rendered.get(i), b = expected.get(i);
                            visible += a.getAlpha() > 0;
                            mismatches += (a.getAlpha() || b.getAlpha()) && a != b;
                        }
                        BOOST_TEST(visible > 0u);
                        BOOST_TEST(visible < rendered.size());
                        BOOST_TEST(mismatches == 0u);
                    }
                }
            }
        }
    };
    // Switch away from the jungle without leaking a tree, stump or animal selection.
    BOOST_REQUIRE(LOADER.loadFilesAtGame("<RTTR_GAME>/DATA/MAP_0_Z.LST", false, nations, {}, std::nullopt, 0, true));
    LOADER.fillCaches();
    BOOST_TEST(LOADER.usesZerus());
    BOOST_TEST(LOADER.defaultWildlifeSet() == wildlife::jungleSet);
    BOOST_TEST(LOADER.usesTreeVariants());
    for(unsigned id : {200u, 214u, 500u, 531u, 550u})
    {
        BOOST_REQUIRE(LOADER.getMapImage(id));
        BOOST_TEST(LOADER.getMapImage(id) != LOADER.getImageN("map_0_z", id));
    }
    {
        std::array<const Loader::TreePoses*, Loader::zerusTreeCount + 1> seen{};
        std::set<const Loader::TreePoses*> uniqueRows;
        for(unsigned type = 0; type < 9; ++type)
        {
            for(unsigned x = 0; x < 512; ++x)
            {
                const auto row = Loader::zerusTreeRow(x, 34, type);
                BOOST_REQUIRE_LE(row, Loader::zerusTreeCount);
                BOOST_TEST((row == Loader::zerusTreeCount) == (type == 5u));
                const auto& poses = LOADER.treePoses(type, x, 34);
                if(seen[row])
                    BOOST_REQUIRE(seen[row] == &poses);
                else
                {
                    seen[row] = &poses;
                    uniqueRows.insert(&poses);
                    for(const auto& pose : poses)
                        BOOST_TEST(!pose.empty());
                }
            }
        }
        BOOST_TEST(uniqueRows.size() == seen.size());
    }
    {
        std::set<const Loader::GraniteStages*> styles;
        for(unsigned x = 0; x < 256; ++x)
        {
            const auto& stages = LOADER.graniteStages(GraniteType::One, x, 34);
            BOOST_TEST(&stages == &LOADER.graniteStages(GraniteType::Two, x, 34));
            if(!styles.insert(&stages).second)
                continue;
            // Composite around the same world anchor, allowing the shadow to project past the cell edge.
            libsiedler2::PixelBufferBGRA previous(144, 88);
            unsigned lastCount = 0;
            for(const auto& sprite : stages)
            {
                BOOST_REQUIRE(!sprite.empty());
                const auto origin = sprite.getOrigin();
                BOOST_REQUIRE_LE(origin.x, 48);
                BOOST_REQUIRE_LE(origin.y, 66);
                const Extent offset(48 - origin.x, 66 - origin.y);
                libsiedler2::PixelBufferBGRA pixels(144, 88);
                BOOST_REQUIRE_LE(offset.x + sprite.getSize().x, pixels.getWidth());
                BOOST_REQUIRE_LE(offset.y + sprite.getSize().y, pixels.getHeight());
                sprite.drawTo(pixels, offset);
                unsigned visible = 0, changed = 0;
                for(unsigned i = 0; i < pixels.size(); ++i)
                {
                    visible += pixels.get(i).getAlpha() == 255;
                    changed += previous.get(i).getAlpha() == 255 && previous.get(i) != pixels.get(i);
                }
                BOOST_TEST(visible > lastCount);
                BOOST_TEST(changed == 0u);
                lastCount = visible;
                previous = std::move(pixels);
            }
        }
        BOOST_TEST(styles.size() == Loader::zerusQuarryCount);
    }
    for(unsigned id = 532; id <= 541; ++id)
    {
        BOOST_TEST(LOADER.getMapImage(id) == LOADER.getImageN("map_0_z", id));
        BOOST_TEST(LOADER.getMapImage(id + 100) == LOADER.getImageN("map_0_z", id + 100));
    }
    checkWildlife("bro_jngfaun");
    // A custom selection overrides the Jungle animals without changing the environment.
    BOOST_REQUIRE(LOADER.loadFilesAtGame("<RTTR_GAME>/DATA/MAP_0_Z.LST", false, nations, {}, 0xFFu, 0, true));
    LOADER.fillCaches();
    BOOST_TEST(LOADER.usesZerus());
    BOOST_TEST(LOADER.defaultWildlifeSet() == 0u);
    checkWildlife("", 0);
    // Mixed wildlife must keep every direction and collapse independent of the landscape.
    BOOST_REQUIRE(LOADER.loadFilesAtGame("<RTTR_GAME>/DATA/MAP_0_Z.LST", false, nations, {}, wildlife::allSets, 0x3FFu));
    LOADER.fillCaches();
    checkWildlife("", 0);
    BOOST_TEST(!LOADER.usesZerus());
    for(const auto type : helpers::enumRange<GraniteType>())
        BOOST_TEST(&LOADER.graniteStages(type, 32, 16) == &LOADER.granite_cache[type]);
    for(unsigned type = 0; type < 9; ++type)
        BOOST_TEST(&LOADER.treePoses(type, 32, 16) == &LOADER.tree_cache[type]);
    checkWildlife("bro_faun", 1);
    checkWildlife("bro_ashfaun", 2);
    checkWildlife("bro_icefaun", 3);
    checkWildlife("bro_jngfaun", wildlife::jungleSet);
    for(unsigned i = 0; i < 10; ++i)
    {
        BOOST_REQUIRE(LOADER.getExtraWildlifePreview(i, 0));
        for(const auto dir : helpers::EnumRange<Direction>{})
            for(unsigned frame = 0; frame < 12; ++frame)
                BOOST_TEST(!LOADER.getExtraAnimalSprite(i, dir, frame).empty());
    }
    BOOST_TEST(!LOADER.getExtraWildlifePreview(10, 0));
    LOADER.clearWildlifePreviews();
    BOOST_REQUIRE(LOADER.loadFilesAtGame("<RTTR_GAME>/DATA/MAP_2_Z.LST", true, nations, {AddonId::BROOD_GRAPHICS},
                                         1u << (16 + rttr::enumCast(Species::Fox))));
    LOADER.fillCaches();
    BOOST_TEST(LOADER.usesBroodWinter());
    BOOST_TEST(LOADER.defaultWildlifeSet() == 0u);
    BOOST_TEST(!LOADER.getDeadAnimalSprite(Species::Fox, Direction::East, 0, 2).empty());
    BOOST_TEST(LOADER.getDeadAnimalSprite(Species::Fox, Direction::East, 0, 3).empty());
    BOOST_TEST(LOADER.getDeadAnimalSprite(Species::Fox, Direction::East, 0, wildlife::jungleSet).empty());
    checkWildlife("", 0);
    for(const bool enabled : {false, true, false})
    {
        const auto graphics = enabled ? std::vector<AddonId>{AddonId::BROOD_GRAPHICS} : std::vector<AddonId>{};
        BOOST_REQUIRE(LOADER.loadFilesAtGame("<RTTR_GAME>/DATA/MAP_0_Z.LST", false, nations, graphics));
        BOOST_TEST(!LOADER.usesBroodWasteland());
        LOADER.fillCaches();
        checkWildlife(enabled ? "bro_faun" : "");
        const auto checkSprite = [enabled](unsigned id, bool tinted, const ResourceId& file = "map_0_z") {
            BOOST_TEST_CONTEXT("Brood graphics=" << enabled << " map sprite=" << id)
            {
                const auto* original = LOADER.getImageN(file, id);
                const bool map = file == "map_0_z";
                auto* active = map ? LOADER.getMapImage(id) : LOADER.getEnvironmentImage(file, id);
                BOOST_REQUIRE(original);
                BOOST_REQUIRE(active);
                BOOST_TEST((map ? LOADER.getMapTexture(id) : LOADER.getTextureN(file, id)) == static_cast<ITexture*>(active));
                if(!enabled || !tinted)
                {
                    BOOST_TEST(active == original);
                    return;
                }
                BOOST_REQUIRE_EQUAL(active->getWidth(), original->getWidth());
                BOOST_REQUIRE_EQUAL(active->getHeight(), original->getHeight());
                BOOST_TEST(active->getNx() == original->getNx());
                BOOST_TEST(active->getNy() == original->getNy());
                libsiedler2::PixelBufferBGRA before(original->getWidth(), original->getHeight());
                libsiedler2::PixelBufferBGRA after(active->getWidth(), active->getHeight());
                BOOST_REQUIRE_EQUAL(original->print(before), 0);
                BOOST_REQUIRE_EQUAL(active->print(after), 0);
                unsigned changed = 0, alphaChanges = 0;
                for(unsigned i = 0; i < before.size(); ++i)
                {
                    if(before.get(i).getAlpha() != after.get(i).getAlpha())
                        ++alphaChanges;
                    if(before.get(i).getAlpha() && before.get(i) != after.get(i))
                        ++changed;
                }
                BOOST_TEST(changed > 0u);
                BOOST_TEST(alphaChanges == 0u);
            }
        };
        // Full-grown, sapling, falling and flowering trees, shrub, reeds and both granite shapes.
        for(unsigned id : {200u, 208u, 214u, 305u, 510u, 545u, 516u, 521u, 522u, 527u})
            checkSprite(id, true);
        for(unsigned id = 532; id <= 541; ++id)
            checkSprite(id, true);
        for(unsigned id : {511u, 560u, 561u})
            checkSprite(id, true);
        for(unsigned id : {2u, 4u, 6u})
            checkSprite(id, true, "mis2bobs");
        checkSprite(4, true, "mis5bobs");
        for(unsigned id = 27; id <= 36; ++id)
            checkSprite(id, true, "wine_bobs");
        for(unsigned id : {547u, 548u, 611u, 636u, 641u, 660u, 661u, 2100u, 2524u})
            checkSprite(id, false);
        checkSprite(40, false, "charburner_bobs");
        checkSprite(37, false, "wine_bobs");
        checkSprite(531, true);  // Stump and loose leaves after felling
        checkSprite(631, false); // Stump shadow
        checkSprite(350, false); // Tree shadow
        checkSprite(616, false); // Granite shadow
        if(enabled)
        {
            BOOST_REQUIRE(LOADER.loadFilesAtGame("<RTTR_GAME>/DATA/MAP_0_Z.LST", false, nations, {}));
            checkSprite(200, false);
            checkSprite(516, false);
            checkSprite(531, false);
            checkSprite(536, false);
            checkSprite(31, false, "wine_bobs");
            checkSprite(6, false, "mis2bobs");
            checkSprite(4, false, "mis5bobs");
            for(const bool winter : {false, true})
            {
                BOOST_REQUIRE(LOADER.loadFilesAtGame(winter ? "<RTTR_GAME>/DATA/MAP_2_Z.LST"
                                                           : "<RTTR_GAME>/DATA/MAP_1_Z.LST",
                                                     winter, nations, graphics));
                LOADER.fillCaches();
                BOOST_TEST(LOADER.usesBroodWasteland() == !winter);
                BOOST_TEST(LOADER.usesBroodWinter() == winter);
                BOOST_TEST(LOADER.usesTreeVariants());
                std::array<std::array<bool, Loader::treeVariants>, 9> seen{};
                std::array<unsigned, 5> counts{};
                for(unsigned species = 0; species < 9; ++species)
                {
                    for(unsigned x = 0; x < 512; ++x)
                    {
                        const unsigned family = winter && species != 5 ? Loader::winterTree(x, 34) : species;
                        if(winter && species != 5)
                        {
                            BOOST_REQUIRE_LT(family, counts.size());
                            ++counts[family];
                        }
                        const unsigned variant = Loader::treeVariant(x, 34, family);
                        BOOST_REQUIRE_LT(variant, Loader::treeVariants);
                        auto& poses = LOADER.treePoses(species, x, 34);
                        BOOST_REQUIRE(&poses == &LOADER.tree_cache[family + 9 * variant]);
                        if(!seen[family][variant])
                            for(auto& pose : poses)
                                BOOST_REQUIRE(!pose.empty());
                        seen[family][variant] = true;
                    }
                }
                for(unsigned i = 0; i < (winter ? 6u : 9u); ++i)
                    for(bool found : seen[i])
                        BOOST_TEST(found);
                if(winter)
                    for(unsigned i = 1; i < counts.size(); ++i)
                        BOOST_TEST(counts[0] > counts[i]);
                const ResourceId archive = winter ? ResourceId("map_2_z") : ResourceId("map_1_z");
                for(unsigned id : {200u, 214u, 334u, 350u, 516u, 531u, 536u, 631u})
                    BOOST_TEST(LOADER.getMapImage(id) != LOADER.getImageN(archive, id));
                checkWildlife(winter ? "bro_icefaun" : "bro_ashfaun");
                for(unsigned id = 200; id < 335; ++id)
                {
                    BOOST_REQUIRE(LOADER.getMapImage(id));
                    BOOST_TEST(LOADER.getMapImage(id)->getNx() == 30);
                    BOOST_TEST(LOADER.getMapImage(id)->getNy() == 68);
                }
                BOOST_REQUIRE(LOADER.loadFilesAtGame(winter ? "<RTTR_GAME>/DATA/MAP_2_Z.LST"
                                                           : "<RTTR_GAME>/DATA/MAP_1_Z.LST",
                                                     winter, nations, {}));
                BOOST_TEST(!LOADER.usesTreeVariants());
                LOADER.fillCaches();
                checkWildlife("");
                for(unsigned id : {200u, 214u, 334u, 350u, 516u, 531u, 536u, 631u})
                    BOOST_TEST(LOADER.getMapImage(id) == LOADER.getImageN(archive, id));
                for(unsigned species = 0; species < 9; ++species)
                    BOOST_TEST(&LOADER.treePoses(species, 32, 16) == &LOADER.tree_cache[species]);
            }
        }
    }
    // Compare the rendered player masks, not just the addresses of the two nation caches.
    const auto borderMask = [](Nation nation) {
        const auto& marker = LOADER.boundary_stone_cache[nation];
        BOOST_REQUIRE(!marker.empty());
        BOOST_REQUIRE(marker.isPlayer());
        const auto size = marker.getSize();
        libsiedler2::PixelBufferBGRA pixels(size.x * 2, size.y);
        marker.drawTo(pixels);
        std::string mask;
        unsigned tinted = 0, fixed = 0, shadow = 0;
        for(unsigned y = 0; y < size.y; ++y)
        {
            for(unsigned x = 0; x < size.x; ++x)
            {
                const auto alpha = pixels.get(x, y).getAlpha();
                const bool player = pixels.get(x + size.x, y).getAlpha() != 0;
                mask += player ? 'X' : '.';
                if(player)
                    ++tinted;
                else if(alpha == 255)
                    ++fixed;
                else if(alpha != 0)
                    ++shadow;
            }
            mask += '\n';
        }
        BOOST_TEST(tinted > 0u);
        if(nation == Nation::BroodSwarm)
        {
            // The colored spine must remain visible above the fixed collar and roots.
            BOOST_TEST(tinted >= 12u);
            BOOST_TEST(fixed >= 8u);
            BOOST_TEST(shadow > 0u);
        }
        return mask;
    };
    std::array<std::string, 2> broodBorderMasks;
    std::array<std::array<std::string, 6>, 2> catapultWithoutAddon;
    for(const bool addons : {false, true})
    for(const bool winter : {false, true})
    {
        BOOST_TEST_CONTEXT("winter=" << winter << " addons=" << addons)
        {
            std::cerr << "Brood resources: winter=" << winter << " addons=" << addons << '\n' << std::flush;
            BOOST_REQUIRE(LOADER.loadFilesAtGame(winter ? "<RTTR_GAME>/DATA/MAP_2_Z.LST" :
                                                         "<RTTR_GAME>/DATA/MAP_0_Z.LST",
                                                winter, nations,
                                                addons ? std::vector<AddonId>{AddonId::WINE, AddonId::LEATHER, AddonId::CHARBURNER, AddonId::CATAPULT_GRAPHICS} : std::vector<AddonId>{}));
            // The optional nation-specific catapult layer must not restore the inherited
            // Roman facade beneath the Brood mechanism. Check pixels AND registration.
            for(unsigned part = 0; part < 6; ++part)
            {
                auto* image = part == 5 ? LOADER.getNationIcon(Nation::BroodSwarm, BuildingType::Catapult)
                                       : LOADER.getNationImage(Nation::BroodSwarm, 330 + part);
                BOOST_REQUIRE(image);
                glSmartBitmap sprite;
                sprite.add(image);
                const auto size = sprite.getSize();
                libsiedler2::PixelBufferBGRA pixels(size.x * 2, size.y);
                sprite.drawTo(pixels);
                std::string fingerprint = std::to_string(image->getNx()) + "," + std::to_string(image->getNy())
                    + "," + std::to_string(size.x) + "," + std::to_string(size.y) + ":";
                for(unsigned y = 0; y < size.y; ++y)
                    for(unsigned x = 0; x < size.x * 2; ++x)
                    {
                        const auto pixel = pixels.get(x, y);
                        fingerprint += char(pixel.getRed());
                        fingerprint += char(pixel.getGreen());
                        fingerprint += char(pixel.getBlue());
                        fingerprint += char(pixel.getAlpha());
                    }
                if(addons)
                    BOOST_TEST(fingerprint == catapultWithoutAddon[winter][part]);
                else
                    catapultWithoutAddon[winter][part] = std::move(fingerprint);
            }
            for(unsigned frame = 0; frame < broodMill::frames; ++frame)
            {
                auto* rotor = LOADER.getNationImage(Nation::BroodSwarm, broodMill::firstImage + frame*2);
                BOOST_REQUIRE(rotor);
                BOOST_TEST(rotor->getWidth() == 56u);
                BOOST_TEST(rotor->getHeight() == 56u);
                BOOST_TEST(rotor->getNx() == 50);
                BOOST_TEST(rotor->getNy() == 60);
                BOOST_REQUIRE(LOADER.getNationImage(Nation::BroodSwarm, broodMill::firstImage + frame*2 + 1));
            }
            // Every path is loaded through the same private resource route as gameplay.
            // Optional output includes actual map projectile registration and addon facade.
            const char* motionDump = std::getenv("RTTR_BROOD_MOTION_DUMP");
            // The stock stone is a player/pseudo bitmap, not a normal map bitmap.
            auto* projectileImage = LOADER.getMapPlayerImage(3100);
            BOOST_REQUIRE(projectileImage);
            glSmartBitmap projectileCheck;
            projectileCheck.add(projectileImage);
            BOOST_REQUIRE(projectileCheck.getSize().x > 0u);
            BOOST_REQUIRE(projectileCheck.getSize().y > 0u);
            std::ofstream motionOrigins;
            std::string motionDir;
            if(motionDump && addons)
            {
                motionDir = std::string(motionDump) + (winter ? "/winter" : "/summer");
                boost::filesystem::create_directories(motionDir);
                motionOrigins.open(motionDir + "/origins.txt");
                const auto stoneSize = projectileCheck.getSize();
                const auto stoneOrigin = projectileCheck.getOrigin();
                std::ofstream(motionDir + "/projectile-origin.txt") << stoneOrigin.x << ' ' << stoneOrigin.y;
                libsiedler2::PixelBufferBGRA stonePixels(stoneSize.x * 2, stoneSize.y);
                projectileCheck.drawTo(stonePixels);
                std::ofstream stoneOut(motionDir + "/projectile.pam", std::ios::binary);
                stoneOut << "P7\nWIDTH " << stoneSize.x << "\nHEIGHT " << stoneSize.y << "\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n";
                for(unsigned y = 0; y < stoneSize.y; ++y) for(unsigned x = 0; x < stoneSize.x; ++x)
                {
                    auto c = stonePixels.get(x,y);
                    const auto playerColor = stonePixels.get(x + stoneSize.x,y);
                    if(playerColor.getAlpha()) c = playerColor;
                    const char rgba[] = {char(c.getRed()),char(c.getGreen()),char(c.getBlue()),char(c.getAlpha())};
                    stoneOut.write(rgba,4);
                }
            }
            for(int wheel = -3; wheel <= 2; ++wheel)
                for(unsigned phase = 0; phase < 2; ++phase)
                    for(unsigned sample = 0; sample < broodCatapult::samples; ++sample)
                    {
                        const unsigned id = broodCatapult::image(wheel, phase != 0, sample);
                        auto* mechanism = LOADER.GetWorkImage(Nation::BroodSwarm, "rom_bobs", id);
                        BOOST_REQUIRE(mechanism);
                        BOOST_TEST(mechanism->getWidth() == 64u);
                        BOOST_TEST(mechanism->getHeight() == 40u);
                        BOOST_TEST(mechanism->getNx() == 40);
                        BOOST_TEST(mechanism->getNy() == 35);
                        if(!motionOrigins.is_open())
                            continue;
                        glSmartBitmap sprite;
                        sprite.addShadow(LOADER.getNationImage(Nation::BroodSwarm, 331));
                        sprite.add(LOADER.getNationImage(Nation::BroodSwarm, 330));
                        mechanism->setNx(38); mechanism->setNy(56);
                        sprite.add(mechanism);
                        auto* stone = projectileImage;
                        const auto stoneX = stone->getNx(), stoneY = stone->getNy();
                        if(phase == 0)
                        {
                            const auto anchor = broodCatapult::cup[wheel + 3][sample];
                            stone->setNx(stoneX - anchor.x); stone->setNy(stoneY - anchor.y);
                            sprite.add(stone);
                        }
                        const auto size = sprite.getSize();
                        const auto origin = sprite.getOrigin();
                        libsiedler2::PixelBufferBGRA pixels(size.x * 2, size.y);
                        sprite.drawTo(pixels);
                        motionOrigins << id << ' ' << origin.x << ' ' << origin.y << '\n';
                        std::ofstream out(motionDir + "/" + std::to_string(id) + ".pam", std::ios::binary);
                        out << "P7\nWIDTH " << size.x << "\nHEIGHT " << size.y << "\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n";
                        for(unsigned y = 0; y < size.y; ++y) for(unsigned x = 0; x < size.x; ++x)
                        {
                            auto c = pixels.get(x,y);
                            const auto playerColor = pixels.get(x + size.x,y);
                            if(playerColor.getAlpha()) c = playerColor;
                            const char rgba[] = {char(c.getRed()),char(c.getGreen()),char(c.getBlue()),char(c.getAlpha())};
                            out.write(rgba,4);
                        }
                        mechanism->setNx(40); mechanism->setNy(35);
                        stone->setNx(stoneX); stone->setNy(stoneY);
                    }
            auto* romans = LOADER.getBob("jobs");
            if(const char* dump = std::getenv("RTTR_BROOD_DUMP"))
            if(!winter && !addons)
            {
                LOADER.fillCaches();
                boost::filesystem::create_directories(dump);
                std::ofstream meta(std::string(dump) + "/origins.txt");
                const auto dumpSprite = [&](const glSmartBitmap& sprite, const std::string& name) {
                    const auto size = sprite.getSize();
                    const auto origin = sprite.getOrigin();
                    meta << name << ' ' << origin.x << ' ' << origin.y << '\n';
                    libsiedler2::PixelBufferBGRA pixels(size.x * 2, size.y);
                    sprite.drawTo(pixels);
                    std::ofstream out(std::string(dump) + "/" + name + ".pam", std::ios::binary);
                    out << "P7\nWIDTH " << size.x << "\nHEIGHT " << size.y << "\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n";
                    for(unsigned y=0; y<size.y; ++y) for(unsigned x=0; x<size.x; ++x) {
                        auto clr=pixels.get(x,y);const auto player=pixels.get(x+size.x,y);
                        if(player.getAlpha()) clr=player;
                        const char rgba[]={char(clr.getRed()),char(clr.getGreen()),char(clr.getBlue()),char(clr.getAlpha())};out.write(rgba,4);
                    }
                };
                for(unsigned id=1775;id<=1847;++id) {
                    if(id == 1799) continue;
                    auto* image=LOADER.GetWorkImage(Nation::BroodSwarm,"rom_bobs",id);
                    BOOST_REQUIRE(image);
                    BOOST_TEST(image != LOADER.getPlayerImage("rom_bobs",id));
                    // The horizontal recoil frame is 17px tall; the raised arm is 32px.
                    BOOST_TEST(image->getHeight() >= 16u);
                    glSmartBitmap sprite;
                    sprite.add(LOADER.getNationImage(Nation::BroodSwarm,330));
                    const auto nx=image->getNx(), ny=image->getNy();
                    image->setNx(nx-2);image->setNy(ny+21);
                    sprite.add(image);
                    dumpSprite(sprite,"catapult-"+std::to_string(id));
                    image->setNx(nx);image->setNy(ny);
                }
                glSmartBitmap projectile;projectile.add(projectileImage);dumpSprite(projectile,"catapult-stone");
                for(unsigned fat = 0; fat < 2; ++fat)
                for(unsigned dir = 0; dir < 6; ++dir)
                for(unsigned frame = 0; frame < 8; ++frame)
                {
                    const auto direction = static_cast<Direction>(dir);
                    const auto& sprite = LOADER.getBobSprite(Nation::BroodSwarm, fat ? Job::Brewer : Job::Helper, direction, frame);
                    const auto size = sprite.getSize();
                    const auto org = sprite.getOrigin();
                    libsiedler2::PixelBufferBGRA pixels(size.x * 2, size.y);
                    sprite.drawTo(pixels);
                    const std::string name = std::to_string(fat) + "-" + std::to_string(dir) + "-" + std::to_string(frame);
                    meta << name << ' ' << org.x << ' ' << org.y << '\n';
                    std::ofstream out(std::string(dump) + "/" + name + ".pam", std::ios::binary);
                    out << "P7\nWIDTH " << size.x << "\nHEIGHT " << size.y << "\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n";
                    for(unsigned y = 0; y < size.y; ++y)
                    for(unsigned x = 0; x < size.x; ++x)
                    {
                        auto clr = pixels.get(pixels.calcIdx(x, y));
                        const auto player = pixels.get(pixels.calcIdx(x + size.x, y));
                        if(player.getAlpha()) clr = player;
                        const char rgba[] = {char(clr.getRed()), char(clr.getGreen()), char(clr.getBlue()), char(clr.getAlpha())};
                        out.write(rgba, 4);
                    }
                }
                for(unsigned dir = 0; dir < 6; ++dir)
                    for(unsigned frame = 0; frame < 8; ++frame)
                        dumpSprite(LOADER.getBobSprite(Nation::BroodSwarm, Job::Shipwright, static_cast<Direction>(dir), frame),
                                   "shipwright-"+std::to_string(dir)+"-"+std::to_string(frame));

                for(const auto job : {Job::PigBreeder, Job::DonkeyBreeder, Job::Private, Job::Helper})
                    for(unsigned dir = 0; dir < 6; ++dir)
                        for(unsigned frame = 0; frame < 8; ++frame)
                            dumpSprite(LOADER.getBobSprite(Nation::BroodSwarm, job, static_cast<Direction>(dir), frame),
                              "job-"+std::to_string(static_cast<unsigned>(job))+"-"+std::to_string(dir)+"-"+std::to_string(frame));
                for(const auto good : {GoodType::WaterEmpty, GoodType::Water})
                    for(unsigned dir = 0; dir < 6; ++dir)
                        for(unsigned frame = 0; frame < 8; ++frame)
                            dumpSprite(LOADER.getCarrierSprite(Nation::BroodSwarm, good, false, static_cast<Direction>(dir), frame),
                              "good-"+std::to_string(static_cast<unsigned>(good))+"-"+std::to_string(dir)+"-"+std::to_string(frame));
}
            auto* brood = LOADER.getBob("bro_jobs");
            BOOST_REQUIRE(romans);
            BOOST_REQUIRE(brood);
            BOOST_TEST(romans != brood);
            BOOST_TEST(romans->getBody(false, libsiedler2::ImgDir::SW, 0)
                       != brood->getBody(false, libsiedler2::ImgDir::SW, 0));
            BOOST_TEST(LOADER.getBob("carrier") != LOADER.getBob("bro_carrier"));
            // Read the reviewed key/index contract to detect lost packed mappings,
            // including a silent fallback to base JOBS mappings.
            if(const char* manifest = std::getenv("RTTR_BROOD_WORKER_MAPPING"))
            {
                std::ifstream expected(manifest);
                BOOST_REQUIRE(expected.good());
                unsigned key, index, count = 0;
                int dy;
                while(expected >> key >> index >> dy)
                {
                    const unsigned bobId = key / 96, phase = (key % 96) / 12;
                    const bool fat = (key % 12) / 6 != 0;
                    const auto direction = static_cast<libsiedler2::ImgDir>(key % 6);
                    const auto overlay = brood->getOverlay(bobId, fat, direction, phase);
                    BOOST_TEST_CONTEXT("worker mapping key=" << key)
                    {
                        BOOST_REQUIRE(overlay.first);
                        BOOST_TEST(static_cast<libsiedler2::ArchivItem*>(overlay.first) == brood->get(index));
                        BOOST_TEST(overlay.second == dy);
                    }
                    ++count;
                }
                BOOST_TEST(expected.eof());
                BOOST_TEST(count > 0u);
            }
            if(const char* manifest = std::getenv("RTTR_BROOD_WORKER_FRAMES"))
            {
                std::ifstream expected(manifest);
                BOOST_REQUIRE(expected.good());
                std::string archive;
                unsigned index, width, height, count = 0;
                int nx, ny;
                while(expected >> archive >> index >> width >> height >> nx >> ny)
                {
                    BOOST_TEST_CONTEXT("worker frame=" << archive << ':' << index)
                    {
                        auto* sprite = LOADER.getPlayerImage(ResourceId::make(archive), index);
                        BOOST_REQUIRE(sprite);
                        BOOST_TEST(sprite->getWidth() == width);
                        BOOST_TEST(sprite->getHeight() == height);
                        BOOST_TEST(sprite->getNx() == nx);
                        BOOST_TEST(sprite->getNy() == ny);
                        const ResourceId original = archive == "bro_work" ? ResourceId("rom_bobs")
                            : archive == "bro_wine" ? ResourceId("wine_bobs")
                            : archive == "bro_leather" ? ResourceId("leather_bobs") : ResourceId("charburner_bobs");
                        BOOST_TEST(LOADER.GetWorkImage(Nation::BroodSwarm, original, index) == sprite);
                    }
                    ++count;
                }
                BOOST_TEST(expected.eof());
                BOOST_TEST(count > 0u);
            }
            // Revision 14: packed sprite pixels are insufficient if their BOB mapping is lost.
            auto* broodCarrier = LOADER.getBob("bro_carrier");
            for(unsigned ware = 0; ware < 34; ++ware)
                for(unsigned fat = 0; fat < 2; ++fat)
                    for(unsigned dir = 0; dir < 6; ++dir)
                        for(unsigned phase = 0; phase < 8; ++phase)
                        {
                            const unsigned key = ware * 96 + phase * 12 + fat * 6 + dir;
                            const unsigned index = (ware == 23 ? 10000 : 14000) + key;
                            const auto overlay = broodCarrier->getOverlay(ware, fat != 0, static_cast<libsiedler2::ImgDir>(dir), phase);
                            BOOST_REQUIRE(overlay.first);
                            BOOST_TEST(static_cast<libsiedler2::ArchivItem*>(overlay.first) == broodCarrier->get(index));
                            if(ware != 23) BOOST_TEST(overlay.second == 0);
                        }

            for(unsigned id = 0; id < 36; ++id)
            {
                BOOST_REQUIRE(LOADER.getImageN("bro_boot", id));
                BOOST_TEST(LOADER.getImageN("bro_boot", id) != LOADER.getImageN("boot_z", id));
            }
            // Approved C registration must survive active nation/addon loading.
            if(!winter)
            {
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 365)->getNx() == 48);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 365)->getNy() == 41);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 366)->getNx() == 77);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 366)->getNy() == 11);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 367)->getNx() == 48);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 367)->getNy() == 27);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 368)->getNx() == 70);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 368)->getNy() == 6);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 369)->getNx() == 48);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 369)->getNy() == 41);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 430)->getNx() == 46);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 430)->getNy() == 34);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 431)->getNx() == 71);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 431)->getNy() == 8);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 432)->getNx() == 46);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 432)->getNy() == 19);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 433)->getNx() == 63);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 433)->getNy() == 3);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 434)->getNx() == 46);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 434)->getNy() == 34);
            }
            if(winter)
            {
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 365)->getNx() == 48);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 365)->getNy() == 41);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 366)->getNx() == 77);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 366)->getNy() == 11);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 367)->getNx() == 48);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 367)->getNy() == 27);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 368)->getNx() == 70);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 368)->getNy() == 6);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 369)->getNx() == 48);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 369)->getNy() == 41);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 430)->getNx() == 46);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 430)->getNy() == 35);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 431)->getNx() == 71);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 431)->getNy() == 9);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 432)->getNx() == 46);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 432)->getNy() == 19);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 433)->getNx() == 63);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 433)->getNy() == 3);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 434)->getNx() == 46);
                BOOST_TEST(LOADER.getNationImage(Nation::BroodSwarm, 434)->getNy() == 35);
            }
            // Naval revision 24: cargo slots must not contain construction hulls/shadows,
            // and the loader must preserve the narrow authored water-contact masks.
            for(unsigned dir = 0; dir < 6; ++dir)
            {
                auto* cargo = LOADER.getImageN("bro_boot", 30 + dir);
                BOOST_REQUIRE(cargo);
                BOOST_TEST(cargo->getWidth() <= 13u);
                BOOST_TEST(cargo->getHeight() <= 8u);
                BOOST_TEST(cargo->getWidth() >= 10u);
                for(unsigned start : {0u, 12u})
                {
                    auto* hull = LOADER.getImageN("bro_boot", start + 2 * dir);
                    auto* contact = LOADER.getImageN("bro_boot", start + 2 * dir + 1);
                    BOOST_REQUIRE(hull); BOOST_REQUIRE(contact);
                    BOOST_TEST(contact->getWidth() == hull->getWidth());
                    BOOST_TEST(contact->getHeight() == hull->getHeight() + 2u);
                    BOOST_TEST(contact->getNx() == hull->getNx());
                    BOOST_TEST(contact->getNy() == hull->getNy());
                }
            }
            for(unsigned phase = 0; phase < 8; ++phase)
            {
                auto* beacon = LOADER.getNationImage(Nation::BroodSwarm, 500 + 5 * phase);
                BOOST_REQUIRE(beacon);
                BOOST_TEST(beacon->getWidth() == 10u);
                BOOST_TEST(beacon->getHeight() == 16u);
                BOOST_TEST(beacon->getNx() == 15);
                BOOST_TEST(beacon->getNy() == 65);
            }
            for(unsigned id = 40; id < 46; ++id)
                BOOST_REQUIRE(LOADER.getPlayerImage("bro_boot", id));
            for(const auto& range : WORKER_WORK_RANGES)
                for(unsigned id = range.first; id <= range.last; ++id)
                {
                    BOOST_TEST_CONTEXT("work resource=" << range.resource << " frame=" << id)
                    {
                        const auto resource = ResourceId::make(std::string(range.resource));
                        auto* custom = LOADER.GetWorkImage(Nation::BroodSwarm, resource, id);
                        BOOST_REQUIRE(custom);
                        BOOST_TEST(custom->getWidth() > 0u);
                        BOOST_TEST(custom->getHeight() > 0u);
                        BOOST_TEST(custom->HasProjectedWorkShadow());
                        BOOST_TEST(custom != LOADER.GetWorkImage(Nation::Romans, resource, id));
                    }
                }
            for(unsigned frame = 0; frame < NUM_SOLDIER_RANKS * 48; ++frame)
            {
                auto* sprite = LOADER.getPlayerImage("bro_private", frame);
                BOOST_REQUIRE(sprite);
                BOOST_TEST(sprite->getWidth() > 0u);
                BOOST_TEST(sprite->getHeight() > 0u);
            }
            BOOST_REQUIRE(LOADER.getNationImage(Nation::BroodSwarm, 250));
            BOOST_TEST(LOADER.getNationImage(Nation::Romans, 250)
                       != LOADER.getNationImage(Nation::BroodSwarm, 250));
            // Brood recoil must use its own consecutive frames, never Roman fallback.
            for(unsigned id = 1806; id <= 1841; ++id)
            {
                auto* image = LOADER.GetWorkImage(Nation::BroodSwarm, "rom_bobs", id);
                BOOST_REQUIRE(image);
                BOOST_TEST(image != LOADER.getPlayerImage("rom_bobs", id));
                BOOST_TEST(image->getWidth() > 0u);
            }
            auto& combat = LOADER.getArchive("rom_bobs");
            // Every rank has its own hit pose in both orientations; no Roman fallback.
            for(unsigned rank = 0; rank < NUM_SOLDIER_RANKS; ++rank)
                for(unsigned side = 0; side < 2; ++side)
                    BOOST_REQUIRE(combat.get(HIT_SOLDIERS[Nation::BroodSwarm][rank] + side));
            for(unsigned rank = 0; rank < NUM_SOLDIER_RANKS; ++rank)
                for(unsigned side = 0; side < 2; ++side)
                    for(unsigned frame = 0; frame < 8; ++frame)
                    {
                        const auto romanId = FIGHT_ANIMATIONS[Nation::Romans][rank][side].attacking[frame];
                        const auto broodId = FIGHT_ANIMATIONS[Nation::BroodSwarm][rank][side].attacking[frame];
                        BOOST_REQUIRE(combat.get(romanId));
                        BOOST_REQUIRE(combat.get(broodId));
                        BOOST_TEST(combat.get(romanId) != combat.get(broodId));
                    }
            LOADER.fillCaches();
            // The Brood well reuses its door layer as the foreground rim.
            // It must survive loading/cache assembly or the lowered bucket is
            // drawn over the front wall instead of disappearing inside the well.
            const auto& wellRim = LOADER.building_cache[Nation::BroodSwarm][BuildingType::Well].door;
            BOOST_TEST(!wellRim.empty());
            BOOST_TEST(wellRim.getSize().x > 0u);
            BOOST_TEST(wellRim.getSize().y > 0u);
            for(const auto nation : nations)
            {
                for(const auto dir : helpers::enumRange<Direction>())
                    for(unsigned frame = 0; frame < 8; ++frame)
                    {
                        for(const auto soldier : SOLDIER_JOBS)
                            BOOST_TEST(!LOADER.getBobSprite(nation, soldier, dir, frame).empty());
                        BOOST_TEST(!LOADER.getBobSprite(nation, Job::Helper, dir, frame).empty());
                        for(const auto ware : helpers::enumRange<GoodType>())
                            for(const bool fat : {false, true})
                                BOOST_TEST(!LOADER.getCarrierSprite(nation, ware, fat, dir, frame).empty());
                        BOOST_TEST(!LOADER.getBoatCarrierSprite(nation, dir, frame).empty());
                    }
                for(const auto building : helpers::enumRange<BuildingType>())
                    if(BuildingProperties::isValid(building)
                       && (addons || (building != BuildingType::Skinner && building != BuildingType::Vineyard
                                     && building != BuildingType::Winery && building != BuildingType::Temple
                                     && building != BuildingType::Tannery && building != BuildingType::LeatherWorks)))
                        BOOST_TEST(!LOADER.building_cache[nation][building].building.empty());
                BOOST_TEST(!LOADER.fight_cache[nation][0][0].attacking[0].empty());
            }
            const auto mask = borderMask(Nation::BroodSwarm);
            BOOST_TEST(mask != borderMask(Nation::Romans));
            if(addons)
                BOOST_TEST(mask == broodBorderMasks[winter]);
            else
                broodBorderMasks[winter] = mask;
            BOOST_TEST(&LOADER.getCarrierSprite(Nation::Romans, GoodType::Boards, false, Direction::West, 0)
                       != &LOADER.getCarrierSprite(Nation::BroodSwarm, GoodType::Boards, false, Direction::West, 0));
        }
    }
}


BOOST_AUTO_TEST_CASE(BroodMillContinuousCycle)
{
    BOOST_TEST(broodMill::frame(0) == 0u);
    BOOST_TEST(broodMill::frame(4*256) == 0u);
    BOOST_TEST(broodMill::frame(116*256) == 0u);
    BOOST_TEST(broodMill::frame(120*256) == 0u);
    unsigned previous = 0, traveled = 0;
    for(unsigned time = 0; time <= 120*256; ++time)
    {
        const unsigned current = broodMill::frame(time);
        const unsigned delta = (current + broodMill::frames - previous) % broodMill::frames;
        BOOST_REQUIRE(delta <= 1u); // No reverse steps or jumps, including wrap and stopped boundaries.
        traveled += delta;
        previous = current;
    }
    BOOST_TEST(traveled == 4u * broodMill::frames);
}
