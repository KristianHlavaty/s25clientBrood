// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "iwMapGenerator.h"
#include "Loader.h"
#include "controls/ctrlComboBox.h"
#include "controls/ctrlMapWorkshop.h"
#include "controls/ctrlTextButton.h"
#include "controls/ctrlText.h"
#include "controls/ctrlProgress.h"
#include "helpers/containerUtils.h"
#include "helpers/format.hpp"
#include "lua/GameDataLoader.h"
#include "gameData/MaxPlayers.h"
#include "gameData/WorldDescription.h"
#include "gameData/const_gui_ids.h"
#include "s25util/StringConversion.h"
#include "s25util/colors.h"
#include <string>

using namespace rttr::mapGenerator;

iwMapGenerator::iwMapGenerator(MapSettings& settings, SavedCallback onSaved)
    : IngameWindow(CGI_MAP_GENERATOR, IngameWindow::posLastOrCenter, Extent(270, 520), _("Map Generator"),
                   LOADER.getImageN("resource", 41), true, CloseBehavior::Custom),
      mapSettings(settings), onSaved(std::move(onSaved)), world(std::make_shared<WorldDescription>())
{
    WorldDescription& desc = *world;
    GameDataLoader gdLoader(desc);
    if(!gdLoader.load())
    {
        close();
        return;
    }

    DrawPoint curPos(20, 0);

    constexpr Extent comboSize(230, 20);
    constexpr Extent comboSizeSmall(130, 20);
    constexpr Extent progressSize(130, 20);
    constexpr Extent buttonSize(100, 20);

    curPos.y += 30;
    ctrlComboBox* combo = addComboBox(ID_cbNumPlayers, curPos, Extent(200, 20), TextureColor::Grey, NormalFont, 120);
    for(unsigned n = 2; n <= MAX_PLAYERS; n++)
        combo->addItem(helpers::format(_("%1% players"), n));

    curPos.y += 30;
    addText(ID_txtMapStyle, curPos, _("Style"), COLOR_YELLOW, FontStyle{}, NormalFont);
    combo =
      addComboBox(ID_cbMapStyle, curPos + DrawPoint(100, -5), comboSizeSmall, TextureColor::Grey, NormalFont, 100);
    combo->addItem(_("Water"));
    combo->addItem(_("Land"));
    combo->addItem(_("Mixed"));

    curPos.y += 30;
    addText(ID_txtMapSize, curPos, _("Size"), COLOR_YELLOW, FontStyle{}, NormalFont);
    auto* cbSizeX =
      addComboBox(ID_cbMapSizeX, curPos + DrawPoint(83, -5), Extent(64, 20), TextureColor::Grey, NormalFont, 300);
    addText(ID_txtMapSizeX, curPos + DrawPoint(156, 5), "x", COLOR_YELLOW, FontStyle::VCENTER, NormalFont);
    auto* cbSizeY =
      addComboBox(ID_cbMapSizeY, curPos + DrawPoint(166, -5), Extent(64, 20), TextureColor::Grey, NormalFont, 300);
    for(const unsigned size : {32u, 64u, 96u, 128u, 160u, 192u, 224u, 256u, 288u, 320u, 384u, 448u, 512u,
                               640u, 768u, 1024u, 1536u, 2048u})
    {
        const auto strSize = s25util::toStringClassic(size);
        cbSizeX->addItem(strSize);
        cbSizeY->addItem(strSize);
    }

    curPos.y += 30;
    addText(ID_txtLandscape, curPos, _("Landscape"), COLOR_YELLOW, FontStyle{}, NormalFont);
    curPos.y += 20;
    combo = addComboBox(ID_cbMapType, curPos, comboSize, TextureColor::Grey, NormalFont, 100);
    for(unsigned i = 0; i < desc.landscapes.size(); i++)
        combo->addItem(_(desc.get(DescIdx<LandscapeDesc>(i)).name));

    curPos.y += 30;
    addText(ID_txtMountainDist, curPos, _("HQ distance to mountain"), COLOR_YELLOW, FontStyle{}, NormalFont);
    curPos.y += 20;
    combo = addComboBox(ID_cbMountainDist, curPos, comboSize, TextureColor::Grey, NormalFont, 100);
    combo->addItem(_("Close"));
    combo->addItem(_("Normal"));
    combo->addItem(_("Far"));
    combo->addItem(_("Very far"));

    curPos.y += 30;
    addText(ID_txtIslands, curPos, _("Islands"), COLOR_YELLOW, FontStyle{}, NormalFont);
    curPos.y += 20;
    combo = addComboBox(ID_cbIslands, curPos, comboSize, TextureColor::Grey, NormalFont, 100);
    combo->addItem(_("Few"));
    combo->addItem(_("Medium"));
    combo->addItem(_("Many"));

    constexpr int pgrOffset = 120;
    curPos.y += 35;
    addText(ID_txtGold, curPos, _("Gold:"), COLOR_YELLOW, FontStyle{}, NormalFont);
    addProgress(ID_pgGoldRatio, DrawPoint(pgrOffset, curPos.y - 5), progressSize, TextureColor::Grey, 139, 138, 100);
    curPos.y += 30;
    addText(ID_txtIron, curPos, _("Iron:"), COLOR_YELLOW, FontStyle{}, NormalFont);
    addProgress(ID_pgIronRatio, DrawPoint(pgrOffset, curPos.y - 5), progressSize, TextureColor::Grey, 139, 138, 100);
    curPos.y += 30;
    addText(ID_txtCoal, curPos, _("Coal:"), COLOR_YELLOW, FontStyle{}, NormalFont);
    addProgress(ID_pgCoalRatio, DrawPoint(pgrOffset, curPos.y - 5), progressSize, TextureColor::Grey, 139, 138, 100);
    curPos.y += 30;
    addText(ID_txtGranite, curPos, _("Granite:"), COLOR_YELLOW, FontStyle{}, NormalFont);
    addProgress(ID_pgGraniteRatio, DrawPoint(pgrOffset, curPos.y - 5), progressSize, TextureColor::Grey, 139, 138, 100);
    curPos.y += 30;
    addText(ID_txtRivers, curPos, _("Rivers:"), COLOR_YELLOW, FontStyle{}, NormalFont);
    addProgress(ID_pgRivers, DrawPoint(pgrOffset, curPos.y - 5), progressSize, TextureColor::Grey, 139, 138, 100);
    curPos.y += 30;
    addText(ID_txtTrees, curPos, _("Trees:"), COLOR_YELLOW, FontStyle{}, NormalFont);
    addProgress(ID_pgTrees, DrawPoint(pgrOffset, curPos.y - 5), progressSize, TextureColor::Grey, 139, 138, 100);
    curPos.y += 30;
    addText(ID_txtStonePiles, curPos, _("Stone piles:"), COLOR_YELLOW, FontStyle{}, NormalFont);
    addProgress(ID_pgStonePiles, DrawPoint(pgrOffset, curPos.y - 5), progressSize, TextureColor::Grey, 139, 138, 100);

    curPos.y += 25;
    addTextButton(ID_btBack, curPos, buttonSize, TextureColor::Red1, _("Back"), NormalFont);
    addTextButton(ID_btApply, DrawPoint(130, curPos.y), buttonSize, TextureColor::Green2, _("Apply"), NormalFont);

    addTextButton(ID_btV2, DrawPoint(226, 28), Extent(24, 24), TextureColor::Green2, "V2", NormalFont,
                  _("Live preview and save map"));
    reset();
}

void iwMapGenerator::msgButtonClick(const unsigned ctrl_id)
{
    switch(ctrl_id)
    {
        case ID_btV2: toggleWorkshop(); break;
        case ID_btBack: close(); break;
        case ID_btApply:
            mapSettings = readSettings();
            close();
            break;
    }
}

void iwMapGenerator::toggleWorkshop()
{
    const bool open = !workshop || !workshop->isVisible();
    if(!workshop)
        workshop = addCtrl(std::make_unique<ctrlMapWorkshop>(*this, ID_workshop, world));

    // V2 uses one row per setting. Keep the original layout when returning to V1.
    const auto place = [this, open](unsigned label, unsigned combo, int row, int originalY, const char* text) {
        auto* caption = this->getCtrl<ctrlText>(label);
        auto* field = this->getCtrl<ctrlComboBox>(combo);
        caption->setPos(DrawPoint(20, open ? row + 5 : originalY));
        caption->setText(text);
        field->setPos(open ? DrawPoint(120, row) : DrawPoint(20, originalY + 20));
        field->resize(Extent(open ? 130 : 230, 20));
    };
    place(ID_txtLandscape, ID_cbMapType, 105, 120, _("Landscape"));
    place(ID_txtMountainDist, ID_cbMountainDist, 130, 170, open ? _("HQ to mines") : _("HQ distance to mountain"));
    place(ID_txtIslands, ID_cbIslands, 155, 220, _("Islands"));
    const int sizeY = open ? 80 : 85;
    getCtrl<ctrlText>(ID_txtMapSize)->setPos(DrawPoint(20, sizeY + 5));
    getCtrl<ctrlText>(ID_txtMapSizeX)->setPos(DrawPoint(176, sizeY + 10));
    getCtrl<ctrlComboBox>(ID_cbMapSizeX)->setPos(DrawPoint(103, sizeY));
    getCtrl<ctrlComboBox>(ID_cbMapSizeY)->setPos(DrawPoint(186, sizeY));

    constexpr unsigned labels[] = {ID_txtGold, ID_txtIron, ID_txtCoal, ID_txtGranite, ID_txtRivers, ID_txtTrees,
                                   ID_txtStonePiles};
    constexpr unsigned bars[] = {ID_pgGoldRatio, ID_pgIronRatio, ID_pgCoalRatio, ID_pgGraniteRatio, ID_pgRivers,
                                 ID_pgTrees, ID_pgStonePiles};
    for(int i = 0; i < 7; ++i)
    {
        const int y = open ? 280 + (i + (i >= 4)) * 25 : 270 + i * 30;
        getCtrl<ctrlText>(labels[i])->setPos(DrawPoint(20, y + 5));
        getCtrl<ctrlProgress>(bars[i])->setPos(DrawPoint(120, y));
    }
    workshop->setVisible(open);
    getCtrl<ctrlButton>(ID_btApply)->setVisible(!open);
    auto* toggle = getCtrl<ctrlTextButton>(ID_btV2);
    toggle->setText(open ? "V1" : "V2");
    toggle->setTooltip(open ? _("Classic generator") : _("Live preview and save map"));
    toggle->hideTooltip();
    auto* back = getCtrl<ctrlButton>(ID_btBack);
    back->setPos(DrawPoint(20, open ? 529 : 480));
    back->resize(open ? Extent(230, 25) : Extent(100, 20));
    setTitle(open ? _("Map Generator V2") : _("Map Generator"));
    resize(open ? Extent(766, 570) : Extent(270, 520));
    moveToCenter();
    if(open)
        workshop->requestPreview();
    else
    {
        getCtrl<ctrlComboBox>(ID_cbIslands)->setVisible(true);
        getCtrl<ctrlText>(ID_txtIslands)->setText(_("Islands"));
    }
}

void iwMapGenerator::msgProgressChange(unsigned, unsigned short)
{
    if(workshop && workshop->isVisible())
        workshop->requestPreview();
}

void iwMapGenerator::msgComboSelectItem(unsigned, unsigned)
{
    if(workshop && workshop->isVisible())
        workshop->requestPreview();
}

void iwMapGenerator::mapSaved(const boost::filesystem::path& path)
{
    mapSettings = readSettings();
    close();
    if(onSaved)
        onSaved(path);
}

MapSettings iwMapGenerator::readSettings() const
{
    MapSettings draft = mapSettings;
    draft.numPlayers = getCtrl<ctrlComboBox>(ID_cbNumPlayers)->getSelection().value() + 2;
    draft.ratioGold = getCtrl<ctrlProgress>(ID_pgGoldRatio)->getPosition();
    draft.ratioIron = getCtrl<ctrlProgress>(ID_pgIronRatio)->getPosition();
    draft.ratioCoal = getCtrl<ctrlProgress>(ID_pgCoalRatio)->getPosition();
    draft.ratioGranite = getCtrl<ctrlProgress>(ID_pgGraniteRatio)->getPosition();
    draft.rivers = getCtrl<ctrlProgress>(ID_pgRivers)->getPosition();
    draft.trees = getCtrl<ctrlProgress>(ID_pgTrees)->getPosition();
    draft.stonePiles = getCtrl<ctrlProgress>(ID_pgStonePiles)->getPosition();

    switch(getCtrl<ctrlComboBox>(ID_cbMountainDist)->getSelection().value())
    {
        case 0: draft.mountainDistance = MountainDistance::Close; break;
        case 1: draft.mountainDistance = MountainDistance::Normal; break;
        case 2: draft.mountainDistance = MountainDistance::Far; break;
        case 3: draft.mountainDistance = MountainDistance::VeryFar; break;
    }
    switch(getCtrl<ctrlComboBox>(ID_cbMapStyle)->getSelection().value())
    {
        case 0: draft.style = MapStyle::Water; break;
        case 1: draft.style = MapStyle::Land; break;
        case 2: draft.style = MapStyle::Mixed; break;
    }
    draft.size.x =
      s25util::fromStringClassic<unsigned>(getCtrl<ctrlComboBox>(ID_cbMapSizeX)->getSelectedText().value_or("128"));
    draft.size.y =
      s25util::fromStringClassic<unsigned>(getCtrl<ctrlComboBox>(ID_cbMapSizeY)->getSelectedText().value_or("128"));
    switch(getCtrl<ctrlComboBox>(ID_cbIslands)->getSelection().value())
    {
        case 0: draft.islands = IslandAmount::Few; break;
        case 1: draft.islands = IslandAmount::Normal; break;
        case 2: draft.islands = IslandAmount::Many; break;
    }
    const auto& mapType = getCtrl<ctrlComboBox>(ID_cbMapType)->getSelection();
    if(mapType)
        draft.type = DescIdx<LandscapeDesc>(*mapType);
    return draft;
}

void iwMapGenerator::reset()
{
    getCtrl<ctrlComboBox>(ID_cbNumPlayers)
      ->setSelection(std::min(mapSettings.numPlayers, MAX_PLAYERS) - 2); // List starts at 2 players

    getCtrl<ctrlProgress>(ID_pgGoldRatio)->setPosition(mapSettings.ratioGold);
    getCtrl<ctrlProgress>(ID_pgIronRatio)->setPosition(mapSettings.ratioIron);
    getCtrl<ctrlProgress>(ID_pgCoalRatio)->setPosition(mapSettings.ratioCoal);
    getCtrl<ctrlProgress>(ID_pgGraniteRatio)->setPosition(mapSettings.ratioGranite);
    getCtrl<ctrlProgress>(ID_pgRivers)->setPosition(mapSettings.rivers);
    getCtrl<ctrlProgress>(ID_pgTrees)->setPosition(mapSettings.trees);
    getCtrl<ctrlProgress>(ID_pgStonePiles)->setPosition(mapSettings.stonePiles);

    auto* combo = getCtrl<ctrlComboBox>(ID_cbMountainDist);
    switch(mapSettings.mountainDistance)
    {
        case MountainDistance::Close: combo->setSelection(0); break;
        case MountainDistance::Normal: combo->setSelection(1); break;
        case MountainDistance::Far: combo->setSelection(2); break;
        case MountainDistance::VeryFar: combo->setSelection(3); break;
    }

    combo = getCtrl<ctrlComboBox>(ID_cbMapStyle);
    switch(mapSettings.style)
    {
        case MapStyle::Water: combo->setSelection(0); break;
        case MapStyle::Land: combo->setSelection(1); break;
        case MapStyle::Mixed: combo->setSelection(2); break;
    }

    const auto strSizeX = s25util::toStringClassic(mapSettings.size.x);
    const auto strSizeY = s25util::toStringClassic(mapSettings.size.y);
    auto* cbSizeX = getCtrl<ctrlComboBox>(ID_cbMapSizeX);
    auto* cbSizeY = getCtrl<ctrlComboBox>(ID_cbMapSizeY);
    const auto numSizes = cbSizeX->getNumItems();
    RTTR_Assert(numSizes == cbSizeY->getNumItems());
    for(unsigned i = 0; i < numSizes; ++i)
    {
        if(cbSizeX->getText(i) == strSizeX)
            cbSizeX->setSelection(i);
        if(cbSizeY->getText(i) == strSizeY)
            cbSizeY->setSelection(i);
    }

    combo = getCtrl<ctrlComboBox>(ID_cbIslands);
    switch(mapSettings.islands)
    {
        case IslandAmount::Few: combo->setSelection(0); break;
        case IslandAmount::Normal: combo->setSelection(1); break;
        case IslandAmount::Many: combo->setSelection(2); break;
    }

    getCtrl<ctrlComboBox>(ID_cbMapType)->setSelection(mapSettings.type.value);
}
