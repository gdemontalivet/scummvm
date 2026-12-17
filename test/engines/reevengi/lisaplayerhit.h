/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/lisaplayerhit.h"
#include <cmath>
using namespace Reevengi::HD;
class LisaPlayerHitTest:public CxxTest::TestSuite {
 struct Events:LisaPlayerHitEvents {
  bool available=true,headingAvailable=true,damageAccepted=true;uint order=0;
  float angle=0;PlayerDirectDamagePacket damage;PlayerContactReaction reactionPacket;
  CampaignRandom atDamage;
  bool bound()const override{return available;}
  bool queueDirectDamage(const PlayerDirectDamagePacket &p,CampaignRandom &r)override{order=order*10+1;damage=p;atDamage=r;return damageAccepted;}
  bool relativeHeading680FF0(const PlayerDirectDamageState &,const Math::Vector3d &,float &out)override{order=order*10+2;out=angle;return headingAvailable;}
  bool reaction(const PlayerContactReaction &p,CampaignRandom &)override{order=order*10+3;reactionPacket=p;return true;}
  bool hitVisual5B4EA0(const PlayerDirectDamageState &,const Math::Vector3d &)override{order=order*10+4;return true;}
 };
 static PlayerDirectDamageState player(int hp=1400){PlayerDirectDamageState s;s.bound=s.present=true;s.health=hp;s.identityLow=10;s.identityHigh=0x10001;return s;}
 static PlayerDirectDamageOwner attacker(){PlayerDirectDamageOwner s;s.bound=true;s.attackerLow=20;s.attackerHigh=0x20002;return s;}
 static LisaHitAdmissionManager manager(){LisaHitAdmissionManager m;m.bound=m.present=true;return m;}
 static LisaPlayerHitRequest request(){LisaPlayerHitRequest r;r.room=0x314;r.damage=200;r.configuration=3;r.kind=1;r.point=Math::Vector3d(10,20,30);return r;}
public:
 void testSharedAdmissionAllowsOneRequestButMarksBothActorWords(){
  LisaHitAdmissionFields a,b;a.word15A0=8;a.word15A4=16;auto m=manager();bool hit=false;
  TS_ASSERT(admitLisaPlayerHit(a,m,1,1,hit));TS_ASSERT(hit);TS_ASSERT_EQUALS(a.word15A0,9U);TS_ASSERT_EQUALS(a.word15A4,17U);TS_ASSERT_EQUALS(m.wordC0D0,1U);
  TS_ASSERT(admitLisaPlayerHit(b,m,1,1,hit));TS_ASSERT(!hit);TS_ASSERT_EQUALS(b.word15A0,1U);TS_ASSERT_EQUALS(b.word15A4,1U);
 }
 void testKnownNullManagerClearsWholeWordsAndUnknownPreservesThem(){
  LisaHitAdmissionFields a;a.word15A0=8;a.word15A4=16;LisaHitAdmissionManager m;bool hit=true;
  TS_ASSERT(!admitLisaPlayerHit(a,m,1,1,hit));TS_ASSERT_EQUALS(a.word15A0,8U);TS_ASSERT(hit);
  m.bound=true;TS_ASSERT(admitLisaPlayerHit(a,m,1,1,hit));TS_ASSERT(!hit);TS_ASSERT_EQUALS(a.word15A0,0U);TS_ASSERT_EQUALS(a.word15A4,0U);
 }
 void testRequestUsesLowByteAndZeroMaskReallySucceeds(){
  LisaHitAdmissionFields a;LisaHitAdmissionManager m;bool hit=true;
  TS_ASSERT(admitLisaPlayerHit(a,m,4,0x100,hit));TS_ASSERT(!hit);TS_ASSERT_EQUALS(a.word15A0,4U);TS_ASSERT_EQUALS(a.word15A4,4U);
  m=manager();m.wordC0D0=0xffff;TS_ASSERT(admitLisaPlayerHit(a,m,0,0x101,hit));TS_ASSERT(hit);TS_ASSERT_EQUALS(m.wordC0D0,0xffffU);
 }
 void testChildContactHasExactInclusiveHalfTurnThreshold(){
  PlayerContactReaction p;
  TS_ASSERT(selectLisaPlayerHitReaction(false,1,1.570796251296997f,Math::Vector3d(),p));TS_ASSERT_EQUALS(p.reaction,0U);
  for(float h:{1.5707963705062866f,-1.5707963705062866f}){TS_ASSERT(selectLisaPlayerHitReaction(false,1,h,Math::Vector3d(),p));TS_ASSERT_EQUALS(p.reaction,1U);TS_ASSERT_EQUALS(p.parameter,10.f);}
  p.reaction=99;TS_ASSERT(!selectLisaPlayerHitReaction(false,0,NAN,Math::Vector3d(),p));TS_ASSERT_EQUALS(p.reaction,99U);
 }
 void testActualDamageQueuePrecedesHeadingReactionAndVisualWithoutApplyingHP(){
  auto p=player();auto r=request();auto m=manager();LisaHitAdmissionFields a;CampaignRandom rng,expected=rng;expected.next();Events events;bool hit=false;Common::String e;
  TS_ASSERT(queueLisaCabinPlayerHit(r,p,attacker(),a,m,rng,events,hit,e));TS_ASSERT(hit);TS_ASSERT_EQUALS(events.order,1234U);TS_ASSERT_EQUALS(events.damage.amount,150);TS_ASSERT_EQUALS(p.health,1400);TS_ASSERT_EQUALS(events.damage.targetLow,10U);TS_ASSERT_EQUALS(events.damage.attackerLow,20U);
  for(uint i=0;i<4;++i){TS_ASSERT_EQUALS(rng.words[i],expected.words[i]);TS_ASSERT_EQUALS(events.atDamage.words[i],expected.words[i]);}
  ProgressState progress;bool accepted=false;expected.next();TS_ASSERT(receivePlayerDirectDamage(progress,p,events.damage,rng,accepted));TS_ASSERT(accepted);TS_ASSERT_EQUALS(progress.health,1250U);TS_ASSERT_EQUALS(p.health,1250);
  for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(rng.words[i],expected.words[i]);
 }
 void testFatalPredictionSkipsUnreachedHeadingOwner(){
  auto p=player(100);auto m=manager();LisaHitAdmissionFields a;CampaignRandom rng;Events events;events.headingAvailable=false;events.angle=NAN;bool hit=false;Common::String e;
  TS_ASSERT(queueLisaCabinPlayerHit(request(),p,attacker(),a,m,rng,events,hit,e));TS_ASSERT(hit);TS_ASSERT_EQUALS(events.order,134U);TS_ASSERT_EQUALS(events.reactionPacket.reaction,0U);TS_ASSERT_EQUALS(p.health,100);
 }
 void testRejectedAdmissionDoesNotRequireUnusedQueueOrConsumeRNG(){
  auto m=manager();m.wordC0D0=1;LisaHitAdmissionFields a;CampaignRandom rng,old=rng;Events events;events.available=false;bool hit=true;Common::String e;PlayerDirectDamageOwner missing;
  TS_ASSERT(queueLisaCabinPlayerHit(request(),player(),missing,a,m,rng,events,hit,e));TS_ASSERT(!hit);TS_ASSERT_EQUALS(events.order,0U);TS_ASSERT_EQUALS(a.word15A0,1U);
  for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(rng.words[i],old.words[i]);
 }
 void testQueueRefusalRetainsAlreadyConsumedSourceDrawAndAdmission(){
  auto m=manager();LisaHitAdmissionFields a;CampaignRandom rng,expected=rng;expected.next();Events events;events.damageAccepted=false;bool hit=true;Common::String e;
  TS_ASSERT(!queueLisaCabinPlayerHit(request(),player(),attacker(),a,m,rng,events,hit,e));TS_ASSERT(hit);TS_ASSERT_EQUALS(events.order,1U);TS_ASSERT_EQUALS(m.wordC0D0,1U);
  for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(rng.words[i],expected.words[i]);
 }
 void testMissingPointIsSourceNoOpAndArena315RequiresItsRealOwner(){
  auto r=request();auto m=manager();LisaHitAdmissionFields a;CampaignRandom rng;Events events;bool hit=true;Common::String e;r.pointPresent=false;
  TS_ASSERT(queueLisaCabinPlayerHit(r,player(),attacker(),a,m,rng,events,hit,e));TS_ASSERT(!hit);TS_ASSERT_EQUALS(m.wordC0D0,0U);TS_ASSERT_EQUALS(events.order,0U);
  r.room=0x315;PlayerDirectDamageState unknown;TS_ASSERT(queueLisaCabinPlayerHit(r,unknown,attacker(),a,m,rng,events,hit,e));TS_ASSERT(!hit);
  r.room=0x315;r.pointPresent=true;TS_ASSERT(!queueLisaCabinPlayerHit(r,player(),attacker(),a,m,rng,events,hit,e));TS_ASSERT_EQUALS(m.wordC0D0,0U);
 }
};
