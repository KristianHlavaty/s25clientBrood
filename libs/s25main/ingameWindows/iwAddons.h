// Copyright (C) 2005 - 2021 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "IngameWindow.h"
#include "addons/const_addons.h"
#include <cstdint>
#include <map>
#include <optional>
#include <memory>
#include <vector>

class AddonGui;
class GlobalGameSettings;
struct MouseCoords;

enum class AddonChangeAllowed
{
    All,
    WhitelistOnly,
    None,
    AllAndSaveToConfig
};

class iwAddons : public IngameWindow
{
public:
    iwAddons(GlobalGameSettings& ggs, Window* parent = nullptr,
             AddonChangeAllowed policy = AddonChangeAllowed::AllAndSaveToConfig,
             std::vector<AddonId> whitelistedAddons = {});
    ~iwAddons() override;

    void close() override;
    /// Only new match lobbies have a landscape and per-match wildlife settings.
    void enableWildlife(unsigned landscapeSet, bool editable);

protected:
    void msgGroupButtonClick(unsigned group_id, unsigned ctrl_id) override;
    void msgPaintBefore() override;
    void msgButtonClick(unsigned ctrl_id) override;
    void msgOptionGroupChange(unsigned ctrl_id, unsigned selection) override;
    void msgScrollChange(unsigned ctrl_id, unsigned short position) override;
    bool msgWheelUp(const MouseCoords& mc) override;
    bool msgWheelDown(const MouseCoords& mc) override;

private:
    /// settings we edit in this window
    GlobalGameSettings& ggs;
    AddonChangeAllowed policy_;
    std::vector<AddonId> whitelistedAddons_;
    std::vector<std::unique_ptr<AddonGui>> addonGuis_;

    std::optional<unsigned> landscapeSet_;
    std::optional<uint32_t> wildlifeMask_;
    uint16_t extraWildlifeMask_ = 0;
    bool rareLandBears_ = false;
    bool editWildlife_ = false;
    unsigned wildlifeIndex_ = 0;
    AddonGui* environmentGui_ = nullptr;
    AddonGui* spawnRateGui_ = nullptr;
    void updateWildlifeButton();

    /// Aktualisiert die Addons, die angezeigt werden sollen
    void updateView(AddonGroup selection);
    bool isReadOnly(AddonId) const;
    void applyAddonStates(const std::map<unsigned, unsigned>& states);
};
