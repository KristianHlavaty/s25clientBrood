// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "ctrlPreviewMinimap.h"
#include <array>
#include <string>
#include <vector>

/// Locations from the generated archive, before lobby rules modify the map.
struct GeneratorLayers
{
    enum Layer : unsigned
    {
        Normal, Starts, Harbors, Gold, Iron, Coal, Granite, Fish, Water, Trees, Stones, Wildlife, Arable, Passes, Scenery, Count
    };

    std::array<std::vector<MapPoint>, Count> points;
    std::array<unsigned, Count> totals{};
    std::vector<uint8_t> amounts;
    static bool isOre(unsigned layer) { return layer >= Gold && layer <= Granite; }
    static unsigned oreColor(unsigned layer, unsigned amount);
    GeneratorLayers() = default;
    GeneratorLayers(const libsiedler2::ArchivItem_Map& map, const std::vector<MapPoint>& usableHarbors);
};

class ctrlGeneratorPreview : public ctrlPreviewMinimap
{
public:
    ctrlGeneratorPreview(Window* parent, unsigned id, DrawPoint pos, Extent size);

    static constexpr unsigned numLayers = GeneratorLayers::Count;
    static std::string layerName(unsigned index);
    void setGeneratedMap(const libsiedler2::ArchivItem_Map& map, const std::vector<MapPoint>& usableHarbors,
                         const std::vector<MapPoint>& mountainPasses, std::vector<MapPoint> fields);
    void setLayer(unsigned index);
    std::string getSummary() const;

private:
    bool msgWheelUp(const MouseCoords& mc) override;
    bool msgWheelDown(const MouseCoords& mc) override;
    bool msgLeftDown(const MouseCoords& mc) override;
    bool msgLeftUp(const MouseCoords& mc) override;
    bool msgMouseMove(const MouseCoords& mc) override;
    bool zoomAt(DrawPoint cursor, unsigned factor);
    void moveView(DrawPoint origin);
    void drawTerrain() override;
    void drawMarkers() override;
    void rebuildOverlay();

    // Source rectangle in minimap texels (two texels per node).
    Rect view;
    unsigned zoom = 1;
    bool dragging = false;
    DrawPoint dragStart, dragOrigin;
    GeneratorLayers layers;

    unsigned selected = GeneratorLayers::Normal;
    glArchivItem_Bitmap_Direct overlay;
    bool dirty = true;
};
