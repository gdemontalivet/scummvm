#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/keeper.h"
class HDKeeperTestSuite:public CxxTest::TestSuite {
public:
 void testOriginal61And1WaitsThenCounter70Release(){
  using namespace Reevengi::HD;KeeperEvent s;uint action=123;
  TS_ASSERT(beginKeeperEvent(s));TS_ASSERT(!beginKeeperEvent(s));
  TS_ASSERT(!advanceKeeperEvent(s,0,false,true,action));TS_ASSERT_EQUALS(action,0U);
  TS_ASSERT(advanceKeeperEvent(s,1,false,true,action));TS_ASSERT_EQUALS(action,uint(kKeeperAlign));
  for(uint i=0;i<60;++i){advanceKeeperEvent(s,1,false,true,action);TS_ASSERT_EQUALS(action,0U);}
  advanceKeeperEvent(s,1,false,true,action);TS_ASSERT_EQUALS(action,uint(kKeeperSpawn));
  advanceKeeperEvent(s,1,false,true,action);TS_ASSERT_EQUALS(action,uint(kKeeperOpen));TS_ASSERT_EQUALS(s.counter,1);
  for(uint i=0;i<69;++i){advanceKeeperEvent(s,1,false,true,action);TS_ASSERT_EQUALS(action,0U);}
  TS_ASSERT_EQUALS(s.counter,70);advanceKeeperEvent(s,1,false,true,action);TS_ASSERT_EQUALS(action,uint(kKeeperRelease));
  advanceKeeperEvent(s,1,false,true,action);TS_ASSERT_EQUALS(action,0U);
 }
 void testFinishedObjectStillRequiresReleaseThenRestoresRewardAndTenUnitTail(){
  using namespace Reevengi::HD;KeeperEvent s;beginKeeperEvent(s);s.phase=4;s.counter=70;uint action;
  advanceKeeperEvent(s,1,true,true,action);TS_ASSERT_EQUALS(action,uint(kKeeperRelease));TS_ASSERT(s.active);
  advanceKeeperEvent(s,1,true,true,action);TS_ASSERT_EQUALS(action,uint(kKeeperRestore));TS_ASSERT_EQUALS(s.phase,6U);
  advanceKeeperEvent(s,1,true,true,action);TS_ASSERT_EQUALS(action,uint(kKeeperReward));TS_ASSERT(!s.locked);TS_ASSERT_EQUALS(s.wait,10);
  for(uint i=0;i<9;++i){advanceKeeperEvent(s,1,true,true,action);TS_ASSERT_EQUALS(action,0U);TS_ASSERT(s.active);}
  advanceKeeperEvent(s,1,true,true,action);TS_ASSERT_EQUALS(action,uint(kKeeperFinish));TS_ASSERT(!s.active);
 }
 void testEarlyAreaExitRestoresControlButWaitsForObjectAndRelease(){
  using namespace Reevengi::HD;KeeperEvent s;beginKeeperEvent(s);s.phase=4;s.counter=4;uint action;
  advanceKeeperEvent(s,1,false,false,action);TS_ASSERT_EQUALS(action,uint(kKeeperRestore));TS_ASSERT_EQUALS(s.phase,10U);
  advanceKeeperEvent(s,1,false,false,action);TS_ASSERT_EQUALS(action,uint(kKeeperReward));TS_ASSERT(!s.locked);
  for(uint i=0;i<10;++i)advanceKeeperEvent(s,1,false,false,action);
  TS_ASSERT_EQUALS(s.phase,4U);TS_ASSERT(s.active);
  s.counter=70;advanceKeeperEvent(s,1,false,false,action);TS_ASSERT_EQUALS(action,uint(kKeeperRelease));
  advanceKeeperEvent(s,1,true,false,action);TS_ASSERT_EQUALS(action,uint(kKeeperFinish));TS_ASSERT(!s.active);
 }
 void testClosedCameraMappingAndTransactionalEventProfile(){
  using namespace Reevengi::HD;KeeperScene s;s.loaded=true;s.remapped=true;
  TS_ASSERT_EQUALS(keeperCameraCut(s,2),6U);TS_ASSERT_EQUALS(keeperCameraCut(s,4),7U);TS_ASSERT_EQUALS(keeperCameraCut(s,5),5U);
  s.remapped=false;TS_ASSERT_EQUALS(keeperCameraCut(s,4),4U);
  Common::Array<RoomEvent> events;events.resize(16);for(auto &e:events)e.enabled=true;
  events[4].type=events[13].type=0;events[4].number=events[13].number=2;events[7].type=events[10].type=4;
  ProgressState p;p.startChris();Common::String error;
  TS_ASSERT(configureKeeperEvents(events,p,s,error));TS_ASSERT(!events[4].enabled);TS_ASSERT(!events[5].enabled);TS_ASSERT(!events[7].enabled);TS_ASSERT(!events[12].enabled);TS_ASSERT(events[13].enabled);
  s.alternate=true;p.campaign.set(1,141);p.campaign.set(3,480);events[12].enabled=true;
  TS_ASSERT(configureKeeperEvents(events,p,s,error));TS_ASSERT(!events[13].enabled);TS_ASSERT(events[7].enabled);TS_ASSERT(events[12].enabled);
  events[13].number=3;events[4].enabled=true;TS_ASSERT(!configureKeeperEvents(events,p,s,error));TS_ASSERT(events[4].enabled);
 }
};
