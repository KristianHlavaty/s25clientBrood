// Copyright (C) 2005 - 2021 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "TerrainRenderer.h"
#include "BroodWater.h"
#include "gameData/EnvironmentStyle.h"
#include "GlobalGameSettings.h"
#include "Loader.h"
#include "addons/const_addons.h"
#include "RttrForeachPt.h"
#include "Settings.h"
#include "drivers/VideoDriverWrapper.h"
#include "helpers/EnumArray.h"
#include "helpers/Range.h"
#include "helpers/containerUtils.h"
#include "network/GameClient.h"
#include "ogl/glArchivItem_Bitmap.h"
#include "ogl/glArchivItem_Bitmap_Raw.h"
#include "world/GameWorldBase.h"
#include "world/GameWorldViewer.h"
#include "world/MapGeometry.h"
#include "gameData/MapConsts.h"
#include "gameData/TerrainDesc.h"
#include "libsiedler2/Archiv.h"
#include "libsiedler2/ArchivItem_PaletteAnimation.h"
#include "libsiedler2/PixelBufferBGRA.h"
#include "s25util/Log.h"
#include <glad/glad.h>
#include <boost/pointer_cast.hpp>
#include <boost/range/adaptor/indexed.hpp>
#include <algorithm>
#include <cstdlib>
#include <openglCfg.hpp>
#include <set>

/* Terrain rendering works like that:
 * Every point is associated with 2 triangles:
 *    x____
 *   /0\ 1/
 *  /___\/
 *
 * So each point in Vertex-Array stores:
 *      its coordinates, the 2 textures, the color (shade) and border information (TODO: What are they?)
 *
 * For OGL we have one entry per triangle in:
 *  - gl_vertices: Vertex (position) (All 3 coordinates of a triangle)
 *  - gl_texCoords: Texture coordinates for the triangle
 *  - gl_colors: Color (shade) at each point of the triangle
 *
 * Drawing then binds a texture and draws all adjacent vertices with the same texture in one call by
 * providing an index and a count into the above arrays.
 */

namespace {
// gl4es has some problems with GL_MODULATE so we need to change the colors without using a gl function
#if RTTR_OGL_GL4ES
constexpr float TEXTURE_COLOR_DIVISOR = 1;
#else
constexpr float TEXTURE_COLOR_DIVISOR = 2;
#endif
} // namespace

glArchivItem_Bitmap* new_clone(const glArchivItem_Bitmap& bmp)
{
    return dynamic_cast<glArchivItem_Bitmap*>(bmp.clone());
}

TerrainRenderer::TerrainRenderer() : size_(0, 0) {}
TerrainRenderer::~TerrainRenderer() = default;

static constexpr unsigned getFlatIndex(DescIdx<LandscapeDesc> ls, LandRoadType road)
{
    return ls.value * helpers::NumEnumValues_v<LandRoadType> + rttr::enumCast(road);
}

PointF TerrainRenderer::getNeighbourVertexPos(MapPoint pt, const Direction dir) const
{
    // Note: We want the real neighbour point which might be outside of the map to get the offset right
    Position ptNb = ::getNeighbour(Position(pt), dir);

    Position offset;
    MapPoint t = convertCoords(ptNb, &offset);

    return getVertexPos(t) + PointF(offset);
}

PointF TerrainRenderer::getNeighbourBorderPos(const MapPoint pt, const unsigned char triangle,
                                              const Direction dir) const
{
    // Note: We want the real neighbour point which might be outside of the map to get the offset right
    Position ptNb = ::getNeighbour(Position(pt), dir);

    Position offset;
    MapPoint t = convertCoords(ptNb, &offset);

    return getBorderPos(t, triangle) + PointF(offset);
}

// Preserve the original fringe silhouette but sample its color from the new ground.
static std::unique_ptr<glArchivItem_Bitmap> makeTerrainEdge(const glArchivItem_Bitmap& edge,
                                                         const glArchivItem_Bitmap& ground, bool sand)
{
    libsiedler2::PixelBufferBGRA mask(edge.getWidth(), edge.getHeight());
    libsiedler2::PixelBufferBGRA pixels(edge.getWidth(), edge.getHeight());
    if(edge.print(mask) || ground.print(pixels))
        throw std::runtime_error("Cannot read Brood terrain fringe");
    for(uint16_t y = 0; y < pixels.getHeight(); ++y)
    {
        for(uint16_t x = 0; x < pixels.getWidth(); ++x)
        {
            // Shorten the long, near-solid points of the desert mask. Dither the last
            // few rows so grains of sand meet both the adjoining soil and the surf.
            auto alpha = mask.get(x, y).getAlpha();
            if(sand && y > 2)
            {
                const unsigned grain = (x * 37u + y * 61u + x * y * 11u) % 97u;
                const unsigned depth = 4u + (x * 7u / 11u) % 3u;
                if(y > depth + grain % 4u)
                    alpha = 0;
                else if(y >= depth)
                    alpha = static_cast<uint8_t>(alpha * (60 + grain) / 160);
            }
            pixels.getPixels()[pixels.calcIdx(x, y)].setAlpha(alpha);
        }
    }
    auto result = std::make_unique<glArchivItem_Bitmap_Raw>();
    if(result->create(pixels))
        throw std::runtime_error("Cannot create Brood terrain fringe");
    result->getTexture();
    return result;
}

// Use the original texture masks, including junctions, road wear and the gaps
// between stones. Only the private extracted bitmaps receive the new palette.
template<class ColorFn>
static void shadeTexture(glArchivItem_Bitmap& texture, ColorFn shade)
{
    libsiedler2::PixelBufferBGRA pixels(texture.getWidth(), texture.getHeight());
    if(texture.print(pixels))
        throw std::runtime_error("Cannot read Brood terrain texture");
    for(auto& pixel : pixels.getPixels())
    {
        if(!pixel.getAlpha())
            continue;
        const int light = (pixel.getRed() * 3 + pixel.getGreen() * 6 + pixel.getBlue()) / 10;
        pixel = libsiedler2::ColorBGRA(shade(light), pixel.getAlpha());
    }
    if(texture.create(pixels))
        throw std::runtime_error("Cannot shade Brood terrain texture");
}

static uint8_t channel(int value)
{
    return static_cast<uint8_t>(std::clamp(value, 0, 255));
}

// Scatter small flowering clusters on the private meadow copy. The common
// ground texture and fringe stay identical across meadow boundaries.
static void addMeadowFlowers(glArchivItem_Bitmap& texture, bool jungle)
{
    using libsiedler2::ColorRGB;
    const int width = texture.getWidth(), height = texture.getHeight();
    if(width == 0 || height == 0)
        return;
    libsiedler2::PixelBufferBGRA pixels(texture.getWidth(), texture.getHeight());
    if(texture.print(pixels))
        throw std::runtime_error("Cannot read Brood flower meadow");

    // Local sequence only. Never advance the simulation RNG while loading art.
    uint32_t seed = 0x4D454144u;
    const auto sample = [&seed](int limit) {
        seed = 1664525u * seed + 1013904223u;
        return static_cast<int>((uint64_t(seed) * limit) >> 32);
    };
    const auto dot = [&](int x, int y, ColorRGB color) {
        // Wrap petals across texture seams, including maps with custom tiles.
        auto& pixel = pixels.getPixels()[pixels.calcIdx((x % width + width) % width, (y % height + height) % height)];
        pixel = libsiedler2::ColorBGRA(color, pixel.getAlpha());
    };
    const unsigned clusters = pixels.getNumPixels() / (jungle ? 1080u : 760u);
    for(unsigned i = 0; i < clusters; ++i)
    {
        const int x = sample(width);
        const int y = sample(height);
        const bool amber = sample(3) == 0;
        const ColorRGB petal = jungle ? (amber ? ColorRGB{236, 159, 53} : ColorRGB{208, 68, 28}) :
                                       amber ? ColorRGB{219, 136, 68} : ColorRGB{190, 133, 186};
        const ColorRGB tip = jungle ? ColorRGB{252, 226, 146} :
                                     amber ? ColorRGB{255, 213, 132} : ColorRGB{247, 204, 242};
        const int count = 1 + sample(3);
        for(int bud = 0; bud < count; ++bud)
        {
            const int px = x + (bud == 0 ? 0 : (bud == 1 ? -1 : 1) * (4 + sample(6)));
            const int py = y + sample(9) - 4;
            dot(px, py + 1, jungle ? ColorRGB{32, 54, 15} : ColorRGB{62, 33, 58});
            dot(px + 1, py + 1, jungle ? ColorRGB{63, 81, 19} : ColorRGB{81, 50, 78});
            dot(px - 1, py, petal);
            dot(px + 1, py, petal);
            if(bud == 0)
                dot(px, py - 1, petal);
            dot(px, py, tip);
        }
    }
    if(texture.create(pixels))
        throw std::runtime_error("Cannot create Brood flower meadow");
}

// The original gl_meadow mask also serves marsh. Custom meadows use its alpha only.
static void tintMarsh(glArchivItem_Bitmap& texture)
{
    shadeTexture(texture, [](int v) -> libsiedler2::ColorRGB {
        return {channel(v * 3 / 4 - 15), channel(v * 3 / 4 + 8), channel(v * 2 / 3 + 31)};
    });
}

static void tintHighlands(glArchivItem_Bitmap& texture, bool snow)
{
    shadeTexture(texture, [snow](int v) -> libsiedler2::ColorRGB {
        if(snow)
            return {channel(v - 4), channel(v - 12), channel(v + 9)};
        return {channel(v - 9), channel(v * 4 / 5 - 4), channel(v * 3 / 4 + 30)};
    });
}

static void tintRoad(glArchivItem_Bitmap& texture, LandRoadType type)
{
    shadeTexture(texture, [type](int v) -> libsiedler2::ColorRGB {
        switch(type)
        {
            case LandRoadType::Normal: return {channel(v * 4 / 5 + 77), channel(v * 4 / 5 + 51), channel(v * 4 / 5 + 37)};
            case LandRoadType::Upgraded: return {channel(v + 54), channel(v + 28), channel(v + 24)};
            case LandRoadType::Mountain: return {channel(v * 4 / 5 + 57), channel(v * 4 / 5 + 21), channel(v * 4 / 5 - 8)};
            case LandRoadType::Boat: return {channel(v - 28), channel(v + 27), channel(v + 26)};
        }
        return {};
    });
}

// Keep palette animation and the original water and lava boundaries.
static void tintBroodWater(glArchivItem_Bitmap& texture, const std::string& name)
{
    if(name == "ww_water" || name == "ww_reefWater" || name == "ww_shallowWater" || name == "ww_iceFloe"
       || name == "ww_iceFloes")
        shadeTexture(texture, [](int v) -> libsiedler2::ColorRGB {
            return {channel(v - 11), channel(v * 11 / 10 + 9), channel(v * 11 / 10 + 43)};
        });
    if(name == "wl_moor" || name == "wl_shallowMoor" || name == "wl_reefMoor")
        shadeTexture(texture, [](int v) -> libsiedler2::ColorRGB {
            return {channel(v * 4 / 5 - 8), channel(v + 8), channel(v * 4 / 5 + 12)};
        });
}

static void tintCinderRoad(glArchivItem_Bitmap& texture, LandRoadType type)
{
    shadeTexture(texture, [type](int v) -> libsiedler2::ColorRGB {
        switch(type)
        {
            case LandRoadType::Normal: return {channel(v + 48), channel(v + 25), channel(v * 4 / 5 + 17)};
            case LandRoadType::Upgraded: return {channel(v + 66), channel(v + 44), channel(v + 24)};
            case LandRoadType::Mountain: return {channel(v + 66), channel(v + 21), channel(v + 5)};
            case LandRoadType::Boat: return {channel(v - 14), channel(v + 37), channel(v + 42)};
        }
        return {};
    });
}

void TerrainRenderer::loadTextures(const WorldDescription& desc, bool broodGraphics)
{
    const bool zerus = LOADER.usesZerus();
    terrainTextures.clear();
    edgeTextures.clear();
    roadTextures.clear();

    std::set<DescIdx<LandscapeDesc>> usedLandscapes;
    std::set<DescIdx<TerrainDesc>> usedTerrains;
    std::set<DescIdx<EdgeDesc>> usedEdges;
    using TerrainPair = std::array<DescIdx<TerrainDesc>, 2>;
    for(const TerrainPair& ts : terrain)
    {
        for(const DescIdx<TerrainDesc>& tIdx : ts)
        {
            if(!helpers::contains(usedTerrains, tIdx))
            {
                usedTerrains.insert(tIdx);
                DescIdx<EdgeDesc> edge = desc.get(tIdx).edgeType;
                if(!!edge)
                    usedEdges.insert(edge);
                DescIdx<LandscapeDesc> lt = desc.get(tIdx).landscape;
                if(!!lt)
                    usedLandscapes.insert(lt);
            }
        }
    }
    terrainTextures.resize(usedTerrains.rbegin()->value + 1);
    edgeTextures.resize(usedEdges.empty() ? 0 : usedEdges.rbegin()->value + 1);
    roadTextures.resize((usedLandscapes.rbegin()->value + 1) * helpers::NumEnumValues_v<LandRoadType>);

    for(DescIdx<EdgeDesc> curIdx : usedEdges)
    {
        const EdgeDesc& cur = desc.get(curIdx);
        const auto textureName = ResourceId::make(bfs::path(cur.texturePath));
        glArchivItem_Bitmap* texBmp = LOADER.getImageN(textureName, 0);
        if(!texBmp)
            throw std::runtime_error("Invalid texture '" + cur.texturePath + "' for edge '" + cur.name + "'");
        edgeTextures[curIdx] = LOADER.extractTexture(*texBmp, cur.posInTexture);
        if(broodGraphics && cur.name == "gl_meadow")
            tintMarsh(*edgeTextures[curIdx]);
        if(broodGraphics && cur.name == "gl_water")
            brood::tintWaterEdge(*edgeTextures[curIdx], zerus);
        if(broodGraphics && (cur.name == "gl_mountain" || cur.name == "gl_snow"))
            tintHighlands(*edgeTextures[curIdx], cur.name == "gl_snow");
        if(broodGraphics)
            tintBroodWater(*edgeTextures[curIdx], cur.name);
        edgeTextures[curIdx]->getTexture(); // Init texture
    }

    // These terrains share their original fringe masks with other terrain types.
    // Allocate a separate colored fringe for each material, leaving the shared masks intact.
    struct Material
    {
        ResourceId resource;
        bool attempted = false;
        glArchivItem_Bitmap* image = nullptr;
        DescIdx<EdgeDesc> edge;
    };
    // The jungle materials share a periodic relief map and meet at the same UVs.
    Material jungle{ResourceId("ze_moss")}, fern{ResourceId("ze_fern")}, prairie{ResourceId("ze_steppe")};
    Material sunlit{ResourceId("ze_sunlit")}, shade{ResourceId("ze_shade")};
    Material beach{ResourceId("ze_sand")}, peat{ResourceId("ze_peat")}, plateau{ResourceId("ze_plateau")};
    Material crag{ResourceId("ze_crag")}, highland{ResourceId("ze_high")}, summit{ResourceId("ze_peak")};
    Material crag2{ResourceId("ze_crag2")}, crag3{ResourceId("ze_crag3")}, crag4{ResourceId("ze_crag4")};
    Material meadow{ResourceId("bro_grass")};
    Material savannah{ResourceId("bro_sav")};
    Material steppe{ResourceId("bro_step")};
    Material sand{ResourceId("bro_sand")};
    Material rock{ResourceId("bro_rock")};
    Material winterMaterial0{ResourceId("frost0")};
    Material winterMaterial1{ResourceId("frost1")};
    Material winterMaterial2{ResourceId("frost2")};
    Material winterMaterial3{ResourceId("frost3")};
    Material winterMaterial4{ResourceId("frost4")};
    Material winterMaterial5{ResourceId("frost5")};
    Material winterMaterial6{ResourceId("frost6")};
    Material winterMaterial7{ResourceId("frost7")};
    Material winterMaterial8{ResourceId("frost8")};
    Material winterMaterial9{ResourceId("frost9")};
    Material winterMaterial10{ResourceId("frost10")};
    Material winterMaterial11{ResourceId("frost11")};
    Material winterMaterial12{ResourceId("frost12")};
    Material winterMaterial13{ResourceId("frost13")};
    Material coil{ResourceId("ch_coil")};
    Material coil2{ResourceId("ch_coil2")};
    Material coil3{ResourceId("ch_coil3")};
    Material bloom{ResourceId("ch_bloom")};
    Material crust{ResourceId("ch_crust")};
    Material ash{ResourceId("ch_ash")};
    Material dune{ResourceId("ch_dune")};
    Material dune2{ResourceId("ch_dune2")};
    Material ridge{ResourceId("ch_ridge")};
    Material ridge2{ResourceId("ch_ridge2")};
    Material ridge3{ResourceId("ch_ridge3")};
    Material ridge4{ResourceId("ch_ridge4")};
    Material plate{ResourceId("ch_plate")};
    Material alp{ResourceId("ch_alp")};
    for(DescIdx<TerrainDesc> curIdx : usedTerrains)
    {
        const TerrainDesc& cur = desc.get(curIdx);
        Material* material = nullptr;
        if(zerus && cur.edgeType)
        {
            if(cur.name == "gl_meadow2")
                material = &sunlit;
            else if(cur.name == "gl_meadow3")
                material = &shade;
            else if(cur.name == "gl_meadow1" || cur.name == "gl_meadowFlowers")
                material = &jungle;
            else if(cur.name == "gl_savannah")
                material = &fern;
            else if(cur.name == "gl_steppe")
                material = &prairie;
            else if(cur.name == "gl_desert1" || cur.name == "gl_desert2")
                material = &beach;
            else if(cur.name == "gl_swamp")
                material = &peat;
            else if(cur.name == "gl_mountainMeadow")
                material = &highland;
            else if(cur.name == "gl_flatMountain")
                material = &plateau;
            else if(cur.name == "gl_mountain1")
                material = &crag;
            else if(cur.name == "gl_mountain2")
                material = &crag2;
            else if(cur.name == "gl_mountain3")
                material = &crag3;
            else if(cur.name == "gl_mountain4")
                material = &crag4;
            else if(cur.name == "gl_snow")
                material = &summit;
        } else if(broodGraphics && cur.edgeType)
        {
            if(cur.name == "ww_taiga")
                material = &winterMaterial0;
            else if(cur.name == "ww_tundra1")
                material = &winterMaterial1;
            else if(cur.name == "ww_tundra2")
                material = &winterMaterial2;
            else if(cur.name == "ww_tundra3")
                material = &winterMaterial3;
            else if(cur.name == "ww_tundra4")
                material = &winterMaterial4;
            else if(cur.name == "ww_tundraFlower")
                material = &winterMaterial5;
            else if(cur.name == "ww_snow")
                material = &winterMaterial6;
            else if(cur.name == "ww_mountain1")
                material = &winterMaterial7;
            else if(cur.name == "ww_mountain2")
                material = &winterMaterial8;
            else if(cur.name == "ww_mountain3")
                material = &winterMaterial9;
            else if(cur.name == "ww_mountain4")
                material = &winterMaterial10;
            else if(cur.name == "ww_flatMountain")
                material = &winterMaterial11;
            else if(cur.name == "ww_ice1")
                material = &winterMaterial12;
            else if(cur.name == "ww_ice2")
                material = &winterMaterial13;
            else if(cur.name == "gl_savannah")
                material = &savannah;
            else if(cur.name == "gl_steppe")
                material = &steppe;
            else if(cur.name == "gl_desert1" || cur.name == "gl_desert2")
                material = &sand;
            else if(cur.name == "gl_mountain1" || cur.name == "gl_mountain2" || cur.name == "gl_mountain3"
                    || cur.name == "gl_mountain4")
                material = &rock;
            else if(cur.name == "gl_meadow1" || cur.name == "gl_meadow2" || cur.name == "gl_meadow3"
                    || cur.name == "gl_meadowFlowers")
                material = &meadow;
            else if(cur.name == "wl_pasture1")
                material = &coil;
            else if(cur.name == "wl_pasture2")
                material = &coil2;
            else if(cur.name == "wl_pasture3")
                material = &coil3;
            else if(cur.name == "wl_flowerPasture")
                material = &bloom;
            else if(cur.name == "wl_dSteppe")
                material = &crust;
            else if(cur.name == "wl_lSteppe")
                material = &ash;
            else if(cur.name == "wl_wasteland1")
                material = &dune;
            else if(cur.name == "wl_wasteland2")
                material = &dune2;
            else if(cur.name == "wl_mountain1")
                material = &ridge;
            else if(cur.name == "wl_mountain2")
                material = &ridge2;
            else if(cur.name == "wl_mountain3")
                material = &ridge3;
            else if(cur.name == "wl_mountain4")
                material = &ridge4;
            else if(cur.name == "wl_flatMountain")
                material = &plate;
            else if(cur.name == "wl_alpPasture")
                material = &alp;
        }
        if(material && !material->attempted)
        {
            material->attempted = true;
            if(edgeTextures.size() + 1 < DescIdx<EdgeDesc>::INVALID && LOADER.load(material->resource))
            {
                material->image = LOADER.getImageN(material->resource, 0);
                if(material->image)
                {
                    material->edge = DescIdx<EdgeDesc>(static_cast<uint8_t>(edgeTextures.size()));
                    const bool sandy = material == &beach || material == &sand || material == &dune || material == &dune2;
                    edgeTextures.pushBack(makeTerrainEdge(*edgeTextures[cur.edgeType], *material->image, sandy));
                }
            }
        }
        if(material && material->image)
        {
            auto& tile = terrainTextures[curIdx];
            tile.worldMappedEdge = material->edge;
            tile.textures.push_back(new_clone(*material->image));
            if(cur.name == "gl_meadowFlowers")
                addMeadowFlowers(tile.textures.front(), zerus);
            tile.textures.front().getTexture();
            continue;
        }
        const auto textureName = ResourceId::make(bfs::path(cur.texturePath));
        glArchivItem_Bitmap* texBmp = LOADER.getImageN(textureName, 0);
        if(!texBmp)
            throw std::runtime_error("Invalid texture '" + cur.texturePath + "' for terrain '" + cur.name + "'");
        if(cur.palAnimIdx >= 0)
        {
            libsiedler2::ArchivItem* animItem = LOADER.getArchive(textureName)[cur.palAnimIdx];
            if(!texBmp->getPalette() || !animItem || animItem->getBobType() != libsiedler2::BobType::PaletteAnim)
            {
                LOG.write("Invalid palette animation '%1%' for '%2%'") % unsigned(cur.palAnimIdx) % cur.name;
                terrainTextures[curIdx].textures.push_back(LOADER.extractTexture(*texBmp, cur.posInTexture));
            } else
            {
                auto& anim = static_cast<libsiedler2::ArchivItem_PaletteAnimation&>(*animItem);
                std::unique_ptr<libsiedler2::Archiv> textures = LOADER.extractAnimatedTexture(
                  *texBmp, cur.posInTexture, anim.firstClr, anim.lastClr - anim.firstClr + 1);
                for(unsigned i = 0; i < textures->size(); i++)
                {
                    terrainTextures[curIdx].textures.push_back(
                      boost::dynamic_pointer_cast<glArchivItem_Bitmap>(textures->release(i)));
                }
            }
        } else
        {
            terrainTextures[curIdx].textures.push_back(LOADER.extractTexture(*texBmp, cur.posInTexture));
        }
        // Initialize OpenGL textures
        for(glArchivItem_Bitmap& bmp : terrainTextures[curIdx].textures)
        {
            if(broodGraphics)
            {
                if(zerus && cur.kind == TerrainKind::Water)
                    brood::water::apply(bmp, brood::water::Type::Lagoon);
                else
                    brood::tintWater(bmp, cur.name);
                tintBroodWater(bmp, cur.name);
                if(cur.name == "gl_swamp")
                    tintMarsh(bmp);
                if(cur.name == "gl_mountainMeadow" || cur.name == "gl_flatMountain" || cur.name == "gl_snow")
                    tintHighlands(bmp, cur.name == "gl_snow");
            }
            bmp.getTexture();
        }
        TerrainDesc::Triangle trianglePos = cur.getRSUTriangle();
        Position texOrigin = cur.posInTexture.getOrigin();
        const glArchivItem_Bitmap& texture = terrainTextures[curIdx].textures[0];
        Triangle& rsuCoord = terrainTextures[curIdx].rsuCoords;
        PointF texSize(texture.getTexSize());
        rsuCoord[0] = PointF(trianglePos.tip - texOrigin);
        rsuCoord[1] = PointF(trianglePos.left - texOrigin);
        rsuCoord[2] = PointF(trianglePos.right - texOrigin);
        // Normalize to texture size
        for(unsigned i = 0; i < 3; i++)
            rsuCoord[i] /= texSize;

        Triangle& usdCoord = terrainTextures[curIdx].usdCoords;
        trianglePos = cur.getUSDTriangle();
        usdCoord[0] = PointF(trianglePos.left - texOrigin);
        usdCoord[1] = PointF(trianglePos.tip - texOrigin);
        usdCoord[2] = PointF(trianglePos.right - texOrigin);
        // Normalize to texture size
        for(unsigned i = 0; i < 3; i++)
            usdCoord[i] /= texSize;
    }
    for(DescIdx<LandscapeDesc> curIdx : usedLandscapes)
    {
        const LandscapeDesc& cur = desc.get(curIdx);
        for(const auto i : helpers::enumRange<LandRoadType>())
        {
            const auto textureName = ResourceId::make(bfs::path(cur.roadTexDesc[i].texturePath));
            glArchivItem_Bitmap* texBmp = LOADER.getImageN(textureName, 0);
            if(!texBmp)
                throw std::runtime_error("Invalid texture '" + cur.roadTexDesc[i].texturePath
                                         + "' for road in landscape '" + cur.name + "'");
            roadTextures[getFlatIndex(curIdx, i)] = LOADER.extractTexture(*texBmp, cur.roadTexDesc[i].posInTexture);
            auto& road = roadTextures[getFlatIndex(curIdx, i)];
            if(zerus && cur.name == "greenland")
                shadeTexture(*road, [i](int v) -> libsiedler2::ColorRGB {
                    switch(i)
                    {
                        case LandRoadType::Normal: return {channel(v + 48), channel(v + 7), channel(v - 36)};
                        case LandRoadType::Upgraded: return {channel(v + 36), channel(v + 29), channel(v + 12)};
                        case LandRoadType::Mountain: return {channel(v + 48), channel(v + 32), channel(v + 10)};
                        case LandRoadType::Boat: return {channel(v - 12), channel(v + 56), channel(v + 44)};
                    }
                    return {};
                });
            else if(broodGraphics && cur.name == "greenland")
                tintRoad(*road, i);
            if(broodGraphics && cur.name == "wasteland")
                tintCinderRoad(*road, i);
            if(broodGraphics && cur.name == "winterworld")
                shadeTexture(*road, [i](int v) -> libsiedler2::ColorRGB {
                    switch(i)
                    {
                        case LandRoadType::Normal: return {channel(v - 3), channel(v - 35), channel(v - 28)};
                        case LandRoadType::Upgraded: return {channel(v + 2), channel(v + 12), channel(v + 32)};
                        case LandRoadType::Mountain: return {channel(v + 54), channel(v + 30), channel(v + 15)};
                        case LandRoadType::Boat: return {channel(v + 61), channel(v + 91), channel(v + 110)};
                    }
                    return {channel(v), channel(v), channel(v)};
                });
            road->getTexture();
        }
    }
}

void TerrainRenderer::generateVertices(const GameWorldViewer& gwv)
{
    // Terrain generieren
    RTTR_FOREACH_PT(MapPoint, size_)
    {
        updateVertexPos(pt, gwv);
        updateVertexColor(pt, gwv);
        loadVertexTerrain(pt, gwv);
    }

    // Ränder generieren
    RTTR_FOREACH_PT(MapPoint, size_)
        updateBorderVertex(pt);
}

void TerrainRenderer::updateVertexPos(const MapPoint pt, const GameWorldViewer& gwv)
{
    getVertex(pt).pos = PointF(gwv.getWorld().getNodePos(pt));
}

void TerrainRenderer::updateVertexColor(const MapPoint pt, const GameWorldViewer& gwv)
{
    auto shadow = static_cast<float>(gwv.getNode(pt).shadow);
    float clr = -1.f / (256.f * 256.f) * shadow * shadow + 1.f / 90.f * shadow + 0.38f;
    switch(gwv.getVisibility(pt))
    {
        case Visibility::Invisible:
            // Unsichtbar -> schwarz
            getVertex(pt).color = 0.0f;
            break;
        case Visibility::FogOfWar:
            // Fog of War -> abgedunkelt
            getVertex(pt).color = clr / (TEXTURE_COLOR_DIVISOR * 2);
            break;
        case Visibility::Visible:
            // Normal sichtbar
            getVertex(pt).color = clr / TEXTURE_COLOR_DIVISOR;
            break;
    }
}

void TerrainRenderer::loadVertexTerrain(const MapPoint pt, const GameWorldViewer& gwv)
{
    const MapNode& node = gwv.getNode(pt);
    terrain[getVertexIdx(pt)][0] = node.t1;
    terrain[getVertexIdx(pt)][1] = node.t2;
}

void TerrainRenderer::updateBorderVertex(const MapPoint pt)
{
    Vertex& vertex = getVertex(pt);
    vertex.borderPos[0] = (getNeighbourVertexPos(pt, Direction::SouthWest) + getVertexPos(pt)
                           + getNeighbourVertexPos(pt, Direction::SouthEast))
                          / 3.0f;
    vertex.borderColor[0] = (getColor(getNeighbour(pt, Direction::SouthWest)) + getColor(pt)
                             + getColor(getNeighbour(pt, Direction::SouthEast)))
                            / 3.0f;

    vertex.borderPos[1] =
      (getNeighbourVertexPos(pt, Direction::East) + getVertexPos(pt) + getNeighbourVertexPos(pt, Direction::SouthEast))
      / 3.0f;
    vertex.borderColor[1] =
      (getColor(getNeighbour(pt, Direction::East)) + getColor(pt) + getColor(getNeighbour(pt, Direction::SouthEast)))
      / 3.0f;
}

void TerrainRenderer::init(const MapExtent& size)
{
    size_ = size;
    // Clear first, so they are default-initialized
    vertices.clear();
    terrain.clear();
    borders.clear();
    vertices.resize(size_.x * size_.y);
    terrain.resize(vertices.size());
    borders.resize(size_.x * size_.y);

    gl_vertices.clear();
    gl_texcoords.clear();
    gl_colors.clear();
    // We have 2 triangles per map point
    gl_vertices.resize(vertices.size() * 2);
    gl_texcoords.resize(gl_vertices.size());
    gl_colors.resize(gl_vertices.size());
}

/**
 *  erzeugt die OpenGL-Vertices.
 */
void TerrainRenderer::generateOpenGL(const GameWorldViewer& gwv)
{
    const GameWorldBase& world = gwv.getWorld();
    init(world.getSize());

    generateVertices(gwv);
    const WorldDescription& desc = world.getDescription();
    const bool broodGraphics = world.getGGS().getSelection(AddonId::BROOD_GRAPHICS) == environment::brood
                               || LOADER.usesZerus();
    loadTextures(desc, broodGraphics);
    DescriptionVector<DescIdx<EdgeDesc>, EdgeDesc> shoreline(edgeTextures.size());

    // The four meadow types share continuous artwork. Only draw a fringe at the outer boundary.
    const auto getEdgeType = [&](DescIdx<TerrainDesc> from, DescIdx<TerrainDesc> to) -> DescIdx<EdgeDesc> {
        const auto& src = desc.get(from);
        if(broodGraphics && (LOADER.usesZerus() || src.name.find("ww_") == 0) && terrainTextures[from].worldMappedEdge
           && terrainTextures[to].worldMappedEdge)
            return {};
        // Wasteland pastures and dark steppe have equal priority in the base game.
        if(broodGraphics && src.name.find("ww_iceFloe") == 0 && terrainTextures[to].worldMappedEdge)
            return {};
        const bool overlap =
          (broodGraphics && terrainTextures[from].worldMappedEdge && desc.get(to).name.find("ww_iceFloe") == 0)
          || (broodGraphics && src.name == "wl_dSteppe"
              && (desc.get(to).name.find("wl_pasture") == 0 || desc.get(to).name == "wl_flowerPasture"));
        if(!src.edgeType || (!overlap && src.edgePriority <= desc.get(to).edgePriority))
            return {};
        if(broodGraphics && src.kind == TerrainKind::Water && desc.get(to).name == "gl_water")
            return {};
        auto edge = terrainTextures[from].worldMappedEdge;
        if(!edge)
            edge = src.edgeType;
        else if(edge == terrainTextures[to].worldMappedEdge)
            return {};
        if(broodGraphics && src.kind != TerrainKind::Water && desc.get(to).name == "gl_water")
        {
            // Ordinary water has lower priority than land. Give each winning fringe
            // a coastal copy, reusing it for every shoreline of that material.
            auto& coast = shoreline[edge];
            if(!coast && edgeTextures.size() + 1 < DescIdx<EdgeDesc>::INVALID)
            {
                coast = DescIdx<EdgeDesc>(static_cast<uint8_t>(edgeTextures.size()));
                edgeTextures.pushBack(brood::makeShoreEdge(*edgeTextures[edge], LOADER.usesZerus()));
            }
            if(coast)
                return coast;
        }
        return edge;
    };

    // Add extra vertices for borders
    unsigned numTriangles = gl_vertices.size();
    RTTR_FOREACH_PT(MapPoint, size_)
    {
        const unsigned pos = getVertexIdx(pt);
        const auto t1 = terrain[pos][0];
        const auto t2 = terrain[pos][1];
        const auto t3 = terrain[getVertexIdx(getNeighbour(pt, Direction::East))][0];
        const auto t4 = terrain[getVertexIdx(getNeighbour(pt, Direction::SouthWest))][1];

        if((borders[pos].left_right[0] = getEdgeType(t2, t1)))
            borders[pos].left_right_offset[0] = numTriangles++;
        if((borders[pos].left_right[1] = getEdgeType(t1, t2)))
            borders[pos].left_right_offset[1] = numTriangles++;

        if((borders[pos].right_left[0] = getEdgeType(t3, t2)))
            borders[pos].right_left_offset[0] = numTriangles++;
        if((borders[pos].right_left[1] = getEdgeType(t2, t3)))
            borders[pos].right_left_offset[1] = numTriangles++;

        if((borders[pos].top_down[0] = getEdgeType(t4, t1)))
            borders[pos].top_down_offset[0] = numTriangles++;
        if((borders[pos].top_down[1] = getEdgeType(t1, t4)))
            borders[pos].top_down_offset[1] = numTriangles++;
    }

    gl_vertices.resize(numTriangles);
    gl_texcoords.resize(numTriangles);
    gl_colors.resize(numTriangles);

    // Normales Terrain erzeugen
    RTTR_FOREACH_PT(MapPoint, size_)
    {
        updateTrianglePos(pt, false);
        updateTriangleColor(pt, false);
        updateTriangleTerrain(pt, false);
    }

    // Ränder erzeugen
    RTTR_FOREACH_PT(MapPoint, size_)
    {
        updateBorderTrianglePos(pt, false);
        updateBorderTriangleColor(pt, false);
        updateBorderTriangleTerrain(pt, false);
    }

    if(SETTINGS.video.vbo)
    {
        // Create and fill the 3 VBOs for vertices, texCoords and colors
        vbo_vertices = ogl::VBO<Triangle>(ogl::Target::Array);
        vbo_vertices.fill(gl_vertices, ogl::Usage::Static);

        vbo_texcoords = ogl::VBO<Triangle>(ogl::Target::Array);
        vbo_texcoords.fill(gl_texcoords, ogl::Usage::Static);

        vbo_colors = ogl::VBO<ColorTriangle>(ogl::Target::Array);
        vbo_colors.fill(gl_colors, ogl::Usage::Static);

        // Unbind VBO to not interfere with other program parts
        vbo_colors.unbind();
    }
}

void TerrainRenderer::updateTrianglePos(const MapPoint pt, bool updateVBO)
{
    unsigned pos = getTriangleIdx(pt);

    gl_vertices[pos][0] = getVertexPos(pt);
    gl_vertices[pos][1] = getNeighbourVertexPos(pt, Direction::SouthWest);
    gl_vertices[pos][2] = getNeighbourVertexPos(pt, Direction::SouthEast);

    ++pos;

    gl_vertices[pos][0] = getVertexPos(pt);
    gl_vertices[pos][1] = getNeighbourVertexPos(pt, Direction::SouthEast);
    gl_vertices[pos][2] = getNeighbourVertexPos(pt, Direction::East);

    if(updateVBO && vbo_vertices.isValid())
    {
        vbo_vertices.update(&gl_vertices[pos - 1], 2, pos - 1);
        vbo_vertices.unbind();
    }
}

void TerrainRenderer::updateTriangleColor(const MapPoint pt, bool updateVBO)
{
    unsigned pos = getTriangleIdx(pt);

    Color& clr0 = gl_colors[pos][0];
    Color& clr1 = gl_colors[pos][1];
    Color& clr2 = gl_colors[pos][2];
    clr0.r = clr0.g = clr0.b = getColor(pt);
    clr1.r = clr1.g = clr1.b = getColor(getNeighbour(pt, Direction::SouthWest));
    clr2.r = clr2.g = clr2.b = getColor(getNeighbour(pt, Direction::SouthEast));

    ++pos;

    Color& clr3 = gl_colors[pos][0];
    Color& clr4 = gl_colors[pos][1];
    Color& clr5 = gl_colors[pos][2];
    clr3.r = clr3.g = clr3.b = getColor(pt);
    clr4.r = clr4.g = clr4.b = getColor(getNeighbour(pt, Direction::SouthEast));
    clr5.r = clr5.g = clr5.b = getColor(getNeighbour(pt, Direction::East));

    if(updateVBO && vbo_colors.isValid())
    {
        vbo_colors.update(&gl_colors[pos - 1], 2, pos - 1);
        vbo_colors.unbind();
    }
}

void TerrainRenderer::updateTriangleTerrain(const MapPoint pt, bool updateVBO)
{
    const unsigned nodeIdx = getVertexIdx(pt);
    const DescIdx<TerrainDesc> t1 = terrain[nodeIdx][0];
    const DescIdx<TerrainDesc> t2 = terrain[nodeIdx][1];

    const unsigned triangleIdx = getTriangleIdx(pt);
    gl_texcoords[triangleIdx] = terrainTextures[t1].rsuCoords;
    gl_texcoords[triangleIdx + 1] = terrainTextures[t2].usdCoords;
    if(terrainTextures[t1].worldMappedEdge || terrainTextures[t2].worldMappedEdge)
    {
        // Span many triangles without repeating a motif on each one. An integer number of repeats
        // across the map keeps the texture continuous even where the world wraps.
        const float dx = float(std::max(1u, (size_.x + 4u) / 8u)) / size_.x;
        const float dy = float(std::max(1u, (size_.y + 8u) / 16u)) / size_.y;
        const PointF origin((pt.x + (pt.y & 1 ? 0.5f : 0.f)) * dx, pt.y * dy);
        const PointF southEast = origin + PointF(0.5f * dx, dy);
        if(terrainTextures[t1].worldMappedEdge)
            gl_texcoords[triangleIdx] = {origin, origin + PointF(-0.5f * dx, dy), southEast};
        if(terrainTextures[t2].worldMappedEdge)
            gl_texcoords[triangleIdx + 1] = {origin, southEast, origin + PointF(dx, 0.f)};
    }

    if(updateVBO && vbo_texcoords.isValid())
    {
        vbo_texcoords.update(&gl_texcoords[triangleIdx - 1], 2, triangleIdx - 1);
        vbo_texcoords.unbind();
    }
}

/// Erzeugt die Dreiecke für die Ränder
void TerrainRenderer::updateBorderTrianglePos(const MapPoint pt, bool updateVBO)
{
    unsigned pos = getVertexIdx(pt);

    // Für VBO-Aktualisierung:
    // Erzeugte Ränder zählen
    unsigned countBorders = 0;
    // Erstes Offset merken
    unsigned firstOffset = 0;

    // Rand links - rechts
    for(unsigned char i = 0; i < 2; ++i)
    {
        if(!borders[pos].left_right[i])
            continue;
        unsigned offset = borders[pos].left_right_offset[i];

        if(!firstOffset)
            firstOffset = offset;

        gl_vertices[offset][i ? 0 : 2] = getVertexPos(pt);
        gl_vertices[offset][1] = getNeighbourVertexPos(pt, Direction::SouthEast);
        gl_vertices[offset][i ? 2 : 0] = getBorderPos(pt, i);

        ++countBorders;
    }

    // Rand rechts - links
    for(unsigned char i = 0; i < 2; ++i)
    {
        if(!borders[pos].right_left[i])
            continue;
        unsigned offset = borders[pos].right_left_offset[i];

        if(!firstOffset)
            firstOffset = offset;

        gl_vertices[offset][i ? 2 : 0] = getNeighbourVertexPos(pt, Direction::SouthEast);
        gl_vertices[offset][1] = getNeighbourVertexPos(pt, Direction::East);

        if(i == 0)
            gl_vertices[offset][2] = getBorderPos(pt, 1);
        else
            gl_vertices[offset][0] = getNeighbourBorderPos(pt, 0, Direction::East);

        ++countBorders;
    }

    // Rand oben - unten
    for(unsigned char i = 0; i < 2; ++i)
    {
        if(!borders[pos].top_down[i])
            continue;
        unsigned offset = borders[pos].top_down_offset[i];

        if(!firstOffset)
            firstOffset = offset;

        gl_vertices[offset][i ? 2 : 0] = getNeighbourVertexPos(pt, Direction::SouthWest);
        gl_vertices[offset][1] = getNeighbourVertexPos(pt, Direction::SouthEast);

        if(i == 0)
            gl_vertices[offset][2] = getBorderPos(pt, i);
        else
            gl_vertices[offset][0] = getNeighbourBorderPos(pt, i, Direction::SouthWest);

        ++countBorders;
    }

    if(updateVBO && vbo_vertices.isValid())
    {
        vbo_vertices.update(&gl_vertices[firstOffset], countBorders, firstOffset);
        vbo_vertices.unbind();
    }
}

void TerrainRenderer::updateBorderTriangleColor(const MapPoint pt, bool updateVBO)
{
    unsigned pos = getVertexIdx(pt);

    // Für VBO-Aktualisierung:
    // Erzeugte Ränder zählen
    unsigned countBorders = 0;
    // Erstes Offset merken
    unsigned firstOffset = 0;

    // Rand links - rechts
    for(unsigned char i = 0; i < 2; ++i)
    {
        if(!borders[pos].left_right[i])
            continue;
        unsigned offset = borders[pos].left_right_offset[i];

        if(!firstOffset)
            firstOffset = offset;

        gl_colors[offset][i ? 0 : 2].r = gl_colors[offset][i ? 0 : 2].g = gl_colors[offset][i ? 0 : 2].b =
          getColor(pt); //-V807
        gl_colors[offset][1].r = gl_colors[offset][1].g = gl_colors[offset][1].b =
          getColor(getNeighbour(pt, Direction::SouthEast)); //-V807
        gl_colors[offset][i ? 2 : 0].r = gl_colors[offset][i ? 2 : 0].g = gl_colors[offset][i ? 2 : 0].b =
          getBorderColor(pt, i); //-V807

        ++countBorders;
    }

    // Rand rechts - links
    for(unsigned char i = 0; i < 2; ++i)
    {
        if(!borders[pos].right_left[i])
            continue;
        unsigned offset = borders[pos].right_left_offset[i];

        if(!firstOffset)
            firstOffset = offset;

        gl_colors[offset][i ? 2 : 0].r = gl_colors[offset][i ? 2 : 0].g = gl_colors[offset][i ? 2 : 0].b =
          getColor(getNeighbour(pt, Direction::SouthEast));
        gl_colors[offset][1].r = gl_colors[offset][1].g = gl_colors[offset][1].b =
          getColor(getNeighbour(pt, Direction::East));
        MapPoint pt2(pt.x + i, pt.y);
        if(pt2.x >= size_.x)
            pt2.x -= size_.x;
        gl_colors[offset][i ? 0 : 2].r = gl_colors[offset][i ? 0 : 2].g = gl_colors[offset][i ? 0 : 2].b =
          getBorderColor(pt2, i ? 0 : 1);

        ++countBorders;
    }

    // Rand oben - unten
    for(unsigned char i = 0; i < 2; ++i)
    {
        if(!borders[pos].top_down[i])
            continue;
        unsigned offset = borders[pos].top_down_offset[i];

        if(!firstOffset)
            firstOffset = offset;

        gl_colors[offset][i ? 2 : 0].r = gl_colors[offset][i ? 2 : 0].g = gl_colors[offset][i ? 2 : 0].b =
          getColor(getNeighbour(pt, Direction::SouthWest));
        gl_colors[offset][1].r = gl_colors[offset][1].g = gl_colors[offset][1].b =
          getColor(getNeighbour(pt, Direction::SouthEast));

        if(i == 0)
            gl_colors[offset][2].r = gl_colors[offset][2].g = gl_colors[offset][2].b = getBorderColor(pt, i); //-V807
        else
            gl_colors[offset][0].r = gl_colors[offset][0].g = gl_colors[offset][0].b =
              getBorderColor(getNeighbour(pt, Direction::SouthWest), i); //-V807

        ++countBorders;
    }

    if(updateVBO && vbo_colors.isValid())
    {
        vbo_colors.update(&gl_colors[firstOffset], countBorders, firstOffset);
        vbo_colors.unbind();
    }
}

void TerrainRenderer::updateBorderTriangleTerrain(const MapPoint pt, bool updateVBO)
{
    unsigned pos = getVertexIdx(pt);

    // For updating the VBO count created borders and first offset
    unsigned countBorders = 0;
    unsigned firstOffset = 0;

    // left to right border
    for(unsigned char i = 0; i < 2; ++i)
    {
        if(borders[pos].left_right[i])
        {
            unsigned offset = borders[pos].left_right_offset[i];

            if(!firstOffset)
                firstOffset = offset;

            const glArchivItem_Bitmap& texture = *edgeTextures[borders[pos].left_right[i]];
            Extent bmpSize = texture.getSize();
            PointF texSize(texture.getTexSize());

            gl_texcoords[offset][i ? 0 : 2] = PointF(0.0f, 0.0f);
            gl_texcoords[offset][1] = PointF(bmpSize.x / texSize.x, 0.0f);
            gl_texcoords[offset][i ? 2 : 0] = PointF(bmpSize.x / texSize.x / 2.f, bmpSize.y / texSize.y);

            ++countBorders;
        }
    }

    // right to left border
    for(unsigned char i = 0; i < 2; ++i)
    {
        if(borders[pos].right_left[i])
        {
            unsigned offset = borders[pos].right_left_offset[i];

            if(!firstOffset)
                firstOffset = offset;

            const glArchivItem_Bitmap& texture = *edgeTextures[borders[pos].right_left[i]];
            Extent bmpSize = texture.getSize();
            PointF texSize(texture.getTexSize());

            gl_texcoords[offset][i ? 2 : 0] = PointF(0.0f, 0.0f);
            gl_texcoords[offset][1] = PointF(bmpSize.x / texSize.x, 0.0f);
            gl_texcoords[offset][i ? 0 : 2] = PointF(bmpSize.x / texSize.x / 2.f, bmpSize.y / texSize.y);

            ++countBorders;
        }
    }

    // top to bottom border
    for(unsigned char i = 0; i < 2; ++i)
    {
        if(borders[pos].top_down[i])
        {
            unsigned offset = borders[pos].top_down_offset[i];

            if(!firstOffset)
                firstOffset = offset;

            const glArchivItem_Bitmap& texture = *edgeTextures[borders[pos].top_down[i]];
            Extent bmpSize = texture.getSize();
            PointF texSize(texture.getTexSize());

            gl_texcoords[offset][i ? 2 : 0] = PointF(0.0f, 0.0f);
            gl_texcoords[offset][1] = PointF(bmpSize.x / texSize.x, 0.0f);
            gl_texcoords[offset][i ? 0 : 2] = PointF(bmpSize.x / texSize.x / 2.f, bmpSize.y / texSize.y);

            ++countBorders;
        }
    }

    if(updateVBO && vbo_texcoords.isValid())
    {
        vbo_texcoords.update(&gl_texcoords[firstOffset], countBorders, firstOffset);
        vbo_texcoords.unbind();
    }
}

void TerrainRenderer::draw(const Position& firstPt, const Position& lastPt, const GameWorldViewer& gwv,
                           unsigned* water) const
{
    RTTR_Assert(!gl_vertices.empty());
    RTTR_Assert(!borders.empty());

    // Cross-fade world-mapped Winter and Zerus textures using the six incident triangles
    // at each corner. Matching UVs and weights keep the blend continuous at seams.
    const bool blendGround = LOADER.usesBroodWinter() || LOADER.usesZerus();
    struct SnowVertex
    {
        float x, y, u, v, r, g, b, a;
    };
    using Id = DescIdx<TerrainDesc>;
    DescriptionVector<std::vector<SnowVertex>, TerrainDesc> drifts(blendGround ? terrainTextures.size() : 0),
      baseSnow(blendGround ? terrainTextures.size() : 0);
    auto land = [&](Id id) { return bool(terrainTextures[id].worldMappedEdge); };
    auto blend = [&](MapPoint p, Position off) {
        auto at = [&](MapPoint a, int k) { return terrain[getVertexIdx(a)][k]; };
        auto weights = [&](MapPoint a) {
            auto west = getNeighbour(a, Direction::West), nw = getNeighbour(a, Direction::NorthWest),
                 ne = getNeighbour(a, Direction::NorthEast);
            return std::array<Id, 6>{at(a, 0), at(a, 1), at(west, 1), at(nw, 0), at(nw, 1), at(ne, 0)};
        };
        auto sw = getNeighbour(p, Direction::SouthWest), se = getNeighbour(p, Direction::SouthEast),
             east = getNeighbour(p, Direction::East);
        for(unsigned k = 0; k < 2; k++)
        {
            auto id = at(p, k);
            if(!land(id))
                continue;
            const auto tris =
              std::array<std::array<Id, 6>, 3>{weights(p), weights(k ? se : sw), weights(k ? east : se)};
            Id keys[18];
            unsigned used = 0;
            float w[18][3] = {};
            for(int j = 0; j < 3; j++)
            {
                unsigned total = 0;
                for(auto other : tris[j])
                    if(land(other))
                    {
                        unsigned l = 0;
                        while(l < used && keys[l] != other)
                            ++l;
                        if(l == used)
                            keys[used++] = other;
                        ++w[l][j];
                        ++total;
                    }
                for(unsigned l = 0; l < used; l++)
                    w[l][j] /= total;
            }
            if(used < 2)
                continue;
            // Keep the triangle centre pure. At each edge midpoint only the two
            // touching materials meet, so a third material cannot bleed across it.
            const unsigned n = getTriangleIdx(p) + k;
            const std::array<Id, 3> across = k
              ? std::array<Id, 3>{at(p, 0), at(east, 0), at(getNeighbour(p, Direction::NorthEast), 0)}
              : std::array<Id, 3>{at(getNeighbour(p, Direction::West), 1), at(sw, 1), at(p, 1)};
            SnowVertex corner[3], mid[3];
            for(unsigned j = 0; j < 3; ++j)
            {
                const auto a = gl_vertices[n][j];
                const auto b = gl_texcoords[n][j];
                const auto c = gl_colors[n][j];
                corner[j] = {a.x + off.x, a.y + off.y, b.x, b.y, c.r, c.g, c.b, 0.f};
            }
            auto interpolate = [](const SnowVertex& a, const SnowVertex& b, float t) {
                const float f = 1.f - t;
                return SnowVertex{a.x*f + b.x*t, a.y*f + b.y*t, a.u*f + b.u*t, a.v*f + b.v*t,
                                  a.r*f + b.r*t, a.g*f + b.g*t, a.b*f + b.b*t, 0.f};
            };
            for(unsigned j = 0; j < 3; ++j)
                mid[j] = interpolate(corner[j], corner[(j + 1) % 3], .5f);
            auto centre = interpolate(mid[0], corner[2], 1.f / 3.f);
            for(unsigned l = 0; l < used; ++l)
            {
                const bool local = keys[l] == id;
                auto& batch = (local ? baseSnow : drifts)[keys[l]];
                centre.a = local ? 1.f : 0.f;
                for(unsigned j = 0; j < 3; ++j)
                {
                    corner[j].a = w[l][j];
                    const auto other = land(across[j]) ? across[j] : id;
                    mid[j].a = (centre.a + (keys[l] == other ? 1.f : 0.f)) * .5f;
                }
                for(unsigned j = 0; j < 3; ++j)
                {
                    const auto& next = corner[(j + 1) % 3];
                    if(local || corner[j].a || mid[j].a)
                        batch.insert(batch.end(), {corner[j], mid[j], centre});
                    if(local || next.a || mid[j].a)
                        batch.insert(batch.end(), {mid[j], next, centre});
                }
            }
        }
    };
    // Sort textures into lists by type
    DescriptionVector<std::vector<MapTile>, TerrainDesc> sorted_textures(terrainTextures.size());
    DescriptionVector<std::vector<BorderTile>, EdgeDesc> sorted_borders(edgeTextures.size());
    PreparedRoads sorted_roads(roadTextures.size());

    Position lastOffset(0, 0);

    // Only draw visible area
    for(auto const y : helpers::range(firstPt.y, lastPt.y + 1))
    {
        DescIdx<TerrainDesc> lastTerrain;
        DescIdx<EdgeDesc> lastBorder;

        for(auto const x : helpers::range(firstPt.x, lastPt.x + 1))
        {
            Position posOffset;
            MapPoint tP = convertCoords(Position(x, y), &posOffset);

            auto t = terrain[getVertexIdx(tP)][0];
            if(blendGround)
                blend(tP, posOffset);
            if(posOffset != lastOffset)
                lastTerrain = DescIdx<TerrainDesc>();

            if(t == lastTerrain && tP != MapPoint(0, 0))
                ++sorted_textures[t].back().count;
            else
            {
                MapTile tmp(getTriangleIdx(tP), posOffset);
                sorted_textures[t].push_back(tmp);
                lastTerrain = t;
            }

            t = terrain[getVertexIdx(tP)][1];

            if(t == lastTerrain)
                ++sorted_textures[t].back().count;
            else
            {
                MapTile tmp(getTriangleIdx(tP) + 1, posOffset);
                sorted_textures[t].push_back(tmp);
            }

            lastTerrain = t;

            const Borders& curBorders = borders[getVertexIdx(tP)];
            helpers::EnumArray<DescIdx<EdgeDesc>, Direction> tiles = {
              {curBorders.left_right[0], curBorders.left_right[1], curBorders.right_left[0], curBorders.right_left[1],
               curBorders.top_down[0], curBorders.top_down[1]}};

            // Offsets into gl_* arrays
            helpers::EnumArray<unsigned, Direction> offsets = {
              {curBorders.left_right_offset[0], curBorders.left_right_offset[1], curBorders.right_left_offset[0],
               curBorders.right_left_offset[1], curBorders.top_down_offset[0], curBorders.top_down_offset[1]}};

            for(const auto dir : helpers::EnumRange<Direction>{})
            {
                if(!tiles[dir])
                    continue;
                if(tiles[dir] == lastBorder)
                {
                    BorderTile& curTile = sorted_borders[lastBorder].back();
                    // Check that we did not wrap around the map and the expected offset matches
                    if(curTile.tileOffset + curTile.count == offsets[dir])
                    {
                        ++curTile.count;
                        continue;
                    }
                }
                lastBorder = tiles[dir];
                BorderTile tmp(offsets[dir], posOffset);
                sorted_borders[lastBorder].push_back(tmp);
            }

            prepareWaysPoint(sorted_roads, gwv, tP, posOffset);

            lastOffset = posOffset;
        }
    }

    if(water)
    {
        const WorldDescription& desc = gwv.getWorld().getDescription();
        unsigned waterCount = 0;
        for(const auto t : sorted_textures.indices())
        {
            if(desc.get(t).kind == TerrainKind::Water)
            {
                for(const MapTile& tile : sorted_textures[t])
                    waterCount += tile.count;
            }
        }

        Position diff =
          lastPt - firstPt + Position(1, 1); // Number of points checked in X and Y, including(!) the last one
        // For each point there are 2 tiles added (USD, RSU) so we have 2 times the tiles as the number of points.
        // Calculate the percentage of water tiles
        *water = 100 * waterCount / (2 * prodOfComponents(diff));
    }

    lastOffset = Position(0, 0);

    glEnableClientState(GL_COLOR_ARRAY);

    const auto bindTerrain = [&] {
        if(vbo_vertices.isValid())
        {
            vbo_vertices.bind();
            glVertexPointer(2, GL_FLOAT, 0, nullptr);

            vbo_texcoords.bind();
            glTexCoordPointer(2, GL_FLOAT, 0, nullptr);

            vbo_colors.bind();
            glColorPointer(3, GL_FLOAT, 0, nullptr);
        } else
        {
            glVertexPointer(2, GL_FLOAT, 0, &gl_vertices.front());
            glTexCoordPointer(2, GL_FLOAT, 0, &gl_texcoords.front());
            glColorPointer(3, GL_FLOAT, 0, &gl_colors.front());
        }
    };
    bindTerrain();
#if RTTR_OGL_GL4ES
    // Gl4ES behaves weird with GL_COMBINE. All textures are too bright and some shadows are missing. The function might
    // not be implemented in GL4ES at all.
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
#else
    // Modulate2x
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
    glTexEnvf(GL_TEXTURE_ENV, GL_RGB_SCALE, TEXTURE_COLOR_DIVISOR);
#endif

    // Disable alpha blending
    glDisable(GL_BLEND);

    glPushMatrix();
    for(const auto t : sorted_textures.indices())
    {
        if(sorted_textures[t].empty())
            continue;
        unsigned animationFrame;
        const unsigned numFrames = terrainTextures[t].textures.size();
        if(numFrames > 1)
            animationFrame = GAMECLIENT.getGlobalAnimation(numFrames, 5 * numFrames, 16, 0); // We have 5/16 per frame
        else
            animationFrame = 0;

        VIDEODRIVER.bindTexture(terrainTextures[t].textures[animationFrame].getTextureNoCreate());

        for(const auto& texture : sorted_textures[t])
        {
            if(texture.posOffset != lastOffset)
            {
                Position trans = texture.posOffset - lastOffset;
                glTranslatef(float(trans.x), float(trans.y), 0.0f);
                lastOffset = texture.posOffset;
            }

            RTTR_Assert(texture.tileOffset + texture.count <= size_.x * size_.y * 2u);
            glDrawArrays(GL_TRIANGLES, texture.tileOffset * 3,
                         texture.count * 3); // Arguments are in Elements. 1 triangle has 3 values
        }
    }
    glPopMatrix();

    if(blendGround)
    {
        // Replace boundary triangles with their first weighted material, then add
        // the remaining contributions. Leave coast masks and roads on top.
        if(vbo_vertices.isValid())
            vbo_vertices.unbind();
        glEnable(GL_BLEND);
        glDisable(GL_ALPHA_TEST);
        for(int pass = 0; pass < 2; pass++)
        {
            const auto& batches = pass ? drifts : baseSnow;
            glBlendFunc(GL_SRC_ALPHA, pass ? GL_ONE : GL_ZERO);
            for(auto id : batches.indices())
            {
                auto& arr = batches[id];
                if(arr.empty())
                    continue;
                VIDEODRIVER.bindTexture(terrainTextures[id].textures[0].getTextureNoCreate());
                glVertexPointer(2, GL_FLOAT, sizeof(SnowVertex), &arr[0].x);
                glTexCoordPointer(2, GL_FLOAT, sizeof(SnowVertex), &arr[0].u);
                glColorPointer(4, GL_FLOAT, sizeof(SnowVertex), &arr[0].r);
                glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(arr.size()));
            }
        }
        glEnable(GL_ALPHA_TEST);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        bindTerrain();
    }
    glEnable(GL_BLEND);

    lastOffset = Position(0, 0);
    glPushMatrix();
    for(const auto i : sorted_borders.indices())
    {
        if(sorted_borders[i].empty())
            continue;
        VIDEODRIVER.bindTexture(edgeTextures[i]->getTextureNoCreate());

        for(const auto& texture : sorted_borders[i])
        {
            if(texture.posOffset != lastOffset)
            {
                Position trans = texture.posOffset - lastOffset;
                glTranslatef(float(trans.x), float(trans.y), 0.0f);
                lastOffset = texture.posOffset;
            }
            RTTR_Assert(texture.tileOffset + texture.count <= gl_vertices.size());
            glDrawArrays(GL_TRIANGLES, texture.tileOffset * 3,
                         texture.count * 3); // Arguments are in elements. 1 triangle has 3 values
        }
    }
    glPopMatrix();

    // unbind VBO
    if(vbo_vertices.isValid())
        vbo_vertices.unbind();

    drawWays(sorted_roads);

    glDisableClientState(GL_COLOR_ARRAY);
    // Switch back to modulation
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
}

MapPoint TerrainRenderer::convertCoords(const Position pt, Position* offset) const
{
    MapPoint ptOut = makeMapPoint(pt, size_);
    RTTR_Assert(ptOut.x < size_.x);
    RTTR_Assert(ptOut.y < size_.y);
    if(offset)
    {
        // We need the offset by which we shifted the point in screen units
        *offset = (pt - ptOut) * Extent(TR_W, TR_H);
    }
    return ptOut;
}

void TerrainRenderer::prepareWaysPoint(PreparedRoads& sorted_roads, const GameWorldViewer& gwViewer, MapPoint pt,
                                       const Position& offset) const
{
    const WorldDescription& desc = gwViewer.getWorld().getDescription();
    Position startPos = Position(Position::Truncate, getVertexPos(pt)) + offset;

    Visibility visibility = gwViewer.getVisibility(pt);

    int totalWidth = size_.x * TR_W;
    int totalHeight = size_.y * TR_H;

    // Wegtypen für die drei Richtungen
    for(const RoadDir dir : helpers::EnumRange<RoadDir>{})
    {
        const PointRoad type = gwViewer.getVisibleRoad(pt, dir, visibility);
        if(type == PointRoad::None)
            continue;
        const Direction targetDir = toDirection(dir);
        MapPoint ta = gwViewer.getNeighbour(pt, targetDir);

        Position endPos = Position(Position::Truncate, getVertexPos(ta)) + offset;
        Position diff = startPos - endPos;

        // Gehen wir über einen Kartenrand (horizontale Richung?)
        if(std::abs(diff.x) >= totalWidth / 2)
        {
            if(std::abs(endPos.x - totalWidth - startPos.x) < std::abs(diff.x))
                endPos.x -= totalWidth;
            else
                endPos.x += totalWidth;
        }
        // Und dasselbe für vertikale Richtung
        if(std::abs(diff.y) >= totalHeight / 2)
        {
            if(std::abs(endPos.y - totalHeight - startPos.y) < std::abs(diff.y))
                endPos.y -= totalHeight;
            else
                endPos.y += totalHeight;
        }

        // The gfx road type is:
        // Boat for boat roads
        // else Mountain left or right is a mountain terrain
        // else Upgraded for Donkey roads
        // else Normal
        uint8_t gfxRoadType;
        const auto terrain = gwViewer.getWorld().getTerrain(pt, targetDir);
        const TerrainDesc& lTerrain = desc.get(terrain.left);
        if(type == PointRoad::Boat)
        {
            gfxRoadType = getFlatIndex(lTerrain.landscape, LandRoadType::Boat);
        } else
        {
            if(desc.get(terrain.left).kind == TerrainKind::Mountain)
                gfxRoadType = getFlatIndex(lTerrain.landscape, LandRoadType::Mountain);
            else
            {
                const TerrainDesc& rTerrain = desc.get(terrain.right);
                if(rTerrain.kind == TerrainKind::Mountain)
                    gfxRoadType = getFlatIndex(rTerrain.landscape, LandRoadType::Mountain);
                else
                    gfxRoadType =
                      getFlatIndex(lTerrain.landscape,
                                   ((type == PointRoad::Donkey) ? LandRoadType::Upgraded : LandRoadType::Normal));
            }
        }

        sorted_roads[gfxRoadType].push_back(PreparedRoad(startPos, endPos, getColor(pt), getColor(ta), dir));
    }
}

struct Tex2C3Ver2
{
    GLfloat tx, ty;
    GLfloat r, g, b;
    GLfloat x, y;
};

void TerrainRenderer::drawWays(const PreparedRoads& sorted_roads) const
{
    static constexpr helpers::EnumArray<std::array<Position, 4>, RoadDir> begin_end_coords = {{
      {{Position(0, -3), Position(0, 3), Position(3, 3), Position(3, -3)}},
      {{Position(2, -4), Position(-4, 2), Position(0, 6), Position(6, 0)}},
      {{Position(4, 2), Position(-2, -4), Position(-6, 0), Position(0, 6)}},
    }};

    size_t maxSize = 0;
    for(const std::vector<PreparedRoad>& sorted_road : sorted_roads)
        maxSize = std::max(maxSize, sorted_road.size());

    if(maxSize == 0)
        return;

    auto vertexData = std::unique_ptr<Tex2C3Ver2[]>(new Tex2C3Ver2[maxSize * 4]);
    // These should still be enabled
    RTTR_Assert(glIsEnabled(GL_VERTEX_ARRAY));
    RTTR_Assert(glIsEnabled(GL_TEXTURE_COORD_ARRAY));
    RTTR_Assert(glIsEnabled(GL_COLOR_ARRAY));
    glVertexPointer(2, GL_FLOAT, sizeof(Tex2C3Ver2), &vertexData[0].x);
    glTexCoordPointer(2, GL_FLOAT, sizeof(Tex2C3Ver2), &vertexData[0].tx);
    glColorPointer(3, GL_FLOAT, sizeof(Tex2C3Ver2), &vertexData[0].r);

    for(const auto itRoad : sorted_roads | boost::adaptors::indexed())
    {
        if(itRoad.value().empty())
            continue;
        Tex2C3Ver2* curVertexData = vertexData.get();
        const glArchivItem_Bitmap& texture = *roadTextures[itRoad.index()];
        PointF scaledTexSize = texture.getSize() / PointF(texture.getTexSize());

        for(const auto& it : itRoad.value())
        {
            curVertexData->tx = 0.0f;
            curVertexData->ty = 0.0f;
            curVertexData->r = curVertexData->g = curVertexData->b = it.color1;
            Position tmpP = it.pos + begin_end_coords[it.dir][0];
            curVertexData->x = GLfloat(tmpP.x);
            curVertexData->y = GLfloat(tmpP.y);

            curVertexData++;

            curVertexData->tx = 0.0f;
            curVertexData->ty = scaledTexSize.y;
            curVertexData->r = curVertexData->g = curVertexData->b = it.color1;
            tmpP = it.pos + begin_end_coords[it.dir][1];
            curVertexData->x = GLfloat(tmpP.x);
            curVertexData->y = GLfloat(tmpP.y);

            curVertexData++;

            curVertexData->tx = scaledTexSize.x;
            curVertexData->ty = scaledTexSize.y;
            curVertexData->r = curVertexData->g = curVertexData->b = it.color2;
            tmpP = it.pos2 + begin_end_coords[it.dir][2];
            curVertexData->x = GLfloat(tmpP.x);
            curVertexData->y = GLfloat(tmpP.y);

            curVertexData++;
            curVertexData->tx = scaledTexSize.x;
            curVertexData->ty = 0.0f;
            curVertexData->r = curVertexData->g = curVertexData->b = it.color2;
            tmpP = it.pos2 + begin_end_coords[it.dir][3];
            curVertexData->x = GLfloat(tmpP.x);
            curVertexData->y = GLfloat(tmpP.y);

            curVertexData++;
        }

        VIDEODRIVER.bindTexture(texture.getTextureNoCreate());
        glDrawArrays(GL_QUADS, 0, itRoad.value().size() * 4);
    }
    // Note: No glDisableClientState as we did not enable it
}

void TerrainRenderer::altitudeChanged(const MapPoint pt, const GameWorldViewer& gwv)
{
    // den selbst sowieso die Punkte darum updaten, da sich bei letzteren die Schattierung geändert haben könnte
    updateVertexPos(pt, gwv);
    updateVertexColor(pt, gwv);

    for(const MapPoint nb : gwv.getNeighbours(pt))
        updateVertexColor(nb, gwv);

    // und für die Ränder
    updateBorderVertex(pt);

    for(const MapPoint nb : gwv.getNeighbours(pt))
        updateBorderVertex(nb);

    // den selbst sowieso die Punkte darum updaten, da sich bei letzteren die Schattierung geändert haben könnte
    updateTrianglePos(pt, true);
    updateTriangleColor(pt, true);

    for(const MapPoint nb : gwv.getNeighbours(pt))
    {
        updateTrianglePos(nb, true);
        updateTriangleColor(nb, true);
    }

    // Auch im zweiten Kreis drumherum die Dreiecke neu berechnen, da die durch die Schattenänderung der umliegenden
    // Punkte auch geändert werden könnten
    for(unsigned i = 0; i < 12; ++i)
        updateTriangleColor(gwv.getWorld().getNeighbour2(pt, i), true);

    // und für die Ränder
    updateBorderTrianglePos(pt, true);
    updateBorderTriangleColor(pt, true);

    for(const MapPoint nb : gwv.getNeighbours(pt))
    {
        updateBorderTrianglePos(nb, true);
        updateBorderTriangleColor(nb, true);
    }

    for(unsigned i = 0; i < 12; ++i)
        updateBorderTriangleColor(gwv.getWorld().getNeighbour2(pt, i), true);
}

void TerrainRenderer::visibilityChanged(const MapPoint pt, const GameWorldViewer& gwv)
{
    /// Noch kein Terrain gebaut? abbrechen
    if(vertices.empty())
        return;

    updateVertexColor(pt, gwv);
    for(const MapPoint nb : gwv.getNeighbours(pt))
        updateVertexColor(nb, gwv);

    // und für die Ränder
    updateBorderVertex(pt);
    for(const MapPoint nb : gwv.getNeighbours(pt))
        updateBorderVertex(nb);

    // den selbst sowieso die Punkte darum updaten, da sich bei letzteren die Schattierung geändert haben könnte
    updateTriangleColor(pt, true);
    for(const MapPoint nb : gwv.getNeighbours(pt))
        updateTriangleColor(nb, true);

    // und für die Ränder
    updateBorderTriangleColor(pt, true);
    for(const MapPoint nb : gwv.getNeighbours(pt))
        updateBorderTriangleColor(nb, true);
}

void TerrainRenderer::updateAllColors(const GameWorldViewer& gwv)
{
    RTTR_FOREACH_PT(MapPoint, size_)
        updateVertexColor(pt, gwv);

    RTTR_FOREACH_PT(MapPoint, size_)
        updateBorderVertex(pt);

    RTTR_FOREACH_PT(MapPoint, size_)
        updateTriangleColor(pt, false);

    RTTR_FOREACH_PT(MapPoint, size_)
        updateBorderTriangleColor(pt, false);

    if(vbo_colors.isValid())
    {
        vbo_colors.update(gl_colors);
        vbo_colors.unbind();
    }
}

MapPoint TerrainRenderer::getNeighbour(const MapPoint& pt, const Direction dir) const
{
    return makeMapPoint(::getNeighbour(Position(pt), dir), size_);
}
