// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "iwAddons.h"
#include "GlobalGameSettings.h"
#include "Loader.h"
#include "WindowManager.h"
#include "addons/Addon.h"
#include "commonDefines.h"
#include "controls/ctrlGroup.h"
#include "controls/ctrlTextButton.h"
#include "controls/ctrlOptionGroup.h"
#include "controls/ctrlScrollBar.h"
#include "helpers/containerUtils.h"
#include "iwAddonPresets.h"
#include "iwEnvironment.h"
#include "iwWildlife.h"
#include "gameData/EnvironmentStyle.h"
#include "gameData/Wildlife.h"
#include "gameData/const_gui_ids.h"
#include "s25util/colors.h"
#include <bitset>
#include <functional>
#include <utility>

namespace {
enum
{
    ID_txtAddFeatures,
    ID_btApply,
    ID_btAbort,
    ID_btS2Defaults,
    ID_btSavePreset,
    ID_btLoadPreset,
    ID_grpAddonGroup,
    ID_scroll,
    ID_grpWildlife,
    ID_grpAddonsStart
};
/// Breite der Scrollbar
constexpr unsigned SCROLLBAR_WIDTH = 20;
constexpr unsigned AddonGuiLineHeight = 30;

} // namespace

iwAddons::iwAddons(GlobalGameSettings& ggs, Window* parent, AddonChangeAllowed policy,
                   std::vector<AddonId> whitelistedAddons)
    : IngameWindow(CGI_ADDONS, IngameWindow::posLastOrCenter, Extent(700, 530), _("Addon Settings"),
                   LOADER.getImageN("resource", 41), true, CloseBehavior::Custom, parent),
      ggs(ggs), policy_(policy), whitelistedAddons_(std::move(whitelistedAddons))
{
    addText(ID_txtAddFeatures, DrawPoint(20, 30), _("Additional features:"), COLOR_YELLOW, FontStyle{}, NormalFont);

    Extent btSize(200, 22);
    if(policy != AddonChangeAllowed::None)
    {
        addTextButton(ID_btSavePreset, DrawPoint(20, getSize().y - 70), btSize, TextureColor::Green2, _("Save"),
                      NormalFont, _("Save Addon Preset"));
        addTextButton(ID_btLoadPreset, DrawPoint(250, getSize().y - 70), btSize, TextureColor::Green2, _("Load"),
                      NormalFont, _("Load Addon Preset"));
        addTextButton(ID_btS2Defaults, DrawPoint(480, getSize().y - 70), btSize, TextureColor::Grey, _("Default"),
                      NormalFont, _("Use S2 Defaults"));
        addTextButton(ID_btApply, DrawPoint(20, getSize().y - 40), btSize, TextureColor::Green2, _("Apply"), NormalFont,
                      _("Apply Changes"));
    }

    addTextButton(ID_btAbort, DrawPoint(250, getSize().y - 40), btSize, TextureColor::Red1, _("Abort"), NormalFont,
                  _("Close Without Saving"));

    // Kategorien
    ctrlOptionGroup* optiongroup = addOptionGroup(ID_grpAddonGroup, GroupSelectType::Check);
    btSize = Extent(120, 22);
    // "Alle"
    optiongroup->addTextButton(static_cast<unsigned>(AddonGroup::All), DrawPoint(20, 50), btSize, TextureColor::Green2,
                               _("All"), NormalFont);
    // "Militär"
    optiongroup->addTextButton(static_cast<unsigned>(AddonGroup::Military), DrawPoint(150, 50), btSize,
                               TextureColor::Green2, _("Military"), NormalFont);
    // "Wirtschaft"
    optiongroup->addTextButton(static_cast<unsigned>(AddonGroup::Economy), DrawPoint(290, 50), btSize,
                               TextureColor::Green2, _("Economy"), NormalFont);
    // "Spielverhalten"
    optiongroup->addTextButton(static_cast<unsigned>(AddonGroup::GamePlay), DrawPoint(430, 50), btSize,
                               TextureColor::Green2, _("Gameplay"), NormalFont);
    // "Sonstiges"
    optiongroup->addTextButton(static_cast<unsigned>(AddonGroup::Other), DrawPoint(560, 50), btSize,
                               TextureColor::Green2, _("Other"), NormalFont);

    ctrlScrollBar* scrollbar =
      addScrollBar(ID_scroll, DrawPoint(getSize().x - SCROLLBAR_WIDTH - 20, 90),
                   Extent(SCROLLBAR_WIDTH, getSize().y - 170), SCROLLBAR_WIDTH, TextureColor::Green2, 1);
    scrollbar->setPageSize(scrollbar->getSize().y / AddonGuiLineHeight);

    for(unsigned i = 0; i < ggs.getNumAddons(); ++i)
    {
        const unsigned id = ID_grpAddonsStart + i;
        const Addon& addon = assertNonNull(ggs.getAddon(i));
        addonGuis_.emplace_back(addon.createGui(*addGroup(id), isReadOnly(addon.getId())));
        auto& gui = *addonGuis_.back();
        gui.setStatus(ggs.getSelection(addon.getId()));
        if(addon.getId() == AddonId::BROOD_GRAPHICS)
            environmentGui_ = &gui;
        else if(addon.getId() == AddonId::MORE_ANIMALS)
            spawnRateGui_ = &gui;
    }

    optiongroup->setSelection(static_cast<unsigned>(AddonGroup::All), true);
}

iwAddons::~iwAddons() = default;

void iwAddons::enableWildlife(unsigned landscapeSet, bool editable)
{
    landscapeSet_ = landscapeSet;
    if(environmentGui_)
        environmentGui_->setStatus(environment::resolve(environmentGui_->getStatus(), landscapeSet));
    editWildlife_ = editable && policy_ == AddonChangeAllowed::All;
    extraWildlifeMask_ = ggs.extraWildlifeMask;
    wildlifeMask_ = ggs.wildlifeMask;
    rareLandBears_ = ggs.rareLandBears;
    // Match GlobalGameSettings::registerAddon, which sorts the translated names.
    const std::string label = _("Wildlife selection");
    wildlifeIndex_ = 0;
    while(wildlifeIndex_ < addonGuis_.size() && addonGuis_[wildlifeIndex_]->getAddon().getName() <= label)
        ++wildlifeIndex_;
    auto* row = addGroup(ID_grpWildlife);
    row->addImageButton(1, DrawPoint(20, 0), Extent(22, 22), TextureColor::Grey, LOADER.getImageN("io", 21),
                        _("Choose which animals appear in this match. Default follows the environment."));
    row->addText(0, DrawPoint(52, 4), label, COLOR_YELLOW, FontStyle{}, NormalFont);
    row->addTextButton(2, DrawPoint(430, 0), Extent(220, 22), TextureColor::Green2, "", NormalFont);
    updateWildlifeButton();
    updateView(static_cast<AddonGroup>(getCtrl<ctrlOptionGroup>(ID_grpAddonGroup)->getSelection()));
}

void iwAddons::updateWildlifeButton()
{
    auto* button = getCtrl<ctrlGroup>(ID_grpWildlife)->getCtrl<ctrlTextButton>(2);
    std::string status = _("Default");
    if(wildlifeMask_ && !*wildlifeMask_ && !extraWildlifeMask_)
        status = _("None");
    else if(wildlifeMask_ || rareLandBears_ || extraWildlifeMask_)
    {
        const auto count = std::bitset<8 * wildlife::setCount>(wildlifeMask_.value_or(255)).count()
                           + std::bitset<10>(extraWildlifeMask_).count();
        status = std::string(_("Custom")) + " (" + std::to_string(count) + ")";
    }
    button->setText(std::string(editWildlife_ ? _("Configure") : _("View")) + " - " + status);
    button->setTooltip(editWildlife_ ? _("Configure animals...") : _("View animals..."));
}

void iwAddons::msgPaintBefore()
{
    IngameWindow::msgPaintBefore();
    if(policy_ == AddonChangeAllowed::None)
    {
        // Also catches host changes received while a message covered the gallery.
        if(auto* gallery = dynamic_cast<iwEnvironment*>(WINDOWMANAGER.getTopMostWindow()))
            gallery->refresh(ggs.getSelection(AddonId::BROOD_GRAPHICS));
        for(auto* gui : {environmentGui_, spawnRateGui_})
        {
            if(!gui)
                continue;
            auto value = ggs.getSelection(gui->getAddon().getId());
            if(gui == environmentGui_)
                value = environment::resolve(value, landscapeSet_.value_or(0u));
            if(gui->getStatus() != value)
                gui->setStatus(value);
        }
    }
    if(landscapeSet_ && !editWildlife_)
    {
        // Refresh on reveal as well, even when a message covered the picker during the host's change.
        if(auto* picker = dynamic_cast<iwWildlife*>(WINDOWMANAGER.getTopMostWindow()))
            picker->sync(ggs.wildlifeMask, wildlife::defaultSet(ggs.getSelection(AddonId::BROOD_GRAPHICS), *landscapeSet_),
                         ggs.rareLandBears, ggs.extraWildlifeMask);
    }
    if(landscapeSet_ && !editWildlife_ && (wildlifeMask_ != ggs.wildlifeMask || rareLandBears_ != ggs.rareLandBears
                                           || extraWildlifeMask_ != ggs.extraWildlifeMask))
    {
        extraWildlifeMask_ = ggs.extraWildlifeMask;
        wildlifeMask_ = ggs.wildlifeMask;
        rareLandBears_ = ggs.rareLandBears;
        updateWildlifeButton();
    }
}

void iwAddons::msgGroupButtonClick(unsigned group_id, unsigned ctrl_id)
{
    if(ctrl_id != 2 || shouldBeClosed())
        return;

    const auto style = environmentGui_ && !isReadOnly(AddonId::BROOD_GRAPHICS)
                         ? environmentGui_->getStatus()
                         : ggs.getSelection(AddonId::BROOD_GRAPHICS);

    if(environmentGui_ && group_id == environmentGui_->getWindow().getID())
    {
        std::function<void(unsigned)> apply;
        if(!isReadOnly(AddonId::BROOD_GRAPHICS))
            apply = [this](unsigned selected) { environmentGui_->setStatus(selected); };
        WINDOWMANAGER.show(std::make_unique<iwEnvironment>(landscapeSet_.value_or(0u), style, std::move(apply)));
        return;
    }
    if(group_id != ID_grpWildlife || !landscapeSet_)
        return;

    iwWildlife::Apply apply;
    if(editWildlife_)
    {
        apply = [this](iwWildlife::Mask selection, bool rare, uint16_t extras) {
            extraWildlifeMask_ = extras;
            wildlifeMask_ = selection;
            rareLandBears_ = rare;
            updateWildlifeButton();
        };
    }
    const auto wildlifeSet = wildlife::defaultSet(style, *landscapeSet_);
    WINDOWMANAGER.show(std::make_unique<iwWildlife>(wildlifeMask_, wildlifeSet, rareLandBears_,
                                                   extraWildlifeMask_, std::move(apply)));
}

void iwAddons::close()
{
    // Close an open save/load preset window: the load window holds a callback into this window,
    // so it must not outlive it
    WINDOWMANAGER.close(CGI_ADDON_PRESETS);
    WINDOWMANAGER.close(CGI_ENVIRONMENT);
    if(landscapeSet_)
        WINDOWMANAGER.close(CGI_WILDLIFE);
    IngameWindow::close();
}

void iwAddons::msgButtonClick(const unsigned ctrl_id)
{
    switch(ctrl_id)
    {
        default: break;

        case ID_btApply:
        {
            if(policy_ != AddonChangeAllowed::None)
            {
                for(const auto& gui : addonGuis_)
                    ggs.setSelection(gui->getAddon().getId(), gui->getStatus());

                if(editWildlife_)
                {
                    ggs.wildlifeMask = wildlifeMask_;
                    ggs.extraWildlifeMask = extraWildlifeMask_;
                    ggs.rareLandBears = rareLandBears_;
                }
                switch(policy_)
                {
                    default: break;
                    case AddonChangeAllowed::AllAndSaveToConfig: ggs.saveSettings(); break;
                    case AddonChangeAllowed::All:
                    case AddonChangeAllowed::WhitelistOnly:
                        // send message via msgboxresult
                        getParent()->msgMsgBoxResult(getID(), MsgboxResult::Yes);
                        break;
                }
            }
            close();
        }
        break;

        case ID_btAbort: // Discard changes
            close();
            break;

        case ID_btSavePreset:
        {
            std::map<unsigned, unsigned> states;
            for(const auto& gui : addonGuis_)
                states[static_cast<unsigned>(gui->getAddon().getId())] = gui->getStatus();
            WINDOWMANAGER.show(std::make_unique<iwSaveAddonPreset>(std::move(states)));
        }
        break;

        case ID_btLoadPreset:
            WINDOWMANAGER.show(std::make_unique<iwLoadAddonPreset>(
              [this](const std::map<unsigned, unsigned>& states) { applyAddonStates(states); }));
            break;

        case ID_btS2Defaults: // Load S2 Defaults
            if(editWildlife_)
            {
                wildlifeMask_.reset();
                extraWildlifeMask_ = 0;
                rareLandBears_ = false;
                updateWildlifeButton();
            }
            for(const auto& gui : addonGuis_)
            {
                const Addon& addon = gui->getAddon();
                if(!isReadOnly(addon.getId()))
                    gui->setStatus(addon.getDefaultStatus());
            }
            break;
    }
}

void iwAddons::updateView(const AddonGroup selection)
{
    auto* scrollbar = getCtrl<ctrlScrollBar>(ID_scroll);
    const unsigned scrollPos = scrollbar->getScrollPos();
    const unsigned scrollPosEnd = scrollPos + scrollbar->getPageSize();
    unsigned short y = 90;
    unsigned short numAddonsInCurCategory = 0;
    auto placeRow = [&](Window& row, bool included) {
        const bool visible = included && numAddonsInCurCategory >= scrollPos && numAddonsInCurCategory < scrollPosEnd;
        row.setVisible(visible);
        if(visible)
        {
            row.setPos({row.getPos().x, y});
            y += AddonGuiLineHeight;
        }
        if(included)
            ++numAddonsInCurCategory;
    };

    for(unsigned i = 0; i <= addonGuis_.size(); ++i)
    {
        if(landscapeSet_ && i == wildlifeIndex_)
            placeRow(*getCtrl<ctrlGroup>(ID_grpWildlife), bitset::any(selection, AddonGroup::GamePlay));
        if(i < addonGuis_.size())
        {
            auto& gui = *addonGuis_[i];
            placeRow(gui.getWindow(), bitset::any(gui.getAddon().getGroups(), selection));
        }
    }
    scrollbar->setRange(numAddonsInCurCategory);
}

void iwAddons::applyAddonStates(const std::map<unsigned, unsigned>& states)
{
    for(const auto& gui : addonGuis_)
    {
        const Addon& addon = gui->getAddon();
        if(!isReadOnly(addon.getId()))
        {
            const auto it = states.find(static_cast<unsigned>(addon.getId()));
            const unsigned rawStatus = (it != states.end()) ? it->second : addon.getDefaultStatus();
            const unsigned status = (rawStatus < addon.getNumOptions()) ? rawStatus : addon.getDefaultStatus();
            gui->setStatus(gui.get() == environmentGui_ ? environment::resolve(status, landscapeSet_.value_or(0u))
                                                       : status);
        }
    }
}

bool iwAddons::isReadOnly(AddonId id) const
{
    return policy_ == AddonChangeAllowed::None
           || (policy_ == AddonChangeAllowed::WhitelistOnly && !helpers::contains(whitelistedAddons_, id));
}

void iwAddons::msgOptionGroupChange(const unsigned ctrl_id, const unsigned selection)
{
    switch(ctrl_id)
    {
        case ID_grpAddonGroup: // richtige Kategorie anzeigen
        {
            getCtrl<ctrlScrollBar>(ID_scroll)->setScrollPos(0);
            updateView(static_cast<AddonGroup>(selection));
        }
        break;
    }
}

/**
 *  get scrollbar notification
 */
void iwAddons::msgScrollChange(const unsigned /*ctrl_id*/, const unsigned short /*position*/)
{
    auto* optiongroup = getCtrl<ctrlOptionGroup>(ID_grpAddonGroup);
    updateView(static_cast<AddonGroup>(optiongroup->getSelection()));
}

bool iwAddons::msgWheelUp(const MouseCoords& /*mc*/)
{
    getCtrl<ctrlScrollBar>(ID_scroll)->scroll(-2);
    return true;
}

bool iwAddons::msgWheelDown(const MouseCoords& /*mc*/)
{
    getCtrl<ctrlScrollBar>(ID_scroll)->scroll(+2);
    return true;
}
