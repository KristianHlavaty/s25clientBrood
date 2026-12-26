// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "EnvironmentStyle.h"
#include "gameTypes/AnimalTypes.h"
#include <array>
#include <optional>

namespace wildlife {
constexpr unsigned bearInterval = 50;
constexpr unsigned startingBears(unsigned population)
{
    return population < bearInterval ? 1u : population / bearInterval;
}

// The low four bytes retain their original network/save layout. Jungle uses byte four.
constexpr unsigned jungleSet = 4;
constexpr unsigned setCount = jungleSet + 1;
constexpr uint64_t allSets = (uint64_t{1} << (8 * setCount)) - 1;

constexpr unsigned defaultSet(unsigned style, unsigned landscapeSet)
{
    if(style == environment::zerus && landscapeSet == 1)
        return jungleSet;
    return style == environment::brood && landscapeSet <= 3 ? landscapeSet : 0u;
}

constexpr uint64_t bit(Species species, unsigned set)
{
    return uint64_t{1} << (8 * set + static_cast<unsigned>(species));
}

// Index order matches the picker and its serialized mask. Each appearance inherits
// an existing habitat, movement speed and hunting lifecycle. No new animal save IDs.
constexpr std::array extraSpecies = {
  Species::Duck,       // Whooper swan
  Species::Stag,       // Bull moose
  Species::RabbitGrey, // Badger
  Species::RabbitWhite, // Red squirrel
  Species::Fox,        // Grey wolf
  Species::Deer,       // Pheasant
  Species::Sheep,      // European bison
  Species::Fox,        // Lynx
  Species::RabbitGrey, // Hedgehog
  Species::Deer        // Peacock
};
constexpr unsigned firstExtra = setCount;
constexpr unsigned appearanceCount = firstExtra + extraSpecies.size();

constexpr bool enabled(uint64_t mask, Species species, uint16_t extras = 0)
{
    if(extras)
        for(unsigned i = 0; i < extraSpecies.size(); ++i)
            if(extraSpecies[i] == species && (extras & (1u << i)))
                return true;
    return (mask & ((allSets / 255u) * bit(species, 0))) != 0;
}

// Spread consecutive object IDs over the available appearances even when species repeat periodically.
constexpr unsigned chooseSet(uint64_t mask, Species species, uint32_t id, uint16_t extras = 0)
{
    unsigned count = 0;
    unsigned choices[appearanceCount] = {};
    for(unsigned set = 0; set < setCount; ++set)
        if(mask & bit(species, set))
            choices[count++] = set;
    if(extras)
        for(unsigned i = 0; i < extraSpecies.size(); ++i)
            if(extraSpecies[i] == species && (extras & (1u << i)))
                choices[count++] = firstExtra + i;
    return count ? choices[((id * 2654435769u) >> 8) % count] : 0;
}

constexpr std::array land = {Species::RabbitWhite, Species::RabbitGrey, Species::Fox,
                             Species::Stag, Species::Deer, Species::Sheep};

constexpr std::optional<Species> chooseSpecies(uint64_t mask, Species requested, uint32_t id,
                                               uint16_t extras = 0)
{
    if(enabled(mask, requested, extras))
        return requested;
    if(requested == Species::Duck || requested == Species::PolarBear)
        return std::nullopt;
    Species choices[land.size()] = {};
    unsigned count = 0;
    for(const auto species : land)
        if(enabled(mask, species, extras))
            choices[count++] = species;
    if(count == 0)
        return std::nullopt;
    return choices[((id * 2654435769u) >> 16) % count];
}
} // namespace wildlife
