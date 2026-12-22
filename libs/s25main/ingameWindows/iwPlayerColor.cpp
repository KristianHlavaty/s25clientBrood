// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "iwPlayerColor.h"
#include "GameLobby.h"
#include "JoinPlayerInfo.h"
#include "Loader.h"
#include "controls/ctrlBaseText.h"
#include "controls/ctrlColorButton.h"
#include "libsiedler2/PixelBufferBGRA.h"
#include "mygettext/mygettext.h"
#include "s25util/colors.h"
#include <algorithm>
#include <array>
#include <utility>

namespace {
constexpr std::array names = {gettext_noop("Blue"),   gettext_noop("Yellow"), gettext_noop("Red"),
                              gettext_noop("Lilac"),  gettext_noop("Black"),  gettext_noop("Green"),
                              gettext_noop("Orange"), gettext_noop("Cyan"),   gettext_noop("White"),
                              gettext_noop("Brown"),  gettext_noop("Purple")};
static_assert(names.size() == PLAYER_COLORS.size());
constexpr unsigned labelId = PLAYER_COLORS.size();
} // namespace

class iwPlayerColor::Swatch final : public ctrlColorButton
{
public:
    Swatch(iwPlayerColor& picker, unsigned id, DrawPoint pos, Extent size)
        : ctrlColorButton(&picker, id, pos, size, TextureColor::Grey, PLAYER_COLORS[id], ""), picker_(picker)
    {}

    bool msgMouseMove(const MouseCoords& mc) override
    {
        const bool over = ctrlColorButton::msgMouseMove(mc) || (!getEnabled() && isMouseOver(mc));
        if(over && picker_.hovered_ != getID())
        {
            picker_.hovered_ = getID();
            picker_.showColor(getID());
        }
        return over;
    }

private:
    void drawContent() const override
    {
        ctrlColorButton::drawContent();
        if(!getEnabled())
        {
            auto& mark = picker_.takenMark_;
            mark.drawFull(getDrawPos() + (getSize() - mark.getSize()) / 2);
        }
    }

    iwPlayerColor& picker_;
};

iwPlayerColor::iwPlayerColor(const GameLobby& lobby, unsigned row, std::function<void(unsigned)> onSelect)
    : IngameWindow(CGI_PLAYER_COLOR, posCenter, Extent(268, 208), _("Choose player color"),
                   LOADER.getImageN("resource", 41), true),
      lobby_(lobby), row_(row), onSelect_(std::move(onSelect))
{
    // Mirror one quadrant to keep the diagonals and their intersection pixel-aligned.
    // All disabled swatches share this one texture for the lifetime of the picker.
    constexpr std::array quadrant = {"01110000", "13331000", "13333100", "12333310",
                                     "01233331", "00123333", "00012333", "00001233"};
    constexpr std::array palette = {0x00000000u, 0xFF17151Au, 0xFFADA493u, 0xFFFFF3D6u};
    constexpr unsigned size = 2 * quadrant.size();
    libsiedler2::PixelBufferBGRA pixels(size, size);
    for(unsigned y = 0; y < size; ++y)
    {
        for(unsigned x = 0; x < size; ++x)
        {
            const auto code = quadrant[std::min(y, size - 1 - y)][std::min(x, size - 1 - x)];
            pixels.set(x, y, libsiedler2::ColorBGRA(palette[code - '0']));
        }
    }
    takenMark_.create(pixels);

    constexpr unsigned columns = 4;
    constexpr unsigned rows = (PLAYER_COLORS.size() + columns - 1) / columns;
    const Extent cell(60, 42);
    const Extent grid = cell * Extent(columns, rows);
    setIwSize(grid + Extent(16, 44));
    moveToCenter();
    for(unsigned i = 0; i < PLAYER_COLORS.size(); ++i)
    {
        const unsigned offset = i / columns == rows - 1 ? (columns * rows - PLAYER_COLORS.size()) * cell.x / 2 : 0;
        const DrawPoint pos(contentOffset + Extent(10 + offset, 10) + cell * Extent(i % columns, i / columns));
        auto* button = addCtrl(std::make_unique<Swatch>(*this, i, pos, cell - Extent(4, 4)));
        button->setChecked(PLAYER_COLORS[i] == lobby_.getPlayer(row_).color);
    }
    addTextDeepening(labelId, DrawPoint(contentOffset + Extent(10, grid.y + 12)), Extent(grid.x - 4, 22),
                     TextureColor::Grey, _("Choose a color"), NormalFont, COLOR_YELLOW);
    refresh();
}

bool iwPlayerColor::taken(unsigned color) const
{
    for(unsigned i = 0; i < lobby_.getNumPlayers(); ++i)
    {
        const auto& other = lobby_.getPlayer(i);
        if(i != row_ && other.isUsed() && other.color == color)
            return true;
    }
    return false;
}

void iwPlayerColor::showColor(unsigned id)
{
    std::string text = _(names[id]);
    if(!getCtrl<Swatch>(id)->getEnabled())
        text += std::string(" - ") + _("Taken");
    else if(getCtrl<Swatch>(id)->getCheck())
        text += std::string(" - ") + _("Current");
    getCtrl<ctrlBaseText>(labelId)->setText(text);
}

bool iwPlayerColor::msgMouseMove(const MouseCoords& mc)
{
    if(hovered_)
    {
        hovered_.reset();
        getCtrl<ctrlBaseText>(labelId)->setText(_("Choose a color"));
    }
    return IngameWindow::msgMouseMove(mc);
}

void iwPlayerColor::refresh()
{
    for(unsigned i = 0; i < PLAYER_COLORS.size(); ++i)
    {
        auto* button = getCtrl<Swatch>(i);
        const bool enabled = !taken(PLAYER_COLORS[i]);
        if(button->getEnabled() != enabled)
        {
            button->setEnabled(enabled);
            if(hovered_ == i)
                showColor(i);
        }
    }
}

void iwPlayerColor::msgPaintBefore()
{
    IngameWindow::msgPaintBefore();
    refresh();
}

void iwPlayerColor::msgButtonClick(unsigned id)
{
    if(shouldBeClosed() || id >= PLAYER_COLORS.size())
        return;
    const unsigned color = PLAYER_COLORS[id];
    if(taken(color))
        return;
    close();
    if(color != lobby_.getPlayer(row_).color)
        onSelect_(color);
}
