// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "AddonBool.h"
#include "mygettext/mygettext.h"

class AddonBroodGraphics : public AddonBool
{
public:
    AddonBroodGraphics()
        : AddonBool(AddonId::BROOD_GRAPHICS, AddonGroup::GamePlay, _("Brood environment graphics"),
                    _("Use Brood artwork on Greenland, Wasteland and Winter maps for all players. Game rules stay the same."))
    {}
};
