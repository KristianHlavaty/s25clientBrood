// SPDX-License-Identifier: GPL-2.0-or-later
// Opt-in, two independent OS processes using production TCP client/server and simulation.
#include "AsyncChecksum.h"
#include "RttrForeachPt.h"
#include "nodeObjs/noAnimal.h"
#include "Game.h"
#include "GameManager.h"
#include "WindowManager.h"
#include "drivers/VideoDriverWrapper.h"
#include "drivers/AudioDriverWrapper.h"
#include "s25util/Log.h"
#include "GamePlayer.h"
#include "GameLobby.h"
#include "GameLobbyController.h"
#include "JoinPlayerInfo.h"
#include "Loader.h"
#include "Settings.h"
#include "BuildingRegister.h"
#include "buildings/nobMilitary.h"
#include "network/ClientInterface.h"
#include "network/CreateServerInfo.h"
#include "network/GameClient.h"
#include "network/GameServer.h"
#include "addons/const_addons.h"
#include "rttr/test/ConfigOverride.hpp"
#include "uiHelper/uiHelpers.hpp"
#include "s25util/Socket.h"
#include <boost/test/unit_test.hpp>
#include <boost/filesystem.hpp>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <thread>

namespace {
struct MultiplayerObserver : ClientInterface {
    std::shared_ptr<Game> game;
    bool failed = false;
    void CI_GameLoading(std::shared_ptr<Game> value) override { game = std::move(value); }
    void CI_Error(ClientError error) override { failed = true; BOOST_ERROR("Client error " << static_cast<int>(error)); }
    void CI_Async(const std::string& values) override { failed = true; BOOST_ERROR("DESYNC " << values); }
};
}
BOOST_AUTO_TEST_CASE(BroodTwoProcessMultiplayer)
{
    const char* role = std::getenv("RTTR_MP_ROLE");
    if(!role) { BOOST_TEST_MESSAGE("Opt-in: run run_multiplayer_v18.py"); return; }
    const bool broodGraphics = std::getenv("RTTR_MP_BROOD_GRAPHICS") != nullptr;
    const bool bears = std::getenv("RTTR_MP_LAND_BEARS") != nullptr;
    const auto* wildlife = std::getenv("RTTR_MP_WILDLIFE");
    const auto* extras = std::getenv("RTTR_MP_EXTRA_WILDLIFE");
    const auto extraMask = extras ? std::stoul(extras, nullptr, 0) : 0u;
    BOOST_REQUIRE(extraMask <= GlobalGameSettings::allExtraWildlife);
    const bool host = std::string(role) == "host";
    const boost::filesystem::path root(std::getenv("RTTR_BROOD_TEST_ROOT"));
    const boost::filesystem::path user(std::getenv("RTTR_MP_USER"));
    boost::filesystem::create_directories(user / "mapsPlayed");
    boost::filesystem::create_directories(user / "replays");
    rttr::test::ConfigOverride gamePath("GAME", root), rttrPath("RTTR", root / "RTTR"), userPath("USERDATA", user);
    uiHelper::initGUITests();
    LOADER.initResourceFolders();
    BOOST_REQUIRE(LOADER.loadFilesAtStart());
    Socket::initialize();
    GameManager manager(LOG, SETTINGS, VIDEODRIVER, AUDIODRIVER, WINDOWMANAGER);
    setGlobalGameManager(&manager);
    SETTINGS.interface.autosaveInterval = 0;
    SETTINGS.lobby.name = host ? "Brood test host" : "Brood test peer";
    auto& client = GAMECLIENT;
    MultiplayerObserver observer;
    client.setInterface(&observer);
    struct Cleanup { ~Cleanup() { GAMECLIENT.setInterface(nullptr); GAMECLIENT.stop(); GAMESERVER.stop(); setGlobalGameManager(nullptr); } } cleanup;
    const auto port = static_cast<uint16_t>(std::stoi(std::getenv("RTTR_MP_PORT")));
    if(host) {
        BOOST_REQUIRE(client.hostGame(CreateServerInfo(ServerType::Direct, port, "Brood regression"),
            MapDescription(std::getenv("RTTR_MP_MAP"), MapType::OldMap)));
    } else BOOST_REQUIRE(client.connect("127.0.0.1", "", ServerType::Direct, port, false, false));
    std::ofstream out((user / "checkpoints.csv").string());
    out << "gf,rng,objects,objectIds,events,eventIds,military,coinCommands\n";
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::minutes(8);
    bool configured=false, countdown=false, started=false;
    unsigned lastGF=0, coinCommands=0;
    const unsigned limit = std::stoul(std::getenv("RTTR_MP_FRAMES"));
    while(std::chrono::steady_clock::now() < deadline && !observer.failed) {
        if(host) GAMESERVER.run();
        client.run();
        if(client.getState() == ClientState::Config) {
            auto lobby = client.getGameLobby();
            GameLobbyController ctrl(lobby, client.getMainPlayer());
            if(!configured && (!host || (lobby->getNumPlayers()>1 && lobby->getPlayer(1).ps == PlayerState::Occupied))) {
                if(host) {
                    for(unsigned i=0;i<lobby->getNumPlayers();++i) {
                        ctrl.setNation(i, i<2 ? Nation::BroodSwarm : PLAYABLE_NATIONS[(i-2)%5]);
                        ctrl.setPortrait(i, i<2 ? 13+i : 0);
                        if(i>=2) ctrl.setPlayerState(i,PlayerState::AI,AI::Info(AI::Type::Default,AI::Level::Hard));
                    }
                    auto ggs=lobby->getSettings();ggs.speed=GameSpeed::VeryFast;ggs.startWares=StartWares::ALot;
                    ggs.objective=GameObjective::None;ggs.randomStartPosition=false;
                    if(std::getenv("RTTR_MP_ADDONS")) for(auto addon:{AddonId::WINE,AddonId::LEATHER,AddonId::CHARBURNER,AddonId::CATAPULT_GRAPHICS}) ggs.setSelection(addon,1);
                    ggs.setSelection(AddonId::BROOD_GRAPHICS, broodGraphics ? 1u : 0u);
                    ggs.extraWildlifeMask = static_cast<uint16_t>(extraMask);
                    if(wildlife)
                        ggs.wildlifeMask = static_cast<uint32_t>(std::stoul(wildlife, nullptr, 0));
                    if(bears)
                    {
                        ggs.rareLandBears = true;
                        ggs.setSelection(AddonId::MORE_ANIMALS, 5);
                    }
                    ctrl.changeGlobalGameSettings(ggs);
                }
                configured=true;
            }
            if(configured && lobby->getPlayer(client.getPlayerId()).nation==Nation::BroodSwarm && !lobby->getPlayer(client.getPlayerId()).isReady) client.commandSetReady(true);
            if(host && configured && !countdown && lobby->getPlayer(0).isReady && lobby->getPlayer(1).isReady) { ctrl.startCountdown(0);countdown=true; }
        }
        if(client.getState()==ClientState::Loading) client.gameLoaded();
        if(client.getState()==ClientState::Game) {
            if(!started) {
                BOOST_REQUIRE(observer.game);
                BOOST_TEST(observer.game->ggs_.extraWildlifeMask == extraMask);
                BOOST_TEST(observer.game->ggs_.isEnabled(AddonId::BROOD_GRAPHICS) == broodGraphics);
                if(wildlife)
                {
                    BOOST_REQUIRE(observer.game->ggs_.wildlifeMask.has_value());
                    BOOST_TEST(*observer.game->ggs_.wildlifeMask == std::stoul(wildlife, nullptr, 0));
                }
                if(bears)
                {
                    BOOST_TEST(observer.game->ggs_.rareLandBears);
                    BOOST_TEST(observer.game->ggs_.getSelection(AddonId::MORE_ANIMALS) == 5u);
                    const auto& world = observer.game->world_;
                    unsigned count = 0;
                    RTTR_FOREACH_PT(MapPoint, world.getSize())
                    {
                        for(const auto& figure : world.getFigures(pt))
                            if(figure.getType() == NodalObjectType::Animal
                               && static_cast<const noAnimal&>(figure).getSpecies() == Species::PolarBear)
                                ++count;
                    }
                    BOOST_TEST_MESSAGE("Starting bears: " << count);
                    BOOST_TEST(count > 0u);
                }
                client.onGameStart();client.toggleHumanAIPlayer(AI::Info(AI::Type::Default,AI::Level::Hard)); if(host) client.setNewSpeed(std::chrono::milliseconds(1));started=true; }
            const unsigned gf=client.getGFNumber();
            if(gf!=lastGF) {
                lastGF=gf;
                auto& buildings=observer.game->world_.getPlayer(client.getPlayerId()).getBuildingRegister().getMilitaryBuildings();
                if(gf%500==0) for(const auto* b:buildings) { client.SetCoinsAllowed(b->getPos(),(gf/500)%2==0);++coinCommands; }
                if(gf%100==0) {const auto c=AsyncChecksum::create(*observer.game);out<<gf<<','<<c.randChecksum<<','<<c.objCt<<','<<c.objIdCt<<','<<c.eventCt<<','<<c.evInstanceCt<<','<<buildings.size()<<','<<coinCommands<<'\n';out.flush();}
                if(gf>=limit) {
                    std::ofstream((user / "reached-target").string()) << gf;
                    const auto peer = user.parent_path() / (host ? "peer" : "host") / "reached-target";
                    if(boost::filesystem::exists(peer)) break;
                }
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    BOOST_TEST(!observer.failed);
    BOOST_TEST(lastGF>=limit);
    BOOST_TEST(coinCommands>0u);
    if(observer.game && lastGF>=limit) BOOST_TEST(client.saveToFile(user / "final.sav"));
    observer.game.reset();
}
