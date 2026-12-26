// SPDX-License-Identifier: GPL-2.0-or-later

#include "AddonBroodGraphics.h"
#include "Loader.h"
#include "Window.h"
#include "commonDefines.h"
#include "controls/ctrlTextButton.h"

namespace {
class EnvironmentGui final : public AddonGui
{
public:
    EnvironmentGui(const Addon& addon, Window& window, bool readonly)
        : AddonGui(addon, window, readonly), readonly_(readonly),
          button_(assertNonNull<ctrlTextButton>(window.addTextButton(2, DrawPoint(430, 0), Extent(220, 22), TextureColor::Green2, "",
                                                     NormalFont, _("Preview landscape graphics"))))
    {
        if(readonly)
            window.addImage(3, button_.getPos() - DrawPoint(1, 0), LOADER.getImageN("io_new", 14), _("Locked"));
    }

    void setStatus(unsigned status) override
    {
        style_ = environment::resolve(status, 0);
        const std::string action = readonly_ ? _("View") : _("Configure");
        button_.setText(action + " - " + AddonBroodGraphics::styleName(style_));
    }

    unsigned getStatus() const override { return style_; }

private:
    unsigned style_ = environment::classic;
    const bool readonly_;
    ctrlTextButton& button_;
};
} // namespace

const char* AddonBroodGraphics::styleName(unsigned style)
{
    switch(style)
    {
        case environment::brood: return _("Brood");
        case environment::zerus: return _("Jungle");
        default: return _("Classic");
    }
}

std::unique_ptr<AddonGui> AddonBroodGraphics::createGui(Window& window, bool readonly) const
{
    return std::make_unique<EnvironmentGui>(*this, window, readonly);
}
