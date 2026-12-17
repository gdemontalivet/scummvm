/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/atticrouteactors.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/routeactorquery.h"
class HDAtticRouteActorsTestSuite:public CxxTest::TestSuite {
 Common::Array<Reevengi::HD::RoomPickup> pickups(bool shells=true){
  using namespace Reevengi::HD;Common::Array<RoomPickup> p;RoomPickup mask;mask.item=127;mask.quantity=1;mask.collectedBit=17;mask.event=0;mask.sourceFlags=0x1c;mask.position=Math::Vector3d(-179.5f,100.5f,-506.6000061035156f);mask.yaw=.5199999809265137f;p.push_back(mask);
  if(shells){RoomPickup ammo;ammo.item=18;ammo.quantity=6;ammo.collectedBit=20;ammo.event=4;ammo.sourceMask=0x33;ammo.sourceFlags=0x44;ammo.position=Math::Vector3d(-246.40000915527344f,152.5f,540);p.push_back(ammo);}return p;
 }
 Reevengi::HD::ProgressState progress(uint difficulty=0){Reevengi::HD::ProgressState p;p.character=0;p.stage=2;p.room=0x10;p.supplyDifficulty=difficulty;return p;}
public:
 void testActualPickupOwnersHaveSourceBodiesFlagsAndOrder(){
  using namespace Reevengi::HD;AtticRouteActors a;TS_ASSERT(!a.registry().bound);const auto p=pickups();TS_ASSERT(a.synchronize(p,progress()));const auto &r=a.registry();TS_ASSERT(r.bound);TS_ASSERT_EQUALS(r.entries.size(),2U);
  for(uint i=0;i<2;++i){const auto &e=r.entries[i];TS_ASSERT_EQUALS(e.identity,i ? 0x21000015U:0x21000012U);TS_ASSERT_EQUALS(e.packedCategory,6U<<5);TS_ASSERT_EQUALS(e.slot,0);TS_ASSERT_EQUALS(e.stateLow3,2);TS_ASSERT_EQUALS(e.queryFlags,0x2a3U);TS_ASSERT(e.body);if(!e.body)continue;
   TS_ASSERT_EQUALS(e.body->position,p[i].position);TS_ASSERT_EQUALS(e.body->yaw,p[i].yaw);TS_ASSERT_EQUALS(e.body->offset,Math::Vector3d());TS_ASSERT_EQUALS(e.body->extentX,10.f);TS_ASSERT_EQUALS(e.body->extentZ,10.f);TS_ASSERT_EQUALS(e.body->extentY,10.f);TS_ASSERT_EQUALS(e.body->shapeFlags,0);
  }
 }
 void testDifficultyGatesShellsWithOriginalMask33(){
  using namespace Reevengi::HD;for(uint d=0;d<4;++d){AtticRouteActors a;TS_ASSERT(a.synchronize(pickups(d!=2),progress(d)));TS_ASSERT_EQUALS(a.registry().entries.size(),d==2 ? 1U:2U);}
 }
 void testCollectionRemovesRegisteredOwnerAndRetainsOtherBodyAddress(){
  using namespace Reevengi::HD;AtticRouteActors a;auto state=progress();auto p=pickups();TS_ASSERT(a.synchronize(p,state));const auto *shells=a.registry().entries[1].body;state.campaign.set(3,17);TS_ASSERT(a.synchronize(p,state));TS_ASSERT_EQUALS(a.registry().entries.size(),1U);TS_ASSERT_EQUALS(a.registry().entries[0].identity,0x21000015U);TS_ASSERT_EQUALS(a.registry().entries[0].body,shells);TS_ASSERT_EQUALS(shells->position,p[1].position);
  state.campaign.set(3,20);p.clear();TS_ASSERT(a.synchronize(p,state));TS_ASSERT(a.registry().bound);TS_ASSERT(a.registry().entries.empty());
 }
 void testMissingUncollectedOwnerCannotBecomeBoundEmpty(){
  using namespace Reevengi::HD;AtticRouteActors a;Common::Array<RoomPickup> empty;TS_ASSERT(!a.synchronize(empty,progress()));TS_ASSERT(!a.registry().bound);
  TS_ASSERT(!a.synchronize(pickups(false),progress()));TS_ASSERT(!a.registry().bound);TS_ASSERT(a.synchronize(pickups(false),progress(2)));
 }
 void testMetadataRefusalConservesOwnedBodiesAndRegistry(){
  using namespace Reevengi::HD;AtticRouteActors a;auto p=pickups();auto state=progress();TS_ASSERT(a.synchronize(p,state));const auto *body=a.registry().entries[0].body;const auto old=body->position;p[0].position.x()+=1;
  TS_ASSERT(!a.synchronize(p,state));TS_ASSERT_EQUALS(a.registry().entries.size(),2U);TS_ASSERT_EQUALS(a.registry().entries[0].body,body);TS_ASSERT_EQUALS(body->position,old);
  p=pickups();p[1].sourceFlags=4;TS_ASSERT(!a.synchronize(p,state));p=pickups();p.push_back(p[0]);TS_ASSERT(!a.synchronize(p,state));p=pickups();p[0].item=17;TS_ASSERT(!a.synchronize(p,state));TS_ASSERT_EQUALS(body->position,old);
 }
 void testInputOrderDoesNotChangeOriginalCreationOrder(){
  using namespace Reevengi::HD;AtticRouteActors a;auto p=pickups();const auto first=p[0];p[0]=p[1];p[1]=first;TS_ASSERT(a.synchronize(p,progress()));TS_ASSERT_EQUALS(a.registry().entries[0].identity,0x21000012U);TS_ASSERT_EQUALS(a.registry().entries[1].identity,0x21000015U);
 }
 void testUnsupportedCharacterRoomAndDifficultyRefuse(){
  using namespace Reevengi::HD;AtticRouteActors a;auto state=progress();state.character=1;TS_ASSERT(!a.synchronize(pickups(),state));state=progress();state.room=0x11;TS_ASSERT(!a.synchronize(pickups(),state));state=progress();state.stage=1;TS_ASSERT(!a.synchronize(pickups(),state));state=progress(4);TS_ASSERT(!a.synchronize(pickups(),state));TS_ASSERT(!a.registry().bound);
 }
 void testAuthoredNonboxActorsParticipateAsActualModeOneMisses(){
  using namespace Reevengi::HD;AtticRouteActors a;TS_ASSERT(a.synchronize(pickups(),progress()));RouteActorQueryResult result;const Math::Vector3d to(1000,100,1000);TS_ASSERT(queryRouteActors(a.registry(),Math::Vector3d(-1000,100,-1000),to,result));TS_ASSERT(!result.hit);TS_ASSERT_EQUALS(result.identity,0U);TS_ASSERT_EQUALS(result.point,to);
 }
};
