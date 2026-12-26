// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "iwWildlife.h"
#include "GlobalGameSettings.h"
#include "Loader.h"
#include "controls/ctrlBaseText.h"
#include "controls/ctrlButton.h"
#include "controls/ctrlTextButton.h"
#include "drivers/VideoDriverWrapper.h"
#include "ogl/glArchivItem_Bitmap.h"
#include "ogl/glFont.h"
#include "gameData/Wildlife.h"
#include "mygettext/mygettext.h"
#include <algorithm>
#include <array>
#include <bitset>
#include <random>
#include <utility>

namespace {
constexpr unsigned defaults = 12, all = 13, clear = 14, randomize = 15, apply = 16, cancel = 17, status = 18;
constexpr unsigned bears = 20, extrasTab = 21, extraFirst = 22, toggleExtras = 32;
constexpr std::array<unsigned, wildlife::setCount> tabIds = {8, 9, 10, 11, 33};
constexpr unsigned extrasPage = wildlife::firstExtra;
constexpr std::array extraNames = {gettext_noop("Whooper swan"), gettext_noop("Bull moose"), gettext_noop("Badger"),
                                   gettext_noop("Red squirrel"), gettext_noop("Grey wolf"), gettext_noop("Pheasant"),
                                   gettext_noop("European bison"), gettext_noop("Lynx"), gettext_noop("Hedgehog"),
                                   gettext_noop("Peacock")};
static_assert(extraNames.size() == wildlife::extraSpecies.size());
constexpr std::array sets = {gettext_noop("Original"), gettext_noop("Greenland"), gettext_noop("Wasteland"),
                             gettext_noop("Winter"), gettext_noop("Jungle")};
static_assert(sets.size() == tabIds.size());
constexpr const char* names[wildlife::setCount][8] = {
  {gettext_noop("Polar bear"), gettext_noop("White rabbit"), gettext_noop("Grey rabbit"), gettext_noop("Fox"),
   gettext_noop("Stag"), gettext_noop("Deer"), gettext_noop("Duck"), gettext_noop("Sheep")},
  {"Horn Bastion", "Ghost Whisker", "Ember Toad", "Reef Sail", "Coral Buck", "Copper Crane", "Lantern Float", "Moss Shag"},
  {"Husk Crusher", "Moon Spring", "Brood Bulb", "Vane Stalker", "Stilt Harvester", "Velvet Grazer", "Hookbill", "Furnace Slug"},
  {"Feathered Ice T. rex", "Lantern Mouse", "Frost Ant", "Crest Roadrunner", "Hoarfrost Elk", "Rose Flamingo",
   "Ribbon Neck", "Masked Raccoon"},
  {"Saltwater crocodile", "Sunlit tree frog", "Coconut crab", "Black panther", "Okapi", "Secretarybird",
   "Spectacled caiman", "Giant pangolin"}};

uint64_t bit(unsigned set, unsigned animal)
{
    return wildlife::bit(static_cast<Species>(animal), set);
}
} // namespace

class iwWildlife::AnimalButton final : public ctrlButton
{
public:
    AnimalButton(iwWildlife& picker, unsigned id, DrawPoint pos)
        : ctrlButton(&picker, id, pos, Extent(id >= extraFirst ? 116 : 146, 112), TextureColor::Grey, ""), picker_(picker)
    {}

private:
    void drawContent() const override
    {
        const bool extra = getID() >= extraFirst;
        const unsigned index = extra ? getID() - extraFirst : getID();
        const int center = extra ? 58 : 73;
        const unsigned width = getSize().x - 8;
        const auto page = picker_.page_;
        if(extra != (page == extrasPage))
            return;
        const auto pos = getDrawPos();
        const unsigned frame = state == ButtonState::Hover ? (VIDEODRIVER.getTickCount() / 120) % 8 : 0;
        const bool hover = state == ButtonState::Hover;
        drawRectangle(Rect(pos + DrawPoint(4, 4), Extent(width, 72)),
                      getCheck() ? (hover ? 0xFF365644 : 0xFF264235) : (hover ? 0xFF505056 : 0xFF38383D));
        if(auto* image = extra ? LOADER.getExtraWildlifePreview(index, frame)
                               : LOADER.getWildlifePreview(page, static_cast<Species>(index), frame))
        {
            // Fixed offsets keep each 64px atlas cell centered across all eight walking frames.
            constexpr int centerY[][8] = {{43, 44, 44, 43, 37, 41, 45, 43},
                                           {41, 44, 44, 43, 38, 40, 43, 44},
                                           {41, 44, 44, 40, 38, 41, 43, 42},
                                           {45, 45, 45, 44, 39, 41, 46, 43}};
            static_assert(std::size(centerY) + 1 == wildlife::setCount);
            const auto size = image->getSize();
            constexpr int extraCenterY[] = {41, 37, 44, 43, 42, 43, 42, 42, 45, 42};
            const int midY = extra ? extraCenterY[index] * 2
                                   : page ? centerY[page - 1][index] * 2 : static_cast<int>(size.y);
            // Bitmap drawing subtracts its unscaled origin even for a scaled destination.
            const DrawPoint topLeft = pos + DrawPoint(center - static_cast<int>(size.x), 40 - midY);
            image->draw(Rect(topLeft + image->getOrigin(), size * 2u), Rect(DrawPoint(0, 0), size));
        }
        if(getCheck())
            LOADER.getImageN("io", 32)->drawFull(pos + DrawPoint(16, 16));
        SmallFont->draw(pos + DrawPoint(center, 84), _(extra ? extraNames[index] : names[page][index]),
                        FontStyle::CENTER | FontStyle::VCENTER,
                        getCheck() ? COLOR_YELLOW : COLOR_WHITE, width);
        const bool water = (extra ? wildlife::extraSpecies[index] : static_cast<Species>(index)) == Species::Duck;
        const auto* habitat = water ? _("Water") : _("Land");
        if(!extra && static_cast<Species>(index) == Species::PolarBear)
        {
            if(page == wildlife::jungleSet)
                habitat = picker_.rareLandBears_ ? _("Rare land") : _("Enable rare land");
            else
                habitat = picker_.rareLandBears_ && getCheck() ? _("Snow + rare land") : _("Snow");
        }
        SmallFont->draw(pos + DrawPoint(center, 99), habitat, FontStyle::CENTER | FontStyle::VCENTER, COLOR_GREY, width);
    }

    iwWildlife& picker_;
};

iwWildlife::iwWildlife(Mask selection, unsigned defaultSet, bool rareLandBears, uint16_t extras, Apply onApply)
    : IngameWindow(CGI_WILDLIFE, posCenter, Extent(640, 380), _("Animals"), LOADER.getImageN("resource", 41), true),
      selection_(selection), defaultSet_(defaultSet), page_(defaultSet), rareLandBears_(rareLandBears),
      extras_(extras), apply_(std::move(onApply))
{
    if(selection_ && (*selection_ & wildlife::allSets))
    {
        page_ = 0;
        while((*selection_ & (uint64_t{0xFF} << (8 * page_))) == 0)
            ++page_;
    }
    if(extras_)
        page_ = extrasPage;
    setIwSize(Extent(620, 390));
    moveToCenter();
    const DrawPoint origin(contentOffset);
    for(unsigned i = 0; i <= extrasPage; ++i)
        addTextButton(i == extrasPage ? extrasTab : tabIds[i], origin + DrawPoint(12 + i * 100, 10), Extent(96, 26),
                      TextureColor::Grey, "", SmallFont);
    for(unsigned i = 0; i < extraNames.size(); ++i)
        addCtrl(std::make_unique<AnimalButton>(*this, extraFirst + i,
                                              origin + DrawPoint(12 + (i % 5) * 120, 42 + (i / 5) * 116)));
    for(unsigned i = 0; i < 8; ++i)
        addCtrl(std::make_unique<AnimalButton>(*this, i, origin + DrawPoint(12 + (i % 4) * 150, 42 + (i / 4) * 116)));
    addTextDeepening(status, origin + DrawPoint(12, 276), Extent(386, 26), TextureColor::Grey, "", NormalFont, COLOR_YELLOW);
    addTextButton(bears, origin + DrawPoint(402, 276), Extent(206, 26), TextureColor::Grey, "", NormalFont);
    addTextButton(toggleExtras, origin + DrawPoint(402, 276), Extent(206, 26), TextureColor::Grey, "", NormalFont);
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

uint64_t iwWildlife::effectiveMask() const
{
    return selection_.value_or(uint64_t{0xFF} << (8 * defaultSet_));
}

void iwWildlife::sync(Mask selection, unsigned defaultSet, bool rareLandBears, uint16_t extras)
{
    if(!apply_ && (selection_ != selection || defaultSet_ != defaultSet || rareLandBears_ != rareLandBears
                   || extras_ != extras))
    {
        extras_ = extras;
        selection_ = selection;
        defaultSet_ = defaultSet;
        rareLandBears_ = rareLandBears;
        refresh();
    }
}

void iwWildlife::refresh()
{
    const uint64_t mask = effectiveMask();
    for(unsigned i = 0; i < sets.size(); ++i)
    {
        auto* button = getCtrl<ctrlTextButton>(tabIds[i]);
        const auto count = std::bitset<8>(mask >> (i * 8)).count();
        button->setText(std::string(_(sets[i])) + " (" + std::to_string(count) + ")");
        button->setChecked(i == page_);
        button->setTexture(i == page_ ? TextureColor::Green2 : TextureColor::Grey);
    }
    const bool extra = page_ == extrasPage;
    const auto extraCount = std::bitset<10>(extras_).count();
    auto* extraTab = getCtrl<ctrlTextButton>(extrasTab);
    extraTab->setText(std::string(_("Extras")) + " (" + std::to_string(extraCount) + ")");
    extraTab->setChecked(extra);
    extraTab->setTexture(extra ? TextureColor::Green2 : TextureColor::Grey);
    for(unsigned i = 0; i < 8; ++i)
        getCtrl<AnimalButton>(i)->setVisible(!extra);
    for(unsigned i = 0; i < extraNames.size(); ++i)
        getCtrl<AnimalButton>(extraFirst + i)->setVisible(extra);
    for(unsigned i = 0; i < (extra ? extraNames.size() : 8u); ++i)
    {
        auto* button = getCtrl<AnimalButton>(extra ? extraFirst + i : i);
        const bool selected = extra ? (extras_ & (1u << i)) != 0 : (mask & bit(page_, i)) != 0;
        button->setChecked(selected);
        button->setTexture(selected ? TextureColor::Green2 : TextureColor::Grey);
    }
    const bool bearSelected = wildlife::enabled(mask, Species::PolarBear);
    if(!bearSelected)
        rareLandBears_ = false;
    auto* toggle = getCtrl<ctrlTextButton>(bears);
    toggle->setVisible(!extra);
    auto* extrasToggle = getCtrl<ctrlTextButton>(toggleExtras);
    extrasToggle->setVisible(extra);
    extrasToggle->setEnabled(bool(apply_));
    const bool full = extras_ == GlobalGameSettings::allExtraWildlife;
    extrasToggle->setText(full ? _("Clear extras") : _("Enable all extras"));
    extrasToggle->setTexture(full ? TextureColor::Green2 : TextureColor::Grey);
    toggle->setEnabled(apply_ && bearSelected);
    toggle->setChecked(rareLandBears_);
    toggle->setTexture(rareLandBears_ ? TextureColor::Green2 : TextureColor::Grey);
    const auto crocodile = wildlife::bit(Species::PolarBear, wildlife::jungleSet);
    if((mask & crocodile) && wildlife::enabled(mask & ~crocodile, Species::PolarBear))
        toggle->setText(rareLandBears_ ? _("Rare bears & crocs (on)") : _("Rare bears & crocs (off)"));
    else if(mask & crocodile)
        toggle->setText(rareLandBears_ ? _("Rare crocs on land (on)") : _("Rare crocs on land (off)"));
    else
        toggle->setText(rareLandBears_ ? _("Rare bears on land (on)") : _("Rare bears on land (off)"));
    toggle->setTooltip(bearSelected ? _("Crocodiles and polar bears normally need snow. Enable rare land spawns here.\n"
                                         "One per 50 starting animals, at least one where possible.\n"
                                         "2% chance per tree spawn.")
                                    : _("Select a polar bear variant or saltwater crocodile first."));
    std::string text;
    if(!selection_ && extras_)
        text = std::string(_("Environment + ")) + std::to_string(extraCount)
               + (extraCount == 1 ? _(" extra animal") : _(" extra animals"));
    else if(!selection_)
        text = _("Wildlife follows the environment.");
    else if(mask == 0 && !extras_)
        text = _("No wildlife. Hunters have no prey.");
    else if(!rareLandBears_ && !wildlife::chooseSpecies(mask, Species::RabbitWhite, 0, extras_))
        text = _("Requires suitable snow or water.");
    else
        text = std::to_string(std::bitset<8 * wildlife::setCount>(mask).count() + extraCount)
               + _(" selected. Custom wildlife.");
    getCtrl<ctrlBaseText>(status)->setText(text);
}

void iwWildlife::msgButtonClick(unsigned id)
{
    if(shouldBeClosed())
        return;
    const auto tab = std::find(tabIds.begin(), tabIds.end(), id);
    if(tab != tabIds.end())
        page_ = static_cast<unsigned>(tab - tabIds.begin());
    else if(id == extrasTab)
        page_ = extrasPage;
    else if(id == cancel)
        return close();
    else if(!apply_)
        return;
    else if(id == toggleExtras && page_ == extrasPage)
        extras_ = extras_ == GlobalGameSettings::allExtraWildlife ? 0 : GlobalGameSettings::allExtraWildlife;
    else if(id >= extraFirst && id < extraFirst + extraNames.size() && page_ == extrasPage)
        extras_ ^= static_cast<uint16_t>(1u << (id - extraFirst));
    else if(id < 8 && page_ != extrasPage)
        selection_ = effectiveMask() ^ bit(page_, id);
    else if(id == defaults)
    {
        selection_.reset();
        extras_ = 0;
        rareLandBears_ = false;
        page_ = defaultSet_;
    } else if(id == all)
    {
        selection_ = wildlife::allSets;
        extras_ = GlobalGameSettings::allExtraWildlife;
    } else if(id == clear)
    {
        selection_ = 0;
        extras_ = 0;
    } else if(id == randomize)
    {
        // Only the host rolls. Send the actual mask, never an RNG seed.
        std::mt19937_64 rng(std::random_device{}());
        selection_ = rng() & wildlife::allSets;
        extras_ = static_cast<uint16_t>(rng() & GlobalGameSettings::allExtraWildlife);
        if(!wildlife::chooseSpecies(*selection_, Species::RabbitWhite, 0))
            *selection_ |= wildlife::bit(Species::RabbitWhite, page_ == extrasPage ? defaultSet_ : page_);
    } else if(id == bears && page_ != extrasPage && wildlife::enabled(effectiveMask(), Species::PolarBear))
        rareLandBears_ = !rareLandBears_;
    else if(id == apply)
    {
        close();
        apply_(selection_, rareLandBears_, extras_);
        return;
    }
    refresh();
}
