// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "Addon.h"
#include "gameData/EnvironmentStyle.h"
#include "mygettext/mygettext.h"

class AddonBroodGraphics : public Addon
{
public:
    AddonBroodGraphics()
        : Addon(AddonId::BROOD_GRAPHICS, AddonGroup::GamePlay, _("Environment graphics"),
                _("Choose the landscape artwork for all players. Jungle is available on Greenland only. Custom wildlife selections take priority."),
                environment::classic)
    {}

    unsigned getNumOptions() const override { return environment::count; }
    static const char* styleName(unsigned style);
    std::unique_ptr<AddonGui> createGui(Window& window, bool readonly) const override;
};
