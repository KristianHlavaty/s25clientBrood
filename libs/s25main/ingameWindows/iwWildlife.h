// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "IngameWindow.h"
#include <cstdint>
#include <functional>
#include <optional>

class iwWildlife final : public IngameWindow
{
public:
    using Mask = std::optional<uint32_t>;
    using Apply = std::function<void(Mask, bool, uint16_t)>;
    iwWildlife(Mask selection, unsigned defaultSet, bool rareLandBears, uint16_t extras, Apply apply);
    ~iwWildlife() override;
    void sync(Mask selection, unsigned defaultSet, bool rareLandBears, uint16_t extras);

private:
    class AnimalButton;
    void msgButtonClick(unsigned id) override;
    void refresh();
    uint32_t effectiveMask() const;

    Mask selection_;
    unsigned defaultSet_, page_;
    bool rareLandBears_;
    uint16_t extras_;
    Apply apply_;
};
