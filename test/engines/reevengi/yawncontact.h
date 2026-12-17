#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/yawncontact.h"
#include <limits>
class HDYawnContactTestSuite : public CxxTest::TestSuite {
 class Host : public Reevengi::HD::YawnContactHost {public:
  Reevengi::HD::YawnContactPlayer player;
  Common::Array<uint> calls,bones,reactions;
  Common::Array<Reevengi::HD::PlayerContactProfile> profiles;
  Common::Array<Reevengi::HD::YawnContactEffect> effects;
  uint queryCount=0,hit=1,status=1,missing=~0U,refuse=~0U,pointReads=0;
  bool enabled=true;
  Host(){player.present=true;player.health=1000;player.position=Math::Vector3d(100,200,300);player.heading=0;}
  bool contactPlayer(Reevengi::HD::YawnContactPlayer &out)override{calls.push_back(0);out=player;return enabled;}
  bool contactBone(byte id,Math::Vector3d &point,bool &present)override {
   calls.push_back(1);bones.push_back(id);point=Math::Vector3d(id,20,30);present=id!=missing;return id!=refuse;
  }
  bool previousContactPoint(byte id,Math::Vector3d &point)override{calls.push_back(2);point=Math::Vector3d(-id,0,0);return true;}
  bool contactActorPoint(uint id,Math::Vector3d &point)override{calls.push_back(3);++pointReads;point=id ? Math::Vector3d(10,50,30):Math::Vector3d(100,0,400);return true;}
  bool queryPlayer(const Reevengi::HD::PlayerContactProfile &profile,const Math::Vector3d &first,
   const Math::Vector3d &second,uint parameter,uint32 flags,Reevengi::HD::CampaignRandom &,uint &result)override {
   calls.push_back(4);profiles.push_back(profile);TS_ASSERT_EQUALS(first.x(),-second.x());
   TS_ASSERT_EQUALS(parameter,10U);TS_ASSERT_EQUALS(flags,0U);result=++queryCount==hit ? status:0;return true;
  }
  bool contactPlayerReaction(uint kind,uint32 flags,float duration,float secondary,const Math::Vector3d &offset,uint damage)override {
   calls.push_back(5);reactions.push_back(kind);TS_ASSERT_EQUALS(flags,1U);TS_ASSERT_EQUALS(duration,10.f);
   TS_ASSERT_EQUALS(secondary,0.f);TS_ASSERT_EQUALS(offset,Math::Vector3d());TS_ASSERT_EQUALS(damage,0U);return true;
  }
  bool contactEffect(const Reevengi::HD::YawnContactEffect &effect)override{calls.push_back(6);effects.push_back(effect);return true;}
  bool contactCombatVoice(uint cue)override{calls.push_back(7);TS_ASSERT_EQUALS(cue,0x12U);return true;}
  bool contactHeadSound(uint cue,int bone)override{calls.push_back(8);TS_ASSERT_EQUALS(cue,0x24U);TS_ASSERT_EQUALS(bone,-1);return true;}
 };
public:
 void testConstructorProfilesAndOutOfRangeFallback() {
  using namespace Reevengi::HD;
  const auto a=yawnAttackContactProfile(0),b=yawnAttackContactProfile(1),c=yawnAttackContactProfile(2),d=yawnAttackContactProfile(99);
  TS_ASSERT_EQUALS(a.radius,75.f);TS_ASSERT_EQUALS(a.damage,200);TS_ASSERT_EQUALS(a.flags,8);
  TS_ASSERT_EQUALS(b.radius,75.f);TS_ASSERT_EQUALS(b.damage,300);TS_ASSERT_EQUALS(b.flags,8);
  TS_ASSERT_EQUALS(c.radius,150.f);TS_ASSERT_EQUALS(c.damage,150);TS_ASSERT_EQUALS(c.flags,12);
  TS_ASSERT_EQUALS(d.radius,a.radius);TS_ASSERT_EQUALS(d.damage,a.damage);TS_ASSERT_EQUALS(d.flags,a.flags);
 }
 void testCurrentBonesTryCachedEndpointsInOrderAndStopAtFirstHit() {
  using namespace Reevengi::HD;YawnControlState state;state.damage.headBone=25;Host host;host.hit=2;
  CampaignRandom random,before=random;bool accepted=false;
  TS_ASSERT(attackYawnContact(state,0,random,host,accepted));TS_ASSERT(accepted);
  TS_ASSERT_EQUALS(host.bones.size(),2U);TS_ASSERT_EQUALS(host.bones[0],2U);TS_ASSERT_EQUALS(host.bones[1],25U);
  TS_ASSERT_EQUALS(host.profiles.size(),2U);TS_ASSERT_EQUALS(host.pointReads,7U);TS_ASSERT_EQUALS(host.effects.size(),4U);
  TS_ASSERT_EQUALS(host.calls[host.calls.size()-2],7U);TS_ASSERT_EQUALS(host.calls.back(),8U);
  for(uint i=0;i<9;++i)before.next();for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],before.words[i]);
 }
 void testMissingBoneSkipsEndpointAndNoHitHasNoEffectsOrRandomDraws() {
  using namespace Reevengi::HD;YawnControlState state;state.damage.headBone=25;Host host;host.missing=2;host.hit=99;
  CampaignRandom random,before=random;bool accepted=true;TS_ASSERT(attackYawnContact(state,0,random,host,accepted));
  TS_ASSERT(!accepted);TS_ASSERT_EQUALS(host.bones.size(),3U);TS_ASSERT_EQUALS(host.queryCount,2U);
  TS_ASSERT_EQUALS(host.effects.size(),0U);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],before.words[i]);
 }
 void testFlag80PromotesOnlyModeZeroAndModeTwoSetsCaptureTimer() {
  using namespace Reevengi::HD;YawnControlState state;state.damage.flags|=0x80;Host host;CampaignRandom random;bool accepted=false;
  TS_ASSERT(attackYawnContact(state,0,random,host,accepted));TS_ASSERT_EQUALS(host.profiles[0].damage,300);
  Host special;TS_ASSERT(attackYawnContact(state,2,random,special,accepted));TS_ASSERT(accepted);
  TS_ASSERT_EQUALS(special.profiles[0].radius,150.f);TS_ASSERT_EQUALS(state.captureClock,45.f);TS_ASSERT(state.damage.flags&0x100);
  TS_ASSERT_EQUALS(special.reactions.size(),1U);TS_ASSERT_EQUALS(special.reactions[0],0x22U);
 }
 void testOrdinaryReactionUsesPlayerPhysicalYawMinusHeadingToActor() {
  using namespace Reevengi::HD;YawnControlState state;CampaignRandom random;bool accepted=false;Host left;left.player.heading=-1;
  TS_ASSERT(attackYawnContact(state,99,random,left,accepted));TS_ASSERT_EQUALS(left.reactions[0],0x25U);
  TS_ASSERT_EQUALS(left.profiles[0].damage,200);TS_ASSERT_EQUALS(state.captureClock,0.f);
  Host right;right.player.heading=1;TS_ASSERT(attackYawnContact(state,0,random,right,accepted));TS_ASSERT_EQUALS(right.reactions[0],0x24U);
 }
 void testSpecialGateUsesLiveActionFrameTruncationRouteAndPlane() {
  using namespace Reevengi::HD;YawnControlState state;state.damage.setting=1;state.routeIndex=4;
  Host host;host.player.position=Math::Vector3d(0,0,0);host.player.actionFrame=-.99f;bool triggered=false;
  TS_ASSERT(checkYawnContactSpecial(state,host,triggered));TS_ASSERT(triggered);TS_ASSERT_EQUALS(state.captureClock,45.f);
  state.damage.flags&=~0x100U;host.player.actionFrame=1;triggered=true;
  TS_ASSERT(checkYawnContactSpecial(state,host,triggered));TS_ASSERT(!triggered);
  host.player.actionFrame=0;host.player.position.x()=-300;TS_ASSERT(checkYawnContactSpecial(state,host,triggered));TS_ASSERT(!triggered);
  host.player.position.x()=0;host.player.action=3;TS_ASSERT(checkYawnContactSpecial(state,host,triggered));TS_ASSERT(!triggered);
 }
 void testSourceGatesAndUnavailableOwnerDoNotPublishSuccess() {
  using namespace Reevengi::HD;YawnControlState state;CampaignRandom random;Host host;bool accepted=true;
  state.damage.flags|=0x1000000;TS_ASSERT(attackYawnContact(state,0,random,host,accepted));TS_ASSERT(!accepted);TS_ASSERT_EQUALS(host.bones.size(),0U);
  state.damage.flags&=~0x1000000U;host.refuse=2;accepted=true;
  TS_ASSERT(!attackYawnContact(state,0,random,host,accepted));TS_ASSERT(accepted);TS_ASSERT_EQUALS(host.queryCount,0U);
  host.enabled=false;bool triggered=true;TS_ASSERT(!checkYawnContactSpecial(state,host,triggered));TS_ASSERT(triggered);
 }
 void testEffectsKeepSourcePositionRandomAndTrailingArguments() {
  using namespace Reevengi::HD;YawnControlState state;state.position.y()=10;Host host;CampaignRandom random,want=random;
  TS_ASSERT(emitYawnContactEffects(state,2,random,host));TS_ASSERT_EQUALS(host.effects.size(),4U);
  TS_ASSERT_EQUALS(host.effects[0].kind,0x25U);TS_ASSERT_DELTA(host.effects[0].position.x(),100,1e-5);
  TS_ASSERT_DELTA(host.effects[0].position.y(),240,1e-5);TS_ASSERT_DELTA(host.effects[0].position.z(),310,1e-5);
  const float x=float(want.next())*2.3283064365386963e-09f+5;
  const float y=float(want.next())*2.3283064365386963e-09f+5;
  const float z=float(want.next())*3.4924596548080444e-09f+10;
  TS_ASSERT_DELTA(host.effects[1].position.x(),100+x,1e-4);TS_ASSERT_DELTA(host.effects[1].position.y(),240+y,1e-4);
  TS_ASSERT_DELTA(host.effects[1].position.z(),300+z,1e-4);
  for(uint i=0;i<4;++i){TS_ASSERT_EQUALS(host.effects[i].parameter,0U);TS_ASSERT_EQUALS(host.effects[i].flags,0U);TS_ASSERT_EQUALS(host.effects[i].owned,1U);}
 }
};
