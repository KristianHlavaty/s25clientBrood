// SPDX-License-Identifier: GPL-2.0-or-later

#include "iwEnvironment.h"
#include "Loader.h"
#include "addons/AddonBroodGraphics.h"
#include "controls/ctrlButton.h"
#include "controls/ctrlTextButton.h"
#include "ogl/glArchivItem_Bitmap.h"
#include "ogl/glFont.h"
#include "mygettext/mygettext.h"
#include <array>
#include <utility>

namespace {
constexpr unsigned use = 2, back = 3, landscapeLabel = 5;
constexpr std::array<unsigned, environment::count> tileIds = {0, 1, 4};
constexpr std::array landscapes = {gettext_noop("Greenland sample"), gettext_noop("Greenland"),
                                   gettext_noop("Wasteland"), gettext_noop("Winter")};
constexpr ResourceId atlas("env_gallery");
constexpr ResourceId zerusPreview("env_zerus");

class EnvironmentTile final : public ctrlButton
{
public:
    EnvironmentTile(Window* parent, unsigned style, DrawPoint pos, glArchivItem_Bitmap* image, DrawPoint offset)
        : ctrlButton(parent, tileIds[style], pos, Extent(294, 214), TextureColor::Grey, ""), image_(image),
          offset_(offset), style_(style)
    {}

private:
    void drawContent() const override
    {
        const auto pos = getDrawPos();
        const auto center = FontStyle::CENTER | FontStyle::VCENTER;
        drawRectangle(Rect(pos + DrawPoint(5, 5), Extent(284, 178)), getCheck() ? COLOR_YELLOW : 0xFF20201C);
        if(image_)
            image_->drawPart(Rect(pos + DrawPoint(7, 7), Extent(280, 174)), offset_);
        else
            NormalFont->draw(pos + DrawPoint(147, 94), _("Preview unavailable"), center, getCheck() ? COLOR_BLACK : COLOR_WHITE);
        NormalFont->draw(pos + DrawPoint(147, 197), AddonBroodGraphics::styleName(style_), center,
                         getCheck() ? COLOR_YELLOW : COLOR_WHITE);
    }

    glArchivItem_Bitmap* image_;
    DrawPoint offset_;
    unsigned style_;
};
} // namespace

iwEnvironment::iwEnvironment(unsigned landscapeSet, unsigned style, std::function<void(unsigned)> apply)
    : IngameWindow(CGI_ENVIRONMENT, posCenter, Extent(640, 350), _("Environment graphics"),
                   LOADER.getImageN("resource", 41), true), apply_(std::move(apply)), landscapeSet_(landscapeSet),
      style_(environment::resolve(style, landscapeSet))
{
    const bool showZerus = environment::resolve(environment::zerus, landscapeSet_) == environment::zerus;
    const int actionsY = showZerus ? 488 : 266;
    setIwSize(Extent(620, actionsY + 40));
    moveToCenter();
    const DrawPoint origin(contentOffset);
    const unsigned sample = landscapeSet_ < landscapes.size() ? landscapeSet_ : 0;
    addTextDeepening(landscapeLabel, origin + DrawPoint(12, 10), Extent(596, 24), TextureColor::Grey,
                     _(landscapes[sample]), NormalFont, COLOR_YELLOW);

    // Load only cached thumbnails. Never swap live terrain resources for previews.
    auto* image = LOADER.load(atlas) ? LOADER.getImageN(atlas, 0) : nullptr;
    for(unsigned i = 0; i < 2; ++i)
    {
        const DrawPoint offset(i * 280, sample ? (sample - 1) * 174 : 0);
        auto* tile = addCtrl(std::make_unique<EnvironmentTile>(this, i, origin + DrawPoint(12 + i * 302, 42),
                                                             image, offset));
        tile->setEnabled(bool(apply_));
    }
    if(showZerus)
    {
        auto* jungle = LOADER.load(zerusPreview) ? LOADER.getImageN(zerusPreview, 0) : nullptr;
        auto* tile = addCtrl(std::make_unique<EnvironmentTile>(this, environment::zerus, origin + DrawPoint(163, 264),
                                                             jungle, DrawPoint(0, 0)));
        tile->setEnabled(bool(apply_));
        tile->setTooltip(_("Greenland only. Uses Jungle wildlife unless customized."));
    }
    if(apply_)
        addTextButton(use, origin + DrawPoint(314, actionsY), Extent(146, 28), TextureColor::Green2, _("Use selection"),
                      NormalFont);
    addTextButton(back, origin + DrawPoint(apply_ ? 160 : 237, actionsY), Extent(146, 28), TextureColor::Red1,
                  apply_ ? _("Back") : _("Close"), NormalFont);
    select(style_);
}

void iwEnvironment::select(unsigned style)
{
    style_ = style;
    for(unsigned i = 0; i < tileIds.size(); ++i)
    {
        auto* tile = getCtrl<ctrlButton>(tileIds[i]);
        if(!tile)
            continue;
        tile->setChecked(i == style_);
        tile->setTexture(i == style_ ? TextureColor::Green2 : TextureColor::Grey);
    }
}

void iwEnvironment::refresh(unsigned style)
{
    const auto resolved = environment::resolve(style, landscapeSet_);
    if(!apply_ && resolved != style_)
        select(resolved);
}

void iwEnvironment::msgButtonClick(unsigned id)
{
    if(shouldBeClosed())
        return;
    if(id == back)
        close();
    else if(apply_ && id == use)
    {
        close();
        apply_(style_);
    } else if(apply_)
    {
        for(unsigned i = 0; i < tileIds.size(); ++i)
            if(id == tileIds[i] && getCtrl<ctrlButton>(id))
                select(i);
    }
}
