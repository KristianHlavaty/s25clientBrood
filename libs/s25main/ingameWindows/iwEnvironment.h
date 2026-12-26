// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "IngameWindow.h"
#include <functional>

class iwEnvironment final : public IngameWindow
{
public:
    // Landscape sets follow iwWildlife. Zero shows a sample outside a map lobby.
    iwEnvironment(unsigned landscapeSet, unsigned style, std::function<void(unsigned)> apply);
    void refresh(unsigned style);

private:
    void select(unsigned style);
    void msgButtonClick(unsigned id) override;
    std::function<void(unsigned)> apply_;
    unsigned landscapeSet_, style_;
};
