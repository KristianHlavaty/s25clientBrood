// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "gameTypes/AnimalTypes.h"
#include <array>
#include <optional>

namespace wildlife {
constexpr unsigned bearInterval = 50;
constexpr unsigned startingBears(unsigned population)
{
    return population < bearInterval ? 1u : population / bearInterval;
}

constexpr uint32_t bit(Species species, unsigned set)
{
    return uint32_t{1} << (8 * set + static_cast<unsigned>(species));
}

constexpr bool enabled(uint32_t mask, Species species)
{
    return (mask & (0x01010101u * bit(species, 0))) != 0;
}

// Spread consecutive object IDs over the available appearances even when species repeat periodically.
constexpr unsigned chooseSet(uint32_t mask, Species species, uint32_t id)
{
    unsigned count = 0;
    unsigned choices[4] = {};
    for(unsigned set = 0; set < 4; ++set)
        if(mask & bit(species, set))
            choices[count++] = set;
    return count ? choices[((id * 2654435769u) >> 8) % count] : 0;
}

constexpr std::array land = {Species::RabbitWhite, Species::RabbitGrey, Species::Fox,
                             Species::Stag, Species::Deer, Species::Sheep};

constexpr std::optional<Species> chooseSpecies(uint32_t mask, Species requested, uint32_t id)
{
    if(enabled(mask, requested))
        return requested;
    if(requested == Species::Duck || requested == Species::PolarBear)
        return std::nullopt;
    Species choices[land.size()] = {};
    unsigned count = 0;
    for(const auto species : land)
        if(enabled(mask, species))
            choices[count++] = species;
    if(count == 0)
        return std::nullopt;
    return choices[((id * 2654435769u) >> 16) % count];
}
} // namespace wildlife
