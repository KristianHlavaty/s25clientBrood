// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "IngameWindow.h"
#include "ogl/glArchivItem_Bitmap_Raw.h"
#include <functional>
#include <optional>

class GameLobby;

class iwPlayerColor final : public IngameWindow
{
public:
    iwPlayerColor(const GameLobby& lobby, unsigned row, std::function<void(unsigned)> onSelect);

private:
    class Swatch;
    void msgButtonClick(unsigned id) override;
    void msgPaintBefore() override;
    bool msgMouseMove(const MouseCoords& mc) override;
    void refresh();
    void showColor(unsigned id);
    bool taken(unsigned color) const;

    glArchivItem_Bitmap_Raw takenMark_;
    const GameLobby& lobby_;
    const unsigned row_;
    std::function<void(unsigned)> onSelect_;
    std::optional<unsigned> hovered_;
};
