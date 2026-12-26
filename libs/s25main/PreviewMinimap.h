// Copyright (C) 2005 - 2021 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "BroodMinimap.h"
#include "Minimap.h"
#include <array>

namespace libsiedler2 {
class ArchivItem_Map;
}

class PreviewMinimap : public Minimap
{
    std::vector<unsigned char> objects, terrain1, terrain2, shadows;
    struct Colors
    {
        broodMinimap::Palette palette;
        std::array<unsigned, 64> terrain{}; // SWD terrain ID occupies the low six bits
    };
    std::array<Colors, environment::count> colors{};
    unsigned style = environment::classic;

public:
    explicit PreviewMinimap(const libsiedler2::ArchivItem_Map* s2map);

    void drawRegion(const Rect& destination, const Rect& source)
    {
        // The GL backend uses true for GL_NEAREST. Keep V2 node boundaries sharp.
        map.setInterpolateTexture(true);
        map.draw(destination, source);
    }
    void setBroodEnvironment(unsigned requestedStyle);
    void setMap(const libsiedler2::ArchivItem_Map& s2map);

protected:
    /// Berechnet die Farbe für einen bestimmten Pixel der Minimap (t = Terrain1 oder 2)
    unsigned calcPixelColor(MapPoint pt, unsigned t) override;

private:
    unsigned char calcShading(MapPoint pt, const std::vector<unsigned char>& altitudes) const;
    void calcShadows(const std::vector<unsigned char>& altitudes);
};
