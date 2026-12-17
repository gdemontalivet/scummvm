#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/playerhitingress.h"
#include <limits>
class HDPlayerHitIngressTestSuite:public CxxTest::TestSuite {public:
 void testQueuedPlayerDamageUsesOneAdditionalWordAndPublishesOriginalReactionFields(){
  using namespace Reevengi::HD;ProgressState p;p.startChris();PlayerHitIngressState s;s.health=p.health;s.heading=.7f;PlayerHitIngressPacket hit;
  hit.attackerLow=100;hit.attackerHigh=200;hit.hit.reaction=4;hit.hit.damage=200;hit.hit.parameter=10;hit.hit.vector=Math::Vector3d(1,2,3);
  CampaignRandom rng,expected;expected=rng;expected.next();bool accepted=false;
  TS_ASSERT(receivePlayerHit(p,s,hit,rng,accepted));TS_ASSERT(accepted);TS_ASSERT_EQUALS(p.health,1200U);TS_ASSERT_EQUALS(rng.words[3],expected.words[3]);
  TS_ASSERT_EQUALS(s.primary,2U);TS_ASSERT_EQUALS(s.action,4U);TS_ASSERT_EQUALS(s.latch,1U);TS_ASSERT_EQUALS(s.invulnerability,10.f);
  TS_ASSERT_EQUALS(s.attackerLow,100U);TS_ASSERT_EQUALS(s.attackerHigh,200U);TS_ASSERT_EQUALS(s.hitPosition,Math::Vector3d(1,2,3));TS_ASSERT_EQUALS(s.heading,.7f);
 }
 void testExactTimerAndLatchGateAndForcedFollowupPreserveHealthOnRefusal(){
  using namespace Reevengi::HD;ProgressState p;p.startChris();PlayerHitIngressState s;s.health=p.health;PlayerHitIngressPacket hit;hit.hit.damage=200;hit.hit.parameter=10;
  CampaignRandom rng,expected;expected=rng;bool accepted=true;s.invulnerability=.5f;
  TS_ASSERT(receivePlayerHit(p,s,hit,rng,accepted));TS_ASSERT(!accepted);TS_ASSERT_EQUALS(p.health,1400U);TS_ASSERT_EQUALS(rng.words[3],expected.words[3]);
  s.invulnerability=0;s.latch=1;TS_ASSERT(receivePlayerHit(p,s,hit,rng,accepted));TS_ASSERT(!accepted);
  hit.hit.flags=1;hit.hit.damage=0;hit.hit.reaction=36;TS_ASSERT(receivePlayerHit(p,s,hit,rng,accepted));TS_ASSERT(accepted);
  TS_ASSERT_EQUALS(s.action,36U);TS_ASSERT_EQUALS(s.latch,1U);TS_ASSERT_EQUALS(p.health,1400U);TS_ASSERT_EQUALS(rng.words[3],expected.words[3]);
 }
 void testNonlethalSpecialPoisonAndStoryGateDoNotResetDrainClock(){
  using namespace Reevengi::HD;ProgressState p;p.startChris();p.health=100;p.poisonClock=7;
  PlayerHitIngressState s;s.health=p.health;PlayerHitIngressPacket hit;hit.hit.damage=150;hit.hit.flags=0x30;hit.hit.parameter=10;
  CampaignRandom rng;bool accepted=false;TS_ASSERT(receivePlayerHit(p,s,hit,rng,accepted));TS_ASSERT(accepted);TS_ASSERT_EQUALS(p.health,1U);
  TS_ASSERT_EQUALS(p.poisonFlags,4U);TS_ASSERT(p.campaign.get(1,48));TS_ASSERT_EQUALS(p.poisonClock,7.f);
  p.poisonFlags=0;s=PlayerHitIngressState();s.health=p.health;hit.hit.damage=0;TS_ASSERT(receivePlayerHit(p,s,hit,rng,accepted));TS_ASSERT_EQUALS(p.poisonFlags,0U);
 }
 void testLethalControllerFlagsClearLatchAndHeadingAndInvalidInputConservation(){
  using namespace Reevengi::HD;ProgressState p;p.startChris();p.health=100;PlayerHitIngressState s;s.health=p.health;s.modelFlags=4;
  PlayerHitIngressPacket hit;hit.hit.damage=200;hit.hit.reaction=6;hit.hit.parameter=18000;hit.hit.flags=2;hit.hit.secondary=-1;
  CampaignRandom rng;bool accepted=false;TS_ASSERT(receivePlayerHit(p,s,hit,rng,accepted));TS_ASSERT_EQUALS(p.health,0U);TS_ASSERT_EQUALS(s.primary,3U);TS_ASSERT_EQUALS(s.action,0U);TS_ASSERT_EQUALS(s.latch,0U);TS_ASSERT_EQUALS(s.heading,-1.f);
  const auto before=rng.words[3];hit.hit.parameter=std::numeric_limits<float>::infinity();accepted=true;TS_ASSERT(!receivePlayerHit(p,s,hit,rng,accepted));TS_ASSERT(accepted);TS_ASSERT_EQUALS(rng.words[3],before);
 }
};
