// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "ctrlGroup.h"
#include "gameTypes/MapCoordinates.h"
#include "libsiedler2/Archiv.h"
#include <chrono>
#include <future>
#include <memory>
#include <optional>
#include <vector>

class iwMapGenerator;
class ctrlGeneratorPreview;
struct WorldDescription;

/// Live panel beside the classic settings. Only the terrain calculation runs off the UI thread.
class ctrlMapWorkshop final : public ctrlGroup
{
public:
    ctrlMapWorkshop(iwMapGenerator& owner, unsigned id, std::shared_ptr<const WorldDescription> world);
    void requestPreview();

private:
    struct Result
    {
        libsiedler2::Archiv archive;
        std::vector<MapPoint> harbors, outposts, fields;
    };
    void msgButtonClick(unsigned id) override;
    void drawImpl() override;
    void msgComboSelectItem(unsigned id, unsigned selection) override;
    void msgCheckboxChange(unsigned id, bool checked) override;
    void msgEditChange(unsigned id) override;
    void msgPaintBefore() override;
    void updateOptions();
    void setPreviewStyle(unsigned style);
    unsigned effectiveStyle() const;
    void showStatus(const std::string& text, bool error = false);
    void selectLayer(unsigned index);
    void save();

    iwMapGenerator& owner;
    std::shared_ptr<const WorldDescription> world;
    ctrlGeneratorPreview* preview;
    // The gallery may outlive this panel. It only holds a weak reference to the preview choice.
    const std::shared_ptr<unsigned> previewStyle = std::make_shared<unsigned>(0u);
    // At most one job and one pending edit. A pending edit invalidates any running result.
    std::future<Result> job;
    std::optional<std::chrono::steady_clock::time_point> pending;
    libsiedler2::Archiv current;
    std::string defaultName;
    unsigned selectedLayer = 0;
};
