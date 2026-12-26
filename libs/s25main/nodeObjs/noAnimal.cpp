// Copyright (C) 2005 - 2021 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "noAnimal.h"
#include "EventManager.h"
#include "GameEvent.h"
#include "GlobalGameSettings.h"
#include "gameData/Wildlife.h"
#include "LeatherLoader.h"
#include "Loader.h"
#include "SerializedGameData.h"
#include "SoundManager.h"
#include "drivers/VideoDriverWrapper.h"
#include "figures/nofHunter.h"
#include "figures/nofSkinner.h"
#include "helpers/random.h"
#include "network/GameClient.h"
#include "ogl/SoundEffectItem.h"
#include "ogl/glSmartBitmap.h"
#include "random/Random.h"
#include "world/GameWorld.h"
#include "gameData/TerrainDesc.h"
#include "s25util/colors.h"
#include <algorithm>

namespace {
bool hasAmbientSound(Species species)
{
    return species == Species::Duck || species == Species::Sheep;
}

auto& getAnimalRng()
{
    static auto soundRng = helpers::getRandomGenerator();
    return soundRng;
}
} // namespace

noAnimal::noAnimal(const Species species, const MapPoint pos)
    : noMovable(NodalObjectType::Animal, pos), species(species), state(State::Walking), pause_way(5 + RANDOM_RAND(15)),
      hunter(nullptr), skinner(nullptr), sound_moment(0)
{}

void noAnimal::serialize(SerializedGameData& sgd) const
{
    noMovable::serialize(sgd);

    sgd.pushEnum<uint8_t>(species);
    sgd.pushEnum<uint8_t>(state);
    sgd.pushUnsignedShort(pause_way);
    sgd.pushObject(hunter, true);
    sgd.pushObject(skinner, true);
}

noAnimal::noAnimal(SerializedGameData& sgd, const unsigned obj_id)
    : noMovable(sgd, obj_id), species(sgd.pop<Species>()), state(sgd.pop<State>()), pause_way(sgd.popUnsignedShort()),
      hunter(sgd.popObject<nofHunter>(GO_Type::NofHunter)), skinner(nullptr), sound_moment(0)
{
    if(sgd.getGameDataVersion() >= 12)
        skinner = sgd.popObject<nofSkinner>(GO_Type::NofSkinner);
}

void noAnimal::spawn(GameWorldBase& gameWorld, Species requested, MapPoint pos)
{
    if(const auto mask = gameWorld.getGGS().wildlifeMask)
    {
        const auto choice = wildlife::chooseSpecies(*mask, requested, GameObject::getObjIDCounter() + 1,
                                                    gameWorld.getGGS().extraWildlifeMask);
        if(!choice)
            return;
        requested = *choice;
    }
    gameWorld.addFigure(pos, std::make_unique<noAnimal>(requested, pos)).startLiving();
}

unsigned noAnimal::wildlifeSet() const
{
    // Both the ID and the match settings survive saves. Choosing artwork must never advance the game RNG.
    const auto& ggs = world->getGGS();
    if(ggs.wildlifeMask)
        return wildlife::chooseSet(*ggs.wildlifeMask, species, getObjId(), ggs.extraWildlifeMask);

    // In environment-following mode reserve one slot per species for the default set.
    if(ggs.extraWildlifeMask)
    {
        const auto choice = wildlife::chooseSet(0xFFu, species, getObjId(), ggs.extraWildlifeMask);
        if(choice >= wildlife::firstExtra)
            return choice;
    }
    return LOADER.defaultWildlifeSet();
}

std::optional<unsigned> noAnimal::extraWildlife() const
{
    const unsigned set = wildlifeSet();
    if(set < wildlife::firstExtra)
        return std::nullopt;
    return set - wildlife::firstExtra;
}

void noAnimal::startLiving()
{
    // anfangen zu laufen
    standardWalking();
}

void noAnimal::draw(DrawPoint drawPt)
{
    const unsigned set = wildlifeSet();
    const bool extra = set >= wildlife::firstExtra;
    const auto sprite = [&](unsigned frame) -> glSmartBitmap& {
        if(extra)
            return LOADER.getExtraAnimalSprite(set - wildlife::firstExtra, getCurMoveDir(), frame);
        return LOADER.getAnimalSprite(species, getCurMoveDir(), frame, set);
    };

    switch(state)
    {
        default: break;
        case State::WalkingUntilWaitingForHunter:
        case State::Walking:
        {
            // Laufend (bzw. Ente schwimmend zeichnen)

            // Interpolieren zwischen beiden Knotenpunkten
            drawPt += calcWalkingRelative();

            const unsigned steps =
              set != 0 ? ANIMAL_MAX_ANIMATION_STEPS : ANIMALCONSTS[species].animation_steps;
            const unsigned aniStep = GAMECLIENT.interpolate(ASCENT_ANIMATION_STEPS[getAscent()], current_ev) % steps;

            // Zeichnen
            sprite(aniStep).draw(drawPt);

            // Bei Enten und Schafen: Soll ein Sound gespielt werden?
            if(hasAmbientSound(species) && set < wildlife::jungleSet)
            {
                const unsigned now = VIDEODRIVER.getTickCount();
                // Wurde der Soundzeitpunkt schon überschritten?
                if(now > sound_moment)
                {
                    // Play the sound if we unless we missed the timeframe by at least 1s
                    if((now < sound_moment + 1000) && !GAMECLIENT.isPaused())
                        world->getSoundMgr().playAnimalSound((species == Species::Sheep) ? 94 : 95);

                    // Calc new sound time
                    sound_moment = now + helpers::randomValue(getAnimalRng(), 8000, 13000);
                }
            }
        }
        break;
        case State::WaitingForHunter:
        case State::Paused:
        {
            // Stehend zeichnen
            sprite(0).draw(drawPt);
        }
        break;
        case State::Dead:
        case State::Disappearing:
        {
            // Keep the last heading throughout collapse and fade. A duck enters
            // Disappearing directly, so its collapse overlaps the start of fading.
            const bool fading = state == State::Disappearing;
            unsigned step = Loader::broodDeathSteps - 1;
            if(set != 0 && current_ev && (!fading || !ANIMALCONSTS[species].dead_id))
            {
                const unsigned elapsed = GAMECLIENT.interpolate(current_ev->length, current_ev);
                step = std::min(step, elapsed / 3u);
            }
            const auto alpha =
              static_cast<unsigned char>(fading ? 255u - GAMECLIENT.interpolate(255u, current_ev) : 255u);
            auto& corpse = extra ? sprite(ANIMAL_MAX_ANIMATION_STEPS + step)
                                 : LOADER.getDeadAnimalSprite(species, getCurMoveDir(), step, set);
            if(!corpse.empty())
                corpse.draw(drawPt, setAlpha(COLOR_WHITE, alpha));
            else if(fading)
                sprite(0).draw(drawPt, setAlpha(COLOR_WHITE, alpha));
        }
        break;
    }
}

/*
    An animal can be hunted by the hunter and skinned by the skinner at the same time.
    We have the following cases:
    - Both do not reach the dead animal in time. It disappears and the noAnimal
      class is responsible for removing and deleting itself afterwards.
    - Both reach the dead animal in time. However finishes last is responsible for removing
      and deleting the dead animal (see nofSkinner::handleStateSkinningCarcass and
      nofHunter::handleStateEviscerating). No disappearing of the animal.
    - Either doesn't arrive soon enough. If the hunter was first the skin remains there
      and if the skinner was first the meat remains there. The animal disappears and the noAnimal
      class is responsible for removing and deleting itself afterwards.
*/
void noAnimal::handleEvent(const unsigned id)
{
    current_ev = nullptr;

    switch(id)
    {
        // Laufevent
        case 0:
        {
            // neue Position einnehmen
            walk();

            // entscheiden, was als nächstes zu tun ist
            walked();
        }
        break;
        // Warte-Event
        case 1:
        {
            // wieder weiterlaufen
            standardWalking();
            // state entsprechen setzen, wenn es nich gestorben ist
            if(state != State::Dead)
                state = State::Walking;
        }
        break;
        // Sterbe-Event
        case 2:
        {
            // nun verschwinden
            current_ev = getEvMgr().addEvent(this, 30, 3);
            state = State::Disappearing;

            // Jäger ggf. Bescheid sagen (falls der es nicht mehr rechtzeitig schafft, bis ich verwest bin)
            if(hunter)
            {
                hunter->animalLost();
                hunter = nullptr;
            }
            if(skinner)
            {
                skinner->animalLost();
                skinner = nullptr;
            }
        }
        break;
        // Verschwind-Event
        case 3:
        {
            // von der Karte tilgen
            getEvMgr().addToKillList(world->removeFigure(pos, *this));
        }
        break;
    }
}

void noAnimal::startWalking(const Direction dir)
{
    startMoving(dir, ANIMALCONSTS[species].speed);
}

void noAnimal::standardWalking()
{
    // neuen Weg suchen
    const helpers::OptionalEnum<Direction> dir = findDir();
    if(!dir)
    {
        // Sterben, weil kein Weg mehr gefunden wurde
        die();
        // Jäger ggf. Bescheid sagen (falls der es nicht mehr rechtzeitig schafft, bis ich verwest bin)
        if(hunter) //-V779
        {
            hunter->animalLost();
            hunter = nullptr;
        }
    } else
    {
        // weiterlaufen
        startWalking(*dir);
    }
}

void noAnimal::walked()
{
    switch(state)
    {
        default: break;
        case State::WalkingUntilWaitingForHunter:
        {
            // stehenbleiben und auf den Jäger warten
            state = State::WaitingForHunter;
        }
        break;
        case State::Walking:
        {
            // ein weiteres Stück gelaufen
            --pause_way;

            // Ist es so lange gelaufen, dass es mal wieder eine Pause braucht?
            if(!pause_way)
            {
                // dann stellt es sich hier hin und wartet erstmal eine Weile
                state = State::Paused;
                pause_way = 5 + RANDOM_RAND(15);
                current_ev = getEvMgr().addEvent(this, 50 + RANDOM_RAND(50), 1);
            } else
            {
                standardWalking();
            }

            // Bei Enten und Schafen: Soundzeitpunkt ggf. setzen
            if(hasAmbientSound(species) && wildlifeSet() < wildlife::jungleSet)
            {
                const unsigned now = VIDEODRIVER.getTickCount();
                // Wurde der Soundzeitpunkt schon überschritten?
                if(now > sound_moment)
                    sound_moment = now + helpers::randomValue(getAnimalRng(), 8000, 13000);
            }
        }
        break;
    }
}

helpers::OptionalEnum<Direction> noAnimal::findDir()
{
    // mit zufälliger Richtung anfangen
    const Direction doffset = RANDOM_ENUM(Direction);
    const WorldDescription& worldDesc = world->getDescription();

    for(const auto dir : helpers::enumRange(doffset))
    {
        const auto terrains = world->getTerrain(pos, dir);
        const DescIdx<TerrainDesc> tLeft = terrains.left;
        const DescIdx<TerrainDesc> tRight = terrains.right;

        if(species == Species::Duck)
        {
            // Enten schwimmen nur auf dem Wasser --> muss daher Wasser sein
            if(worldDesc.get(tLeft).kind == TerrainKind::Water && worldDesc.get(tRight).kind == TerrainKind::Water)
                return dir;
            continue;
        }
        if(species == Species::PolarBear)
        {
            if(worldDesc.get(tLeft).kind == TerrainKind::Snow && worldDesc.get(tRight).kind == TerrainKind::Snow)
                return dir;
            if(!world->getGGS().rareLandBears)
                continue;
            // Away from snow, use the same terrain and obstacle checks as other land animals.
        }
        // Die anderen Tiere dürfen nur auf Wiesen,Savannen usw. laufen, nicht auf Bergen oder in der Wüste!
        if(!worldDesc.get(tLeft).isUsableByAnimals() || !worldDesc.get(tRight).isUsableByAnimals())
            continue;

        // Außerdem dürfen keine Hindernisse im Weg sein
        const MapPoint dst = world->getNeighbour(pos, dir);
        const noBase* no = world->getNO(dst);

        if(no->getType() != NodalObjectType::Nothing && no->getType() != NodalObjectType::Environment
           && no->getType() != NodalObjectType::Tree)
            continue;

        // Schließlich auch möglichst keine anderen Figuren bzw. Tiere
        if(!world->getFigures(dst).empty())
            continue;

        // Und möglichst auch keine Straßen
        for(const auto dir2 : helpers::EnumRange<Direction>{})
        {
            if(world->getPointRoad(dst, dir2) != PointRoad::None)
                return std::nullopt;
        }
        return dir;
    }

    // kein Weg mehr gefunden
    return std::nullopt;
}

bool noAnimal::canBeSkinned() const
{
    return (species != Species::Duck && state == State::Dead && !skinner);
}

bool noAnimal::isGettingSkinned() const
{
    return skinner != nullptr;
}

void noAnimal::skinned()
{
    if(!hunter)
    {
        // Remove decay event for animal because skinner has taken it
        getEvMgr().removeEvent(current_ev);
    }
    // Reset skinner
    skinner = nullptr;
}

void noAnimal::beginSkinning(nofSkinner* skinner)
{
    this->skinner = skinner;
}

void noAnimal::stopSkinning()
{
    skinner = nullptr;
}

bool noAnimal::canHunted() const
{
    // Enten sowie Tiere, die bereits gejagt werden, oder schon tot daliegen, können nicht gejagt werden
    return (species != Species::Duck && state != State::Dead && state != State::Disappearing && !hunter);
}

bool noAnimal::isHunted() const
{
    return hunter != nullptr;
}

void noAnimal::beginHunting(nofHunter* hunter)
{
    this->hunter = hunter;
}

MapPoint noAnimal::hunterIsNear()
{
    // Steht es gerade?
    if(state == State::Paused)
    {
        // dann bleibt es einfach stehen und gibt seine jetzigen Koordinaten zurück
        state = State::WaitingForHunter;
        // Warteevent abmelden
        getEvMgr().removeEvent(current_ev);
        return pos;
    } else
    {
        // ansonsten nach dem Laufen stehenbleiben und die Koordinaten zurückgeben von dem Punkt, der erreicht wird
        state = State::WalkingUntilWaitingForHunter;
        return world->getNeighbour(pos, getCurMoveDir());
    }
}

void noAnimal::stopHunting()
{
    // keiner jagt uns mehr
    hunter = nullptr;

    switch(state)
    {
        default: return;

        case State::WaitingForHunter:
        {
            // wenn wir stehen, zusätzlich loslaufen
            state = State::Walking;
            standardWalking();
        }
        break;
        case State::WalkingUntilWaitingForHunter:
        {
            // wir können wieder normal weiterlaufen
            state = State::Walking;
        }
        break;
    }
}

void noAnimal::die()
{
    // nun bin ich tot
    if(ANIMALCONSTS[species].dead_id)
    {
        // Verwesungsevent
        unsigned gf_length = leatheraddon::isAddonActive(*world) ? 600 : 300;
        current_ev = getEvMgr().addEvent(this, gf_length, 2);
        state = State::Dead;
    } else
    {
        // Falls keine Verwesungsgrafik --> sofort verschwinden
        current_ev = getEvMgr().addEvent(this, 30, 3);
        state = State::Disappearing;
    }
}

void noAnimal::eviscerated()
{
    // Event abmelden
    if(!isGettingSkinned())
        getEvMgr().removeEvent(current_ev);
    // Reset hunter
    hunter = nullptr;
}
