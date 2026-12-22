// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "iwPortrait.h"
#include "Loader.h"
#include "controls/ctrlBaseText.h"
#include "controls/ctrlImageButton.h"
#include "gameData/PortraitConsts.h"
#include <utility>

namespace {
void showName(Window& picker, unsigned id)
{
    auto* label = picker.getCtrl<ctrlBaseText>(Portraits.size());
    const auto* name = _(Portraits[id].name);
    if(label->getText() != name)
        label->setText(name);
}

class PortraitButton final : public ctrlImageButton
{
public:
    using ctrlImageButton::ctrlImageButton;

    bool msgMouseMove(const MouseCoords& mc) override
    {
        const bool hovered = ctrlImageButton::msgMouseMove(mc);
        if(hovered)
            showName(*getParent(), getID());
        return hovered;
    }
};
} // namespace

iwPortrait::iwPortrait(unsigned current, std::function<void(unsigned)> onSelect)
    : IngameWindow(CGI_PORTRAIT, posCenter, Extent(280, 280), _("Choose portrait"),
                   LOADER.getImageN("resource", 41), true),
      current_(current), onSelect_(std::move(onSelect))
{
    constexpr unsigned columns = 4;
    constexpr unsigned rows = (Portraits.size() + columns - 1) / columns;
    const Extent cell(64, 54);
    const Extent grid = cell * Extent(columns, rows);
    setIwSize(grid + Extent(16, 44));
    moveToCenter();

    for(unsigned i = 0; i < Portraits.size(); ++i)
    {
        const auto& portrait = Portraits[i];
        const DrawPoint pos(contentOffset + Extent(10, 10) + cell * Extent(i % columns, i / columns));
        const auto color = i == current ? TextureColor::Green2 : TextureColor::Grey;
        auto* button = addCtrl(std::make_unique<PortraitButton>(
          this, i, pos, cell - Extent(4, 4), color, LOADER.getTextureN(portrait.resourceId, portrait.resourceIndex), ""));
        button->setChecked(i == current);
        button->setIlluminated(i == current);
    }
    addTextDeepening(Portraits.size(), DrawPoint(contentOffset + Extent(10, grid.y + 12)), Extent(grid.x - 4, 22),
                     TextureColor::Grey, _(Portraits[current].name), NormalFont, COLOR_YELLOW);
}

bool iwPortrait::msgMouseMove(const MouseCoords& mc)
{
    // The window receives moves only when no portrait handled them.
    showName(*this, current_);
    return IngameWindow::msgMouseMove(mc);
}

void iwPortrait::msgButtonClick(unsigned id)
{
    if(shouldBeClosed() || id >= Portraits.size())
        return;
    close();
    if(id != current_)
        onSelect_(id);
}
