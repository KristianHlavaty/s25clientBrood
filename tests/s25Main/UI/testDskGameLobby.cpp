// Copyright (C) 2005 - 2021 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "GameLobby.h"
#include "GlobalGameSettings.h"
#include "addons/Addon.h"
#include "controls/ctrlTextButton.h"
#include "ingameWindows/iwEnvironment.h"
#include "controls/ctrlComboBox.h"
#include "ingameWindows/iwAddons.h"
#include "ILobbyClient.hpp"
#include "JoinPlayerInfo.h"
#include "RTTR_Version.h"
#include "WindowManager.h"
#include "controls/ctrlBaseText.h"
#include "controls/ctrlButton.h"
#include "controls/ctrlColorButton.h"
#include "controls/ctrlGroup.h"
#include "controls/ctrlImageButton.h"
#include "controls/ctrlOptionGroup.h"
#include "controls/ctrlScrollBar.h"
#include "desktops/dskGameLobby.h"
#include "desktops/dskLobby.h"
#include "driver/KeyEvent.h"
#include "driver/MouseCoords.h"
#include "ingameWindows/iwPlayerColor.h"
#include "ingameWindows/iwPortrait.h"
#include "ingameWindows/iwWildlife.h"
#include "uiHelper/uiHelpers.hpp"
#include "gameData/PortraitConsts.h"
#include "gameData/Wildlife.h"
#include "liblobby/LobbyServerInfo.h"
#include <rttr/test/LogAccessor.hpp>
#include <turtle/mock.hpp>
#include <boost/test/unit_test.hpp>
#include <algorithm>
#include <map>

//-V:MOCK_METHOD:813
//-V:MOCK_EXPECT:807

BOOST_AUTO_TEST_SUITE(UI)

MOCK_BASE_CLASS(MockLobbyClient, ILobbyClient)
{
    MOCK_METHOD(isLoggedIn, 0);
    MOCK_METHOD(addListener, 1);
    MOCK_METHOD(removeListener, 1);
    MOCK_METHOD(sendServerJoinRequest, 0);
    MOCK_METHOD(sendChat, 1);
};

BOOST_FIXTURE_TEST_CASE(LobbyChat, uiHelper::Fixture)
{
    rttr::test::LogAccessor logAcc;

    GameLobby gameLobby(false, true, 2);
    JoinPlayerInfo& player = gameLobby.getPlayer(0);
    player.ps = PlayerState::Occupied;
    player.name = "TestName";
    player.isHost = true;

    auto client = std::make_unique<MockLobbyClient>();
    mock::sequence s, s2;
    MOCK_EXPECT(client->isLoggedIn).at_least(1).in(s2).returns(true);
    MOCK_EXPECT(client->addListener).exactly(1).in(s);
    MOCK_EXPECT(client->removeListener).exactly(1).in(s);
    MOCK_EXPECT(client->sendServerJoinRequest).exactly(1).in(s2);
    MOCK_EXPECT(client->sendChat).exactly(1);

    // TODO: How to trigger through dskGameLobby?
    client->sendChat("");

    auto* desktop = WINDOWMANAGER.switchTo(std::make_unique<dskGameLobby>(
      ServerType::Lobby, std::shared_ptr<GameLobby>(&gameLobby, [](auto) {}), 0, std::move(client)));
    auto* ci = dynamic_cast<ClientInterface*>(desktop);
    auto* li = dynamic_cast<LobbyInterface*>(desktop);
    BOOST_TEST_REQUIRE((ci && li));
    std::vector<ctrlOptionGroup*> chatTab = desktop->getCtrls<ctrlOptionGroup>();
    BOOST_TEST_REQUIRE(chatTab.size() == 1u);
    std::vector<ctrlButton*> chatBts = chatTab.front()->getCtrls<ctrlButton>();
    BOOST_TEST_REQUIRE(chatBts.size() == 2u);

    WINDOWMANAGER.draw();

    // Send a chat message via lobby chat and game chat with either visible
    for(unsigned i = 0; i < 3; i++)
    {
        ci->CI_Chat(0, ChatDestination::All, "Test2");
        RTTR_REQUIRE_LOG_CONTAINS("<TestName>", false);
        li->LC_Chat("OtherPlayer", "Test");
        RTTR_REQUIRE_LOG_CONTAINS("<OtherPlayer>", false);
        desktop->msgOptionGroupChange(chatTab.front()->getID(), chatBts[i % 2]->getID());
    }
    // Free desktop etc to trigger mock verification
    WINDOWMANAGER.cleanUp();
}

BOOST_FIXTURE_TEST_CASE(PortraitGridSelection, uiHelper::Fixture)
{
    for(unsigned choice = 0; choice < Portraits.size(); ++choice)
    {
        const unsigned current = 1;
        std::vector<unsigned> selected;
        auto& picker = WINDOWMANAGER.show(
          std::make_unique<iwPortrait>(current, [&](unsigned id) { selected.push_back(id); }));
        WINDOWMANAGER.draw();
        BOOST_TEST(picker.isModal());
        BOOST_TEST(picker.getCtrls<ctrlImageButton>().size() == Portraits.size());
        for(unsigned id = 0; id < Portraits.size(); ++id)
        {
            auto* button = picker.getCtrl<ctrlImageButton>(id);
            BOOST_REQUIRE(button);
            BOOST_TEST(button->getCheck() == (id == current));
        }
        const auto* button = picker.getCtrl<ctrlImageButton>(choice);
        MouseCoords click(button->getDrawPos() + button->getSize() / 2);
        WINDOWMANAGER.msgMouseMove(click);
        const auto* label = picker.getCtrl<ctrlBaseText>(Portraits.size());
        BOOST_REQUIRE(label);
        BOOST_TEST(label->getText() == _(Portraits[choice].name));
        WINDOWMANAGER.msgMouseMove(MouseCoords(DrawPoint(0, 0)));
        BOOST_TEST(label->getText() == _(Portraits[current].name));
        click.ldown = true;
        WINDOWMANAGER.msgLeftDown(click);
        click.ldown = false;
        WINDOWMANAGER.msgLeftUp(click);
        BOOST_REQUIRE(picker.shouldBeClosed());
        // A second event before the next draw must not dispatch another selection.
        static_cast<Window&>(picker).msgButtonClick(0);
        if(choice == current)
            BOOST_TEST(selected.empty());
        else
        {
            BOOST_REQUIRE_EQUAL(selected.size(), 1u);
            BOOST_TEST(selected.front() == choice);
        }
        WINDOWMANAGER.draw();
        BOOST_TEST(!WINDOWMANAGER.getTopMostWindow());
    }
}

BOOST_FIXTURE_TEST_CASE(PortraitGridCancelReleasesCallback, uiHelper::Fixture)
{
    for(unsigned i = 0; i < 32; ++i)
    {
        auto token = std::make_shared<int>(0);
        std::weak_ptr<int> lifetime = token;
        WINDOWMANAGER.show(std::make_unique<iwPortrait>(0, [token](unsigned) { ++*token; }));
        WINDOWMANAGER.msgKeyDown(KeyEvent(KeyType::Escape));
        WINDOWMANAGER.draw();
        BOOST_TEST(!WINDOWMANAGER.getTopMostWindow());
        BOOST_TEST(*token == 0);
        token.reset();
        BOOST_TEST(lifetime.expired());
    }
}

BOOST_FIXTURE_TEST_CASE(LobbyPortraitPreservesReadyOnCancelAndRowChange, uiHelper::Fixture)
{
    auto lobby = std::make_shared<GameLobby>(false, false, 2);
    auto& local = lobby->getPlayer(1);
    local.ps = PlayerState::Occupied;
    local.portraitIndex = 3;
    lobby->getPlayer(0).ps = PlayerState::Occupied;
    lobby->getPlayer(0).isHost = true;
    auto* desktop = WINDOWMANAGER.switchTo(std::make_unique<dskGameLobby>(ServerType::Direct, lobby, 1, nullptr));
    WINDOWMANAGER.draw();
    // Lobby initialization clears ready when applying the initial game settings.
    local.isReady = true;
    // Only the local row may have an editable portrait. No map file is needed in this fixture.
    std::vector<ctrlImageButton*> portraits;
    for(auto* group : desktop->getCtrls<ctrlGroup>())
    {
        const auto buttons = group->getCtrls<ctrlImageButton>();
        portraits.insert(portraits.end(), buttons.begin(), buttons.end());
    }
    BOOST_REQUIRE_EQUAL(portraits.size(), 1u);
    auto openPicker = [&]() {
        auto* button = portraits.front();
        button->getParent()->msgButtonClick(button->getID());
        auto* picker = dynamic_cast<iwPortrait*>(WINDOWMANAGER.getTopMostWindow());
        BOOST_REQUIRE(picker);
        BOOST_TEST(local.isReady);
        BOOST_TEST(local.portraitIndex == 3u);
        return picker;
    };
    openPicker();
    WINDOWMANAGER.msgKeyDown(KeyEvent(KeyType::Escape));
    WINDOWMANAGER.draw();
    static_cast<Window&>(*openPicker()).msgButtonClick(local.portraitIndex);
    WINDOWMANAGER.draw();
    auto* picker = openPicker();
    auto* client = dynamic_cast<ClientInterface*>(desktop);
    BOOST_REQUIRE(client);
    client->CI_PlayerDataChanged(1);
    BOOST_TEST(picker->shouldBeClosed());
    static_cast<Window&>(*picker).msgButtonClick(5);
    WINDOWMANAGER.draw();
    BOOST_TEST(local.isReady);
    BOOST_TEST(local.portraitIndex == 3u);
}

BOOST_FIXTURE_TEST_CASE(PlayerColorGridSelection, uiHelper::Fixture)
{
    GameLobby lobby(false, true, 2);
    auto& local = lobby.getPlayer(0);
    local.ps = PlayerState::Occupied;
    local.color = PLAYER_COLORS[1];
    // An unused slot must not reserve its old color.
    lobby.getPlayer(1).ps = PlayerState::Free;
    lobby.getPlayer(1).color = PLAYER_COLORS[0];

    for(unsigned choice = 0; choice < PLAYER_COLORS.size(); ++choice)
    {
        std::vector<unsigned> selected;
        auto& picker = WINDOWMANAGER.show(
          std::make_unique<iwPlayerColor>(lobby, 0, [&](unsigned color) { selected.push_back(color); }));
        WINDOWMANAGER.draw();
        BOOST_TEST(picker.isModal());
        BOOST_TEST(picker.getCtrls<ctrlColorButton>().size() == PLAYER_COLORS.size());
        const auto* button = picker.getCtrl<ctrlColorButton>(choice);
        BOOST_REQUIRE(button);
        BOOST_TEST(button->getEnabled());
        BOOST_TEST(button->getCheck() == (choice == 1u));
        MouseCoords click(button->getDrawPos() + button->getSize() / 2);
        WINDOWMANAGER.msgMouseMove(click);
        click.ldown = true;
        WINDOWMANAGER.msgLeftDown(click);
        click.ldown = false;
        WINDOWMANAGER.msgLeftUp(click);
        BOOST_REQUIRE(picker.shouldBeClosed());
        // Ignore repeated input before deferred destruction.
        static_cast<Window&>(picker).msgButtonClick(0);
        if(choice == 1u)
            BOOST_TEST(selected.empty());
        else
        {
            BOOST_REQUIRE_EQUAL(selected.size(), 1u);
            BOOST_TEST(selected.front() == PLAYER_COLORS[choice]);
        }
        WINDOWMANAGER.draw();
        BOOST_TEST(!WINDOWMANAGER.getTopMostWindow());
    }
}

BOOST_FIXTURE_TEST_CASE(LobbyColorAvailabilityAndCancel, uiHelper::Fixture)
{
    auto lobby = std::make_shared<GameLobby>(false, false, 3);
    auto& host = lobby->getPlayer(0);
    host.ps = PlayerState::Occupied;
    host.isHost = true;
    host.color = PLAYER_COLORS[0];
    auto& local = lobby->getPlayer(1);
    local.ps = PlayerState::Occupied;
    local.color = PLAYER_COLORS[1];
    auto& ai = lobby->getPlayer(2);
    ai.ps = PlayerState::AI;
    ai.color = PLAYER_COLORS[2];
    auto* desktop = WINDOWMANAGER.switchTo(std::make_unique<dskGameLobby>(ServerType::Direct, lobby, 1, nullptr));
    WINDOWMANAGER.draw();
    local.isReady = true;

    // The fixture has no map file, so a map-load dialog may be underneath the picker.
    const auto* previous = WINDOWMANAGER.getTopMostWindow();

    // A non-host can edit only their own row.
    std::vector<ctrlColorButton*> buttons;
    for(auto* group : desktop->getCtrls<ctrlGroup>())
    {
        const auto colors = group->getCtrls<ctrlColorButton>();
        buttons.insert(buttons.end(), colors.begin(), colors.end());
    }
    BOOST_REQUIRE_EQUAL(buttons.size(), 1u);
    auto* button = buttons.front();
    BOOST_TEST(button->getColor() == local.color);
    button->getParent()->msgButtonClick(button->getID());
    WINDOWMANAGER.draw();
    auto* picker = dynamic_cast<iwPlayerColor*>(WINDOWMANAGER.getTopMostWindow());
    BOOST_REQUIRE(picker);
    BOOST_TEST(!picker->getCtrl<ctrlColorButton>(0)->getEnabled());
    BOOST_TEST(!picker->getCtrl<ctrlColorButton>(2)->getEnabled());
    BOOST_TEST(picker->getCtrl<ctrlColorButton>(3)->getEnabled());

    auto* disabled = picker->getCtrl<ctrlColorButton>(0);
    MouseCoords click(disabled->getDrawPos() + disabled->getSize() / 2);
    WINDOWMANAGER.msgMouseMove(click);
    click.ldown = true;
    WINDOWMANAGER.msgLeftDown(click);
    click.ldown = false;
    WINDOWMANAGER.msgLeftUp(click);
    BOOST_REQUIRE(!picker->shouldBeClosed());
    BOOST_TEST(local.isReady);
    BOOST_TEST(local.color == PLAYER_COLORS[1]);

    // A network update can claim a previously free color before the next draw.
    ai.color = PLAYER_COLORS[3];
    static_cast<Window&>(*picker).msgButtonClick(3);
    BOOST_REQUIRE(!picker->shouldBeClosed());
    WINDOWMANAGER.draw();
    BOOST_TEST(!picker->getCtrl<ctrlColorButton>(3)->getEnabled());
    BOOST_TEST(picker->getCtrl<ctrlColorButton>(2)->getEnabled());
    ai.ps = PlayerState::Free;
    WINDOWMANAGER.draw();
    BOOST_TEST(picker->getCtrl<ctrlColorButton>(3)->getEnabled());

    WINDOWMANAGER.msgKeyDown(KeyEvent(KeyType::Escape));
    WINDOWMANAGER.draw();
    BOOST_TEST(WINDOWMANAGER.getTopMostWindow() == previous);
    BOOST_TEST(local.isReady);
    BOOST_TEST(local.color == PLAYER_COLORS[1]);

    button->getParent()->msgButtonClick(button->getID());
    picker = dynamic_cast<iwPlayerColor*>(WINDOWMANAGER.getTopMostWindow());
    BOOST_REQUIRE(picker);
    auto* client = dynamic_cast<ClientInterface*>(desktop);
    BOOST_REQUIRE(client);
    client->CI_PlayerDataChanged(1);
    BOOST_REQUIRE(picker->shouldBeClosed());
    static_cast<Window&>(*picker).msgButtonClick(4);
    WINDOWMANAGER.draw();
    BOOST_TEST(WINDOWMANAGER.getTopMostWindow() == previous);
    BOOST_TEST(local.isReady);
    BOOST_TEST(local.color == PLAYER_COLORS[1]);
}

BOOST_FIXTURE_TEST_CASE(AlphabeticalAddonTabs, uiHelper::Fixture)
{
    GlobalGameSettings ggs;
    iwAddons settings(ggs, nullptr, AddonChangeAllowed::None);
    settings.enableWildlife(1, false);
    auto* tabs = settings.getCtrl<ctrlOptionGroup>(6);
    auto* scroll = settings.getCtrl<ctrlScrollBar>(7);
    for(const auto tab : {AddonGroup::All, AddonGroup::Military, AddonGroup::Economy, AddonGroup::GamePlay,
                          AddonGroup::Other})
    {
        tabs->setSelection(static_cast<unsigned>(tab), true);
        std::vector<std::string> expected;
        for(unsigned i = 0; i < ggs.getNumAddons(); ++i)
        {
            const auto* addon = ggs.getAddon(i);
            if(bitset::any(addon->getGroups(), tab))
                expected.push_back(addon->getName());
        }
        if(bitset::any(tab, AddonGroup::GamePlay))
            expected.push_back(settings.getCtrl<ctrlGroup>(8)->getCtrl<ctrlBaseText>(0)->getText());
        std::sort(expected.begin(), expected.end());
        do
        {
            const auto start = scroll->getScrollPos();
            std::map<int, std::string> rows;
            for(auto* group : settings.getCtrls<ctrlGroup>())
                if(group->isVisible() && group->getID() >= 8)
                    rows.emplace(group->getPos().y, group->getCtrl<ctrlBaseText>(0)->getText());
            BOOST_REQUIRE_EQUAL(rows.size(), std::min<size_t>(scroll->getPageSize(), expected.size() - start));
            unsigned index = start;
            for(const auto& row : rows)
                BOOST_TEST(row.second == expected[index++]);
            scroll->scroll(scroll->getPageSize());
            if(start == scroll->getScrollPos())
            {
                BOOST_TEST(index == expected.size());
                break;
            }
        } while(true);
    }
}

BOOST_FIXTURE_TEST_CASE(WildlifeInAddonSettings, uiHelper::Fixture)
{
    GlobalGameSettings ggs;
    Window parent(nullptr, 0, DrawPoint(0, 0));
    auto openSettings = [&](bool editable, unsigned landscape = 2) -> Window& {
        auto& settings = WINDOWMANAGER.show(std::make_unique<iwAddons>(
          ggs, &parent, editable ? AddonChangeAllowed::All : AddonChangeAllowed::None));
        settings.enableWildlife(landscape, editable);
        auto* tabs = settings.getCtrl<ctrlOptionGroup>(6);
        BOOST_REQUIRE(tabs);
        tabs->setSelection(static_cast<unsigned>(AddonGroup::GamePlay), true);
        auto* row = settings.getCtrl<ctrlGroup>(8);
        BOOST_REQUIRE(row);
        auto* scroll = settings.getCtrl<ctrlScrollBar>(7);
        BOOST_REQUIRE(scroll);
        while(!row->isVisible())
        {
            const auto before = scroll->getScrollPos();
            scroll->scroll(1);
            BOOST_REQUIRE(scroll->getScrollPos() > before);
        }
        BOOST_REQUIRE(row->getCtrl<ctrlButton>(2));
        return settings;
    };
    auto openPicker = [](Window& settings) -> Window& {
        settings.msgGroupButtonClick(8, 2);
        auto* picker = dynamic_cast<iwWildlife*>(WINDOWMANAGER.getTopMostWindow());
        BOOST_REQUIRE(picker);
        return *picker;
    };

    auto openGallery = [&](Window& settings) -> Window& {
        ctrlGroup* row = nullptr;
        for(auto* group : settings.getCtrls<ctrlGroup>())
        {
            const auto* label = group->getCtrl<ctrlBaseText>(0);
            if(label && label->getText() == ggs.getAddon(AddonId::BROOD_GRAPHICS)->getName())
                row = group;
        }
        BOOST_REQUIRE(row);
        BOOST_REQUIRE(row->getCtrl<ctrlTextButton>(2));
        settings.msgGroupButtonClick(row->getID(), 2);
        auto* gallery = dynamic_cast<iwEnvironment*>(WINDOWMANAGER.getTopMostWindow());
        BOOST_REQUIRE(gallery);
        return *gallery;
    };

    // The preview should follow a pending graphics change, even before the lobby sees it.
    auto& draft = openSettings(true);
    auto& gallery = openGallery(draft);
    BOOST_TEST(!gallery.getCtrl<ctrlButton>(4)); // No Jungle on Wasteland.
    gallery.msgButtonClick(1); // Brood
    gallery.msgButtonClick(2); // Use
    WINDOWMANAGER.draw();
    auto& cancel = openGallery(draft);
    cancel.msgButtonClick(0); // Classic
    cancel.msgButtonClick(3); // Back preserves the pending Brood choice
    WINDOWMANAGER.draw();
    auto& picker = openPicker(draft);
    BOOST_TEST(picker.getCtrl<ctrlButton>(10)->getCheck()); // Wasteland
    picker.msgButtonClick(14); // Clear
    picker.msgButtonClick(16); // Apply to settings only
    WINDOWMANAGER.draw();
    BOOST_TEST(!ggs.wildlifeMask.has_value());
    BOOST_TEST(!ggs.isEnabled(AddonId::BROOD_GRAPHICS));
    auto& reopened = openPicker(draft);
    BOOST_TEST(!reopened.getCtrl<ctrlButton>(0)->getCheck());
    reopened.msgButtonClick(17);
    WINDOWMANAGER.draw();
    draft.msgButtonClick(2); // Abort outer settings
    WINDOWMANAGER.draw();
    BOOST_TEST(!ggs.wildlifeMask.has_value());
    BOOST_TEST(!ggs.isEnabled(AddonId::BROOD_GRAPHICS));

    auto& host = openSettings(true);
    auto& all = openPicker(host);
    all.msgButtonClick(13); // Select all
    all.msgButtonClick(20); // Rare land bears
    all.msgButtonClick(16);
    WINDOWMANAGER.draw();
    BOOST_TEST(!ggs.rareLandBears);
    auto& environment = openGallery(host);
    environment.msgButtonClick(1);
    environment.msgButtonClick(2);
    WINDOWMANAGER.draw();
    host.msgButtonClick(1);
    WINDOWMANAGER.draw();
    BOOST_REQUIRE(ggs.wildlifeMask.has_value());
    BOOST_TEST(*ggs.wildlifeMask == wildlife::allSets);
    BOOST_TEST(ggs.extraWildlifeMask == GlobalGameSettings::allExtraWildlife);
    BOOST_TEST(ggs.rareLandBears);

    BOOST_TEST(ggs.isEnabled(AddonId::BROOD_GRAPHICS));
    auto& client = openSettings(false);
    auto& guest = openGallery(client);
    BOOST_TEST(!guest.getCtrl<ctrlButton>(2));
    guest.msgButtonClick(0);
    BOOST_TEST(guest.getCtrl<ctrlButton>(1)->getCheck());
    ggs.setSelection(AddonId::BROOD_GRAPHICS, 0);
    WINDOWMANAGER.draw();
    BOOST_TEST(guest.getCtrl<ctrlButton>(0)->getCheck());
    guest.msgButtonClick(3);
    WINDOWMANAGER.draw();
    ggs.setSelection(AddonId::MORE_ANIMALS, 5);
    WINDOWMANAGER.draw();
    for(auto* group : client.getCtrls<ctrlGroup>())
    {
        const auto* label = group->getCtrl<ctrlBaseText>(0);
        if(label && label->getText() == ggs.getAddon(AddonId::BROOD_GRAPHICS)->getName())
        {
            const auto* button = group->getCtrl<ctrlTextButton>(2);
            BOOST_REQUIRE(button);
            BOOST_TEST(button->getText() == std::string(_("View")) + " - " + _("Classic"));
        }
        if(label && label->getText() == ggs.getAddon(AddonId::MORE_ANIMALS)->getName())
            BOOST_TEST(group->getCtrl<ctrlComboBox>(2)->getSelection().value() == 5u);
    }
    auto& view = openPicker(client);
    BOOST_TEST(!view.getCtrl<ctrlButton>(16));
    BOOST_TEST(view.getCtrl<ctrlButton>(20)->getCheck());
    ggs.wildlifeMask = wildlife::bit(Species::RabbitGrey, wildlife::jungleSet);
    ggs.extraWildlifeMask = 0;
    ggs.rareLandBears = false;
    WINDOWMANAGER.draw();
    view.msgButtonClick(33);
    BOOST_TEST(view.getCtrl<ctrlButton>(2)->getCheck());
    BOOST_TEST(!view.getCtrl<ctrlButton>(0)->getCheck());
    ggs.rareLandBears = true;
    ggs.wildlifeMask = wildlife::allSets;
    ggs.extraWildlifeMask = GlobalGameSettings::allExtraWildlife;
    static_cast<iwAddons&>(client).close();
    WINDOWMANAGER.draw();
    BOOST_TEST(!WINDOWMANAGER.getTopMostWindow());

    auto& reset = openSettings(true);
    reset.msgButtonClick(3); // Defaults
    BOOST_TEST(ggs.rareLandBears);
    reset.msgButtonClick(1);
    WINDOWMANAGER.draw();
    BOOST_TEST(!ggs.wildlifeMask.has_value());
    BOOST_TEST(!ggs.rareLandBears);
    BOOST_TEST(ggs.extraWildlifeMask == 0u);

    auto& jungle = openSettings(true, 1);
    auto& green = openGallery(jungle);
    BOOST_REQUIRE(green.getCtrl<ctrlButton>(4));
    BOOST_TEST(green.getSize().y <= 600u);
    green.msgButtonClick(4); // Jungle
    BOOST_TEST(green.getCtrl<ctrlButton>(4)->getCheck());
    green.msgButtonClick(2);
    WINDOWMANAGER.draw();
    BOOST_TEST(ggs.getSelection(AddonId::BROOD_GRAPHICS) == 0u);
    auto& tropical = openPicker(jungle);
    BOOST_TEST(tropical.getCtrl<ctrlButton>(33)->getCheck());
    for(unsigned animal = 0; animal < 8; ++animal)
        BOOST_TEST(tropical.getCtrl<ctrlButton>(animal)->getCheck());
    tropical.msgButtonClick(17);
    WINDOWMANAGER.draw();
    jungle.msgButtonClick(1);
    WINDOWMANAGER.draw();
    BOOST_TEST(ggs.getSelection(AddonId::BROOD_GRAPHICS) == 2u);
    BOOST_TEST(!ggs.wildlifeMask.has_value());

    // A Jungle-only override still applies after the host switches back to Classic graphics.
    auto& mixed = openSettings(true, 1);
    auto& custom = openPicker(mixed);
    custom.msgButtonClick(14);
    custom.msgButtonClick(7); // Giant pangolin, bit 39.
    custom.msgButtonClick(16);
    WINDOWMANAGER.draw();
    auto& classic = openGallery(mixed);
    classic.msgButtonClick(0);
    classic.msgButtonClick(2);
    WINDOWMANAGER.draw();
    auto& saved = openPicker(mixed);
    BOOST_TEST(saved.getCtrl<ctrlButton>(33)->getCheck());
    BOOST_TEST(saved.getCtrl<ctrlButton>(7)->getCheck());
    BOOST_TEST(!saved.getCtrl<ctrlButton>(0)->getCheck());
    saved.msgButtonClick(17);
    WINDOWMANAGER.draw();
    mixed.msgButtonClick(1);
    WINDOWMANAGER.draw();
    BOOST_TEST(ggs.getSelection(AddonId::BROOD_GRAPHICS) == 0u);
    BOOST_REQUIRE(ggs.wildlifeMask.has_value());
    BOOST_TEST(*ggs.wildlifeMask == wildlife::bit(Species::Sheep, wildlife::jungleSet));

    ggs.setSelection(AddonId::BROOD_GRAPHICS, 2);
    auto& winter = openSettings(true, 3);
    auto& ice = openGallery(winter);
    BOOST_TEST(!ice.getCtrl<ctrlButton>(4));
    BOOST_TEST(ice.getCtrl<ctrlButton>(0)->getCheck()); // Unsupported preset falls back to Classic.
    ice.msgButtonClick(3);
    WINDOWMANAGER.draw();
    winter.msgButtonClick(2);
    WINDOWMANAGER.draw();
    BOOST_TEST(ggs.getSelection(AddonId::BROOD_GRAPHICS) == 2u);
}

BOOST_FIXTURE_TEST_CASE(WildlifePickerDraft, uiHelper::Fixture)
{
    std::vector<iwWildlife::Mask> applied;
    auto save = [&](iwWildlife::Mask mask, bool, uint16_t) { applied.push_back(mask); };
    auto& picker = WINDOWMANAGER.show(std::make_unique<iwWildlife>(std::nullopt, 2, false, 0, save));
    WINDOWMANAGER.draw();
    auto click = [&](unsigned id) {
        const auto* button = picker.getCtrl<ctrlButton>(id);
        BOOST_REQUIRE(button);
        MouseCoords mc(button->getDrawPos() + button->getSize() / 2);
        WINDOWMANAGER.msgMouseMove(mc);
        mc.ldown = true;
        WINDOWMANAGER.msgLeftDown(mc);
        mc.ldown = false;
        WINDOWMANAGER.msgLeftUp(mc);
    };
    BOOST_TEST(picker.isModal());
    BOOST_TEST(picker.getCtrl<ctrlButton>(10)->getCheck()); // Map defaults to Wasteland.
    click(14); // Clear across every page.
    for(unsigned page = 0; page < 4; ++page)
    {
        click(8 + page);
        for(unsigned animal = 0; animal < 8; ++animal)
            BOOST_TEST(!picker.getCtrl<ctrlButton>(animal)->getCheck());
        click(page * 2 + 1);
    }
    click(33); // Jungle
    BOOST_TEST(picker.getCtrl<ctrlButton>(33)->getCheck());
    click(7);
    BOOST_TEST(applied.empty());
    click(16); // Apply a mix including the high bit.
    static_cast<Window&>(picker).msgButtonClick(16);
    BOOST_REQUIRE_EQUAL(applied.size(), 1u);
    BOOST_REQUIRE(applied.front().has_value());
    BOOST_TEST(*applied.front() == 0x8080200802ULL);
    WINDOWMANAGER.draw();

    for(unsigned action : {12u, 13u, 14u, 15u})
    {
        auto& next = WINDOWMANAGER.show(std::make_unique<iwWildlife>(applied.front(), 2, false, 0, save));
        static_cast<Window&>(next).msgButtonClick(action);
        static_cast<Window&>(next).msgButtonClick(16);
        WINDOWMANAGER.draw();
    }
    BOOST_REQUIRE_EQUAL(applied.size(), 5u);
    BOOST_TEST(!applied[1].has_value());
    BOOST_TEST(applied[2].value() == wildlife::allSets);
    BOOST_TEST(applied[3].value() == 0u);
    BOOST_TEST(applied[4].value() != 0u);
    BOOST_TEST(applied[4].value() <= wildlife::allSets);
    auto& cancel = WINDOWMANAGER.show(std::make_unique<iwWildlife>(applied.front(), 2, false, 0, save));
    static_cast<Window&>(cancel).msgButtonClick(14);
    WINDOWMANAGER.msgKeyDown(KeyEvent(KeyType::Escape));
    WINDOWMANAGER.draw();
    BOOST_TEST(applied.size() == 5u);
    BOOST_TEST(!WINDOWMANAGER.getTopMostWindow());
}

BOOST_FIXTURE_TEST_CASE(WildlifePickerExtras, uiHelper::Fixture)
{
    uint16_t applied = 0;
    auto save = [&](iwWildlife::Mask mask, bool rare, uint16_t extras) {
        BOOST_TEST(!mask.has_value());
        BOOST_TEST(!rare);
        applied = extras;
    };
    auto& picker = WINDOWMANAGER.show(std::make_unique<iwWildlife>(std::nullopt, 2, false, 0, save));
    WINDOWMANAGER.draw();
    auto click = [&](unsigned id) {
        const auto* button = picker.getCtrl<ctrlButton>(id);
        BOOST_REQUIRE(button);
        BOOST_REQUIRE(button->isVisible());
        MouseCoords mc(button->getDrawPos() + button->getSize() / 2);
        WINDOWMANAGER.msgMouseMove(mc);
        mc.ldown = true;
        WINDOWMANAGER.msgLeftDown(mc);
        mc.ldown = false;
        WINDOWMANAGER.msgLeftUp(mc);
    };
    click(21);
    WINDOWMANAGER.draw();
    BOOST_TEST(!picker.getCtrl<ctrlButton>(0)->isVisible());
    BOOST_TEST(!picker.getCtrl<ctrlButton>(20)->isVisible());
    for(unsigned i = 22; i <= 31; ++i)
        BOOST_TEST(!picker.getCtrl<ctrlButton>(i)->getCheck());
    click(32);
    for(unsigned i = 22; i <= 31; ++i)
        BOOST_TEST(picker.getCtrl<ctrlButton>(i)->getCheck());
    click(32);
    click(22);
    click(31);
    click(10);
    BOOST_TEST(!picker.getCtrl<ctrlButton>(22)->isVisible());
    BOOST_TEST(picker.getCtrl<ctrlButton>(0)->getCheck());
    click(21);
    BOOST_TEST(picker.getCtrl<ctrlButton>(31)->getCheck());
    click(16);
    WINDOWMANAGER.draw();
    BOOST_TEST(applied == 0x201u);

    // Clearing all sets and picking only the peacock must preserve an explicit empty base mask.
    auto extrasOnly = [&](iwWildlife::Mask mask, bool, uint16_t extras) {
        BOOST_REQUIRE(mask.has_value());
        BOOST_TEST(*mask == 0u);
        applied = extras;
    };
    auto& next = WINDOWMANAGER.show(std::make_unique<iwWildlife>(std::nullopt, 2, false, applied, extrasOnly));
    BOOST_TEST(next.getCtrl<ctrlButton>(21)->getCheck());
    auto& window = static_cast<Window&>(next);
    window.msgButtonClick(14);
    window.msgButtonClick(31);
    window.msgButtonClick(16);
    WINDOWMANAGER.draw();
    BOOST_TEST(applied == 0x200u);
}

BOOST_FIXTURE_TEST_CASE(WildlifePickerRareBears, uiHelper::Fixture)
{
    bool applied = false;
    auto save = [&](iwWildlife::Mask mask, bool rare, uint16_t) {
        BOOST_TEST(!mask.has_value());
        applied = rare;
    };
    auto& picker = WINDOWMANAGER.show(std::make_unique<iwWildlife>(std::nullopt, 1, false, 0, save));
    auto* bears = picker.getCtrl<ctrlButton>(20);
    BOOST_REQUIRE(bears);
    auto click = [&](unsigned id) { static_cast<Window&>(picker).msgButtonClick(id); };
    BOOST_TEST(!bears->getCheck());
    click(20);
    BOOST_TEST(bears->getCheck());
    click(0); // Last bear deselected.
    BOOST_TEST(!bears->getEnabled());
    click(20);
    BOOST_TEST(!bears->getCheck());
    click(11);
    click(0); // Winter bear.
    BOOST_TEST(bears->getEnabled());
    click(20);
    BOOST_TEST(bears->getCheck());
    click(12); // Default resets rare bears.
    BOOST_TEST(!bears->getCheck());
    click(20);
    click(16);
    BOOST_TEST(applied);
    WINDOWMANAGER.draw();
}

BOOST_FIXTURE_TEST_CASE(WildlifePickerClient, uiHelper::Fixture)
{
    auto& view = WINDOWMANAGER.show(std::make_unique<iwWildlife>(0u, 0, false, 0, iwWildlife::Apply{}));
    BOOST_TEST(!view.getCtrl<ctrlButton>(16));
    static_cast<Window&>(view).msgButtonClick(0);
    BOOST_TEST(!view.getCtrl<ctrlButton>(0)->getCheck());
    view.sync(0x80000000u, 0, false, 0);
    static_cast<Window&>(view).msgButtonClick(11);
    BOOST_TEST(view.getCtrl<ctrlButton>(7)->getCheck());
    static_cast<Window&>(view).msgButtonClick(14);
    BOOST_TEST(view.getCtrl<ctrlButton>(7)->getCheck());
    view.sync(wildlife::bit(Species::Duck, wildlife::jungleSet), 0, false, 0);
    static_cast<Window&>(view).msgButtonClick(33);
    BOOST_TEST(view.getCtrl<ctrlButton>(6)->getCheck());
    BOOST_TEST(!view.getCtrl<ctrlButton>(7)->getCheck());
    view.sync(std::nullopt, 1, true, 0);
    BOOST_TEST(!view.getCtrl<ctrlButton>(20)->getEnabled());
    static_cast<Window&>(view).msgButtonClick(20);
    BOOST_TEST(view.getCtrl<ctrlButton>(20)->getCheck());
    BOOST_TEST(!view.getCtrl<ctrlButton>(7)->getCheck());
    static_cast<Window&>(view).msgButtonClick(9);
    BOOST_TEST(view.getCtrl<ctrlButton>(7)->getCheck());
    static_cast<Window&>(view).msgButtonClick(21);
    view.sync(std::nullopt, 1, true, 0x0200);
    BOOST_TEST(view.getCtrl<ctrlButton>(31)->getCheck());
    BOOST_TEST(!view.getCtrl<ctrlButton>(32)->getEnabled());
    static_cast<Window&>(view).msgButtonClick(31);
    BOOST_TEST(view.getCtrl<ctrlButton>(31)->getCheck());
    static_cast<Window&>(view).msgButtonClick(17);
    WINDOWMANAGER.draw();
    BOOST_TEST(!WINDOWMANAGER.getTopMostWindow());
}

BOOST_AUTO_TEST_CASE(CheckServerVersionValidity)
{
    LobbyServerInfo info;
    // Empty is invalid
    info.setVersion("");
    BOOST_TEST(!isServerVersionValid(info));
    // Exact match
    info.setVersion(rttr::version::getReadableVersion());
    BOOST_TEST(isServerVersionValid(info));
    // Build with same revision but on 30.07.2012
    info.setVersion("v20120730 - " + rttr::version::getShortRevision());
    BOOST_TEST(isServerVersionValid(info));
    // Build with same revision on a tag
    info.setVersion("v0.8.9 - " + rttr::version::getShortRevision());
    BOOST_TEST(isServerVersionValid(info));
    // Wrong revision (purposely non-hex char to avoid accidental match)
    info.setVersion("v0.8.9 - a1b2z3d");
    BOOST_TEST(!isServerVersionValid(info));
    rttr::test::LogAccessor logAcc;
    // Invalid format (can't get revision)
    info.setVersion("v20120730 " + rttr::version::getShortRevision());
    BOOST_TEST(!isServerVersionValid(info));
    RTTR_REQUIRE_LOG_CONTAINS("Can't get server revision", true);
}

BOOST_AUTO_TEST_SUITE_END()
