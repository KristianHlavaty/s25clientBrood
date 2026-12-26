// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// Stored addon indices. Keep the original checkbox values for old games and presets.
namespace environment {
constexpr unsigned classic = 0, brood = 1, zerus = 2, count = 3;

// Like iwWildlife, landscape sets are one-based. Zero is the global settings sample.
constexpr unsigned resolve(unsigned style, unsigned landscapeSet)
{
    if(style >= count || (style == zerus && landscapeSet > 1))
        return classic;
    return style;
}
} // namespace environment
