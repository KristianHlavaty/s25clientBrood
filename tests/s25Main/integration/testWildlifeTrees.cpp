// Copyright (C) 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "RttrForeachPt.h"
#include "gameData/Wildlife.h"
#include "nodeObjs/noAnimal.h"
#include "nodeObjs/noTree.h"
#include "random/Random.h"
#include "worldFixtures/CreateEmptyWorld.h"
#include "worldFixtures/WorldFixture.h"
#include <boost/test/unit_test.hpp>
#include <optional>

namespace {
constexpr auto fox = wildlife::bit(Species::Fox, 1);
constexpr auto bear = wildlife::bit(Species::PolarBear, 3);

struct SpawnCounts
{
    unsigned producers = 0;
    unsigned alive = 0;
    unsigned bears = 0;
    unsigned unexpected = 0;
    unsigned seenExtras = 0;
};

SpawnCounts runForest(unsigned frequency, std::optional<uint64_t> selection, bool landBears, uint16_t extras = 0)
{
    WorldFixture<CreateEmptyWorld, 0, 80, 80> fixture;
    auto& world = fixture.world;
    fixture.ggs.setSelection(AddonId::MORE_ANIMALS, frequency);
    fixture.ggs.wildlifeMask = selection;
    fixture.ggs.rareLandBears = landBears;
    fixture.ggs.extraWildlifeMask = extras;

    // Use the same meadow, 3200 mature trees and seed for each configuration.
    RANDOM.init(12345);
    SpawnCounts result;
    const auto initialEvents = fixture.em.getNumActiveEvents();
    RTTR_FOREACH_PT(MapPoint, world.getSize())
    {
        if(pt.x % 2 == 0)
            world.setNO(pt, new noTree(pt, 0, 3));
    }
    result.producers = fixture.em.getNumActiveEvents() - initialEvents;
    // The first wave is due at 6000..7999. Let the animals walk before counting
    // so stranded bears that immediately die on meadow cannot pass this test.
    rttrSkipGfs(fixture.em, 8100);
    RTTR_FOREACH_PT(MapPoint, world.getSize())
    {
        for(const auto& figure : world.getFigures(pt))
        {
            if(figure.getType() != NodalObjectType::Animal)
                continue;
            const auto& animal = static_cast<const noAnimal&>(figure);
            if(const auto extra = animal.extraWildlife())
            {
                result.seenExtras |= 1u << *extra;
                if(!(extras & (1u << *extra)) || wildlife::extraSpecies[*extra] != animal.getSpecies())
                    ++result.unexpected;
            } else if(selection && !(*selection & wildlife::bit(animal.getSpecies(), animal.wildlifeSet())))
                ++result.unexpected;
            if(animal.canHunted())
            {
                ++result.alive;
                if(animal.getSpecies() == Species::PolarBear)
                    ++result.bears;
            }
        }
    }
    BOOST_TEST_MESSAGE("Frequency level " << frequency << ", producers " << result.producers << ", alive "
                                           << result.alive << ", bears " << result.bears);
    BOOST_TEST(result.unexpected == 0u);
    return result;
}
} // namespace

BOOST_AUTO_TEST_SUITE(WildlifeTrees)

BOOST_AUTO_TEST_CASE(SpawnFrequencyAppliesWithAndWithoutOverrides)
{
    const auto low = runForest(0, std::nullopt, false);
    const auto high = runForest(5, std::nullopt, false);
    BOOST_TEST(low.alive > 0u);
    BOOST_TEST(high.alive > low.alive * 5u);
    BOOST_TEST(high.bears == 0u);

    const auto defaultWithBears = runForest(5, std::nullopt, true);
    BOOST_TEST(defaultWithBears.producers == high.producers);
    BOOST_TEST(defaultWithBears.bears > 0u);
    BOOST_TEST(defaultWithBears.bears * 10u < defaultWithBears.alive);

    const auto customLow = runForest(0, fox | bear, true);
    auto previous = customLow.producers;
    for(unsigned level = 1; level < 5; ++level)
    {
        const auto middle = runForest(level, fox | bear, true);
        BOOST_TEST(middle.producers > previous);
        previous = middle.producers;
    }
    const auto customHigh = runForest(5, fox | bear, true);
    BOOST_TEST(customHigh.producers > previous);
    BOOST_TEST(customLow.producers == low.producers);
    BOOST_TEST(customHigh.producers == high.producers);
    BOOST_TEST(customLow.alive > 0u);
    BOOST_TEST(customHigh.alive > customLow.alive * 5u);
    BOOST_TEST(customHigh.bears > 0u);
    BOOST_TEST(customHigh.bears * 10u < customHigh.alive);
}

BOOST_AUTO_TEST_CASE(LandBearsRespectSelectionAndSwitch)
{
    const auto disabled = runForest(5, fox | bear, false);
    BOOST_TEST(disabled.bears == 0u);
    BOOST_TEST(disabled.alive > 0u);
    const auto excluded = runForest(5, fox, true);
    BOOST_TEST(excluded.bears == 0u);
    BOOST_TEST(excluded.alive > 0u);
    BOOST_TEST(runForest(5, 0u, true).alive == 0u);
}

BOOST_AUTO_TEST_CASE(JungleWildlifeSharesExistingSpawnEvents)
{
    constexpr auto jungle = wildlife::bit(Species::Fox, wildlife::jungleSet)
                            | wildlife::bit(Species::PolarBear, wildlife::jungleSet);
    const auto normal = runForest(5, fox | bear, true);
    const auto selected = runForest(5, jungle, true);
    BOOST_TEST(selected.producers == normal.producers);
    BOOST_TEST(selected.alive == normal.alive);
    BOOST_TEST(selected.bears == normal.bears);
}

BOOST_AUTO_TEST_CASE(ExtraWildlifeSharesExistingSpawnEvents)
{
    const auto normal = runForest(5, std::nullopt, false);
    const auto mixed = runForest(5, std::nullopt, false, GlobalGameSettings::allExtraWildlife);
    BOOST_TEST(normal.seenExtras == 0u);
    BOOST_TEST(mixed.producers == normal.producers);
    BOOST_TEST(mixed.alive == normal.alive);
    BOOST_TEST(mixed.seenExtras == (GlobalGameSettings::allExtraWildlife & ~1u));
    BOOST_TEST(runForest(5, 0u, false, 1u).alive == 0u);

    constexpr uint16_t catsAndWolves = (1u << 7) | (1u << 4);
    const auto low = runForest(0, 0u, false, catsAndWolves);
    const auto high = runForest(5, 0u, false, catsAndWolves);
    BOOST_TEST(high.seenExtras == catsAndWolves);
    BOOST_TEST(high.alive > low.alive * 5u);
}

BOOST_AUTO_TEST_SUITE_END()
