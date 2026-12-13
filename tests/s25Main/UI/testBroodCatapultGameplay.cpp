#include "CatapultStone.h"
#include "PointOutput.h"
#include "GameEvent.h"
#include "Ware.h"
#include "buildings/nobUsual.h"
#include "buildings/nobMilitary.h"
#include "factories/BuildingFactory.h"
#include "figures/nofCatapultMan.h"
#include "figures/nofPassiveSoldier.h"
#include "worldFixtures/WorldWithGCExecution.h"
#include "worldFixtures/initGameRNG.hpp"
#include <boost/test/unit_test.hpp>

BOOST_FIXTURE_TEST_CASE(BroodCatapultFiresAndReturnsToIdle, WorldWithGCExecution2P)
{
    initGameRNG();
    world.getPlayer(0).nation = Nation::BroodSwarm;
    const MapPoint catPos(15,10), targetPos(23,10);
    auto* target = dynamic_cast<nobMilitary*>(BuildingFactory::createBuilding(world,BuildingType::Barracks,targetPos,1,Nation::Romans));
    BOOST_REQUIRE(target);
    auto& defender=world.addFigure(targetPos,std::make_unique<nofPassiveSoldier>(targetPos,1,target,target,0));
    world.getPlayer(1).increaseInventoryJob(Job::Private,1);
    defender.walkToGoal();
    BOOST_REQUIRE(!target->isNewBuilt());
    world.makeVisibleAroundPoint(targetPos,2,0);
    BOOST_TEST_CHECKPOINT("target made visible");
    auto* cat = dynamic_cast<nobUsual*>(BuildingFactory::createBuilding(world,BuildingType::Catapult,catPos,0,Nation::BroodSwarm));
    BOOST_REQUIRE(cat);
    auto& worker=world.addFigure(catPos,std::make_unique<nofCatapultMan>(catPos,0,cat));
    world.getPlayer(0).increaseInventoryJob(Job::Helper,1);
    BOOST_TEST_CHECKPOINT("worker created");
    cat->gotWorker(Job::Helper,worker);
    BOOST_TEST_CHECKPOINT("worker assigned");
    worker.walkToGoal();
    BOOST_TEST(!cat->is_working);
    world.getPlayer(0).increaseInventoryWare(GoodType::Stones,1);
    cat->addWare(std::make_unique<Ware>(GoodType::Stones,cat,cat));
    BOOST_TEST(cat->getNumWares(0)==1u);
    RTTR_EXEC_TILL(5000,worker.getState()==nofBuildingWorker::State::CatapultTargetBuilding);
    BOOST_TEST(cat->is_working);
    BOOST_TEST(cat->getNumWares(0)==0u);
    RTTR_EXEC_TILL(150,worker.getState()==nofBuildingWorker::State::CatapultBackoff);
    const auto projectiles=[&] {
        unsigned count=0;
        for(const auto* event:em.getEvents()) if(const auto* stone=dynamic_cast<CatapultStone*>(event->obj)) {
            BOOST_TEST(stone->dest_building==targetPos);
            ++count;
        }
        return count;
    };
    BOOST_TEST(projectiles()==1u);
    RTTR_SKIP_GFS(150);
    BOOST_TEST(projectiles()==0u);
    BOOST_TEST(!cat->is_working);
    BOOST_CHECK(worker.getState()==nofBuildingWorker::State::WaitingForWaresOrProductionStopped);
}
