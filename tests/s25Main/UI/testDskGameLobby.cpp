// Copyright (C) 2005 - 2021 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "GameLobby.h"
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
#include "desktops/dskGameLobby.h"
#include "desktops/dskLobby.h"
#include "driver/KeyEvent.h"
#include "driver/MouseCoords.h"
#include "ingameWindows/iwPlayerColor.h"
#include "ingameWindows/iwPortrait.h"
#include "uiHelper/uiHelpers.hpp"
#include "gameData/PortraitConsts.h"
#include "liblobby/LobbyServerInfo.h"
#include <rttr/test/LogAccessor.hpp>
#include <turtle/mock.hpp>
#include <boost/test/unit_test.hpp>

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
