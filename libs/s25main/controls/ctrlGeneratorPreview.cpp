// SPDX-License-Identifier: GPL-2.0-or-later

#include "ctrlGeneratorPreview.h"
#include "CollisionDetection.h"
#include "mapGenerator/Scenery.h"
#include "driver/MouseCoords.h"
#include "Loader.h"
#include "ogl/glFont.h"
#include "libsiedler2/ArchivItem_Map.h"
#include "libsiedler2/ArchivItem_Map_Header.h"
#include "libsiedler2/PixelBufferBGRA.h"
#include "mygettext/mygettext.h"
#include <algorithm>

namespace {
using Layers = GeneratorLayers;

// Match the open intervals in MapLoader::initNodes. The low three bits of ore encode the quantity.
Layers::Layer resourceLayer(uint8_t value)
{
    if(value == 0x20 || value == 0x21)
        return Layers::Water;
    if(value > 0x80 && value < 0x90)
        return Layers::Fish;
    if(value > 0x40 && value < 0x60 && (value & 7))
    {
        constexpr Layers::Layer ores[] = {Layers::Coal, Layers::Iron, Layers::Gold, Layers::Granite};
        return ores[(value - 0x40) / 8];
    }
    return Layers::Normal;
}

struct LayerStyle
{
    const char* name;
    unsigned color;
};
constexpr LayerStyle styles[] = {
  {"Normal", 0},          {"Starts", COLOR_WHITE},    {"Harbors", 0xFF62FFFF}, {"Gold", 0xFFFFDE32},
  {"Iron", 0xFFFF9155},   {"Coal", 0xFFD8B6FF},   {"Granite", 0xFFF9EADB}, {"Fish", 0xFF55FFFF},
  {"Water", 0xFF64BFFF},  {"Trees", 0xFF9AFF54},  {"Stones", 0xFFFFFBE2},  {"Fauna", 0xFFFF94BE},
  {"Arable", 0xFFB3ED53}, {"Passes", COLOR_WHITE}, {"Scenery", 0xFFFFB868}};
static_assert(std::size(styles) == Layers::Count);
} // namespace

unsigned GeneratorLayers::oreColor(unsigned layer, unsigned amount)
{
    // Seven discrete shades, shared by the rendered deposits and the key.
    static constexpr unsigned shades[][7] = {
      {0xFF98500B, 0xFFB36B0A, 0xFFCF880B, 0xFFEEA912, 0xFFFFCE21, 0xFFFFE76A, 0xFFFFF8C0},
      {0xFF8F3022, 0xFFAF4328, 0xFFD05A2F, 0xFFEF753A, 0xFFFF9551, 0xFFFFB97A, 0xFFFFDCB2},
      {0xFF59378E, 0xFF734CAD, 0xFF8B64CC, 0xFFA57FE3, 0xFFC19CF9, 0xFFDBBFFF, 0xFFF0E0FF},
      {0xFF676976, 0xFF81818A, 0xFF99999E, 0xFFB4B1AD, 0xFFCEC9BF, 0xFFE7E2D7, 0xFFFFFDF4}};
    if(!isOre(layer) || amount == 0 || amount > 7)
        return 0;
    return shades[layer - Gold][amount - 1];
}

GeneratorLayers::GeneratorLayers(const libsiedler2::ArchivItem_Map& map, const std::vector<MapPoint>& usableHarbors)
{
    using libsiedler2::MapLayer;
    // The generator already checked coastal access. Raw triangle flags also include unusable sites.
    points[Harbors] = usableHarbors;
    const auto& objects = map.getLayer(MapLayer::ObjectType);
    const auto& indices = map.getLayer(MapLayer::ObjectIndex);
    const auto& resources = map.getLayer(MapLayer::Resources);
    amounts.resize(resources.size());
    const auto& animals = map.getLayer(MapLayer::Animals);
    const unsigned width = map.getHeader().getWidth();
    for(unsigned i = 0; i < objects.size(); ++i)
    {
        const MapPoint pt(static_cast<MapCoord>(i % width), static_cast<MapCoord>(i / width));
        const auto obj = objects[i];
        if(obj == libsiedler2::OT_HeadquarterMask)
            points[Starts].push_back(pt);
        else if(obj >= 0xC4 && obj <= 0xC6)
            points[Trees].push_back(pt);
        else if(obj == libsiedler2::OT_Stone1 || obj == libsiedler2::OT_Stone2)
            points[Stones].push_back(pt);
        else if(rttr::mapGenerator::isScenery(obj, indices[i]))
            points[Scenery].push_back(pt);

        const auto deposit = resourceLayer(resources[i]);
        if(isOre(deposit))
        {
            amounts[i] = resources[i] & 7;
            totals[deposit] += amounts[i];
        }
        if(deposit != Normal)
            points[deposit].push_back(pt);
        if(animals[i] != static_cast<uint8_t>(libsiedler2::Animal::None))
            points[Wildlife].push_back(pt);
    }
}

ctrlGeneratorPreview::ctrlGeneratorPreview(Window* parent, unsigned id, DrawPoint pos, Extent size)
    : ctrlPreviewMinimap(parent, id, pos, size, nullptr)
{}

std::string ctrlGeneratorPreview::layerName(unsigned index)
{
    return index < numLayers ? styles[index].name : "";
}

void ctrlGeneratorPreview::setGeneratedMap(const libsiedler2::ArchivItem_Map& map,
                                           const std::vector<MapPoint>& usableHarbors,
                                           const std::vector<MapPoint>& mountainPasses, std::vector<MapPoint> fields)
{
    layers = GeneratorLayers(map, usableHarbors);
    layers.points[Layers::Passes] = mountainPasses;
    layers.points[Layers::Arable] = std::move(fields);
    const auto previousSize = mapSize;
    setMap(&map);
    dragging = false;
    if(previousSize != mapSize)
    {
        zoom = 1;
        view = Rect(0, 0, mapSize.x * 2, mapSize.y);
    }
    dirty = true;
}

void ctrlGeneratorPreview::setLayer(unsigned index)
{
    if(index >= numLayers || index == selected)
        return;
    selected = index;
    dirty = true;
}

std::string ctrlGeneratorPreview::getSummary() const
{
    if(selected == Layers::Normal)
        return std::to_string(layers.points[Layers::Starts].size()) + " starts, "
               + std::to_string(layers.points[Layers::Harbors].size()) + " harbors";
    if(selected == Layers::Passes && layers.points[selected].empty())
        return _("No sites. Enable Mountain passes on a wide ridge.");
    if(Layers::isOre(selected))
        return layerName(selected) + "   " + std::to_string(layers.points[selected].size()) + _(" nodes   ")
               + std::to_string(layers.totals[selected]) + _(" units");
    return layerName(selected) + ": " + std::to_string(layers.points[selected].size());
}

void ctrlGeneratorPreview::moveView(DrawPoint origin)
{
    const Extent full(mapSize.x * 2, mapSize.y);
    view.setOrigin(elMax(DrawPoint::all(0), elMin(origin, DrawPoint(full - view.getSize()))));
}

bool ctrlGeneratorPreview::zoomAt(DrawPoint cursor, unsigned factor)
{
    const auto area = getMapDrawArea();
    if(!isPointInRect(cursor, area) || !mapSize.x || !mapSize.y)
        return false;
    dragging = false;
    zoom = std::clamp(factor, 1u, std::max(mapSize.x, mapSize.y) > 512 ? 32u : 8u);
    const Extent next(mapSize.x * 2 / zoom, mapSize.y / zoom);
    const auto delta = DrawPoint(view.getSize()) - DrawPoint(next);
    const auto offset = (cursor - area.getOrigin()) * delta / DrawPoint(area.getSize());
    view.setSize(next);
    moveView(view.getOrigin() + offset);
    return true;
}

bool ctrlGeneratorPreview::msgWheelUp(const MouseCoords& mc)
{
    return zoomAt(mc.pos, zoom * 2);
}

bool ctrlGeneratorPreview::msgWheelDown(const MouseCoords& mc)
{
    return zoomAt(mc.pos, zoom / 2);
}

bool ctrlGeneratorPreview::msgLeftDown(const MouseCoords& mc)
{
    dragging = zoom > 1 && isPointInRect(mc.pos, getMapDrawArea());
    dragStart = mc.pos;
    dragOrigin = view.getOrigin();
    return dragging;
}

bool ctrlGeneratorPreview::msgLeftUp(const MouseCoords& mc)
{
    const bool handled = dragging;
    dragging = false;
    if(mc.dbl_click && handled)
        return zoomAt(mc.pos, 1);
    return handled;
}

bool ctrlGeneratorPreview::msgMouseMove(const MouseCoords& mc)
{
    if(!dragging || !mc.ldown)
    {
        dragging = false;
        return false;
    }
    moveView(dragOrigin + (dragStart - mc.pos) * DrawPoint(view.getSize()) / DrawPoint(getCurMapSize()));
    return true;
}

void ctrlGeneratorPreview::drawTerrain()
{
    minimap.drawRegion(getMapDrawArea(), view);
}

// Store the overlay at the exact same resolution as the underlying terrain.
// Zooming and panning change only the source rectangle, never the texture.
void ctrlGeneratorPreview::rebuildOverlay()
{
    const unsigned width = 2 * mapSize.x;
    libsiedler2::PixelBufferBGRA buffer(static_cast<uint16_t>(width), static_cast<uint16_t>(mapSize.y),
                                       libsiedler2::ColorBGRA(0x95000000));
    if(selected != Layers::Starts && selected != Layers::Passes && selected != Layers::Harbors)
    {
        for(const auto pt : layers.points[selected])
        {
            const unsigned amount = layers.amounts[pt.y * mapSize.x + pt.x];
            const unsigned color = Layers::isOre(selected) ? Layers::oreColor(selected, amount) : styles[selected].color;
            const unsigned column = 2u * pt.x + (pt.y & 1);
            for(unsigned x = column; x < column + 2; ++x)
                buffer.set(pt.y * width + x % width, libsiedler2::ColorBGRA(color));
        }
    }
    overlay.deleteTexture();
    overlay.setInterpolateTexture(true);
    overlay.create(buffer);
    dirty = false;
}

void ctrlGeneratorPreview::drawMarkers()
{
    const auto area = getMapDrawArea();
    if(selected != Layers::Normal)
    {
        if(dirty)
            rebuildOverlay();
        overlay.draw(area, view);
    }

    // Keep landmarks legible at every scale. Never pin offscreen sites to the frame.
    const auto marker = [&](MapPoint pt, unsigned color, int side, bool hollow) {
        const int x = std::min(int(mapSize.x * 2 - 1), int(pt.x * 2 + 1 + (pt.y & 1)));
        if(!isPointInRect(DrawPoint(x, pt.y), view))
            return;
        const auto size = area.getSize();
        const DrawPoint center((x - view.left) * size.x / view.getSize().x,
                               (2 * (pt.y - view.top) + 1) * size.y / (2 * view.getSize().y));
        const auto pos = area.getOrigin() + elMax(DrawPoint::all(0), elMin(center - DrawPoint::all(side / 2),
                                                                         DrawPoint(size) - DrawPoint::all(side)));
        drawRectangle(Rect(pos - DrawPoint::all(1), Extent::all(side + 2)), COLOR_BLACK);
        drawRectangle(Rect(pos, Extent::all(side)), color);
        if(hollow)
            drawRectangle(Rect(pos + DrawPoint::all(2), Extent::all(side - 4)), COLOR_BLACK);
    };
    if(selected == Layers::Harbors || selected == Layers::Passes)
        for(const auto pt : layers.points[selected])
            marker(pt, styles[selected].color, selected == Layers::Passes ? 7 : 5, selected == Layers::Passes);
    for(const auto& player : players)
        if(player.pos.isValid())
            marker(player.pos, player.color, selected == Layers::Starts ? 9 : 5, false);

    if(zoom > 1)
    {
        const auto pos = area.getOrigin() + DrawPoint(3, 3);
        drawRectangle(Rect(pos, 26, 17), 0xC0000000);
        SmallFont->draw(pos + DrawPoint(13, 8), std::to_string(zoom) + "x", FontStyle::CENTER | FontStyle::VCENTER,
                        COLOR_YELLOW);
    }
}
