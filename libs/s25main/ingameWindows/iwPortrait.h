// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "IngameWindow.h"
#include <functional>

class iwPortrait final : public IngameWindow
{
public:
    iwPortrait(unsigned current, std::function<void(unsigned)> onSelect);

private:
    bool msgMouseMove(const MouseCoords& mc) override;
    void msgButtonClick(unsigned id) override;

    const unsigned current_;
    std::function<void(unsigned)> onSelect_;
};
