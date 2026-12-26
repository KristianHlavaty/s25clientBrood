// Copyright (C) 2005 - 2024 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "GameCommands.h"
#include "GameEvent.h"
#include "GamePlayer.h"
#include "GlobalGameSettings.h"
#include "PointOutput.h"
#include "Replay.h"
#include "RttrForeachPt.h"
#include "Savegame.h"
#include "SerializedGameData.h"
#include "Ware.h"
#include "addons/Addon.h"
#include "buildings/nobBaseWarehouse.h"
#include "buildings/nobUsual.h"
#include "buildings/noBuildingSite.h"
#include "gameData/BroodBuildingPlacement.h"
#include "factories/BuildingFactory.h"
#include "factories/GameCommandFactory.h"
#include "figures/nofHunter.h"
#include "helpers/OptionalIO.h"
#include "helpers/format.hpp"
#include "helpers/serializeEnums.h"
#include "network/GameMessage_Chat.h"
#include "network/PlayerGameCommands.h"
#include "worldFixtures/CreateEmptyWorld.h"
#include "worldFixtures/MockLocalGameState.h"
#include "worldFixtures/WorldFixture.h"
#include "world/MapLoader.h"
#include "nodeObjs/noAnimal.h"
#include "gameData/Wildlife.h"
#include "nodeObjs/noFire.h"
#include "nodeObjs/noFlag.h"
#include "gameTypes/GameTypesOutput.h"
#include "gameTypes/MapInfo.h"
#include "gameTypes/MineResourceBehavior.h"
#include "s25util/tmpFile.h"
#include <rttr/test/random.hpp>
#include <rttr/test/testHelpers.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/test/unit_test.hpp>
#include <memory>

// LCOV_EXCL_START
BOOST_TEST_DONT_PRINT_LOG_VALUE(Resource)
BOOST_TEST_DONT_PRINT_LOG_VALUE(AddonId)
BOOST_TEST_DONT_PRINT_LOG_VALUE(MineResourceBehavior)
BOOST_TEST_DONT_PRINT_LOG_VALUE(nofBuildingWorker::State)
// LCOV_EXCL_STOP

namespace {
using EmptyWorldFixture1P = WorldFixture<CreateEmptyWorld, 1>;
struct RandWorldFixture : public WorldFixture<CreateEmptyWorld, 4>
{
    RandWorldFixture()
    {
        RTTR_FOREACH_PT(MapPoint, world.getSize())
        {
            MapNode& worldNode = world.getNodeWriteable(pt);
            worldNode.altitude = rttr::test::randomValue(10, 20);
            worldNode.shadow = rttr::test::randomValue(0, 20);
            worldNode.resources = Resource(rttr::test::randomValue<uint8_t>());
            worldNode.reserved = rttr::test::randomValue(0, 1) == 0;
            worldNode.seaId = SeaId(rttr::test::randomValue(0, 20));
            worldNode.harborId = HarborId(rttr::test::randomValue(0, 20));
        }
        world.initAfterLoad();
        world.getPlayer(0).name = "Human";
        world.getPlayer(1).ps = PlayerState::AI; //-V807
        world.getPlayer(1).aiInfo = AI::Info(AI::Type::Default, AI::Level::Medium);
        world.getPlayer(1).name = "PlAI";
        world.getPlayer(2).ps = PlayerState::Locked;
        world.getPlayer(3).ps = PlayerState::AI; //-V807
        world.getPlayer(3).aiInfo = AI::Info(AI::Type::Default, AI::Level::Easy);
        world.getPlayer(3).name = "PlAI2";

        ggs.speed = GameSpeed::VeryFast;
    }
};

struct GetTestCommands : public GameCommandFactory
{
    PlayerGameCommands result;

    GetTestCommands& create(const Game& game)
    {
        result.checksum = AsyncChecksum::create(game);
        SetFlag(MapPoint(4, 5));
        SetCoinsAllowed(MapPoint(42, 24), false);
        return *this;
    }

protected:
    bool addGC(gc::GameCommandPtr gc) override
    {
        result.gcs.push_back(gc);
        return true;
    }
};

void addReplayCmds(Replay& replay, const PlayerGameCommands& cmds)
{
    replay.updateLastGF(1);
    replay.addChatCommand(1, 2, ChatDestination::Enemies, "Hello");
    replay.addChatCommand(1, 3, ChatDestination::All, "Hello2");
    replay.addChatCommand(2, 2, ChatDestination::Allies, "Hello3");

    replay.addGameCommand(2, 0, cmds);
    replay.addChatCommand(2, 2, ChatDestination::Enemies, "Hello4");
    replay.updateLastGF(5);
}

void checkReplayCmds(Replay& loadReplay, const PlayerGameCommands& recordedCmds)
{
    BOOST_TEST_REQUIRE(loadReplay.isReplaying());

    auto gf = loadReplay.readGF();
    BOOST_TEST(gf == 1u);
    {
        const auto cmd = get<Replay::ChatCommand>(loadReplay.readCommand());
        BOOST_TEST(cmd.player == 2);
        BOOST_TEST(cmd.dest == ChatDestination::Enemies);
        BOOST_TEST(cmd.msg == "Hello");
    }

    gf = loadReplay.readGF();
    BOOST_TEST(gf == 1u);
    {
        const auto cmd = get<Replay::ChatCommand>(loadReplay.readCommand());
        BOOST_TEST(cmd.player == 3);
        BOOST_TEST(cmd.dest == ChatDestination::All);
        BOOST_TEST(cmd.msg == "Hello2");
    }

    gf = loadReplay.readGF();
    BOOST_TEST(gf == 2u);
    {
        const auto cmd = get<Replay::ChatCommand>(loadReplay.readCommand());
        BOOST_TEST(cmd.player == 2);
        BOOST_TEST(cmd.dest == ChatDestination::Allies);
        BOOST_TEST(cmd.msg == "Hello3");
    }

    gf = loadReplay.readGF();
    BOOST_TEST(gf == 2u);
    {
        const auto cmd = get<Replay::GameCommand>(loadReplay.readCommand());
        BOOST_TEST(cmd.player == 0);
        BOOST_TEST(cmd.cmds.checksum == recordedCmds.checksum);
        BOOST_TEST(cmd.cmds.gcs.size() == recordedCmds.gcs.size());
        BOOST_TEST(dynamic_cast<gc::SetFlag*>(cmd.cmds.gcs[0].get()));
        BOOST_TEST(dynamic_cast<gc::SetCoinsAllowed*>(cmd.cmds.gcs[1].get()));
    }

    gf = loadReplay.readGF();
    BOOST_TEST(gf == 2u);
    {
        const auto cmd = get<Replay::ChatCommand>(loadReplay.readCommand());
        BOOST_TEST(cmd.player == 2);
        BOOST_TEST(cmd.dest == ChatDestination::Enemies);
        BOOST_TEST(cmd.msg == "Hello4");
    }

    gf = loadReplay.readGF();
    BOOST_TEST(!gf);
}

void pushSerializedGGSHeader(Serializer& ser)
{
    helpers::pushEnum<uint8_t>(ser, GameSpeed::Normal);
    helpers::pushEnum<uint8_t>(ser, GameObjective::None);
    helpers::pushEnum<uint8_t>(ser, StartWares::Normal);
    ser.pushBool(false);
    helpers::pushEnum<uint8_t>(ser, Exploration::FogOfWar);
    ser.pushBool(true);
    ser.pushBool(false);
}
} // namespace

BOOST_AUTO_TEST_SUITE(Serialization)

BOOST_AUTO_TEST_CASE(SerializeGGS)
{
    GlobalGameSettings ggs;
    ggs.speed = rttr::test::randomEnum<GameSpeed>();
    ggs.objective = rttr::test::randomEnum<GameObjective>();
    ggs.startWares = rttr::test::randomEnum<StartWares>();
    ggs.lockedTeams = rttr::test::randomBool();
    ggs.exploration = rttr::test::randomEnum<Exploration>();
    ggs.teamView = rttr::test::randomBool();
    ggs.randomStartPosition = rttr::test::randomBool();
    for(unsigned i = 0; i < ggs.getNumAddons(); i++)
    {
        const auto* addon = ggs.getAddon(i);
        BOOST_TEST_REQUIRE(addon);
        ggs.setSelection(addon->getId(), rttr::test::randomValue(0u, addon->getNumOptions() - 1));
    }
    ::Serializer ser;
    ggs.serialize(ser);
    ::Serializer loader(ser.getData(), ser.getLength());
    GlobalGameSettings ggsLoaded;
    ggsLoaded.deserialize(loader);
    BOOST_TEST(ggs.speed == ggsLoaded.speed);
    BOOST_TEST(ggs.objective == ggsLoaded.objective);
    BOOST_TEST(ggs.startWares == ggsLoaded.startWares);
    BOOST_TEST(ggs.lockedTeams == ggsLoaded.lockedTeams);
    BOOST_TEST(ggs.exploration == ggsLoaded.exploration);
    BOOST_TEST(ggs.teamView == ggsLoaded.teamView);
    BOOST_TEST(ggs.randomStartPosition == ggsLoaded.randomStartPosition);
    for(unsigned i = 0; i < ggs.getNumAddons(); i++)
    {
        const auto* addon = ggs.getAddon(i);
        const auto* addonLoaded = ggsLoaded.getAddon(i);
        BOOST_TEST_REQUIRE(addonLoaded);
        BOOST_TEST_REQUIRE(addon->getId() == addonLoaded->getId());
        BOOST_TEST(ggs.getSelection(addon->getId()) == ggsLoaded.getSelection(addon->getId()));
    }
}

BOOST_AUTO_TEST_CASE(WildlifeOverridesAreOptionalMatchSettings)
{
    GlobalGameSettings settings;
    BOOST_TEST(!settings.wildlifeMask.has_value());
    BOOST_TEST(!settings.rareLandBears);
    Serializer defaults;
    settings.serialize(defaults);
    GlobalGameSettings loaded;
    for(const uint64_t mask : {0ull, 0x80000001ull, 0x01020408ull, 0xFF00000000ull, 0xFFFFFFFFFFull, 0xFFFFFFFFull})
    {
        settings.wildlifeMask = mask;
        settings.resetAddons();
        GlobalGameSettings copy(settings);
        GlobalGameSettings assigned;
        assigned = copy;
        BOOST_REQUIRE(assigned.wildlifeMask.has_value());
        BOOST_TEST(*assigned.wildlifeMask == mask);

        Serializer data;
        assigned.serialize(data);
        BOOST_TEST(data.getLength() == defaults.getLength() + (mask > UINT32_MAX ? 16u : 8u));
        Serializer reader(data.getData(), data.getLength());
        loaded.deserialize(reader);
        BOOST_REQUIRE(loaded.wildlifeMask.has_value());
        BOOST_TEST(*loaded.wildlifeMask == mask);
    }

    settings.rareLandBears = true;
    settings.setSelection(AddonId::MORE_ANIMALS, 5);
    for(const bool useMask : {true, false})
    {
        if(!useMask)
            settings.wildlifeMask.reset();
        GlobalGameSettings copy(settings);
        GlobalGameSettings assigned;
        assigned = copy;
        BOOST_TEST(assigned.rareLandBears);
        Serializer data;
        assigned.serialize(data);
        BOOST_TEST(data.getLength() == defaults.getLength() + (useMask ? 16u : 8u));
        Serializer reader(data.getData(), data.getLength());
        loaded.deserialize(reader);
        BOOST_TEST(loaded.rareLandBears);
        BOOST_TEST(loaded.wildlifeMask.has_value() == useMask);
        BOOST_TEST(loaded.getSelection(AddonId::MORE_ANIMALS) == 5u);
    }

    // Reading the v35 format or starting another map must clear any previous override.
    loaded.wildlifeMask = 0u;
    settings.wildlifeMask = 0u;
    Serializer legacy(defaults.getData(), defaults.getLength());
    loaded.deserialize(legacy);
    BOOST_TEST(!loaded.wildlifeMask.has_value());
    BOOST_TEST(!loaded.rareLandBears);
    settings.loadSettings();
    BOOST_TEST(!settings.wildlifeMask.has_value());
    BOOST_TEST(!settings.rareLandBears);
}

BOOST_AUTO_TEST_CASE(ExtraWildlifeIsOptInPerMatch)
{
    GlobalGameSettings settings;
    BOOST_TEST(settings.extraWildlifeMask == 0u);
    Serializer defaults;
    settings.serialize(defaults);
    GlobalGameSettings loaded;
    for(const unsigned mask : {1u, 0x200u, 0x155u, 0x3FFu})
    {
        settings.extraWildlifeMask = static_cast<uint16_t>(mask);
        GlobalGameSettings copy(settings);
        GlobalGameSettings assigned;
        assigned = copy;
        BOOST_TEST(assigned.extraWildlifeMask == mask);
        Serializer data;
        assigned.serialize(data);
        BOOST_TEST(data.getLength() == defaults.getLength() + 8u);
        Serializer reader(data.getData(), data.getLength());
        loaded.deserialize(reader);
        BOOST_TEST(loaded.extraWildlifeMask == mask);
        BOOST_TEST(!loaded.wildlifeMask.has_value());
        BOOST_TEST(!loaded.rareLandBears);
    }
    Serializer legacy(defaults.getData(), defaults.getLength());
    loaded.deserialize(legacy);
    BOOST_TEST(loaded.extraWildlifeMask == 0u);
    settings.loadSettings();
    BOOST_TEST(settings.extraWildlifeMask == 0u);
}

BOOST_AUTO_TEST_CASE(BroodGraphicsAreOptInForNewAndLegacyGames)
{
    GlobalGameSettings ggs;
    BOOST_TEST_REQUIRE(ggs.getAddon(AddonId::BROOD_GRAPHICS));
    BOOST_TEST(!ggs.isEnabled(AddonId::BROOD_GRAPHICS));

    ggs.setSelection(AddonId::BROOD_GRAPHICS, 1);
    Serializer current;
    ggs.serialize(current);
    Serializer reader(current.getData(), current.getLength());
    GlobalGameSettings loaded;
    loaded.deserialize(reader);
    BOOST_TEST(loaded.isEnabled(AddonId::BROOD_GRAPHICS));

    ggs.setSelection(AddonId::BROOD_GRAPHICS, 2);
    Serializer jungle;
    ggs.serialize(jungle);
    Serializer jungleReader(jungle.getData(), jungle.getLength());
    loaded.deserialize(jungleReader);
    BOOST_TEST(loaded.getSelection(AddonId::BROOD_GRAPHICS) == 2u);

    // Loading a pre-toggle match must clear the previous match's graphics selection.
    Serializer legacy;
    pushSerializedGGSHeader(legacy);
    legacy.pushUnsignedInt(0);
    Serializer oldReader(legacy.getData(), legacy.getLength());
    loaded.deserialize(oldReader);
    BOOST_TEST(!loaded.isEnabled(AddonId::BROOD_GRAPHICS));
}

BOOST_AUTO_TEST_CASE(LegacyInexhaustibleMinesDeserializeMigratesToPerMineBehaviors)
{
    Serializer ser;
    pushSerializedGGSHeader(ser);
    ser.pushUnsignedInt(1);
    ser.pushUnsignedInt(static_cast<unsigned>(AddonId::INEXHAUSTIBLE_MINES));
    ser.pushUnsignedInt(1);

    Serializer loader(ser.getData(), ser.getLength());
    GlobalGameSettings ggsLoaded;
    ggsLoaded.deserialize(loader);

    for(const BuildingType mineType :
        {BuildingType::GraniteMine, BuildingType::CoalMine, BuildingType::IronMine, BuildingType::GoldMine})
        BOOST_TEST(getMineResourceBehavior(ggsLoaded, mineType) == MineResourceBehavior::Inexhaustible);
    BOOST_TEST(ggsLoaded.getSelection(AddonId::INEXHAUSTIBLE_MINES) == 0u);
}

BOOST_AUTO_TEST_CASE(LegacyInexhaustibleMinesDeserializeAlsoMigratesLegacyGraniteAddonValue)
{
    // Old data always contains an explicit value for GRANITEMINE_RESOURCE_BEHAVIOR, because that
    // id reuses the slot of the former INEXHAUSTIBLE_GRANITEMINES addon which was always serialized. Before this
    // refactor the separate INEXHAUSTIBLE_MINES setting turned granite mines inexhaustible on its own, so migration
    // must not let a disabled granite value suppress that: granite still becomes Inexhaustible here.
    Serializer ser;
    pushSerializedGGSHeader(ser);
    ser.pushUnsignedInt(2);
    ser.pushUnsignedInt(static_cast<unsigned>(AddonId::INEXHAUSTIBLE_MINES));
    ser.pushUnsignedInt(1);
    ser.pushUnsignedInt(static_cast<unsigned>(AddonId::GRANITEMINE_RESOURCE_BEHAVIOR));
    ser.pushUnsignedInt(0);

    Serializer loader(ser.getData(), ser.getLength());
    GlobalGameSettings ggsLoaded;
    ggsLoaded.deserialize(loader);

    for(const BuildingType mineType :
        {BuildingType::GraniteMine, BuildingType::CoalMine, BuildingType::IronMine, BuildingType::GoldMine})
        BOOST_TEST(getMineResourceBehavior(ggsLoaded, mineType) == MineResourceBehavior::Inexhaustible);
}

BOOST_AUTO_TEST_CASE(LegacyInexhaustibleMinesDeserializeDoesNotOverridePerMineBehavior)
{
    Serializer ser;
    pushSerializedGGSHeader(ser);
    ser.pushUnsignedInt(2);
    ser.pushUnsignedInt(static_cast<unsigned>(AddonId::INEXHAUSTIBLE_MINES));
    ser.pushUnsignedInt(1);
    ser.pushUnsignedInt(static_cast<unsigned>(AddonId::COALMINE_RESOURCE_BEHAVIOR));
    ser.pushUnsignedInt(static_cast<unsigned>(MineResourceBehavior::S4LikeExhaustion));

    Serializer loader(ser.getData(), ser.getLength());
    GlobalGameSettings ggsLoaded;
    ggsLoaded.deserialize(loader);

    BOOST_TEST(getMineResourceBehavior(ggsLoaded, BuildingType::CoalMine) == MineResourceBehavior::S4LikeExhaustion);
    BOOST_TEST(getMineResourceBehavior(ggsLoaded, BuildingType::GraniteMine) == MineResourceBehavior::Inexhaustible);
    BOOST_TEST(getMineResourceBehavior(ggsLoaded, BuildingType::IronMine) == MineResourceBehavior::Inexhaustible);
    BOOST_TEST(getMineResourceBehavior(ggsLoaded, BuildingType::GoldMine) == MineResourceBehavior::Inexhaustible);
}

BOOST_FIXTURE_TEST_CASE(BaseSaveLoad, RandWorldFixture)
{
    MockLocalGameState lgsGame;
    const std::string luaScript = helpers::format(
      "-- Hello World\n function getRequiredLuaVersion()\n return %1%\n end", LuaInterfaceGameBase::getVersion());
    {
        MapLoader loader(world);
        TmpFile validLuaFile(".lua");
        validLuaFile.getStream() << luaScript;
        validLuaFile.close();

        BOOST_TEST_REQUIRE(loader.loadLuaScript(*game, lgsGame, validLuaFile.filePath));
        BOOST_TEST(world.hasLua());
    }

    const MapPoint hqPos = world.getPlayer(0).getHQPos();
    auto& hq = ensureNonNull(world.getSpecObj<nobBaseWarehouse>(hqPos));
    auto& hqFlag = ensureNonNull(hq.getFlag());
    const MapPoint usualBldPos = world.makeMapPoint(hqPos + Position(3, 0));
    auto* usualBld = static_cast<nobUsual*>(
      BuildingFactory::createBuilding(world, BuildingType::Bakery, usualBldPos, 0, Nation::Vikings));
    world.recalcBQAroundPointBig(usualBldPos);
    world.BuildRoad(0, false, hqFlag.getPos(), std::vector<Direction>(3, Direction::East));
    usualBld->is_working = true;

    // Add 3 fires with first between the others to have a mixed event order in the same GF
    for(const auto& offset : {Position(8, 0), Position(7, 0), Position(9, 0)})
    {
        const auto pt = world.makeMapPoint(hqPos + offset);
        BOOST_TEST_REQUIRE(!world.getNode(pt).obj);
        world.setNO(pt, new noFire(pt, false));
        world.recalcBQAroundPoint(pt);
    }

    for(unsigned i = 0; i < 100; i++)
        em.executeNextGF();

    // Do this after running GFs to keep the state
    // Add ware to flag
    auto ware = std::make_unique<Ware>(GoodType::Flour, usualBld, &hqFlag);
    ware->waitAtFlag(hqFlag);
    ware->recalcRoute();
    hqFlag.addWare(std::move(ware));
    // Add a ware waiting in a warehouse. See https://github.com/Return-To-The-Roots/s25client/issues/1293
    ware = std::make_unique<Ware>(GoodType::Flour, usualBld, &hq);
    hq.addWaitingWare(std::move(ware));

    Savegame save;

    for(const auto& player : world.getPlayers())
        save.addPlayer(player);

    save.ggs = ggs;
    save.ggs.wildlifeMask = 0x81002402u;
    save.ggs.rareLandBears = true;
    save.start_gf = em.getCurrentGF();
    save.sgd.makeSnapshot(*game);

    TmpFile tmpFile;
    BOOST_TEST_REQUIRE(tmpFile.isValid());
    tmpFile.close();

    s25util::time64_t saveTime = s25util::Time::currentTime();
    BOOST_TEST_REQUIRE(save.save(tmpFile.filePath, "MapTitle"));
    BOOST_TEST(save.getSaveTime() - saveTime <= 20); // 20s difference max
    const unsigned origObjNum = GameObject::getNumObjs();
    const unsigned origObjIdNum = GameObject::getObjIDCounter();

    for(const auto what : {SaveGameDataToLoad::Header, SaveGameDataToLoad::HeaderAndSettings, SaveGameDataToLoad::All})
    {
        Savegame loadSave;
        BOOST_TEST_REQUIRE(loadSave.load(tmpFile.filePath, what));
        BOOST_TEST(loadSave.getMinorVersion() == 3u);
        BOOST_TEST(loadSave.getSaveTime() == save.getSaveTime());
        BOOST_TEST(loadSave.getMapName() == "MapTitle");
        BOOST_TEST(loadSave.getPlayerNames().size() == 3u);
        BOOST_TEST(loadSave.getPlayerNames()[0] == "Human");
        BOOST_TEST(loadSave.getPlayerNames()[1] == "PlAI");
        BOOST_TEST(loadSave.getPlayerNames()[2] == "PlAI2");
        BOOST_TEST(loadSave.start_gf == em.getCurrentGF());
        // Players are loaded with the settings
        if(what == SaveGameDataToLoad::Header)
        {
            BOOST_TEST(loadSave.getNumPlayers() == 0u);
        } else
        {
            BOOST_TEST_REQUIRE(loadSave.getNumPlayers() == 4u);
            for(unsigned j = 0; j < 4; j++)
            {
                const BasePlayerInfo& loadPlayer = loadSave.getPlayer(j);
                const BasePlayerInfo& worldPlayer = world.getPlayer(j);
                BOOST_TEST(loadPlayer.ps == worldPlayer.ps);
                if(!loadPlayer.isUsed())
                    continue;
                BOOST_TEST(loadPlayer.name == worldPlayer.name);
                if(!loadPlayer.isHuman())
                {
                    BOOST_TEST(loadPlayer.aiInfo.type == worldPlayer.aiInfo.type);
                    BOOST_TEST(loadPlayer.aiInfo.level == worldPlayer.aiInfo.level);
                }
            }
            BOOST_TEST(loadSave.ggs.speed == ggs.speed);
            BOOST_REQUIRE(loadSave.ggs.wildlifeMask.has_value());
            BOOST_TEST(*loadSave.ggs.wildlifeMask == 0x81002402u);
            BOOST_TEST(loadSave.ggs.rareLandBears);
        }
        if(what != SaveGameDataToLoad::All)
            BOOST_TEST(loadSave.sgd.getLength() == 0u);
        else
        {
            std::vector<PlayerInfo> players;
            for(unsigned j = 0; j < 4; j++)
                players.push_back(PlayerInfo(loadSave.getPlayer(j)));
            Game game(save.ggs, loadSave.start_gf, players);
            MockLocalGameState localGameState;
            save.sgd.readSnapshot(game, localGameState);
            game.world_.initAfterLoad();
            const World& newWorld = game.world_;
            auto& newEm = static_cast<TestEventManager&>(game.world_.getEvMgr());

            BOOST_TEST(newWorld.getSize() == world.getSize());
            BOOST_TEST(newEm.getCurrentGF() == em.getCurrentGF());
            BOOST_TEST(GameObject::getNumObjs() == origObjNum);
            BOOST_TEST(GameObject::getObjIDCounter() == origObjIdNum);
            std::vector<const GameEvent*> worldEvs = em.getEvents();
            std::vector<const GameEvent*> loadEvs = newEm.getEvents();
            BOOST_TEST(worldEvs.size() == loadEvs.size());
            for(unsigned j = 0; j < worldEvs.size(); ++j)
            {
                BOOST_TEST(worldEvs[j]->getInstanceId() == loadEvs[j]->getInstanceId());
                BOOST_TEST(worldEvs[j]->startGF == loadEvs[j]->startGF);
                BOOST_TEST(worldEvs[j]->length == loadEvs[j]->length);
                BOOST_TEST(worldEvs[j]->id == loadEvs[j]->id);
            }
            RTTR_FOREACH_PT(MapPoint, world.getSize())
                BOOST_TEST_CONTEXT("Point " << pt)
                {
                    const MapNode& worldNode = world.getNode(pt);
                    const MapNode& loadNode = newWorld.getNode(pt);
                    BOOST_TEST(loadNode.roads == worldNode.roads, boost::test_tools::per_element());
                    BOOST_TEST(loadNode.altitude == worldNode.altitude);
                    BOOST_TEST(loadNode.shadow == worldNode.shadow);
                    BOOST_TEST(loadNode.t1 == worldNode.t1);
                    BOOST_TEST(loadNode.t2 == worldNode.t2);
                    BOOST_TEST(loadNode.resources == worldNode.resources);
                    BOOST_TEST(loadNode.reserved == worldNode.reserved);
                    BOOST_TEST(loadNode.owner == worldNode.owner);
                    BOOST_TEST(loadNode.bq == worldNode.bq);
                    BOOST_TEST(loadNode.seaId == worldNode.seaId);
                    BOOST_TEST(loadNode.harborId == worldNode.harborId);
                    BOOST_TEST((loadNode.obj != nullptr) == (worldNode.obj != nullptr));
                }
            const auto* newUsual = newWorld.getSpecObj<nobUsual>(usualBldPos);
            BOOST_TEST_REQUIRE(newUsual);
            BOOST_TEST(newUsual->is_working == usualBld->is_working);
            BOOST_TEST(newUsual->hasWorker() == usualBld->hasWorker());
            BOOST_TEST(newUsual->getProductivity() == usualBld->getProductivity());

            auto* hqLoaded = world.getSpecObj<nobBaseWarehouse>(hqPos);
            BOOST_TEST_REQUIRE(hqLoaded);
            auto* hqFlagLoaded = hqLoaded->getFlag();
            BOOST_TEST_REQUIRE(hqFlagLoaded);
            BOOST_TEST(hqFlagLoaded->getNumWares() == 1u);

            BOOST_TEST_REQUIRE(world.hasLua());
            BOOST_TEST(world.getLua().getScript() == luaScript);

            SerializedGameData loadedSgd;
            loadedSgd.makeSnapshot(game);
            BOOST_REQUIRE_EQUAL_COLLECTIONS(loadedSgd.getData(), loadedSgd.getData() + loadedSgd.getLength(),
                                            save.sgd.getData(), save.sgd.getData() + save.sgd.getLength());
        }
    }
}

BOOST_FIXTURE_TEST_CASE(ExtraWildlifeSave, EmptyWorldFixture1P)
{
    ggs.extraWildlifeMask = 0x201u;
    ggs.wildlifeMask = 0u;
    ggs.rareLandBears = true;
    Savegame save;
    for(const auto& player : world.getPlayers())
        save.addPlayer(player);
    save.ggs = ggs;
    save.start_gf = em.getCurrentGF();
    save.sgd.makeSnapshot(*game);
    TmpFile tmpFile;
    BOOST_REQUIRE(tmpFile.isValid());
    tmpFile.close();
    BOOST_REQUIRE(save.save(tmpFile.filePath, "Extra wildlife"));
    Savegame loaded;
    BOOST_REQUIRE(loaded.load(tmpFile.filePath, SaveGameDataToLoad::All));
    BOOST_TEST(loaded.getMinorVersion() == 4u);
    BOOST_TEST(loaded.ggs.extraWildlifeMask == 0x201u);
    BOOST_REQUIRE(loaded.ggs.wildlifeMask.has_value());
    BOOST_TEST(*loaded.ggs.wildlifeMask == 0u);
    BOOST_TEST(loaded.ggs.rareLandBears);

    save.ggs.wildlifeMask = wildlife::bit(Species::Sheep, wildlife::jungleSet) | wildlife::bit(Species::Stag, 1);
    BOOST_REQUIRE(save.save(tmpFile.filePath, "Mixed Jungle wildlife"));
    BOOST_REQUIRE(loaded.load(tmpFile.filePath, SaveGameDataToLoad::All));
    BOOST_TEST(loaded.getMinorVersion() == 5u);
    BOOST_REQUIRE(loaded.ggs.wildlifeMask == save.ggs.wildlifeMask);
    BOOST_TEST(loaded.ggs.extraWildlifeMask == 0x201u);
    BOOST_TEST(loaded.ggs.rareLandBears);
}

struct ReplayMapFixture
{
    MapInfo map;
    std::vector<PlayerInfo> players;

    ReplayMapFixture() : players(4)
    {
        map.type = MapType::OldMap;
        map.title = "MapTitle";
        map.filepath = "Map.swd";
        map.luaFilepath = "Map.lua";
        map.mapData.data = std::vector<char>(rttr::test::randomValue(30, 60), rttr::test::randomValue<int8_t>());
        map.mapData.uncompressedLength = rttr::test::randomValue(20, 50);
        map.luaData.data = std::vector<char>(rttr::test::randomValue(30, 60), rttr::test::randomValue<int8_t>());
        map.luaData.uncompressedLength = rttr::test::randomValue(20, 50);

        players[0].ps = PlayerState::Occupied;
        players[0].name = "Human";
        players[1].ps = PlayerState::AI;
        players[1].aiInfo = AI::Info(rttr::test::randomEnum<AI::Type>(), rttr::test::randomEnum<AI::Level>());
        players[1].name = "PlAI";
        players[2].ps = PlayerState::Locked;
        players[3].ps = PlayerState::AI;
        players[3].aiInfo = AI::Info(rttr::test::randomEnum<AI::Type>(), rttr::test::randomEnum<AI::Level>());
        players[3].name = "PlAI2";
    }
};

BOOST_FIXTURE_TEST_CASE(EmptyReplayRecordingIsRemoved, ReplayMapFixture)
{
    Replay replay;
    for(const BasePlayerInfo& player : players)
        replay.addPlayer(player);
    replay.ggs.speed = GameSpeed::VeryFast;

    TmpFile tmpFile(".rpl");
    BOOST_TEST_REQUIRE(tmpFile.isValid());
    tmpFile.close();
    bfs::remove(tmpFile.filePath);

    BOOST_TEST_REQUIRE(replay.startRecording(tmpFile.filePath, map, 42));
    BOOST_TEST_REQUIRE(replay.isRecording());
    BOOST_TEST(replay.getLastGF() == 0u);

    BOOST_TEST_REQUIRE(replay.stopRecording());
    BOOST_TEST_REQUIRE(!replay.isRecording());
    BOOST_TEST(!bfs::exists(tmpFile.filePath));
}

static void checkWildlifeReplay(ReplayMapFixture& fixture, bool bears, uint16_t extraMask, unsigned expectedVersion,
                                std::optional<uint64_t> mask = {})
{
    Replay replay;
    for(const BasePlayerInfo& player : fixture.players)
        replay.addPlayer(player);
    replay.ggs.rareLandBears = bears;
    replay.ggs.extraWildlifeMask = extraMask;
    replay.ggs.wildlifeMask = mask;
    TmpFile tmpFile;
    BOOST_TEST_REQUIRE(tmpFile.isValid());
    tmpFile.close();
    bfs::remove(tmpFile.filePath);
    BOOST_TEST_REQUIRE(replay.startRecording(tmpFile.filePath, fixture.map, 42));
    GlobalGameSettings ggs = replay.ggs;
    Game game(ggs, 0u, fixture.players);
    PlayerGameCommands cmds = GetTestCommands().create(game).result;
    addReplayCmds(replay, cmds);
    BOOST_TEST_REQUIRE(replay.stopRecording());

    Replay loaded;
    BOOST_TEST_REQUIRE(loaded.loadHeader(tmpFile.filePath));
    BOOST_TEST(loaded.getMinorVersion() == expectedVersion);
    MapInfo newMap;
    BOOST_TEST_REQUIRE(loaded.loadGameData(newMap));
    BOOST_TEST(loaded.ggs.rareLandBears == bears);
    BOOST_TEST(loaded.ggs.extraWildlifeMask == extraMask);
    BOOST_REQUIRE(loaded.ggs.wildlifeMask == mask);
}

BOOST_FIXTURE_TEST_CASE(ReplayWithJungleWildlife, ReplayMapFixture)
{
    checkWildlifeReplay(*this, true, 0, 8, wildlife::bit(Species::PolarBear, wildlife::jungleSet));
}

BOOST_FIXTURE_TEST_CASE(ReplayWithRareBearsAndDefaultWildlife, ReplayMapFixture)
{
    checkWildlifeReplay(*this, true, 0, 6);
}

BOOST_FIXTURE_TEST_CASE(ReplayWithExtraWildlife, ReplayMapFixture)
{
    checkWildlifeReplay(*this, false, GlobalGameSettings::allExtraWildlife, 7);
}

BOOST_FIXTURE_TEST_CASE(ReplayWithMap, ReplayMapFixture)
{
    Replay replay;
    BOOST_TEST_REQUIRE(!replay.isRecording());
    BOOST_TEST_REQUIRE(!replay.isReplaying());
    for(const BasePlayerInfo& player : players)
        replay.addPlayer(player);
    replay.ggs.speed = GameSpeed::VeryFast;
    replay.ggs.wildlifeMask = 0u;

    TmpFile tmpFile;
    BOOST_TEST_REQUIRE(tmpFile.isValid());
    tmpFile.close();
    // No overwrite
    BOOST_TEST_REQUIRE(!replay.startRecording(tmpFile.filePath, map, 815));
    BOOST_TEST_REQUIRE(!replay.isRecording());
    BOOST_TEST(!replay.isReplaying());

    bfs::remove(tmpFile.filePath);
    s25util::time64_t saveTime = s25util::Time::currentTime();
    BOOST_TEST_REQUIRE(replay.startRecording(tmpFile.filePath, map, 42));
    BOOST_TEST(replay.getSaveTime() - saveTime <= 20); // 20s difference max
    BOOST_TEST_REQUIRE(replay.isRecording());
    BOOST_TEST(!replay.isReplaying());

    GlobalGameSettings ggs = replay.ggs;
    Game game(ggs, 0u, players);
    PlayerGameCommands cmds = GetTestCommands().create(game).result;
    addReplayCmds(replay, cmds);
    BOOST_TEST(replay.getLastGF() == 5u);
    BOOST_TEST_REQUIRE(replay.stopRecording());
    BOOST_TEST_REQUIRE(!replay.isRecording());
    BOOST_TEST(!replay.isReplaying());

    for(const bool loadSettings : {false, true})
    {
        Replay loadReplay;
        BOOST_TEST_REQUIRE(loadReplay.loadHeader(tmpFile.filePath));
        BOOST_TEST(loadReplay.getMinorVersion() == 5u);
        BOOST_TEST(loadReplay.getSaveTime() == replay.getSaveTime());
        BOOST_TEST(loadReplay.getMapName() == "MapTitle");
        BOOST_TEST_REQUIRE(loadReplay.getPlayerNames().size() == 3u);
        BOOST_TEST(loadReplay.getPlayerNames()[0] == "Human");
        BOOST_TEST(loadReplay.getPlayerNames()[1] == "PlAI");
        BOOST_TEST(loadReplay.getPlayerNames()[2] == "PlAI2");
        BOOST_TEST(loadReplay.getLastGF() == 5u);
        if(!loadSettings)
        {
            // Not loaded
            BOOST_TEST(loadReplay.getNumPlayers() == 0u);
            continue;
        }
        MapInfo newMap;
        BOOST_TEST_REQUIRE(loadReplay.loadGameData(newMap));
        BOOST_TEST_REQUIRE(loadReplay.getNumPlayers() == 4u);
        for(unsigned j = 0; j < 4; j++)
        {
            const BasePlayerInfo& loadPlayer = loadReplay.getPlayer(j);
            const BasePlayerInfo& worldPlayer = players[j];
            BOOST_TEST(loadPlayer.ps == worldPlayer.ps);
            if(!loadPlayer.isUsed())
                continue;
            BOOST_TEST(loadPlayer.name == worldPlayer.name);
            if(!loadPlayer.isHuman())
            {
                BOOST_TEST(loadPlayer.aiInfo.type == worldPlayer.aiInfo.type);
                BOOST_TEST(loadPlayer.aiInfo.level == worldPlayer.aiInfo.level);
            }
        }
        BOOST_TEST(loadReplay.ggs.speed == replay.ggs.speed);
        BOOST_REQUIRE(loadReplay.ggs.wildlifeMask.has_value());
        BOOST_TEST(*loadReplay.ggs.wildlifeMask == 0u);
        BOOST_TEST(loadReplay.getSeed() == replay.getSeed());
        BOOST_TEST(newMap.type == map.type);
        BOOST_TEST(newMap.title == map.title);
        BOOST_TEST(newMap.filepath == map.filepath);
        BOOST_TEST(newMap.mapData.data == map.mapData.data, boost::test_tools::per_element());
        BOOST_TEST(newMap.luaData.data == map.luaData.data, boost::test_tools::per_element());

        checkReplayCmds(loadReplay, cmds);
    }
}

BOOST_FIXTURE_TEST_CASE(BrokenReplayWithMap, ReplayMapFixture)
{
    GlobalGameSettings ggs;
    ggs.speed = GameSpeed::VeryFast;
    Game game(ggs, 0u, players);
    const PlayerGameCommands cmds = GetTestCommands().create(game).result;
    TmpFile tmpFile;
    BOOST_TEST_REQUIRE(tmpFile.isValid());
    tmpFile.close();
    bfs::remove(tmpFile.filePath);

    const auto randomInit = rttr::test::randomValue<unsigned>();
    s25util::time64_t saveTime;
    {
        Replay replay;
        for(const BasePlayerInfo& player : players)
            replay.addPlayer(player);
        replay.ggs.speed = GameSpeed::VeryFast;

        BOOST_TEST_REQUIRE(replay.startRecording(tmpFile.filePath, map, randomInit));
        saveTime = replay.getSaveTime();
        BOOST_TEST_REQUIRE(replay.isRecording());
        addReplayCmds(replay, cmds);
        BOOST_TEST(replay.getLastGF() == 5u);
        // Assume an exception/crash here so Replay is simply destroyed without Close or stopRecording
    }

    Replay loadReplay;
    BOOST_TEST_REQUIRE(loadReplay.loadHeader(tmpFile.filePath));
    BOOST_TEST(loadReplay.getSaveTime() == saveTime);
    BOOST_TEST(loadReplay.getMapName() == map.title);
    BOOST_TEST(loadReplay.getPlayerNames().size() == 3u);
    BOOST_TEST(loadReplay.getPlayerNames()[0] == "Human");
    BOOST_TEST(loadReplay.getPlayerNames()[1] == "PlAI");
    BOOST_TEST(loadReplay.getPlayerNames()[2] == "PlAI2");
    BOOST_TEST(loadReplay.getLastGF() == 5u);
    MapInfo newMap;
    BOOST_TEST_REQUIRE(loadReplay.loadGameData(newMap));
    BOOST_TEST_REQUIRE(loadReplay.getNumPlayers() == 4u);
    for(unsigned j = 0; j < 4; j++)
    {
        const BasePlayerInfo& loadPlayer = loadReplay.getPlayer(j);
        const BasePlayerInfo& worldPlayer = players[j];
        BOOST_TEST_REQUIRE(loadPlayer.ps == worldPlayer.ps);
        if(loadPlayer.isUsed())
            BOOST_TEST_REQUIRE(loadPlayer.name == worldPlayer.name);
    }
    BOOST_TEST(loadReplay.ggs.speed == ggs.speed);
    BOOST_TEST(loadReplay.getSeed() == randomInit);
    BOOST_TEST(newMap.type == map.type);
    BOOST_TEST(newMap.title == map.title);
    BOOST_TEST(newMap.filepath == map.filepath);
    BOOST_TEST(newMap.mapData.data == map.mapData.data, boost::test_tools::per_element());
    BOOST_TEST(newMap.luaData.data == map.luaData.data, boost::test_tools::per_element());

    checkReplayCmds(loadReplay, cmds);
}

BOOST_FIXTURE_TEST_CASE(ReplayWithSavegame, RandWorldFixture)
{
    MapInfo map;
    map.type = MapType::Savegame;
    map.title = "MapTitle";
    map.filepath = "Map.swd";
    map.luaFilepath = "Map.lua";
    map.savegame = std::make_unique<Savegame>();
    for(const auto& player : world.getPlayers())
        map.savegame->addPlayer(player);
    // We can change players
    std::vector<BasePlayerInfo> players(4);
    players[0].ps = PlayerState::AI;
    players[0].aiInfo = AI::Info(AI::Type::Default, AI::Level::Medium);
    players[0].name = "PlAI";
    players[1].ps = PlayerState::Occupied;
    players[1].name = "Human";
    players[2].ps = PlayerState::Locked;
    players[3].ps = PlayerState::AI;
    players[3].aiInfo = AI::Info(AI::Type::Default, AI::Level::Easy);
    players[3].name = "PlAI2";

    map.savegame->ggs = ggs;
    map.savegame->start_gf = em.getCurrentGF();
    map.savegame->sgd.makeSnapshot(*game);

    Replay replay;
    BOOST_TEST_REQUIRE(!replay.isRecording());
    BOOST_TEST_REQUIRE(!replay.isReplaying());
    for(const BasePlayerInfo& player : players)
        replay.addPlayer(player);
    replay.ggs.speed = GameSpeed::VeryFast;

    TmpFile tmpFile;
    BOOST_TEST_REQUIRE(tmpFile.isValid());
    tmpFile.close();
    bfs::remove(tmpFile.filePath);
    s25util::time64_t saveTime = s25util::Time::currentTime();
    BOOST_TEST_REQUIRE(replay.startRecording(tmpFile.filePath, map, 815));
    BOOST_TEST_REQUIRE(replay.getSaveTime() - saveTime <= 20); // 20s difference max
    BOOST_TEST_REQUIRE(replay.isRecording());
    BOOST_TEST(!replay.isReplaying());

    PlayerGameCommands cmds = GetTestCommands().create(*game).result;
    addReplayCmds(replay, cmds);
    BOOST_TEST(replay.getLastGF() == 5u);
    BOOST_TEST_REQUIRE(replay.stopRecording());
    BOOST_TEST(!replay.isRecording());
    BOOST_TEST_REQUIRE(!replay.isReplaying());

    for(const bool loadSettings : {false, true})
    {
        Replay loadReplay;
        BOOST_TEST_REQUIRE(loadReplay.loadHeader(tmpFile.filePath));
        BOOST_TEST(loadReplay.getMinorVersion() == 4u);
        BOOST_TEST(loadReplay.getSaveTime() == replay.getSaveTime());
        BOOST_TEST(loadReplay.getMapName() == "MapTitle");
        BOOST_TEST_REQUIRE(loadReplay.getPlayerNames().size() == 3u);
        BOOST_TEST(loadReplay.getPlayerNames()[0] == "PlAI");
        BOOST_TEST(loadReplay.getPlayerNames()[1] == "Human");
        BOOST_TEST(loadReplay.getPlayerNames()[2] == "PlAI2");
        BOOST_TEST(loadReplay.getLastGF() == 5u);
        if(!loadSettings)
        {
            // Not loaded
            BOOST_TEST(loadReplay.getNumPlayers() == 0u);
            continue;
        }
        MapInfo newMap;
        BOOST_TEST_REQUIRE(loadReplay.loadGameData(newMap));
        BOOST_TEST_REQUIRE(loadReplay.getNumPlayers() == 4u);
        for(unsigned j = 0; j < 4; j++)
        {
            const BasePlayerInfo& loadPlayer = loadReplay.getPlayer(j);
            const BasePlayerInfo& worldPlayer = players[j];
            BOOST_TEST_REQUIRE(loadPlayer.ps == worldPlayer.ps);
            if(!loadPlayer.isUsed())
                continue;
            BOOST_TEST_REQUIRE(loadPlayer.name == worldPlayer.name);
            if(!loadPlayer.isHuman())
            {
                BOOST_TEST_REQUIRE(loadPlayer.aiInfo.type == worldPlayer.aiInfo.type);
                BOOST_TEST_REQUIRE(loadPlayer.aiInfo.level == worldPlayer.aiInfo.level);
            }
        }
        BOOST_TEST(loadReplay.ggs.speed == replay.ggs.speed);
        BOOST_TEST(loadReplay.getSeed() == replay.getSeed());
        BOOST_TEST(newMap.type == map.type);
        BOOST_TEST(newMap.title == map.title);
        BOOST_TEST(newMap.filepath == map.filepath);

        BOOST_TEST(newMap.savegame->getMinorVersion() == 1u);
        BOOST_REQUIRE_EQUAL_COLLECTIONS(newMap.savegame->sgd.getData(),                                    //-V807
                                        newMap.savegame->sgd.getData() + newMap.savegame->sgd.getLength(), //-V807
                                        map.savegame->sgd.getData(),
                                        map.savegame->sgd.getData() + map.savegame->sgd.getLength());

        checkReplayCmds(loadReplay, cmds);
    }
}

BOOST_AUTO_TEST_CASE(WildlifeChoicesRespectHabitatsAndAppearance)
{
    const auto mask = wildlife::bit(Species::Stag, 2) | wildlife::bit(Species::Stag, 3)
                      | wildlife::bit(Species::Stag, wildlife::jungleSet);
    uint64_t seen = 0;
    for(unsigned id = 1; id < 128; ++id)
    {
        BOOST_REQUIRE(!wildlife::chooseSpecies(0, Species::Stag, id));
        BOOST_REQUIRE(!wildlife::chooseSpecies(mask, Species::Duck, id));
        BOOST_REQUIRE(!wildlife::chooseSpecies(mask, Species::PolarBear, id));
        BOOST_REQUIRE(wildlife::chooseSpecies(mask, Species::RabbitGrey, id) == Species::Stag);
        seen |= wildlife::bit(Species::Stag, wildlife::chooseSet(mask, Species::Stag, id));
    }
    BOOST_TEST(seen == mask);
}

static void checkHuntedAnimal(EmptyWorldFixture1P& fixture, Species species, std::optional<unsigned> extra = {},
                              bool jungle = false)
{
    auto& ggs = fixture.ggs;
    auto& world = fixture.world;
    auto& em = fixture.em;
    auto& game = fixture.game;
    ggs.rareLandBears = species == Species::PolarBear;
    ggs.setSelection(AddonId::BROOD_GRAPHICS, ggs.rareLandBears ? 0u : 1u);
    ggs.wildlifeMask = wildlife::bit(species, 2) | wildlife::bit(species, 3);
    if(jungle)
        ggs.wildlifeMask = wildlife::bit(species, wildlife::jungleSet);
    if(extra)
    {
        ggs.wildlifeMask = 0u;
        ggs.extraWildlifeMask = static_cast<uint16_t>(1u << *extra);
    }
    const MapPoint hut(4, 4);
    const MapPoint spawn(6, 5);
    auto* workplace = static_cast<nobUsual*>(BuildingFactory::createBuilding(world, BuildingType::Hunter, hut, 0,
                                                                            Nation::Romans));
    auto& hunter = world.addFigure(hut, std::make_unique<nofHunter>(hut, 0, workplace));
    auto& prey = world.addFigure(spawn, std::make_unique<noAnimal>(species, spawn));
    prey.startLiving();
    workplace->gotWorker(Job::Hunter, hunter);
    hunter.actAtFirst();
    for(unsigned i = 0; i < 1200 && !prey.isReadyForShooting(); ++i)
        em.executeNextGF();
    BOOST_REQUIRE(prey.isReadyForShooting());
    const auto appearance = prey.wildlifeSet();
    if(extra)
        BOOST_REQUIRE(prey.extraWildlife() == extra);
    else if(jungle)
        BOOST_REQUIRE(appearance == wildlife::jungleSet);
    else
        BOOST_REQUIRE((appearance == 2 || appearance == 3));
    const auto facing = prey.getCurMoveDir();
    const auto pos = prey.getPos();
    for(unsigned i = 0; i < 500 && !prey.canBeSkinned(); ++i)
        em.executeNextGF();
    BOOST_REQUIRE(prey.canBeSkinned());
    BOOST_REQUIRE(prey.getCurMoveDir() == facing);
    for(unsigned i = 0; i < 5; ++i)
        em.executeNextGF();
    SerializedGameData sgd;
    sgd.makeSnapshot(*game);
    MockLocalGameState lgs;
    em.clear();
    world.unload();
    sgd.readSnapshot(*game, lgs);
    const noAnimal* restored = nullptr;
    for(const auto& figure : world.getFigures(pos))
        if(figure.getType() == NodalObjectType::Animal)
            restored = static_cast<const noAnimal*>(&figure);
    BOOST_REQUIRE(restored);
    BOOST_REQUIRE(restored->canBeSkinned());
    BOOST_REQUIRE(restored->getSpecies() == species);
    BOOST_REQUIRE(restored->getCurMoveDir() == facing);
    BOOST_TEST(restored->wildlifeSet() == appearance);
    BOOST_REQUIRE(restored->extraWildlife() == extra);
    // The hunter must retrieve the carcass before the 300-frame decay timer.
    rttrSkipGfs(em, 285);
    for(const auto& figure : world.getFigures(pos))
        BOOST_REQUIRE(figure.getType() != NodalObjectType::Animal);
}

BOOST_AUTO_TEST_CASE(JungleLandWildlifeHuntAndReload)
{
    for(const auto species : {Species::PolarBear, Species::RabbitWhite, Species::RabbitGrey, Species::Fox,
                              Species::Stag, Species::Deer, Species::Sheep})
    {
        BOOST_TEST_CONTEXT("Jungle species " << static_cast<unsigned>(species))
        {
            EmptyWorldFixture1P fixture;
            checkHuntedAnimal(fixture, species, {}, true);
        }
    }
}

BOOST_FIXTURE_TEST_CASE(JungleCaimanStaysAquatic, EmptyWorldFixture1P)
{
    ggs.wildlifeMask = wildlife::bit(Species::Duck, wildlife::jungleSet);
    BOOST_REQUIRE(!wildlife::chooseSpecies(*ggs.wildlifeMask, Species::Stag, 1));
    const MapPoint pos(6, 5);
    auto& caiman = world.addFigure(pos, std::make_unique<noAnimal>(Species::Duck, pos));
    BOOST_TEST(caiman.wildlifeSet() == wildlife::jungleSet);
    BOOST_TEST(!caiman.canHunted());
    caiman.startLiving();
    BOOST_TEST(!caiman.canBeSkinned());
    RTTR_SKIP_GFS(31);
    BOOST_REQUIRE(world.getFigures(pos).empty());
}

BOOST_AUTO_TEST_CASE(ExtraLandWildlifeHuntAndReload)
{
    for(unsigned i = 1; i < wildlife::extraSpecies.size(); ++i)
    {
        BOOST_TEST_CONTEXT("Extra animal " << i)
        {
            EmptyWorldFixture1P fixture;
            checkHuntedAnimal(fixture, wildlife::extraSpecies[i], i);
        }
    }
}

BOOST_FIXTURE_TEST_CASE(ExtraSwanStaysAquatic, EmptyWorldFixture1P)
{
    ggs.wildlifeMask = 0u;
    ggs.extraWildlifeMask = 1u;
    BOOST_REQUIRE(!wildlife::chooseSpecies(0, Species::Stag, 1, ggs.extraWildlifeMask));
    const MapPoint pos(6, 5);
    auto& swan = world.addFigure(pos, std::make_unique<noAnimal>(Species::Duck, pos));
    BOOST_REQUIRE(swan.extraWildlife() == 0u);
    BOOST_TEST(!swan.canHunted());
    swan.startLiving(); // No water in this fixture, so the swan immediately starts fading.
    BOOST_TEST(!swan.canBeSkinned());
    RTTR_SKIP_GFS(31);
    BOOST_REQUIRE(world.getFigures(pos).empty());
}

BOOST_FIXTURE_TEST_CASE(HuntedAnimalKeepsFacingThroughDeathAndReload, EmptyWorldFixture1P)
{
    checkHuntedAnimal(*this, Species::Stag);
}

BOOST_FIXTURE_TEST_CASE(HuntedLandBearKeepsFacingThroughDeathAndReload, EmptyWorldFixture1P)
{
    checkHuntedAnimal(*this, Species::PolarBear);
}

BOOST_FIXTURE_TEST_CASE(SerializeHunter, EmptyWorldFixture1P)
{
    SerializedGameData sgd;
    const auto hunterPos1 = world.makeMapPoint(world.getPlayer(0).getHQPos() + rttr::test::randomPoint<Position>(2, 4));
    const auto hunterPos2 = world.makeMapPoint(hunterPos1 + Position(2, 0));
    {
        auto* hunterBld1 = static_cast<nobUsual*>(BuildingFactory::createBuilding(
          world, BuildingType::Hunter, hunterPos1, 0, PLAYABLE_NATIONS[rttr::test::randomValue(0u, 5u)]));
        auto* hunterBld2 = static_cast<nobUsual*>(BuildingFactory::createBuilding(
          world, BuildingType::Hunter, hunterPos2, 0, PLAYABLE_NATIONS[rttr::test::randomValue(0u, 5u)]));
        world.addFigure(hunterPos1,
                        std::make_unique<nofHunter>(hunterPos1, rttr::test::randomValue(0u, 10u), hunterBld1));
        auto& hunter2 = world.addFigure(
          hunterPos2, std::make_unique<nofHunter>(hunterPos2, rttr::test::randomValue(0u, 10u), hunterBld2));
        world.addFigure(hunterPos2, std::make_unique<noAnimal>(Species::Deer, hunterPos2));
        hunter2.tryStartHunting();
        sgd.makeSnapshot(*game);
    }
    MockLocalGameState lgs;
    em.clear();
    world.unload();
    sgd.readSnapshot(*game, lgs);
    BOOST_TEST_REQUIRE(world.getFigures(hunterPos1).size() == 1u);
    BOOST_TEST_REQUIRE(world.getFigures(hunterPos2).size() == 2u);
    const auto* deserializedHunter1 = dynamic_cast<const nofHunter*>(&world.getFigures(hunterPos1).front());
    const auto* deserializedHunter2 = dynamic_cast<const nofHunter*>(&world.getFigures(hunterPos2).front());
    BOOST_TEST_REQUIRE(deserializedHunter1);
    BOOST_TEST_REQUIRE(deserializedHunter2);
    BOOST_TEST(deserializedHunter1->getState() != deserializedHunter2->getState());

    // Serialize again and compare data
    SerializedGameData sgd2;
    sgd2.makeSnapshot(*game);
    BOOST_CHECK_EQUAL_COLLECTIONS(sgd.getData(), sgd.getData() + sgd.getLength(), sgd2.getData(),
                                  sgd2.getData() + sgd2.getLength());
}

BOOST_AUTO_TEST_CASE(SerializeGameMessageChat)
{
    const GameMessage_Chat msg(rttr::test::randomValue(0u, 10u), rttr::test::randomEnum<ChatDestination>(), "Hello");
    Serializer ser;
    msg.serialize(ser);
    std::unique_ptr<Message> newMsg(GameMessage::createGame(msg.getId()));
    BOOST_TEST_REQUIRE(!!newMsg);
    newMsg->deserialize(ser);
    const auto* newMsgChat = dynamic_cast<GameMessage_Chat*>(newMsg.get());
    BOOST_TEST_REQUIRE(newMsgChat);
    BOOST_TEST(newMsgChat->player == msg.player);
    BOOST_TEST(newMsgChat->destination == msg.destination);
    BOOST_TEST(newMsgChat->text == msg.text);
}


using BroodPlacementFixture = WorldFixture<CreateEmptyWorld, 1, 32, 24>;
BOOST_FIXTURE_TEST_CASE(BroodPlacementPresentationPreservesOldSaveState, BroodPlacementFixture)
{
    world.getPlayer(0).nation = Nation::BroodSwarm;
    const std::array<MapPoint, 2> positions = {MapPoint(3, 4), MapPoint(world.getWidth()-1, world.getHeight()-1)};
    const std::array<BuildingType, 2> types = {BuildingType::Brewery, BuildingType::Shipyard};
    for(unsigned i = 0; i < positions.size(); ++i)
    {
        // Keep heights above zero for the downhill uint8_t test case.
        world.changeAltitude(positions[i], 10);
        world.changeAltitude(world.getNeighbour(positions[i], Direction::SouthEast), 10);
        auto* building = BuildingFactory::createBuilding(world, types[i], positions[i], 0, Nation::BroodSwarm);
        // New, as-yet uncomputed cache and the old zero cache must both display the corrected entry.
        SerializedGameData uncomputedBefore;
        uncomputedBefore.makeSnapshot(*game);
        BOOST_TEST(building->getDoorPoint() == Position(9, 9));
        SerializedGameData uncomputedAfter;
        uncomputedAfter.makeSnapshot(*game);
        BOOST_CHECK_EQUAL_COLLECTIONS(uncomputedBefore.getData(), uncomputedBefore.getData()+uncomputedBefore.getLength(),
                                     uncomputedAfter.getData(), uncomputedAfter.getData()+uncomputedAfter.getLength());
        BOOST_TEST(building->getDoorPointX() == 0);
        BOOST_TEST(building->getDoorPointY() == 0);
        const auto flag = building->getFlagPos();
        const auto altitude = world.getNode(flag).altitude;
        for(const int delta : {-1, 0, 1})
        {
            world.changeAltitude(flag, altitude + delta);
            const int dy = 28 - delta * 5;
            BOOST_TEST(building->getDoorPoint() == Position(9 * 28 / dy, 9));
            BOOST_TEST(building->getDoorPointX() == 0);
            BOOST_TEST(building->getDoorPointY() == 0);
        }
        world.changeAltitude(flag, altitude);
    }
    const MapPoint sitePos(7,4);
    auto* site = new noBuildingSite(BuildingType::Brewery, sitePos, 0);
    world.setNO(sitePos, site);
    BOOST_TEST(site->getDoorPoint() == Position(9,9));
    BOOST_TEST(site->getDoorPointX() == 0);
    const MapPoint sawmillPos(11,4);
    auto* sawmill = BuildingFactory::createBuilding(world, BuildingType::Sawmill, sawmillPos, 0, Nation::BroodSwarm);
    BOOST_TEST(sawmill->getDoorPoint() == Position(0,0));
    world.getPlayer(0).nation = Nation::Romans;
    auto* roman = BuildingFactory::createBuilding(world, BuildingType::Brewery, MapPoint(15,4), 0, Nation::Romans);
    BOOST_TEST(roman->getDoorPoint() == Position(16,16));
    world.getPlayer(0).nation = Nation::BroodSwarm;

    SerializedGameData before;
    before.makeSnapshot(*game);
    for(const auto pt : positions)
        BOOST_TEST(world.getSpecObj<noBaseBuilding>(pt)->getDoorPoint() == Position(9,9));
    SerializedGameData after;
    after.makeSnapshot(*game);
    BOOST_CHECK_EQUAL_COLLECTIONS(before.getData(), before.getData()+before.getLength(),
                                 after.getData(), after.getData()+after.getLength());
    // load a world containing exactly the old serialized zero entrance caches.
    MockLocalGameState lgs;
    em.clear(); world.unload(); before.readSnapshot(*game,lgs);
    for(const auto pt : positions)
    {
        auto* loaded = world.getSpecObj<noBaseBuilding>(pt);
        BOOST_TEST(loaded->getDoorPointX() == 0);
        BOOST_TEST(loaded->getDoorPointY() == 0);
        BOOST_TEST(loaded->getDoorPoint() == Position(9,9));
    }
    BOOST_TEST(world.getSpecObj<noBaseBuilding>(sitePos)->getDoorPoint() == Position(9,9));
    SerializedGameData reloaded;
    reloaded.makeSnapshot(*game);
    BOOST_CHECK_EQUAL_COLLECTIONS(before.getData(), before.getData()+before.getLength(),
                                 reloaded.getData(), reloaded.getData()+reloaded.getLength());
}


using BroodAllPlacementFixture = WorldFixture<CreateEmptyWorld, 1, 64, 48>;
BOOST_FIXTURE_TEST_CASE(BroodAllBuildingVisualEntrancesPreserveSave, BroodAllPlacementFixture)
{
    world.getPlayer(0).nation = Nation::BroodSwarm;
    const std::array<BuildingType, 16> types = {BuildingType::Barracks, BuildingType::Skinner,
      BuildingType::Winery, BuildingType::Tannery, BuildingType::CoalMine, BuildingType::LeatherWorks,
      BuildingType::Fishery, BuildingType::Slaughterhouse, BuildingType::Hunter, BuildingType::Armory,
      BuildingType::Metalworks, BuildingType::Ironsmelter, BuildingType::Storehouse,
      BuildingType::PigFarm, BuildingType::DonkeyBreeder, BuildingType::Well};
    const std::array<Position, 16> entries = {Position(5,5),Position(5,5),Position(7,7),Position(4,4),
      Position(6,6),Position(3,3),Position(1,1),Position(6,6),Position(2,2),Position(4,4),
      Position(2,2),Position(1,1),Position(7,8),Position(-10,-10),Position(-2,-6),Position(7,-4)};
    for(unsigned i=0;i<types.size();++i)
    {
        const MapPoint pt(3+4*(i%7),4+6*(i/7));
        auto* b=BuildingFactory::createBuilding(world, types[i], pt,0,Nation::BroodSwarm);
        BOOST_TEST(b->getDoorPointX()==0);
        BOOST_TEST(b->getDoorPointY()==0);
    }
    SerializedGameData before; before.makeSnapshot(*game);
    for(unsigned i=0;i<types.size();++i)
        BOOST_TEST(world.getSpecObj<noBaseBuilding>(MapPoint(3+4*(i%7),4+6*(i/7)))->getDoorPoint()==entries[i]);
    SerializedGameData after;after.makeSnapshot(*game);
    BOOST_CHECK_EQUAL_COLLECTIONS(before.getData(), before.getData()+before.getLength(),after.getData(),after.getData()+after.getLength());
    MockLocalGameState lgs;em.clear();world.unload();before.readSnapshot(*game,lgs);
    for(unsigned i=0;i<types.size();++i)
        BOOST_TEST(world.getSpecObj<noBaseBuilding>(MapPoint(3+4*(i%7),4+6*(i/7)))->getDoorPoint()==entries[i]);
    const MapPoint sitePos(40,4);auto* site=new noBuildingSite(BuildingType::Well,sitePos,0);world.setNO(sitePos,site);
    BOOST_TEST(site->getDoorPoint()==Position(3,-4));
}

BOOST_AUTO_TEST_CASE(BroodPigGateRouteClearsFeedingTrough)
{
    for(const int flagY : {18,23,28,33,38})
    {
        const DrawPoint flag(28,flagY);
        BOOST_TEST(BroodPigAccessPoint(flag,0)==DrawPoint(-10,-10));
        BOOST_TEST(BroodPigAccessPoint(flag,30)==DrawPoint(-5,5));
        BOOST_TEST(BroodPigAccessPoint(flag,100)==flag);
        DrawPoint previous(-10,-10);
        for(unsigned phase=0;phase<=100;++phase)
        {
            const auto pt=BroodPigAccessPoint(flag,phase);
            // The route passes through the left gate and stays in front of the right trough.
            BOOST_TEST(!(pt.x>=0 && pt.x<=13 && pt.y>=-4 && pt.y<=3));
            BOOST_TEST(std::abs(pt.x-previous.x)<=1);
            BOOST_TEST(std::abs(pt.y-previous.y)<=1);
            previous=pt;
        }
    }
    BOOST_TEST(BroodBuildingOffset(Nation::Romans,BuildingType::Barracks)==DrawPoint(0,0));
    BOOST_TEST(BroodBuildingOffset(Nation::BroodSwarm,BuildingType::Sawmill)==DrawPoint(0,0));
}

BOOST_AUTO_TEST_SUITE_END()
