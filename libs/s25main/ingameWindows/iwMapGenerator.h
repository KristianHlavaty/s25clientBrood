// Copyright (C) 2005 - 2022 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "IngameWindow.h"
#include "mapGenerator/MapSettings.h"
#include <boost/filesystem/path.hpp>
#include <functional>
#include <memory>

struct WorldDescription;
class ctrlMapWorkshop;

/// Window to configure parameters used for random map generation
class iwMapGenerator : public IngameWindow
{
public:
    enum
    {
        ID_btBack,
        ID_btApply,
        ID_txtLandscape,
        ID_txtGold,
        ID_txtIron,
        ID_txtCoal,
        ID_txtGranite,
        ID_txtRivers,
        ID_txtMountainDist,
        ID_txtTrees,
        ID_txtStonePiles,
        ID_txtIslands,
        ID_cbNumPlayers,
        ID_txtMapStyle,
        ID_cbMapStyle,
        ID_txtMapSize,
        ID_txtMapSizeX,
        ID_cbMapSizeX,
        ID_cbMapSizeY,
        ID_cbMapType,
        ID_pgGoldRatio,
        ID_pgIronRatio,
        ID_pgCoalRatio,
        ID_pgGraniteRatio,
        ID_pgRivers,
        ID_cbMountainDist,
        ID_pgTrees,
        ID_pgStonePiles,
        ID_cbIslands,
        ID_btV2,
        ID_workshop
    };

    using SavedCallback = std::function<void(const boost::filesystem::path&)>;
    explicit iwMapGenerator(rttr::mapGenerator::MapSettings& settings, SavedCallback onSaved = {});

    void msgButtonClick(unsigned ctrl_id) override;

    void msgProgressChange(unsigned, unsigned short) override;
    void msgComboSelectItem(unsigned, unsigned) override;
    rttr::mapGenerator::MapSettings readSettings() const;
    void mapSaved(const boost::filesystem::path& path);

private:
    rttr::mapGenerator::MapSettings& mapSettings;
    SavedCallback onSaved;
    std::shared_ptr<WorldDescription> world;
    ctrlMapWorkshop* workshop = nullptr;
    void toggleWorkshop();

    /// Reset the UI to the values of @ref mapSettings
    void reset();
};
