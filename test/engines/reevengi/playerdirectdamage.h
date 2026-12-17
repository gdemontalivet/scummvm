/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/playerdirectdamage.h"
class HDPlayerDirectDamageTestSuite:public CxxTest::TestSuite {
 struct Events:Reevengi::HD::PlayerDirectDamageEvents {
  uint calls=0;bool success=true;Reevengi::HD::PlayerDirectDamagePacket packet;Reevengi::HD::CampaignRandom observed;
  bool queueDirectDamage(const Reevengi::HD::PlayerDirectDamagePacket &p,Reevengi::HD::CampaignRandom &r)override{++calls;packet=p;observed=r;return success;}
 };
 Reevengi::HD::PlayerDirectDamageState target(int32 health=1400){Reevengi::HD::PlayerDirectDamageState s;s.bound=s.present=true;s.health=health;s.identityLow=0x60;s.identityHigh=0x10001;return s;}
 Reevengi::HD::PlayerDirectDamageOwner owner(){Reevengi::HD::PlayerDirectDamageOwner o;o.bound=true;o.attackerLow=0x80;o.attackerHigh=0x20002;return o;}
public:
 void testRequestIsQueuedAndConsumesDrawBeforePublication(){
  using namespace Reevengi::HD;auto s=target();CampaignRandom random,expected=random;expected.next();Events events;bool lethal=true;
  TS_ASSERT(requestPlayerDirectDamage(s,200,0,0,owner(),random,events,lethal));TS_ASSERT(!lethal);TS_ASSERT_EQUALS(s.health,1400);TS_ASSERT_EQUALS(events.calls,1U);
  TS_ASSERT_EQUALS(events.packet.amount,200);TS_ASSERT_EQUALS(events.packet.targetLow,s.identityLow);TS_ASSERT_EQUALS(events.packet.targetHigh,s.identityHigh);TS_ASSERT_EQUALS(events.packet.attackerLow,0x80U);
  for(uint i=0;i<4;++i){TS_ASSERT_EQUALS(random.words[i],expected.words[i]);TS_ASSERT_EQUALS(events.observed.words[i],expected.words[i]);}
 }
 void testZeroAmountFatalFlagIsDifferentFromKindFourLatchFlag(){
  using namespace Reevengi::HD;auto s=target();ProgressState progress;CampaignRandom random,expected=random;expected.next();expected.next();Events events;bool lethal=false;
  TS_ASSERT(requestPlayerDirectDamage(s,0,0,2,owner(),random,events,lethal));TS_ASSERT(lethal);TS_ASSERT_EQUALS(progress.health,1400U);bool accepted=false;
  TS_ASSERT(receivePlayerDirectDamage(progress,s,events.packet,random,accepted));TS_ASSERT(accepted);TS_ASSERT_EQUALS(s.health,0);TS_ASSERT_EQUALS(progress.health,0U);
  for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],expected.words[i]);
 }
 void testSignedHealthAndBothLethalFlagsFollowSourceOrder(){
  using namespace Reevengi::HD;CampaignRandom random;auto s=target(5);PlayerDirectDamagePacket packet;packet.targetLow=s.identityLow;packet.targetHigh=s.identityHigh;packet.amount=9;bool accepted=false;
  TS_ASSERT(receivePlayerDirectDamage(s,packet,random,accepted));TS_ASSERT_EQUALS(s.health,-4);
  packet.amount=0;packet.flags=1;TS_ASSERT(receivePlayerDirectDamage(s,packet,random,accepted));TS_ASSERT_EQUALS(s.health,1);
  packet.flags=3;TS_ASSERT(receivePlayerDirectDamage(s,packet,random,accepted));TS_ASSERT_EQUALS(s.health,1);
  Events events;bool lethal=true;TS_ASSERT(requestPlayerDirectDamage(s,100,0,3,owner(),random,events,lethal));TS_ASSERT(!lethal);
 }
 void testVarianceUsesLow16AndRequestPredictionPrecedesHealthApplication(){
  using namespace Reevengi::HD;auto s=target(10);CampaignRandom random,expected=random;const int amount=10+int((expected.next()&0xffff)%40)-20;Events events;bool lethal=false;
  TS_ASSERT(requestPlayerDirectDamage(s,10,20,0,owner(),random,events,lethal));TS_ASSERT_EQUALS(events.packet.amount,amount);TS_ASSERT_EQUALS(lethal,10<=amount);TS_ASSERT_EQUALS(s.health,10);
  expected.next();bool accepted=false;TS_ASSERT(receivePlayerDirectDamage(s,events.packet,random,accepted));TS_ASSERT_EQUALS(s.health,10-amount);
  for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],expected.words[i]);
 }
 void testConfirmedAbsenceSkipsUnusedOwnerAndAllDraws(){
  using namespace Reevengi::HD;PlayerDirectDamageState s;s.bound=true;PlayerDirectDamageOwner absent;CampaignRandom random,before=random;Events events;bool lethal=true;
  TS_ASSERT(requestPlayerDirectDamage(s,0,0xffffffff,0,absent,random,events,lethal));TS_ASSERT(!lethal);TS_ASSERT_EQUALS(events.calls,0U);bool accepted=true;PlayerDirectDamagePacket packet;
  TS_ASSERT(receivePlayerDirectDamage(s,packet,random,accepted));TS_ASSERT(!accepted);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],before.words[i]);
 }
 void testRefusalsAndCanonicalBridgeConserveOwnedOutputs(){
  using namespace Reevengi::HD;auto s=target();CampaignRandom random,before=random;Events events;bool lethal=true;
  TS_ASSERT(!requestPlayerDirectDamage(s,0,0x40000000,0,owner(),random,events,lethal));TS_ASSERT(lethal);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],before.words[i]);
  events.success=false;TS_ASSERT(!requestPlayerDirectDamage(s,10,0,0,owner(),random,events,lethal));TS_ASSERT(lethal);before.next();for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],before.words[i]);
  auto packet=events.packet;packet.targetHigh++;bool accepted=true;TS_ASSERT(!receivePlayerDirectDamage(s,packet,random,accepted));TS_ASSERT(accepted);TS_ASSERT_EQUALS(s.health,1400);
  packet.targetHigh=s.identityHigh;packet.amount=-1;ProgressState progress;TS_ASSERT(!receivePlayerDirectDamage(progress,s,packet,random,accepted));TS_ASSERT(accepted);TS_ASSERT_EQUALS(s.health,1400);TS_ASSERT_EQUALS(progress.health,1400U);
  for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],before.words[i]);
 }
};
