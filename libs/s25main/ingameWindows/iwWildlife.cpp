// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "iwWildlife.h"
#include "Loader.h"
#include "controls/ctrlBaseText.h"
#include "controls/ctrlButton.h"
#include "controls/ctrlTextButton.h"
#include "drivers/VideoDriverWrapper.h"
#include "ogl/glArchivItem_Bitmap.h"
#include "ogl/glFont.h"
#include "gameData/Wildlife.h"
#include "mygettext/mygettext.h"
#include <array>
#include <bitset>
#include <random>
#include <utility>

namespace {
constexpr unsigned tab = 8, defaults = 12, all = 13, clear = 14, randomize = 15, apply = 16, cancel = 17, status = 18;
constexpr unsigned bears = 20;
constexpr std::array sets = {gettext_noop("Original"), gettext_noop("Greenland"), gettext_noop("Wasteland"),
                             gettext_noop("Winter")};
constexpr const char* names[4][8] = {
  {gettext_noop("Polar bear"), gettext_noop("White rabbit"), gettext_noop("Grey rabbit"), gettext_noop("Fox"),
   gettext_noop("Stag"), gettext_noop("Deer"), gettext_noop("Duck"), gettext_noop("Sheep")},
  {"Horn Bastion", "Ghost Whisker", "Ember Toad", "Reef Sail", "Coral Buck", "Copper Crane", "Lantern Float", "Moss Shag"},
  {"Husk Crusher", "Moon Spring", "Brood Bulb", "Vane Stalker", "Stilt Harvester", "Velvet Grazer", "Hookbill", "Furnace Slug"},
  {"Feathered Ice T. rex", "Lantern Mouse", "Frost Ant", "Crest Roadrunner", "Hoarfrost Elk", "Rose Flamingo",
   "Ribbon Neck", "Masked Raccoon"}};

uint32_t bit(unsigned set, unsigned animal)
{
    return wildlife::bit(static_cast<Species>(animal), set);
}
} // namespace

class iwWildlife::AnimalButton final : public ctrlButton
{
public:
    AnimalButton(iwWildlife& picker, unsigned id, DrawPoint pos)
        : ctrlButton(&picker, id, pos, Extent(146, 112), TextureColor::Grey, ""), picker_(picker)
    {}

private:
    void drawContent() const override
    {
        const auto species = static_cast<Species>(getID());
        const auto page = picker_.page_;
        const auto pos = getDrawPos();
        const unsigned frame = state == ButtonState::Hover ? (VIDEODRIVER.getTickCount() / 120) % 8 : 0;
        const bool hover = state == ButtonState::Hover;
        drawRectangle(Rect(pos + DrawPoint(4, 4), Extent(138, 72)),
                      getCheck() ? (hover ? 0xFF365644 : 0xFF264235) : (hover ? 0xFF505056 : 0xFF38383D));
        if(auto* image = LOADER.getWildlifePreview(page, species, frame))
        {
            // Fixed offsets keep each 64px atlas cell centered across all eight walking frames.
            constexpr int centerY[3][8] = {{43, 44, 44, 43, 37, 41, 45, 43},
                                           {41, 44, 44, 43, 38, 40, 43, 44},
                                           {41, 44, 44, 40, 38, 41, 43, 42}};
            const auto size = image->getSize();
            const int midY = page ? centerY[page - 1][getID()] * 2 : static_cast<int>(size.y);
            // Bitmap drawing subtracts its unscaled origin even for a scaled destination.
            const DrawPoint topLeft = pos + DrawPoint(73 - static_cast<int>(size.x), 40 - midY);
            image->draw(Rect(topLeft + image->getOrigin(), size * 2u), Rect(DrawPoint(0, 0), size));
        }
        if(getCheck())
            LOADER.getImageN("io", 32)->drawFull(pos + DrawPoint(16, 16));
        SmallFont->draw(pos + DrawPoint(73, 84), _(names[page][getID()]), FontStyle::CENTER | FontStyle::VCENTER,
                        getCheck() ? COLOR_YELLOW : COLOR_WHITE, 138);
        const auto* habitat = species == Species::Duck ? _("Water") : _("Land");
        if(species == Species::PolarBear)
            habitat = picker_.rareLandBears_ && getCheck() ? _("Snow + rare land") : _("Snow");
        SmallFont->draw(pos + DrawPoint(73, 99), habitat, FontStyle::CENTER | FontStyle::VCENTER, COLOR_GREY, 138);
    }

    iwWildlife& picker_;
};

iwWildlife::iwWildlife(Mask selection, unsigned defaultSet, bool rareLandBears, Apply onApply)
    : IngameWindow(CGI_WILDLIFE, posCenter, Extent(640, 380), _("Animals"), LOADER.getImageN("resource", 41), true),
      selection_(selection), defaultSet_(defaultSet), page_(defaultSet), rareLandBears_(rareLandBears),
      apply_(std::move(onApply))
{
    if(selection_ && *selection_)
    {
        page_ = 0;
        while((*selection_ & (0xFFu << (8 * page_))) == 0)
            ++page_;
    }
    setIwSize(Extent(620, 390));
    moveToCenter();
    const DrawPoint origin(contentOffset);
    for(unsigned i = 0; i < 4; ++i)
        addTextButton(tab + i, origin + DrawPoint(12 + i * 150, 10), Extent(146, 26), TextureColor::Grey, "", NormalFont);
    for(unsigned i = 0; i < 8; ++i)
        addCtrl(std::make_unique<AnimalButton>(*this, i, origin + DrawPoint(12 + (i % 4) * 150, 42 + (i / 4) * 116)));
    addTextDeepening(status, origin + DrawPoint(12, 276), Extent(386, 26), TextureColor::Grey, "", NormalFont, COLOR_YELLOW);
    addTextButton(bears, origin + DrawPoint(402, 276), Extent(206, 26), TextureColor::Grey, "", NormalFont);
    if(apply_)
    {
        const std::array actions = {_("Default"), _("Select all"), _("Clear"), _("Randomize")};
        for(unsigned i = 0; i < actions.size(); ++i)
            addTextButton(defaults + i, origin + DrawPoint(12 + i * 150, 310), Extent(146, 26), TextureColor::Grey,
                          actions[i], NormalFont);
        addTextButton(apply, origin + DrawPoint(312, 350), Extent(146, 28), TextureColor::Green2, _("Apply"), NormalFont);
    } else
        addText(19, origin + DrawPoint(310, 316), _("Wildlife settings are locked."), COLOR_YELLOW,
                FontStyle::CENTER, NormalFont);
    addTextButton(cancel, origin + DrawPoint(apply_ ? 162 : 237, 350), Extent(146, 28), TextureColor::Red1,
                  apply_ ? _("Cancel") : _("Close"), NormalFont);
    refresh();
}

iwWildlife::~iwWildlife()
{
    LOADER.clearWildlifePreviews();
}

uint32_t iwWildlife::effectiveMask() const
{
    return selection_.value_or(0xFFu << (8 * defaultSet_));
}

void iwWildlife::sync(Mask selection, unsigned defaultSet, bool rareLandBears)
{
    if(!apply_)
    {
        selection_ = selection;
        defaultSet_ = defaultSet;
        rareLandBears_ = rareLandBears;
        refresh();
    }
}

void iwWildlife::refresh()
{
    const uint32_t mask = effectiveMask();
    for(unsigned i = 0; i < 4; ++i)
    {
        auto* button = getCtrl<ctrlTextButton>(tab + i);
        const auto count = std::bitset<8>(mask >> (i * 8)).count();
        button->setText(std::string(_(sets[i])) + " (" + std::to_string(count) + ")");
        button->setChecked(i == page_);
        button->setTexture(i == page_ ? TextureColor::Green2 : TextureColor::Grey);
    }
    for(unsigned i = 0; i < 8; ++i)
    {
        auto* button = getCtrl<AnimalButton>(i);
        const bool selected = (mask & bit(page_, i)) != 0;
        button->setChecked(selected);
        button->setTexture(selected ? TextureColor::Green2 : TextureColor::Grey);
    }
    const bool bearSelected = wildlife::enabled(mask, Species::PolarBear);
    if(!bearSelected)
        rareLandBears_ = false;
    auto* toggle = getCtrl<ctrlTextButton>(bears);
    toggle->setEnabled(apply_ && bearSelected);
    toggle->setChecked(rareLandBears_);
    toggle->setTexture(rareLandBears_ ? TextureColor::Green2 : TextureColor::Grey);
    toggle->setText(rareLandBears_ ? _("Rare bears on land (on)") : _("Rare bears on land (off)"));
    toggle->setTooltip(bearSelected ? _("Applies to all selected polar bear variants.\n"
                                         "One per 50 starting animals, at least one where possible.\n"
                                         "2% chance per tree spawn.")
                                    : _("Select a polar bear variant first."));
    std::string text;
    if(!selection_)
        text = _("Wildlife follows the environment.");
    else if(mask == 0)
        text = _("No wildlife. Hunters have no prey.");
    else if(!rareLandBears_ && !wildlife::chooseSpecies(mask, Species::RabbitWhite, 0))
        text = _("Requires suitable snow or water.");
    else
        text = std::to_string(std::bitset<32>(mask).count()) + _(" selected. Custom wildlife.");
    getCtrl<ctrlBaseText>(status)->setText(text);
}

void iwWildlife::msgButtonClick(unsigned id)
{
    if(shouldBeClosed())
        return;
    if(id >= tab && id < defaults)
        page_ = id - tab;
    else if(id == cancel)
        return close();
    else if(!apply_)
        return;
    else if(id < tab)
        selection_ = effectiveMask() ^ bit(page_, id);
    else if(id == defaults)
    {
        selection_.reset();
        rareLandBears_ = false;
        page_ = defaultSet_;
    } else if(id == all)
        selection_ = UINT32_MAX;
    else if(id == clear)
        selection_ = 0;
    else if(id == randomize)
    {
        // Only the host rolls. Send the actual mask, never an RNG seed.
        std::mt19937 rng(std::random_device{}());
        selection_ = rng();
        if(!wildlife::chooseSpecies(*selection_, Species::RabbitWhite, 0))
            *selection_ |= wildlife::bit(Species::RabbitWhite, page_);
    } else if(id == bears && wildlife::enabled(effectiveMask(), Species::PolarBear))
        rareLandBears_ = !rareLandBears_;
    else if(id == apply)
    {
        close();
        apply_(selection_, rareLandBears_);
        return;
    }
    refresh();
}
