// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <cmath>

#include "Loader.h"
#include "gameData/BuildingConsts.h"

inline void drawBuildingSite(DrawPoint pos, Nation nation, BuildingType type, unsigned progress, unsigned color = 0xFFFFFFFF)
{
    const auto cost = BUILDING_COSTS[type];
    const unsigned frameSteps = cost.boards * (cost.stones ? 8u : 4u);
    const unsigned shellSteps = cost.stones ? cost.stones * 8u : frameSteps;
    auto& sprites = LOADER.building_cache[nation][type];
    if(progress <= frameSteps)
    {
        sprites.skeleton.drawPercent(pos, progress * 100 / frameSteps, color);
        return;
    }

    const unsigned percent = (progress - frameSteps) * 100 / shellSteps;
    if(nation == Nation::BroodSwarm && type == BuildingType::Bakery && !LOADER.broodBakeryShell.empty())
    {
        // Replace the frame from the ground up. Clip its shadow too, so no
        // part of the unfinished facade survives under the completed walls.
        auto& shell = LOADER.broodBakeryShell;
        auto& frame = sprites.skeleton;
        const int boundary = int(std::round(shell.getSize().y * (1 - percent / 100.f))) - shell.getOrigin().y;
        const int height = std::clamp(boundary + frame.getOrigin().y, 0, int(frame.getSize().y));
        if(height > 0 && percent < 100)
        {
            const int width = frame.getSize().x;
            frame.drawRect(Rect(pos.x, pos.y, width, height), Rect(0, 0, width, height), color);
        }
        shell.drawPercent(pos, percent, color);
    } else
    {
        sprites.skeleton.drawFull(pos, color);
        sprites.building.drawPercent(pos, percent, color);
    }
}
