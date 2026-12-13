// Copyright (C) 2005 - 2021 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "nofPigbreeder.h"
#include "EventManager.h"
#include "GamePlayer.h"
#include "Loader.h"
#include "SoundManager.h"
#include "buildings/nobUsual.h"
#include "network/GameClient.h"
#include "ogl/glArchivItem_Bitmap.h"
#include "ogl/glArchivItem_Bitmap_Player.h"
#include "ogl/glSmartBitmap.h"
#include "world/GameWorld.h"

nofPigbreeder::nofPigbreeder(const MapPoint pos, const unsigned char player, nobUsual* workplace)
    : nofWorkman(Job::PigBreeder, pos, player, workplace)
{}

nofPigbreeder::nofPigbreeder(SerializedGameData& sgd, const unsigned obj_id) : nofWorkman(sgd, obj_id) {}

void nofPigbreeder::drawWorking(DrawPoint drawPt)
{
    constexpr helpers::EnumArray<DrawPoint, Nation> offsets = {{{10, 2}, {10, 2}, {10, 2}, {10, 2}, {10, 2},
   {},
   {},
   {18, 5}}};
    constexpr helpers::EnumArray<DrawPoint, Nation> walkstart = {{{-6, -6}, {-6, -6}, {-6, -6}, {-6, -6}, {-6, -6},
   {},
   {},
   {-10, -10}}};

    unsigned maxId = 240;
    int nowId = GAMECLIENT.interpolate(maxId, current_ev);
    const Nation wpNation = workplace->getNation();
    unsigned plColor = world->getPlayer(player).color;
    int walksteps = 16;

    if(wpNation == Nation::BroodSwarm)
    {
        const DrawPoint door(-10,-10), gate(-5,5), feeding(18,5);
        if(nowId < 16)
        {
            const auto pt = nowId < 8 ? door + (gate-door)*nowId/8 : gate + (feeding-gate)*(nowId-8)/8;
            LOADER.getBobSprite(wpNation, Job::PigBreeder, nowId < 8 ? Direction::SouthEast : Direction::East, nowId%8)
              .draw(drawPt+pt,COLOR_WHITE,plColor);
            return;
        }
        if(nowId >= 40 && nowId < 56)
        {
            const int t = nowId-40;
            const auto pt = t < 8 ? feeding+(gate-feeding)*t/8 : gate+(door-gate)*(t-8)/8;
            LOADER.getBobSprite(wpNation, Job::PigBreeder, t < 8 ? Direction::West : Direction::NorthWest,t%8)
              .draw(drawPt+pt,COLOR_WHITE,plColor);
            return;
        }
    }

    if(nowId < 16)
    {
        if(nowId < 8)
            LOADER.building_cache[wpNation][BuildingType::PigFarm].door.drawFull(drawPt);
        // TODO: Use GlobalAnimation?
        DrawPoint walkPos =
          drawPt + walkstart[wpNation] + (offsets[wpNation] - walkstart[wpNation]) * nowId / walksteps;

        LOADER.getBobSprite(wpNation, Job::PigBreeder, Direction::SouthEast, nowId % 8)
          .draw(walkPos, COLOR_WHITE, plColor);
    } else if(nowId < 40)
    {
        LOADER.GetWorkImage(world->getPlayer(player).nation, "rom_bobs", 148 + (nowId - 16) / 2)
          ->drawFull(drawPt + offsets[wpNation], COLOR_WHITE, plColor);

        // Evtl Sound abspielen
        if((nowId - 16) == 10)
        {
            world->getSoundMgr().playNOSound(65, *this, 0);
            was_sounding = true;
        }
    } else if(nowId < 56)
    {
        if(nowId > 46)
            LOADER.building_cache[wpNation][BuildingType::PigFarm].door.drawFull(drawPt);
        // TODO: Use GlobalAnimation?
        // The Brood feeding station is at the pen, not at the door.
        // Start the return at that station so the worker does not teleport.
        const DrawPoint returnStart =
          IsBroodNation(wpNation) ? offsets[wpNation] : walkstart[wpNation];
        DrawPoint walkPos =
          drawPt + returnStart + (walkstart[wpNation] - offsets[wpNation]) * (nowId - 40) / walksteps;
        LOADER.getBobSprite(wpNation, Job::PigBreeder, Direction::NorthWest, (nowId - 40) % 8)
          .draw(walkPos, COLOR_WHITE, plColor);
    }
}

helpers::OptionalEnum<GoodType> nofPigbreeder::produceWare()
{
    return GoodType::Ham;
}

void nofPigbreeder::makePigSounds()
{
    /// Ist es wieder Zeit fĂĽr einen Schweine-Sound?
    unsigned timeDiffSound = 600 + unsigned(rand() % 200) - workplace->getProductivity() * 5u;
    if(getEvMgr().getCurrentGF() - last_id > timeDiffSound)
    {
        // "Oink"
        world->getSoundMgr().playNOSound(86, *this, 1);
        last_id = getEvMgr().getCurrentGF();
    }
}
