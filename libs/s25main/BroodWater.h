// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "ogl/glArchivItem_Bitmap_Raw.h"
#include "libsiedler2/ArchivItem_Palette.h"
#include "libsiedler2/PixelBufferBGRA.h"
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace brood {
namespace water {
    enum class Type
    {
        Deep,
        Lagoon,
        LagoonFoam,
        Foam
    };

    // Greenland's wave cycle varies the green channel. Map brightness rather than the
    // palette slot so the loader's phase shifts, cycle length and timing survive.
    inline libsiedler2::ColorRGB tint(libsiedler2::ColorRGB original, Type type)
    {
        const int light = original.g;
        const int crest = light > 107 ? light - 107 : 0;
        const auto channel = [](int v) { return static_cast<uint8_t>(v > 255 ? 255 : (v < 0 ? 0 : v)); };
        switch(type)
        {
            case Type::Foam:
                return {channel(light - 61 + crest * 10), channel(light + 2 + crest * 7), channel(light + 29 + crest * 6)};
            case Type::LagoonFoam:
                return {channel(light - 42 + crest * 10), channel(light + 25 + crest * 6),
                        channel(light + 19 + crest * 5)};
            case Type::Lagoon:
                return {channel(11 + (light - 99) / 2 + crest), channel(99 + (light - 99) * 4 / 5 + crest),
                        channel(102 + (light - 99) * 2 / 3 + crest)};
            case Type::Deep:
                // Compress the wave contrast so the repeated wave tile stays unobtrusive.
                return {channel(13 + (light - 99) / 2 + crest), channel(84 + (light - 99) * 2 / 3),
                        channel(111 + (light - 99) * 2 / 3 + crest / 2)};
        }
        return original;
    }

    inline void apply(glArchivItem_Bitmap& frame, Type type)
    {
        auto palette = libsiedler2::clone(frame.getPalette());
        if(!palette)
            return;
        // Only extracted, private frame palettes are replaced. Never edit the shared
        // terrain atlas, its edge transparency, or any of the original game data.
        for(unsigned i = 0; i < 256; ++i)
        {
            const auto idx = static_cast<uint8_t>(i);
            if(!palette->isTransparent(idx))
                palette->set(idx, tint(palette->get(idx), type));
        }
        frame.setPalette(std::move(palette));
    }
} // namespace water

inline void tintWater(glArchivItem_Bitmap& frame, std::string_view terrain)
{
    // Maps use reef strips as invisible barriers and shallow triangles as fords.
    // Preserve the shared water surface without exposing their geometry.
    if(terrain == "gl_water" || terrain == "gl_reefWater" || terrain == "gl_shallowWater")
        water::apply(frame, water::Type::Deep);
}

inline void tintWaterEdge(glArchivItem_Bitmap& edge, bool lagoon)
{
    water::apply(edge, lagoon ? water::Type::LagoonFoam : water::Type::Foam);
}

// Water has lower edge priority than land. Add surf on a private copy of the
// winning land fringe, leaving that same material's inland borders untouched.
inline std::unique_ptr<glArchivItem_Bitmap> makeShoreEdge(const glArchivItem_Bitmap& land, bool lagoon)
{
    libsiedler2::PixelBufferBGRA pixels(land.getWidth(), land.getHeight());
    if(land.print(pixels))
        throw std::runtime_error("Cannot read Brood shoreline");

    const auto glint = lagoon ? libsiedler2::ColorRGB(185, 218, 183) : libsiedler2::ColorRGB(141, 202, 202);
    const auto wash = lagoon ? libsiedler2::ColorRGB(73, 158, 142) : libsiedler2::ColorRGB(82, 144, 170);
    // Follow the outermost opaque texel in each column. Leave holes in the
    // land mask open so the original moving water remains visible through it.
    for(uint16_t x = 0; x < land.getWidth(); ++x)
    {
        uint16_t y = land.getHeight();
        while(y && !pixels.get(x, static_cast<uint16_t>(y - 1)).getAlpha())
            --y;
        if(!y || y == land.getHeight())
            continue;

        // Broken groups of two to five glints, independent of simulation RNG.
        const unsigned wave = (x * 7u + (x / 9u) * 13u) % 37u;
        const unsigned fleck = (x * 17u + y * 11u) % 29u;
        if(wave > 28 || fleck < 4)
            continue;
        const auto opacity = static_cast<uint8_t>(80 + fleck * 4);
        pixels.set(x, y, libsiedler2::ColorBGRA(glint, opacity));
        if(y + 1 < land.getHeight() && wave < 17)
            pixels.set(x, static_cast<uint16_t>(y + 1), libsiedler2::ColorBGRA(wash, 95));
    }

    auto shore = std::make_unique<glArchivItem_Bitmap_Raw>();
    if(shore->create(pixels))
        throw std::runtime_error("Cannot create Brood shoreline");
    shore->getTexture();
    return shore;
}
} // namespace brood
