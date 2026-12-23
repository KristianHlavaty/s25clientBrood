// Copyright (C) 2005 - 2021 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "gameData/TerrainDesc.h"

// Use a higher contrast than the main view at minimap scale. Leave lava,
// unknown terrain and the shared landscape descriptors untouched.
namespace broodMinimap {
constexpr unsigned greenlandTree = 0xFF482344;
constexpr unsigned greenlandGranite = 0xFFBCAABC;
constexpr unsigned winterTree = 0xFF355260;
constexpr unsigned winterGranite = 0xFF51405F;
constexpr unsigned wastelandTree = 0xFF482E26;
constexpr unsigned wastelandGranite = 0xFFDC8353;

inline unsigned terrainColor(const TerrainDesc& terrain)
{
    const auto& name = terrain.name;
    if(name == "ww_water" || name == "ww_reefWater" || name == "ww_shallowWater")
        return 0xFF233F63;
    if(name == "ww_iceFloe" || name == "ww_iceFloes")
        return 0xFF597E98;
    if(name == "ww_ice1" || name == "ww_ice2")
        return 0xFF93BFD1;
    if(name == "ww_snow")
        return 0xFFDFE6EF;
    if(name == "ww_flatMountain")
        return 0xFF95859B;
    if(name.find("ww_mountain") == 0)
        return 0xFF645970;
    if(name == "ww_taiga")
        return 0xFF948597;
    if(name == "ww_tundraFlower")
        return 0xFFC795AA;
    if(name.find("ww_tundra") == 0)
        return 0xFFBDAEBF;
    if(name == "wl_moor" || name == "wl_shallowMoor" || name == "wl_reefMoor")
        return 0xFF355354;
    if(name.find("wl_lava") == 0)
        return terrain.minimapColor;
    if(name.find("wl_mountain") == 0)
        return 0xFF362A32;
    if(name == "wl_alpPasture" || name == "wl_flatMountain")
        return 0xFF764039;
    if(name == "wl_dSteppe")
        return 0xFF5B2725;
    if(name == "wl_lSteppe")
        return 0xFF9D422B;
    if(name == "wl_wasteland1" || name == "wl_wasteland2")
        return 0xFFB76237;
    if(name.find("wl_") == 0)
        return 0xFF862D23;
    if(name == "gl_water" || name == "gl_shallowWater" || name == "gl_reefWater")
        return 0xFF0D586F;
    if(name == "gl_meadow1" || name == "gl_meadow2" || name == "gl_meadow3")
        return 0xFF965F87;
    if(name == "gl_meadowFlowers")
        return 0xFFB67690;
    if(name == "gl_savannah")
        return 0xFFA96967;
    if(name == "gl_steppe")
        return 0xFFBB8259;
    if(name == "gl_desert1" || name == "gl_desert2")
        return 0xFFE0A275;
    if(name == "gl_swamp")
        return 0xFF576279;
    if(name == "gl_mountain1" || name == "gl_mountain2" || name == "gl_mountain3" || name == "gl_mountain4")
        return 0xFF747693;
    if(name == "gl_mountainMeadow" || name == "gl_flatMountain")
        return 0xFF867388;
    if(name == "gl_snow")
        return 0xFFE6DFEF;
    return terrain.minimapColor;
}
} // namespace broodMinimap
