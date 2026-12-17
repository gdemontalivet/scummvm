#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/yawn.h"
#include "engines/reevengi/hd/yawncontrol.h"
class HDYawnTestSuite : public CxxTest::TestSuite {
private:
 class PathProbe : public Reevengi::HD::YawnPathQueries {
 public:
  int count=-1,failRay=-1;uint countReads=0,pointReads=0,yawReads=0;
  float yaw=0;Math::Vector3d normal=Math::Vector3d(-1,0,0);
  Common::Array<Math::Vector3d> points,from,to;
  Common::Array<bool> hits;
  int waypointCount() override{++countReads;return count;}
  bool waypoint(uint index,Math::Vector3d &point) override{++pointReads;if(index>=points.size())return false;point=points[index];return true;}
  bool segment(const Math::Vector3d &a,const Math::Vector3d &b,bool &hit,Math::Vector3d &out) override{const uint i=from.size();from.push_back(a);to.push_back(b);if(int(i)==failRay)return false;hit=i<hits.size() && hits[i];out=normal;return true;}
  float physicalHeading() override{++yawReads;return yaw;}
 };
 class ReactionHost : public Reevengi::HD::YawnFrameHost {
 public:
  PathProbe paths;
  bool player=true,suppressed=false,finished=false,clear=false,marker=false,headFinished=false;
  float heading=0,waveSpeed=2,physicalHeading=0,actionFrame=0,preWaveSpeed=0;uint motion=99,tail=0,playerAction=0,queryFlags=0xffffffff;uint32 motionFlags=0;
  uint markerMask=0,windowMask=0;bool area=false,special=false,contact=false;
  int32 hp=1400;Math::Vector3d playerPosition=Math::Vector3d(0,0,100),headPosition,routeTarget,routeRoot,routeOffset;
  Common::Array<uint> contacts;
  Common::Array<Reevengi::HD::YawnReactionOperation> calls;
  Common::Array<uint> headClips,voices;
  Common::Array<uint> offsetEffects,motionParameters,windowRequests;
  Common::Array<Reevengi::HD::YawnFrameOperation> frameCalls;Common::Array<uint> dispatchCalls;
  int basePrimary=-1,damagePrimary=-1,dispatchPrimary=-1;uint dispatchFlags=0,roomId=0x210,playerState=0,visibilityCalls=0;
  bool female=false,visibilityHit=false,visibilityRefuse=false;Math::Vector3d playerBonePosition,visibilityFrom,visibilityTo;
  bool frame(Reevengi::HD::YawnFrameOperation op,Reevengi::HD::YawnControlState &s,Reevengi::HD::CampaignRandom &) override{
   using namespace Reevengi::HD;frameCalls.push_back(op);if(op==kYawnFrameBaseActor && basePrimary>=0)s.damage.primary=basePrimary;if(op==kYawnFrameDamage && damagePrimary>=0)s.damage.primary=damagePrimary;return true;
  }
  float actorHeading() override{return physicalHeading;}
  uint room() override{return roomId;}
  uint playerPrimary() override{return playerState;}
  bool playerFemale() override{return female;}
  Math::Vector3d playerBonePoint(uint) override{return playerBonePosition;}
  bool visibility(const Math::Vector3d &from,const Math::Vector3d &to,bool &hit) override{++visibilityCalls;visibilityFrom=from;visibilityTo=to;hit=visibilityHit;return !visibilityRefuse;}
  bool dispatch(uint primary,Reevengi::HD::YawnControlState &s,float,Reevengi::HD::CampaignRandom &) override{dispatchCalls.push_back(primary);if(dispatchPrimary>=0)s.damage.primary=dispatchPrimary;s.damage.flags|=dispatchFlags;return true;}
  uint countFrame(Reevengi::HD::YawnFrameOperation op){uint n=0;for(auto call:frameCalls)n+=call==op;return n;}
  bool playerPresent() override{return player;}
  bool effectsSuppressed() override{return suppressed;}
  float playerHeading(const Reevengi::HD::YawnControlState &) override{return heading;}
  Math::Vector3d bonePoint(uint) override{return headPosition;}
  Math::Vector3d playerPoint() override{return playerPosition;}
  int32 playerHealth() override{return hp;}
  uint invoke(Reevengi::HD::YawnReactionOperation op,Reevengi::HD::YawnControlState &s,Reevengi::HD::CampaignRandom &,uint a,uint b,uint32 c,uint d) override{
   using namespace Reevengi::HD;calls.push_back(op);
   if(op==kYawnReactionMotion){motion=a;tail=d;motionFlags=c;motionParameters.push_back(s.damage.parameter);}
   if(op==kYawnMovementHeading)s.front.heading=heading;
   if(op==kYawnRouteTarget){float x,y,z;memcpy(&x,&a,4);memcpy(&y,&b,4);memcpy(&z,&c,4);routeTarget=Math::Vector3d(x,y,z);routeRoot=s.position;s.path=routeTarget+routeOffset;}
   if(op==kYawnSetPhysicalHeading)memcpy(&physicalHeading,&a,4);
   if(op==kYawnPlayerAction)return playerAction;
   if(op==kYawnPlayerActionFrame){uint32 bits;memcpy(&bits,&actionFrame,4);return bits;}
   if(op==kYawnHiddenPosition)s.position=Math::Vector3d(1000000,1000000,1000000);
   if(op==kYawnResetEuler)physicalHeading=0;
   if(op==kYawnQueryFlags)queryFlags=a ? queryFlags|b:queryFlags&b;
   if(op==kYawnMovementOffsetEffect)offsetEffects.push_back(a);
   if(op==kYawnReactionHeadAssign)headClips.push_back(a);
   if(op==kYawnReactionVoiceCue)voices.push_back(a);
   if(op==kYawnReactionHeadFinished)return headFinished;
   if(op==kYawnReactionBindHead)s.damage.headBone=a;
   if(op==kYawnReactionWave){preWaveSpeed=s.localVelocity.z();s.localVelocity.z()=waveSpeed;}
   if(op==kYawnReactionAdvanceMotion)return finished;
   if(op==kYawnReactionCanAdvance)return clear;
   if(op==kYawnReactionMarker)return marker ? a:markerMask&a;
   if(op==kYawnAttackMotionWindow){windowRequests.push_back(a);return windowMask&a;}
   if(op==kYawnAttackPlayerArea || op==kYawnTargetActorArea)return area;
   if(op==kYawnAttackSpecialGate)return special;
   if(op==kYawnAttackContact){contacts.push_back(a);if(contact)hp-=200;return contact;}
   if(op==kYawnAttackCaptureDamage)hp-=200;
   return 0;
  }
  uint count(Reevengi::HD::YawnReactionOperation op){uint n=0;for(auto call:calls)n+=call==op;return n;}
 };
 class DamageEvents : public Reevengi::HD::YawnDamageEvents {public:
  Reevengi::HD::YawnControlState *owner=nullptr;bool refuseBlood=false;Common::Array<uint> order,pending;Common::Array<float> clock,shake;Common::Array<int32> health;Common::Array<uint32> random;
  void record(uint kind,Reevengi::HD::YawnDamageState &s,Reevengi::HD::CampaignRandom &rng){order.push_back(kind);pending.push_back(owner ? owner->pendingHit.flags:0);clock.push_back(s.voiceClock);shake.push_back(s.shake);health.push_back(s.health);random.push_back(rng.words[3]);}
  bool blood(Reevengi::HD::YawnDamageState &s,const Reevengi::HD::YawnHit &,Reevengi::HD::CampaignRandom &r) override{record(0,s,r);if(refuseBlood)return false;r.next();return true;}
  bool defeated(Reevengi::HD::YawnDamageState &s,Reevengi::HD::CampaignRandom &r) override{record(1,s,r);return true;}
  bool counter(Reevengi::HD::YawnDamageState &s,Reevengi::HD::CampaignRandom &r) override{record(2,s,r);return true;}
  bool voice(Reevengi::HD::YawnDamageState &s,const Reevengi::HD::YawnSoundRequest &q,Reevengi::HD::CampaignRandom &r) override{record(q.cue,s,r);return true;}
 };
	void bodyFixture(Common::Array<Reevengi::HD::PlayerBone> &bones,Common::Array<Math::Matrix4> &world,Reevengi::HD::YawnBodyState &body){
		bones.resize(49);world.resize(49);body.initialized=true;
		for(uint i=0;i<49;++i){bones[i].animationId=i;bones[i].parent=i==0 ? 255 : i<=16 ? 0 : i-1;bones[i].length=i<=16 ? 0 : 18;
			Math::Vector3d position(0,36.4f,i<16 ? 0 : -18.f*(i-15));if(i<19)position+=Math::Vector3d(8,0,10);world[i].setPosition(position);
		}
		for(uint i=0;i<33;++i)body.previous[i]=Math::Vector3d(0,36.4f,-18.f*(i+1));
	}
public:
 void testIncomingHitRemainsPendingForMissingOrDeadPlayer(){
  using namespace Reevengi::HD;CampaignRandom random,before=random;YawnControlState s;s.pendingHit.flags=1;s.pendingHit.weapon=3;ReactionHost player;DamageEvents events;events.owner=&s;YawnDamageResult result;
  player.player=false;TS_ASSERT(consumeYawnHit(s,random,player,events,result));TS_ASSERT_EQUALS(s.pendingHit.flags,1U);TS_ASSERT(events.order.empty());
  player.player=true;player.hp=0;TS_ASSERT(consumeYawnHit(s,random,player,events,result));TS_ASSERT_EQUALS(s.pendingHit.flags,1U);TS_ASSERT_EQUALS(s.damage.health,3000);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],before.words[i]);
 }
 void testIncomingHitClearsLatchBeforeLiveBloodAndVoice(){
  using namespace Reevengi::HD;CampaignRandom random;YawnControlState s;s.pendingHit.flags=1;s.pendingHit.weapon=3;s.pendingHit.bone=20;ReactionHost player;DamageEvents events;events.owner=&s;YawnDamageResult result;
  TS_ASSERT(consumeYawnHit(s,random,player,events,result));TS_ASSERT(result.consumed);TS_ASSERT_EQUALS(result.damage,201);TS_ASSERT_EQUALS(s.damage.health,2799);TS_ASSERT_EQUALS(events.order[0],0U);TS_ASSERT_EQUALS(events.order[1],19U);for(auto flags:events.pending)TS_ASSERT_EQUALS(flags,0U);TS_ASSERT_EQUALS(events.health[0],2799);TS_ASSERT_EQUALS(events.shake[1],0.f);TS_ASSERT_EQUALS(s.damage.shake,10.f);TS_ASSERT(s.damage.bodyPulse[4]);
  const uint count=events.order.size();TS_ASSERT(consumeYawnHit(s,random,player,events,result));TS_ASSERT(!result.consumed);TS_ASSERT_EQUALS(events.order.size(),count);
 }
 void testHeadVoiceRunsBeforeCooldownDrawAndPartVoice(){
  using namespace Reevengi::HD;CampaignRandom random;YawnControlState s;s.pendingHit.flags=1;s.pendingHit.weapon=3;s.pendingHit.bone=0;ReactionHost player;DamageEvents events;events.owner=&s;YawnDamageResult result;
  TS_ASSERT(consumeYawnHit(s,random,player,events,result));TS_ASSERT_EQUALS(s.damage.primary,2U);TS_ASSERT_EQUALS(events.order.size(),3U);TS_ASSERT_EQUALS(events.order[0],0U);TS_ASSERT_EQUALS(events.order[1],46U);TS_ASSERT_EQUALS(events.order[2],19U);TS_ASSERT_EQUALS(events.clock[1],0.f);TS_ASSERT(events.clock[2]>=120);TS_ASSERT_DIFFERS(events.random[1],events.random[2]);
 }
 void testLethalHitPublishesBloodThenDefeatCounterAndVoice(){
  using namespace Reevengi::HD;CampaignRandom random;YawnControlState s;s.damage.health=10;s.pendingHit.flags=1;s.pendingHit.weapon=3;s.pendingHit.bone=0;ReactionHost player;DamageEvents events;events.owner=&s;YawnDamageResult result;
  TS_ASSERT(consumeYawnHit(s,random,player,events,result));TS_ASSERT_EQUALS(events.order.size(),4U);TS_ASSERT_EQUALS(events.order[0],0U);TS_ASSERT_EQUALS(events.order[1],1U);TS_ASSERT_EQUALS(events.order[2],2U);TS_ASSERT_EQUALS(events.order[3],19U);TS_ASSERT_EQUALS(result.defeats,1U);
 }
 void testRetreatFloorPublishesDefeatBeforeBloodButScriptedFloorDoesNot(){
  using namespace Reevengi::HD;CampaignRandom random;
  for(uint scripted=0;scripted<2;++scripted){YawnControlState s;s.damage.health=10;s.damage.flags=0x80;s.damage.setting=scripted;s.pendingHit.flags=1;s.pendingHit.weapon=3;s.pendingHit.bone=20;ReactionHost player;DamageEvents events;YawnDamageResult result;
   TS_ASSERT(consumeYawnHit(s,random,player,events,result));TS_ASSERT_EQUALS(s.damage.health,1);TS_ASSERT_EQUALS(events.order[0],scripted ? 0U:1U);TS_ASSERT_EQUALS(result.defeats,scripted ? 0U:1U);TS_ASSERT_EQUALS(s.damage.retreatClock,scripted ? 0.f:10.f);
  }
 }
 void testOwnedFeedbackRefusalPreservesAlreadyAppliedDamage(){
  using namespace Reevengi::HD;CampaignRandom random;YawnControlState s;s.pendingHit.flags=1;s.pendingHit.weapon=3;ReactionHost player;DamageEvents events;events.owner=&s;events.refuseBlood=true;YawnDamageResult result;
  TS_ASSERT(!consumeYawnHit(s,random,player,events,result));TS_ASSERT_EQUALS(s.pendingHit.flags,0U);TS_ASSERT_EQUALS(s.damage.health,2600);TS_ASSERT_EQUALS(s.damage.primary,1U);TS_ASSERT_EQUALS(events.order.size(),1U);
 }
 void testFrameBaseActorClockPreservesSentinelsAndClampsOrdinaryExpiry(){
  using namespace Reevengi::HD;CampaignRandom random;
  for(float clock:{-1.f,0.f,.1f,1.f,18000.f,18001.f}){YawnControlState s;s.damage.primary=0;s.damage.damageScale=clock;ReactionHost host;
   TS_ASSERT(advanceYawnFrame(s,3,random,host,host.paths));TS_ASSERT_EQUALS(s.damage.damageScale,clock>0 && clock<18000 ? 0.f:clock);TS_ASSERT_EQUALS(host.countFrame(kYawnFrameBaseContext),0U);
  }
 }
 void testFrameDerivesPlayerDistanceAngleAndUsesJointVisibility(){
  using namespace Reevengi::HD;YawnControlState s;ReactionHost host;host.playerPosition=Math::Vector3d(3,0,4);host.playerBonePosition=Math::Vector3d(3,50,4);host.headPosition=Math::Vector3d(7,80,9);CampaignRandom random;
  TS_ASSERT(advanceYawnFrame(s,1,random,host,host.paths));TS_ASSERT_EQUALS(s.targetDistanceSquared,25.f);TS_ASSERT_EQUALS(s.playerDistance,5.f);TS_ASSERT_DELTA(s.playerAngle,.6435011f,.000001f);TS_ASSERT_EQUALS(s.targetAngle,s.playerAngle);TS_ASSERT_EQUALS(host.visibilityFrom,host.headPosition);TS_ASSERT_EQUALS(host.visibilityTo,host.playerBonePosition);TS_ASSERT_EQUALS(host.countFrame(kYawnFrameDamage),1U);TS_ASSERT_EQUALS(host.countFrame(kYawnFrameBodyFinalize),1U);TS_ASSERT_EQUALS(host.dispatchCalls[0],1U);
 }
 void testFrameMissingPlayerRetainsDistanceButMarksTargetUnseen(){
  using namespace Reevengi::HD;YawnControlState s;s.position=Math::Vector3d(1,0,0);s.targetDistanceSquared=73;s.playerDistance=11;ReactionHost host;host.player=false;CampaignRandom random;
  TS_ASSERT(advanceYawnFrame(s,1,random,host,host.paths));TS_ASSERT_EQUALS(s.targetDistanceSquared,73.f);TS_ASSERT_EQUALS(s.playerDistance,11.f);TS_ASSERT_DELTA(s.playerAngle,-1.57079637f,.000001f);TS_ASSERT_EQUALS(host.visibilityCalls,0U);TS_ASSERT(s.damage.flags&0x400);TS_ASSERT(!(s.damage.flags&0x1000));
 }
 void testFrameHeightFlagHasStrictTenUnitBoundary(){
  using namespace Reevengi::HD;CampaignRandom random;
  for(float y:{-10.001f,-10.f,10.f,10.001f}){YawnControlState s;s.position.y()=y;ReactionHost host;TS_ASSERT(advanceYawnFrame(s,1,random,host,host.paths));TS_ASSERT_EQUALS(bool(s.damage.flags&0x200),fabsf(y)>10);}
 }
 void testFrameVisibilityAndAngularGateRemainIndependent(){
  using namespace Reevengi::HD;CampaignRandom random;
  for(uint mode=0;mode<3;++mode){YawnControlState s;ReactionHost host;host.playerPosition=Math::Vector3d(mode==2 ? 101:100,0,100);host.visibilityHit=mode==1;
   TS_ASSERT(advanceYawnFrame(s,1,random,host,host.paths));TS_ASSERT_EQUALS(bool(s.damage.flags&0x1000),mode!=1);TS_ASSERT_EQUALS(bool(s.damage.flags&0x400),mode!=0);
  }
 }
 void testFrameCapturesPrimaryAfterBaseAndBeforeDamage(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.primary=1;s.postVoiceClock=1;s.captureClock=1;ReactionHost host;host.basePrimary=4;host.damagePrimary=0;host.dispatchPrimary=1;host.dispatchFlags=0x4000;CampaignRandom random;
  TS_ASSERT(advanceYawnFrame(s,1,random,host,host.paths));TS_ASSERT_EQUALS(host.dispatchCalls[0],0U);TS_ASSERT_EQUALS(s.damage.primary,1U);TS_ASSERT_EQUALS(s.postVoiceClock,0.f);TS_ASSERT_EQUALS(s.captureClock,1.f);TS_ASSERT_EQUALS(s.bendLimit,.19634954631328583f);TS_ASSERT(!(s.damage.flags&0x4000));TS_ASSERT_EQUALS(host.count(kYawnReactionWave),1U);TS_ASSERT_EQUALS(host.countFrame(kYawnFrameBodyFinalize),0U);
 }
 void testFrameDispatchCannotChangeCapturedPrimaryPostBranch(){
  using namespace Reevengi::HD;YawnControlState s;s.postVoiceClock=1;s.captureClock=1;ReactionHost host;host.dispatchPrimary=4;host.marker=true;CampaignRandom random;
  TS_ASSERT(advanceYawnFrame(s,1,random,host,host.paths));TS_ASSERT_EQUALS(s.postVoiceClock,0.f);TS_ASSERT_EQUALS(host.voices.size(),1U);TS_ASSERT_EQUALS(host.voices[0],49U);TS_ASSERT_EQUALS(host.countFrame(kYawnFrameBodyFinalize),1U);TS_ASSERT_EQUALS(host.countFrame(kYawnFrameEffectsPost),1U);TS_ASSERT_EQUALS(host.countFrame(kYawnFramePoisonCapture),1U);TS_ASSERT(s.commonFlags&2);TS_ASSERT_EQUALS(host.count(kYawnOwnedEffect),1U);
 }
 void testFramePrimaryFourRetainsItsSpecialHeadAndRetreatPostRules(){
  using namespace Reevengi::HD;CampaignRandom random;
  for(uint retreat=0;retreat<2;++retreat){YawnControlState s;s.damage.primary=4;s.commonFlags=4;s.postHeadPhase=9;s.postHeadBone=8;ReactionHost host;host.dispatchFlags=0x4000|(retreat ? 0x80:0);
   TS_ASSERT(advanceYawnFrame(s,1,random,host,host.paths));TS_ASSERT_EQUALS(s.postHeadPhase,0);TS_ASSERT_EQUALS(s.postHeadBone,17);TS_ASSERT_EQUALS(host.countFrame(kYawnFrameBodyPost),retreat);TS_ASSERT_EQUALS(host.countFrame(kYawnFrameBodyFinalize),0U);
  }
 }
 void testFrameCaptureDoesNotOverridePlayerStateThree(){
  using namespace Reevengi::HD;YawnControlState s;s.captureClock=.1f;ReactionHost host;host.playerState=3;CampaignRandom random;
  TS_ASSERT(advanceYawnFrame(s,1,random,host,host.paths));TS_ASSERT_DELTA(s.captureClock,-.9f,.000001f);TS_ASSERT_EQUALS(host.countFrame(kYawnFramePoisonCapture),0U);TS_ASSERT(!(s.commonFlags&2));
 }
 void testFrameVisibilityRefusalNeverDispatchesOrResetsSharedTimers(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.stamina=90;ReactionHost host;host.visibilityRefuse=true;CampaignRandom random;
  TS_ASSERT(!advanceYawnFrame(s,1,random,host,host.paths));TS_ASSERT(host.dispatchCalls.empty());TS_ASSERT_EQUALS(s.damage.stamina,90.f);TS_ASSERT_EQUALS(host.countFrame(kYawnFrameDamage),1U);
 }
 void testPathCorrectionSkipsNearAndBlockedWaypointsInResourceOrder(){
  using namespace Reevengi::HD;YawnControlState s;s.position=Math::Vector3d(0,200,0);s.path=Math::Vector3d(9,8,7);ReactionHost host;host.headPosition=Math::Vector3d(0,999,0);
  auto &q=host.paths;q.count=3;q.points.push_back(Math::Vector3d(0,7,149));q.points.push_back(Math::Vector3d(0,9,150));q.points.push_back(Math::Vector3d(0,11,200));q.hits.push_back(true);q.hits.push_back(false);
  TS_ASSERT(correctYawnPathTurn(s,0,host,q));TS_ASSERT_EQUALS(q.pointReads,3U);TS_ASSERT_EQUALS(q.from.size(),2U);TS_ASSERT_EQUALS(q.from[0].y(),250.f);TS_ASSERT_EQUALS(q.to[0].y(),59.f);TS_ASSERT_EQUALS(s.path.y(),61.f);TS_ASSERT_EQUALS(s.path.z(),200.f);
 }
 void testPathCorrectionUsesActorRootForHeadingAndHeadForRay(){
  using namespace Reevengi::HD;YawnControlState s;ReactionHost host;host.headPosition=Math::Vector3d(300,80,0);auto &q=host.paths;q.count=2;q.points.push_back(Math::Vector3d(0,10,300));q.points.push_back(Math::Vector3d(200,20,300));
  TS_ASSERT(correctYawnPathTurn(s,0,host,q));TS_ASSERT_EQUALS(s.path.x(),0.f);TS_ASSERT_EQUALS(q.from[0].x(),300.f);TS_ASSERT_EQUALS(q.from[0].y(),50.f);
 }
 void testPathCorrectionEqualAngleSelectsLastWaypoint(){
  using namespace Reevengi::HD;YawnControlState s;ReactionHost host;auto &q=host.paths;q.count=2;q.points.push_back(Math::Vector3d(0,10,200));q.points.push_back(Math::Vector3d(0,20,400));
  TS_ASSERT(correctYawnPathTurn(s,0,host,q));TS_ASSERT_EQUALS(s.path.z(),400.f);TS_ASSERT_EQUALS(s.path.y(),70.f);
 }
 void testPathCorrectionPrefersForwardSectorOverRequestedSide(){
  using namespace Reevengi::HD;YawnControlState s;ReactionHost host;auto &q=host.paths;q.count=2;q.points.push_back(Math::Vector3d(400,0,0));q.points.push_back(Math::Vector3d(0,0,300));
  TS_ASSERT(correctYawnPathTurn(s,1.5707963705062866f,host,q));TS_ASSERT_EQUALS(s.path.x(),0.f);TS_ASSERT_EQUALS(s.path.z(),300.f);
 }
 void testPathCorrectionRefusalRestoresPriorPath(){
  using namespace Reevengi::HD;YawnControlState s;s.path=Math::Vector3d(1,2,3);ReactionHost host;auto &q=host.paths;q.count=2;q.points.push_back(Math::Vector3d(0,0,200));q.points.push_back(Math::Vector3d(0,0,300));q.failRay=1;
  TS_ASSERT(!correctYawnPathTurn(s,0,host,q));TS_ASSERT_EQUALS(s.path.x(),1.f);TS_ASSERT_EQUALS(s.path.y(),2.f);TS_ASSERT_EQUALS(s.path.z(),3.f);TS_ASSERT_EQUALS(q.from.size(),2U);
 }
 void testPathForwardProbeStartsAtPosedHeadAndExtends150(){
  using namespace Reevengi::HD;YawnControlState s;ReactionHost host;host.headPosition=Math::Vector3d(7,80,9);
  TS_ASSERT(correctYawnPathForward(s,host,host.paths));TS_ASSERT_EQUALS(host.paths.from.size(),1U);TS_ASSERT_EQUALS(host.paths.from[0].y(),80.f);TS_ASSERT_EQUALS(host.paths.to[0].x(),7.f);TS_ASSERT_EQUALS(host.paths.to[0].z(),159.f);TS_ASSERT_EQUALS(host.paths.yawReads,0U);
  s.front.heading=1.5707963705062866f;TS_ASSERT(correctYawnPathForward(s,host,host.paths));TS_ASSERT_DELTA(host.paths.to[1].x(),157.f,.00002f);TS_ASSERT_DELTA(host.paths.to[1].z(),9.f,.00002f);
 }
 void testPathForwardWallHitRequestsTurnAndReadsPhysicalHeading(){
  using namespace Reevengi::HD;YawnControlState s;s.path=Math::Vector3d(-400,0,400);ReactionHost host;auto &q=host.paths;q.hits.push_back(true);q.count=1;q.points.push_back(Math::Vector3d(0,0,300));
  TS_ASSERT(correctYawnPathForward(s,host,q));TS_ASSERT_EQUALS(q.yawReads,1U);TS_ASSERT_EQUALS(q.countReads,1U);TS_ASSERT_EQUALS(q.from.size(),2U);TS_ASSERT_EQUALS(s.path.z(),300.f);
 }
 void testPathForwardNanWallUsesPhysicalHeading(){
  using namespace Reevengi::HD;YawnControlState s;s.path=Math::Vector3d(-400,0,400);ReactionHost host;auto &q=host.paths;q.hits.push_back(true);q.normal.x()=NAN;q.yaw=0;
  TS_ASSERT(correctYawnPathForward(s,host,q));TS_ASSERT_EQUALS(q.yawReads,1U);TS_ASSERT_EQUALS(q.countReads,0U);TS_ASSERT_EQUALS(s.path.x(),-400.f);
 }
 void testTargetDecisionAdvancesScriptedRouteAndRestoresStaminaAtThirdPoint(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.setting=1;s.routeIndex=2;s.damage.stamina=70;s.position=Math::Vector3d(-465.20001220703125f,-999,-688);ReactionHost host;host.player=false;CampaignRandom random,before=random;
  TS_ASSERT(selectYawnTarget(s,random,host,host.paths));TS_ASSERT_EQUALS(s.routeIndex,3);TS_ASSERT_EQUALS(s.damage.stamina,30.f);TS_ASSERT_EQUALS(s.path.x(),-180.f);TS_ASSERT_EQUALS(s.path.y(),400.f);TS_ASSERT_EQUALS(s.path.z(),-690.f);TS_ASSERT(host.calls.empty());for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],before.words[i]);
 }
 void testTargetDecisionScriptedHalfPlaneAndInvalidRouteRetainSourceRules(){
  using namespace Reevengi::HD;CampaignRandom random;ReactionHost host;
  for(float z:{-399.f,-401.f}){YawnControlState s;s.damage.setting=1;s.routeIndex=1;s.position=Math::Vector3d(-465.20001220703125f,400,z);TS_ASSERT(selectYawnTarget(s,random,host,host.paths));TS_ASSERT_EQUALS(s.routeIndex,z< -400 ? 2:1);}
  YawnControlState s;s.damage.setting=1;s.routeIndex=255;s.position=Math::Vector3d(-458.6000061035156f,400,110.5f);TS_ASSERT(selectYawnTarget(s,random,host,host.paths));TS_ASSERT_EQUALS(s.routeIndex,255);TS_ASSERT_EQUALS(s.path.x(),-458.6000061035156f);
 }
 void testTargetDecisionRoutesFromHeadThenRestoresPhysicalRoot(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.flags=0x20;s.position=Math::Vector3d(1000,50,3000);ReactionHost host;host.headPosition=Math::Vector3d(10,5,20);host.playerPosition=Math::Vector3d(400,7,500);host.routeOffset=Math::Vector3d(-1,2,3);CampaignRandom random;
  TS_ASSERT(selectYawnTarget(s,random,host,host.paths));TS_ASSERT_EQUALS(host.routeRoot.x(),10.f);TS_ASSERT_EQUALS(host.routeRoot.y(),5.f);TS_ASSERT_EQUALS(s.position.x(),1000.f);TS_ASSERT_EQUALS(s.position.y(),50.f);TS_ASSERT_EQUALS(s.position.z(),3000.f);TS_ASSERT_EQUALS(s.path.x(),399.f);TS_ASSERT_EQUALS(s.path.y(),9.f);TS_ASSERT_EQUALS(s.path.z(),503.f);TS_ASSERT_EQUALS(host.paths.from.size(),1U);TS_ASSERT_EQUALS(host.paths.countReads,0U);
 }
 void testTargetDecisionDeadHomePrecedesPlayerAndHeightFallback(){
  using namespace Reevengi::HD;CampaignRandom random;
  for(uint scenario=0;scenario<3;++scenario){YawnControlState s;s.damage.flags=scenario==2 ? 0x200:0x220;s.damage.health=scenario==0 ? 0:3000;ReactionHost host;TS_ASSERT(selectYawnTarget(s,random,host,host.paths));TS_ASSERT_EQUALS(host.routeTarget.x(),scenario==0 ? 178.5f:scenario==1 ? 0.f:-16.399999618530273f);TS_ASSERT_EQUALS(host.routeTarget.z(),scenario==0 ? -373.6000061035156f:scenario==1 ? 100.f:253.1999969482422f);}
 }
 void testTargetDecisionCornerAndVisibilityFlagUseInclusiveBounds(){
  using namespace Reevengi::HD;CampaignRandom random;
  for(uint scenario=0;scenario<4;++scenario){YawnControlState s;s.damage.flags=scenario==1 ? 0x1000:scenario==2 ? 0x800000:0;ReactionHost host;host.headPosition.z()=scenario==2 ? 101.f:scenario==3 ? -451.f:0.f;TS_ASSERT(selectYawnTarget(s,random,host,host.paths));const bool player=scenario==1 || scenario==3;TS_ASSERT_EQUALS(bool(s.damage.flags&0x800000),player);TS_ASSERT_EQUALS(host.routeTarget.x(),player ? 0.f:-45.f);TS_ASSERT_EQUALS(host.routeTarget.z(),player ? 100.f:-550.f);}
 }
 void testTargetDecisionUsesTurnCorrectionForNearHeadTarget(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.flags=0x20;ReactionHost host;host.playerPosition=Math::Vector3d(0,0,149);CampaignRandom random;
  TS_ASSERT(selectYawnTarget(s,random,host,host.paths));TS_ASSERT_EQUALS(host.paths.countReads,1U);TS_ASSERT(host.paths.from.empty());host.calls.clear();host.paths.countReads=0;host.playerPosition.z()=150;TS_ASSERT(selectYawnTarget(s,random,host,host.paths));TS_ASSERT_EQUALS(host.paths.from.size(),1U);TS_ASSERT_EQUALS(host.paths.countReads,0U);
 }
 void testTargetDecisionMissingPlayerAndBadHeadingConserveState(){
  using namespace Reevengi::HD;YawnControlState s;s.path=Math::Vector3d(1,2,3);ReactionHost host;host.player=false;CampaignRandom random;
  TS_ASSERT(selectYawnTarget(s,random,host,host.paths));TS_ASSERT_EQUALS(s.path.x(),1.f);TS_ASSERT(host.calls.empty());host.player=true;s.front.heading=NAN;TS_ASSERT(!selectYawnTarget(s,random,host,host.paths));TS_ASSERT(host.calls.empty());
 }
 void testTargetVelocityConsumesAtMostOneClockStepAndKeepsGenerator(){
  using namespace Reevengi::HD;YawnControlState s;s.movementClock=.5f;s.localVelocity.x()=10;ReactionHost host;CampaignRandom random,before=random;
  TS_ASSERT(advanceYawnTargetVelocity(s,0,3,random,host));TS_ASSERT_EQUALS(s.movementClock,2.5f);TS_ASSERT_EQUALS(s.localVelocity.x(),8.5f);TS_ASSERT_EQUALS(s.localVelocity.z(),.5250000357627869f);TS_ASSERT_EQUALS(s.swayPhase,0.f);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],before.words[i]);
 }
 void testTargetLungeCapAndUncappedBoostRemainSeparate(){
  using namespace Reevengi::HD;ReactionHost host;host.windowMask=8;CampaignRandom random;
  for(uint mode:{2U,3U}){YawnControlState s;s.localVelocity.z()=25;s.localVelocity.x()=10;
   TS_ASSERT(advanceYawnTargetVelocity(s,mode,1,random,host));TS_ASSERT_EQUALS(s.localVelocity.x(),8.5f);TS_ASSERT_DELTA(s.localVelocity.z(),mode==2 ? 20.f:26.950000762939453f,.000001f);
  }
  YawnControlState s;s.damage.setting=1;TS_ASSERT(advanceYawnTargetVelocity(s,2,1,random,host));TS_ASSERT_EQUALS(s.localVelocity.z(),1.2000000476837158f);
 }
 void testTargetScriptedRoutesAndDeadPlayerControlAccelerationWithoutSway(){
  using namespace Reevengi::HD;ReactionHost host;CampaignRandom random;
  for(uint route:{2U,3U,4U}){YawnControlState s;s.damage.setting=1;s.routeIndex=route;s.localVelocity.z()=10;s.localVelocity.x()=10;s.targetDistanceSquared=22500;
   TS_ASSERT(advanceYawnTargetVelocity(s,0,1,random,host));TS_ASSERT_DELTA(s.localVelocity.z(),route==2 ? 9.025f:route==3 ? 9.475f:8.5f,.000001f);TS_ASSERT_EQUALS(s.localVelocity.x(),8.5f);TS_ASSERT_EQUALS(s.swayPhase,0.f);TS_ASSERT_EQUALS(host.count(kYawnTargetActorArea),0U);
  }
 }
 void testTargetDeadAndHeightBranchesAccumulateTheirSeparateDecays(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.health=0;s.damage.flags=0x200;s.position=Math::Vector3d(-16.399999618530273f,0,253.1999969482422f);s.path=s.position+Math::Vector3d(0,0,100);s.localVelocity.z()=10;ReactionHost host;CampaignRandom random;
  TS_ASSERT(advanceYawnTargetVelocity(s,0,1,random,host));TS_ASSERT_DELTA(s.localVelocity.z(),7.3706875f,.000002f);TS_ASSERT_EQUALS(host.count(kYawnTargetActorArea),1U);
 }
 void testTargetSwayUsesActorAreaAndSourceRetreatMultiplier(){
  using namespace Reevengi::HD;CampaignRandom random;float first=0;
  for(uint profile=0;profile<3;++profile){YawnControlState s;s.damage.flags=profile ? 0x80:0;s.localVelocity.z()=10;ReactionHost host;host.area=profile==2;
   TS_ASSERT(advanceYawnTargetVelocity(s,0,3,random,host));TS_ASSERT_EQUALS(s.swayPhase,.09817477315664291f);TS_ASSERT_EQUALS(host.count(kYawnTargetActorArea),1U);TS_ASSERT_EQUALS(host.count(kYawnAttackPlayerArea),0U);if(!profile)first=s.localVelocity.x();else TS_ASSERT_DELTA(s.localVelocity.x(),first*(profile==1 ? 2:4),.0000001f);
  }
 }
 void testTargetFastThresholdIsStrictAndNearDistanceOverridesIt(){
  using namespace Reevengi::HD;ReactionHost host;CampaignRandom random;
  for(uint scenario=0;scenario<3;++scenario){YawnControlState s;s.damage.flags=0;s.damage.damageTotal=scenario ? 401:400;s.targetDistanceSquared=scenario==2 ? 22500:22501;
   TS_ASSERT(advanceYawnTargetVelocity(s,0,1,random,host));TS_ASSERT_EQUALS(s.localVelocity.z(),scenario==0 ? .8250000476837158f:scenario==1 ? 1.2000000476837158f:.5250000357627869f);
  }
 }
 void testTargetVelocityRejectsBadInputBeforeCallbacksAndMissingPlayerPreservesClock(){
  using namespace Reevengi::HD;YawnControlState s;ReactionHost host;CampaignRandom random;s.movementClock=.5f;host.player=false;
  TS_ASSERT(advanceYawnTargetVelocity(s,2,3,random,host));TS_ASSERT_EQUALS(s.movementClock,.5f);TS_ASSERT(host.calls.empty());host.player=true;s.swayPhase=NAN;TS_ASSERT(!advanceYawnTargetVelocity(s,0,1,random,host));TS_ASSERT(host.calls.empty());
 }
 void testIdleEntryDrawsOriginalClocksAndClearsOnlyItsParameter(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.parameter=2;s.targetDistanceSquared=200000;CampaignRandom random,expected=random;const float action=expected.nextByte()%30+30,idle=expected.nextByte()%150+225;ReactionHost host;
  TS_ASSERT(advanceYawnIdle(s,1,random,host));TS_ASSERT_EQUALS(s.damage.headBone,18);TS_ASSERT_EQUALS(s.damage.parameter,0U);TS_ASSERT_EQUALS(s.damage.stamina,150.f);TS_ASSERT_EQUALS(s.actionClock,action);TS_ASSERT_EQUALS(s.idleClock,idle-1);TS_ASSERT_EQUALS(s.movePeriod,49.f);TS_ASSERT_EQUALS(host.motion,0U);TS_ASSERT_EQUALS(host.tail,8U);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],expected.words[i]);
 }
 void testIdleResetPhaseDoesNotApplyMovementBlendOrEffects(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.phase=10;s.damage.flags=1;s.bodyScale=2;s.bendLimit=.3f;s.actionClock=.1f;ReactionHost host;CampaignRandom random;
  TS_ASSERT(advanceYawnIdle(s,3,random,host));TS_ASSERT_EQUALS(host.physicalHeading,float(M_PI));TS_ASSERT_EQUALS(s.front.heading,float(M_PI));TS_ASSERT_EQUALS(s.damage.phase,0U);TS_ASSERT(!(s.damage.flags&1));TS_ASSERT_EQUALS(s.bodyScale,2.f);TS_ASSERT_EQUALS(s.bendLimit,.3f);TS_ASSERT_EQUALS(s.actionClock,-2.9f);TS_ASSERT_EQUALS(host.count(kYawnReactionEffects),0U);TS_ASSERT_EQUALS(host.count(kYawnReactionAdvanceMotion),1U);
 }
 void testIdleWeakPlayerGrabPrecedesOrdinaryAttack(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.phase=1;s.damage.flags=0x1000;s.damage.stamina=0;s.lowHealthClock=0;s.targetDistanceSquared=10000;s.targetAngle=0;ReactionHost host;host.hp=339;host.area=true;CampaignRandom random;
  TS_ASSERT(advanceYawnIdle(s,1,random,host));TS_ASSERT_EQUALS(s.damage.substate,7U);TS_ASSERT_EQUALS(s.damage.phase,0U);TS_ASSERT_EQUALS(host.count(kYawnAttackPlayerArea),1U);
 }
 void testIdleScriptedRouteRequiresUncapturedPlayerAndTruncatedZeroFrame(){
  using namespace Reevengi::HD;
  for(float frame:{.9f,1.f}){YawnControlState s;s.damage.phase=1;s.damage.setting=1;s.damage.stamina=0;s.targetDistanceSquared=10000;s.routeIndex=3;ReactionHost host;host.actionFrame=frame;CampaignRandom random;
   TS_ASSERT(advanceYawnIdle(s,1,random,host));TS_ASSERT_EQUALS(s.damage.substate,frame<1 ? 10U:0U);TS_ASSERT_EQUALS(host.count(kYawnPlayerAction),1U);TS_ASSERT_EQUALS(host.count(kYawnPlayerActionFrame),1U);
  }
 }
 void testIdleMovePeriodResetsAt255AndActionClockHasIndependentFlagGates(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.phase=1;s.damage.flags=0x1400;s.movePeriod=254;s.actionClock=2;s.idleClock=10;s.targetDistanceSquared=200000;s.position=Math::Vector3d(2000,0,0);ReactionHost host;CampaignRandom random;
  TS_ASSERT(advanceYawnIdle(s,3,random,host));TS_ASSERT_EQUALS(s.movePeriod,0.f);TS_ASSERT_EQUALS(s.actionClock,2.f);TS_ASSERT_EQUALS(s.idleClock,7.f);s.damage.flags&=~0x400U;TS_ASSERT(advanceYawnIdle(s,3,random,host));TS_ASSERT_EQUALS(s.actionClock,0.f);
 }
 void testIdleDeadHomeCompletionUsesSourcePlanarRadiusAndFlag(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.phase=1;s.damage.health=0;s.damage.flags=0x20;s.position=Math::Vector3d(178.5f,999,-373.6000061035156f);ReactionHost host;CampaignRandom random;
  TS_ASSERT(advanceYawnIdle(s,1,random,host));TS_ASSERT(s.commonFlags&1);TS_ASSERT_EQUALS(s.damage.substate,0U);
 }
 void testHiddenStagePublishesPositionAndQueryMaskOnlyOnEntry(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.substate=8;ReactionHost host;host.player=false;CampaignRandom random,before=random;
  TS_ASSERT(advanceYawnStaging(s,1,random,host));TS_ASSERT_EQUALS(s.position.x(),1000000.f);TS_ASSERT_EQUALS(s.damage.phase,1U);TS_ASSERT_EQUALS(host.queryFlags,0xffffffedU);TS_ASSERT(advanceYawnStaging(s,1,random,host));TS_ASSERT_EQUALS(host.count(kYawnHiddenPosition),1U);TS_ASSERT_EQUALS(host.count(kYawnReactionSample),2U);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],before.words[i]);
 }
 void testEmergenceDelayRetainsOvershootAndDefersCompletion(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.substate=9;s.damage.parameter=1;s.cachedPosition=Math::Vector3d(1,2,3);ReactionHost host;host.finished=true;CampaignRandom random;
  TS_ASSERT(advanceYawnStaging(s,1,random,host));TS_ASSERT_EQUALS(s.actionClock,90.f);TS_ASSERT_EQUALS(s.cachedPosition.length(),0.f);TS_ASSERT_EQUALS(host.queryFlags,0xffffffefU);s.actionClock=.1f;
  TS_ASSERT(advanceYawnStaging(s,3,random,host));TS_ASSERT_EQUALS(s.actionClock,-2.9f);TS_ASSERT_EQUALS(s.damage.phase,1U);TS_ASSERT_EQUALS(host.count(kYawnReactionAdvanceMotion),0U);TS_ASSERT(advanceYawnStaging(s,1,random,host));TS_ASSERT_EQUALS(s.damage.phase,2U);TS_ASSERT_EQUALS(s.bodyScale,.35f);TS_ASSERT_EQUALS(s.bendLimit,.4f);
 }
 void testEmergenceSettlesSourcePoseAndClearsAll49AnglesBeforeIdle(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.substate=9;s.damage.phase=2;s.damage.flags=0x100;for(float &angle:s.front.angles)angle=1;ReactionHost host;CampaignRandom random;
  TS_ASSERT(advanceYawnStaging(s,1,random,host));TS_ASSERT_EQUALS(s.position.x(),352.70001220703125f);TS_ASSERT_EQUALS(s.position.z(),211.3000030517578f);TS_ASSERT_EQUALS(host.physicalHeading,1.57f);TS_ASSERT(!(s.damage.flags&0x100));TS_ASSERT_EQUALS(s.damage.substate,0U);TS_ASSERT_EQUALS(s.damage.phase,0U);for(float angle:s.front.angles)TS_ASSERT_EQUALS(angle,0.f);TS_ASSERT(host.queryFlags&0x10);TS_ASSERT_EQUALS(host.calls.back(),kYawnReactionSample);
 }
 void testPrimaryOneDispatchesEveryActionAndRejectsUnknownWithoutCallbacks(){
  using namespace Reevengi::HD;
  for(uint action=0;action<12;++action){YawnControlState s;s.damage.substate=action;ReactionHost host;CampaignRandom random;TS_ASSERT(advanceYawnPrimary1Action(s,1,random,host));TS_ASSERT(!host.calls.empty());}
  YawnControlState s;s.damage.substate=12;ReactionHost host;CampaignRandom random;TS_ASSERT(!advanceYawnPrimary1Action(s,1,random,host));TS_ASSERT(host.calls.empty());s.damage.substate=8;s.actionClock=NAN;TS_ASSERT(!advanceYawnPrimary1Action(s,1,random,host));TS_ASSERT(host.calls.empty());
 }
 void testMovementInitializesOriginalNearAndFarPairsWithoutSwitchingOnCompletion(){
  using namespace Reevengi::HD;
  for(float distance:{159999.f,160000.f}){YawnControlState s;s.damage.substate=1;s.targetDistanceSquared=distance;CampaignRandom random;ReactionHost host;
   TS_ASSERT(advanceYawnMovement(s,1,random,host));const bool far=distance>=160000;
   TS_ASSERT_EQUALS(s.bodyMotionA,far ? 5U:4U);TS_ASSERT_EQUALS(s.bodyMotionB,far ? 13U:12U);TS_ASSERT_EQUALS(bool(s.damage.flags&0x40000),!far);TS_ASSERT_EQUALS(s.damage.headBone,26);TS_ASSERT_EQUALS(s.bodyStartFrame,7.f);TS_ASSERT_EQUALS(s.bodyBlendDuration,8.f);TS_ASSERT_EQUALS(s.bodyBlend,0);TS_ASSERT_EQUALS(s.blendSwitchClock,14.f);TS_ASSERT_EQUALS(s.damage.phase,1U);TS_ASSERT_EQUALS(host.count(kYawnMovementBlend),1U);
   s.targetDistanceSquared=far ? 10000:200000;host.finished=true;TS_ASSERT(advanceYawnMovement(s,1,random,host));TS_ASSERT_EQUALS(s.bodyMotionA,far ? 5U:4U);
  }
 }
 void testMovementResetUsesPhysicalYawAndPreservesSourceParameterOrdering(){
  using namespace Reevengi::HD;
  for(uint parameter:{1U,2U}){YawnControlState s;s.damage.substate=1;s.damage.parameter=parameter;s.front.heading=-1;s.localVelocity=Math::Vector3d(2,3,4);s.front.angles[15]=3;s.front.angles[16]=4;s.front.angles[48]=5;CampaignRandom random,before=random;ReactionHost host;host.heading=.7f;
   TS_ASSERT(advanceYawnMovement(s,1,random,host));TS_ASSERT_EQUALS(host.motion,parameter==1 ? 30U:1U);TS_ASSERT_EQUALS(host.motionParameters[0],parameter==1 ? 1U:0U);TS_ASSERT_EQUALS(s.damage.parameter,0U);TS_ASSERT_EQUALS(s.damage.phase,0U);TS_ASSERT_EQUALS(s.damage.headBone,26);TS_ASSERT_EQUALS(s.damage.stamina,150.f);TS_ASSERT_EQUALS(s.front.heading,.7f);TS_ASSERT_EQUALS(s.front.angles[15],3.f);TS_ASSERT_EQUALS(s.front.angles[16],0.f);TS_ASSERT_EQUALS(s.front.angles[48],0.f);TS_ASSERT_EQUALS(s.localVelocity.length(),0.f);TS_ASSERT_EQUALS(host.count(kYawnReactionSample),1U);TS_ASSERT_EQUALS(host.count(kYawnMovementBlend),0U);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],before.words[i]);
  }
 }
 void testMovementWindowSelectsTargetOrSingleDecayStep(){
  using namespace Reevengi::HD;CampaignRandom random;
  for(uint window:{0U,8U}){YawnControlState s;s.damage.substate=1;s.damage.phase=1;s.damage.flags=0x8000;s.localVelocity.x()=10;s.localVelocity.z()=0;s.movementClock=.5f;ReactionHost host;host.windowMask=window;
   TS_ASSERT(advanceYawnMovement(s,3,random,host));TS_ASSERT_EQUALS(host.count(kYawnReactionMoveTarget),0U);TS_ASSERT_DELTA(s.localVelocity.x(),8.5f,.000001f);TS_ASSERT_EQUALS(s.movementClock,2.5f);TS_ASSERT_EQUALS(host.preWaveSpeed,window ? .5250000357627869f:0.f);
  }
 }
 void testMovementBlendSwitchExpiryAndByteClampsUseOriginalGates(){
  using namespace Reevengi::HD;CampaignRandom random;ReactionHost host;YawnControlState s;s.damage.substate=1;s.damage.phase=1;s.bodyBlend=255;s.actionEffectClock=10;s.damage.flags=0x8000;s.targetDistanceSquared=10000;s.blendSwitchClock=.1f;
  TS_ASSERT(advanceYawnMovement(s,1,random,host));TS_ASSERT(s.damage.flags&0x8000);TS_ASSERT_EQUALS(s.bodyBlend,229);TS_ASSERT_EQUALS(s.bodyControllerWeight,229);TS_ASSERT_EQUALS(s.blendSwitchClock,0.f);
  s.actionEffectClock=9.99f;s.blendSwitchClock=.1f;s.bodyBlend=255;TS_ASSERT(advanceYawnMovement(s,3,random,host));TS_ASSERT(!(s.damage.flags&0x8000));TS_ASSERT(s.damage.flags&0x2000);TS_ASSERT_EQUALS(s.bodyBlend,255);TS_ASSERT_EQUALS(s.blendSwitchClock,90.f);
  s.targetDistanceSquared=200000;s.blendSwitchClock=.1f;TS_ASSERT(advanceYawnMovement(s,1,random,host));TS_ASSERT(s.damage.flags&0x8000);TS_ASSERT_EQUALS(s.blendSwitchClock,120.f);
 }
 void testMovementEffectsHaveIndependentClocksAndSuppressedAlternative(){
  using namespace Reevengi::HD;CampaignRandom random,expected=random;YawnControlState s;s.damage.substate=1;s.damage.phase=1;s.damage.flags=0x8000;s.leftEffectClock=.1f;s.rightEffectClock=0;s.actionEffectClock=0;ReactionHost host;host.suppressed=true;
  const float right=expected.nextByte()%60+30,effect=expected.nextByte()%120+60;
  TS_ASSERT(advanceYawnMovement(s,3,random,host));TS_ASSERT_EQUALS(s.leftEffectClock,-2.9f);TS_ASSERT_EQUALS(s.rightEffectClock,right);TS_ASSERT_EQUALS(s.actionEffectClock,effect);TS_ASSERT_EQUALS(host.offsetEffects.size(),1U);TS_ASSERT_EQUALS(host.offsetEffects[0],1U);TS_ASSERT_EQUALS(host.count(kYawnOwnedEffect),1U);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],expected.words[i]);
 }
 void testMovementCooldownReadsCurrentHealthAndChoosesOriginalFollowup(){
  using namespace Reevengi::HD;
  for(int32 hp:{789,790}){YawnControlState s;s.damage.substate=1;s.damage.phase=1;s.damage.flags=0x1000;s.actionClock=.1f;ReactionHost host;host.hp=hp;CampaignRandom random;
   TS_ASSERT(advanceYawnMovement(s,1,random,host));TS_ASSERT_EQUALS(s.damage.substate,hp>=790 ? 11U:6U);TS_ASSERT_EQUALS(s.damage.phase,0U);TS_ASSERT_EQUALS(s.actionClock,0.f);
  }
 }
 void testMovementBiteUsesSquaredHeadDistanceAndAdjustedHeading(){
  using namespace Reevengi::HD;
  for(float distance:{149.f,150.f}){YawnControlState s;s.damage.substate=1;s.damage.phase=1;s.damage.flags=0x1000;s.damage.stamina=0;s.front.turn=1;ReactionHost host;host.playerPosition=Math::Vector3d(0,0,distance);CampaignRandom random;
   TS_ASSERT(advanceYawnMovement(s,1,random,host));TS_ASSERT_EQUALS(s.damage.substate,distance<150 ? 5U:1U);
  }
  YawnControlState s;s.damage.substate=1;s.damage.phase=1;s.damage.health=0;ReactionHost host;CampaignRandom random;TS_ASSERT(advanceYawnMovement(s,1,random,host));TS_ASSERT_EQUALS(s.damage.substate,1U);host.clear=true;TS_ASSERT(advanceYawnMovement(s,1,random,host));TS_ASSERT_EQUALS(s.damage.substate,3U);
 }
 void testMovementMissingPlayerAndMalformedInputDoNotDispatch(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.substate=1;ReactionHost host;CampaignRandom random,before=random;host.player=false;
  TS_ASSERT(advanceYawnMovement(s,1,random,host));TS_ASSERT_EQUALS(s.commonFlags,0U);TS_ASSERT(host.calls.empty());host.player=true;s.bodyStartFrame=NAN;TS_ASSERT(!advanceYawnMovement(s,1,random,host));TS_ASSERT(host.calls.empty());for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],before.words[i]);
 }
 void testNearAttackSelectsOriginalClipAndIndependentHeadBinding(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.substate=4;s.targetDistanceSquared=10000;CampaignRandom random,expected=random;const bool special=!(expected.next()&1);ReactionHost host;
  TS_ASSERT(advanceYawnAttack(s,1,random,host));TS_ASSERT_EQUALS(host.motion,special ? 35U:11U);TS_ASSERT_EQUALS(s.damage.headBone,special ? 26U:22U);TS_ASSERT_EQUALS(bool(s.damage.flags&0x80000),special);TS_ASSERT(s.damage.flags&0x200000);TS_ASSERT_EQUALS(host.motionFlags,0x10U);TS_ASSERT_EQUALS(s.attackCounter,1);TS_ASSERT_EQUALS(s.followupCount,0);TS_ASSERT_EQUALS(s.actionClock,60.f);TS_ASSERT_EQUALS(s.damage.phase,1U);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],expected.words[i]);
 }
 void testAttackSpecialGatePreventsContactAndNormalRecovery(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.substate=4;s.damage.phase=1;CampaignRandom random;ReactionHost host;host.finished=host.special=true;host.markerMask=1;
  TS_ASSERT(advanceYawnAttack(s,1,random,host));TS_ASSERT(host.contacts.empty());TS_ASSERT_EQUALS(s.damage.substate,4U);TS_ASSERT_EQUALS(s.damage.phase,1U);
  host.special=false;TS_ASSERT(advanceYawnAttack(s,1,random,host));TS_ASSERT_EQUALS(host.contacts.size(),1U);TS_ASSERT_EQUALS(host.contacts[0],0U);TS_ASSERT_EQUALS(s.damage.substate,0U);TS_ASSERT(s.damage.stamina>=90 && s.damage.stamina<=149);
 }
 void testScriptedAttackUsesShortOriginalCooldownAndContactModeTwo(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.substate=10;s.damage.phase=1;s.damage.setting=1;CampaignRandom random,expected=random;expected.next();const float cooldown=expected.nextByte()%15+15;ReactionHost host;host.finished=true;host.markerMask=1;
  TS_ASSERT(advanceYawnAttack(s,1,random,host));TS_ASSERT_EQUALS(s.damage.stamina,cooldown);TS_ASSERT_EQUALS(s.damage.substate,0U);TS_ASSERT_EQUALS(host.contacts.size(),1U);TS_ASSERT_EQUALS(host.contacts[0],2U);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],expected.words[i]);
 }
 void testAttackTurnWindowsRemainSeparateFromEdgeMarkers(){
  using namespace Reevengi::HD;CampaignRandom random;YawnControlState a;a.damage.substate=4;a.damage.phase=1;a.front.heading=1;ReactionHost host;host.windowMask=2;
  TS_ASSERT(advanceYawnAttack(a,1,random,host));TS_ASSERT_DELTA(a.front.heading,.9509126134f,.000001f);TS_ASSERT_EQUALS(host.count(kYawnAttackMotionWindow),2U);TS_ASSERT_EQUALS(host.windowRequests.size(),2U);TS_ASSERT_EQUALS(host.windowRequests[0],2U);TS_ASSERT_EQUALS(host.windowRequests[1],8U);
  YawnControlState b;b.damage.substate=10;b.damage.phase=1;b.front.heading=1;host.calls.clear();host.windowRequests.clear();TS_ASSERT(advanceYawnAttack(b,1,random,host));TS_ASSERT_EQUALS(b.front.heading,1.f);TS_ASSERT_EQUALS(host.count(kYawnAttackMotionWindow),0U);
 }
 void testFarSideAttackUsesOriginalMirroredMotionFlags(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.substate=5;CampaignRandom random;ReactionHost host;host.playerPosition=Math::Vector3d(0,0,-100);
  TS_ASSERT(advanceYawnAttack(s,1,random,host));TS_ASSERT_EQUALS(host.motion,7U);TS_ASSERT_EQUALS(host.motionFlags,0x80000110U);TS_ASSERT_EQUALS(s.followupCount,1);TS_ASSERT_EQUALS(s.attackCounter,1);
 }
 void testFollowupReadsPlayerHealthAfterContactAndUsesOriginalThreshold(){
  using namespace Reevengi::HD;CampaignRandom random;bool found=false;for(uint seed=1;seed<1024;++seed){random.seed(seed);auto probe=random;probe.next();if(!(probe.next()&3)){found=true;break;}}TS_ASSERT(found);
  YawnControlState s;s.damage.substate=5;s.damage.phase=1;s.damage.flags|=0x1000;s.followupCount=1;ReactionHost host;host.hp=900;host.contact=host.finished=true;host.markerMask=1;
  TS_ASSERT(advanceYawnAttack(s,1,random,host));TS_ASSERT_EQUALS(host.hp,700);TS_ASSERT_EQUALS(s.followupCount,0);TS_ASSERT_EQUALS(s.damage.substate,6U);
 }
 void testGrabUsesAuthoredDamageMarkerAndDoesNotInventAnimationEndRelease(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.substate=7;CampaignRandom random;ReactionHost host;host.finished=true;host.markerMask=0x10;
  TS_ASSERT(advanceYawnAttack(s,1,random,host));TS_ASSERT_EQUALS(host.motion,10U);TS_ASSERT_EQUALS(host.tail,3U);TS_ASSERT_EQUALS(host.count(kYawnAttackLatch),1U);TS_ASSERT_EQUALS(host.count(kYawnAttackCaptureDamage),1U);TS_ASSERT_EQUALS(s.damage.substate,7U);TS_ASSERT_EQUALS(s.actionClock,26.f);
  s.actionClock=.5f;host.calls.clear();TS_ASSERT(advanceYawnAttack(s,1,random,host));TS_ASSERT_EQUALS(s.damage.headBone,27U);TS_ASSERT_EQUALS(s.actionClock,0.f);TS_ASSERT_EQUALS(host.calls[host.calls.size()-3],kYawnAttackImpact);TS_ASSERT_EQUALS(host.calls[host.calls.size()-2],kYawnAttackCaptureDamage);TS_ASSERT_EQUALS(host.calls.back(),kYawnAttackPlayerSound);
 }
 void testFollowupCounterWrapAndHeavyAttackEffectRemainDistinct(){
  using namespace Reevengi::HD;for(uint action:{6U,11U}){YawnControlState s;s.damage.substate=action;s.followupCount=255;s.actionEffectClock=9;CampaignRandom random;ReactionHost host;host.finished=host.suppressed=true;
   TS_ASSERT(advanceYawnAttack(s,1,random,host));TS_ASSERT_EQUALS(s.followupCount,0);TS_ASSERT_EQUALS(host.motion,action==6 ? 9U:19U);TS_ASSERT_EQUALS(s.damage.substate,1U);TS_ASSERT_EQUALS(host.count(kYawnOwnedEffect),action==11 ? 1U:0U);TS_ASSERT_EQUALS(s.actionEffectClock,action==11 ? 0.f:9.f);
  }
 }
 void testUntranslatedPrimaryStatesRemainExplicitAndAbsentPlayerCannotAttack(){
  using namespace Reevengi::HD;CampaignRandom random;ReactionHost host;for(uint action:{0U,1U,8U,9U}){YawnControlState s;s.damage.substate=action;TS_ASSERT(!advanceYawnAttack(s,1,random,host));TS_ASSERT(host.calls.empty());TS_ASSERT_EQUALS(s.commonFlags,0U);}
  YawnControlState s;s.damage.substate=4;host.player=false;TS_ASSERT(advanceYawnAttack(s,1,random,host));TS_ASSERT_EQUALS(s.damage.phase,0U);TS_ASSERT_EQUALS(s.commonFlags,0U);
 }
 void testHeadMotionStartsItsIndependentClipAndSoundsOnlyOnClockCrossing(){
  using namespace Reevengi::HD;YawnControlState s;s.headMotionPhase=0;CampaignRandom random,expected=random;const uint clip=((~expected.next())&1)+21;ReactionHost host;
  TS_ASSERT(advanceYawnHeadMotion(s,1,random,host));TS_ASSERT_EQUALS(host.headClips.size(),1U);TS_ASSERT_EQUALS(host.headClips[0],clip);TS_ASSERT_EQUALS(s.headMotionPhase,1);TS_ASSERT_EQUALS(s.headVoiceClock,3.f);
  TS_ASSERT(advanceYawnHeadMotion(s,2,random,host));TS_ASSERT(host.voices.empty());TS_ASSERT_EQUALS(s.headVoiceClock,1.f);
  TS_ASSERT(advanceYawnHeadMotion(s,2,random,host));TS_ASSERT_EQUALS(s.headVoiceClock,-1.f);TS_ASSERT_EQUALS(host.voices.size(),1U);TS_ASSERT_EQUALS(host.voices[0],51U);
  TS_ASSERT(advanceYawnHeadMotion(s,1,random,host));TS_ASSERT_EQUALS(host.voices.size(),1U);TS_ASSERT_EQUALS(s.headMotionPhase,1);
  host.headFinished=true;const byte wait=expected.nextByte();TS_ASSERT(advanceYawnHeadMotion(s,1,random,host));TS_ASSERT_EQUALS(s.headMotionPhase,2);TS_ASSERT_EQUALS(s.headWaitClock,float(wait%100));for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],expected.words[i]);
 }
 void testHeadMotionForcedGatesSkipCompletionQueryAndRetainWaitOvershoot(){
  using namespace Reevengi::HD;YawnControlState s;CampaignRandom random;ReactionHost host;s.headMotionPhase=1;s.damage.flags=0x40;
  TS_ASSERT(advanceYawnHeadMotion(s,1,random,host));TS_ASSERT_EQUALS(s.headMotionPhase,2);TS_ASSERT_EQUALS(host.count(kYawnReactionHeadFinished),0U);
  s.damage.flags=0;s.headWaitClock=.5f;TS_ASSERT(advanceYawnHeadMotion(s,3,random,host));TS_ASSERT_EQUALS(s.headWaitClock,-2.5f);TS_ASSERT_EQUALS(s.headMotionPhase,2);
  s.damage.flags=1;const auto before=random;TS_ASSERT(advanceYawnHeadMotion(s,1,random,host));TS_ASSERT_EQUALS(s.headMotionPhase,0);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],before.words[i]);
  s.headMotionPhase=3;TS_ASSERT(advanceYawnHeadMotion(s,1,random,host));TS_ASSERT_EQUALS(s.headMotionPhase,4);TS_ASSERT_EQUALS(host.headClips.back(),23U);TS_ASSERT_EQUALS(s.headVoiceClock,5.f);
  s.damage.flags=0x400000;TS_ASSERT(advanceYawnHeadMotion(s,1,random,host));TS_ASSERT_EQUALS(s.headMotionPhase,2);TS_ASSERT_EQUALS(host.count(kYawnReactionHeadFinished),0U);
 }
 void testMovementVoiceRetainsNegativeClockAndSourceCycleRandomDraws(){
  using namespace Reevengi::HD;YawnControlState s;CampaignRandom random,expected=random;ReactionHost host;s.movementVoiceClock=.5f;s.movementStep=2;
  TS_ASSERT(advanceYawnMovementVoice(s,0,12,1,random,host));TS_ASSERT_EQUALS(s.movementVoiceClock,-.5f);TS_ASSERT(host.voices.empty());
  for(uint i=0;i<4;++i){s.movementVoiceClock=0;const uint cue=(expected.next()&15) ? 37+i:41;
   TS_ASSERT(advanceYawnMovementVoice(s,0,12,1,random,host));TS_ASSERT_EQUALS(host.voices.back(),cue);TS_ASSERT_EQUALS(s.movementVoiceClock,12.f);
  }TS_ASSERT_EQUALS(s.movementVoiceIndex,0);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],expected.words[i]);
 }
 void testMovementVoiceSpeedThresholdAndForcedCuePreserveGenerator(){
  using namespace Reevengi::HD;YawnControlState s;CampaignRandom random,expected=random;ReactionHost host;s.movementVoiceClock=0;s.movementStep=.499f;
  TS_ASSERT(advanceYawnMovementVoice(s,0,12,1,random,host));TS_ASSERT(host.voices.empty());TS_ASSERT_EQUALS(s.movementVoiceClock,0.f);
  TS_ASSERT(advanceYawnMovementVoice(s,1,25,1,random,host));TS_ASSERT_EQUALS(host.voices.back(),42U);TS_ASSERT_EQUALS(s.movementVoiceClock,25.f);TS_ASSERT_EQUALS(s.movementVoiceIndex,0);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],expected.words[i]);
  s.movementVoiceClock=0;s.movementStep=.5f;TS_ASSERT(advanceYawnMovementVoice(s,0,12,1,random,host));TS_ASSERT_EQUALS(s.movementVoiceIndex,1);
 }
 void testSteeringUsesPriorTurnSpeedAndOriginalForwardSpeedGate(){
  using namespace Reevengi::HD;YawnControlState s;s.path=Math::Vector3d(100,999,0);s.turnSpeed=.1f;s.localVelocity.z()=.8f;
  TS_ASSERT(steerYawnTowardsPath(s,1));TS_ASSERT_EQUALS(s.front.heading,0.f);s.localVelocity.z()=.80001f;TS_ASSERT(steerYawnTowardsPath(s,1));TS_ASSERT_EQUALS(s.front.heading,.1f);
  s.front.heading=3.1f;s.path=Math::Vector3d(-100,-999,-1000);TS_ASSERT(steerYawnTowardsPath(s,1));TS_ASSERT_DELTA(s.front.heading,-3.0831854f,.000001f);
 }
 void testHeadAndMovementHelpersRejectNonfiniteInputBeforeCallbacks(){
  using namespace Reevengi::HD;YawnControlState s;s.headMotionPhase=0;CampaignRandom random,before=random;ReactionHost host;s.headVoiceClock=NAN;
  TS_ASSERT(!advanceYawnHeadMotion(s,1,random,host));TS_ASSERT(host.calls.empty());s.movementVoiceClock=NAN;TS_ASSERT(!advanceYawnMovementVoice(s,0,12,1,random,host));TS_ASSERT(host.calls.empty());for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],before.words[i]);
 }
 void testReactionUsesLivePoseResultsAndReturnsFromBodyHitToIdle(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.primary=2;s.damage.substate=0;s.damage.attackCount=1;CampaignRandom random;ReactionHost host;host.finished=true;
  TS_ASSERT(advanceYawnReaction(s,1,random,host));TS_ASSERT_EQUALS(host.motion,17U);TS_ASSERT_EQUALS(host.tail,3U);TS_ASSERT_EQUALS(host.motionFlags,0x80000000U);TS_ASSERT_EQUALS(s.damage.headBone,18U);TS_ASSERT_EQUALS(s.damage.attackCount,0U);TS_ASSERT_EQUALS(s.damage.primary,1U);TS_ASSERT_EQUALS(s.damage.substate,0U);TS_ASSERT_EQUALS(s.damage.phase,0U);TS_ASSERT_EQUALS(s.movementStep,2.f);TS_ASSERT(s.turnSpeed>0);TS_ASSERT(s.commonFlags&0x40000000);
  TS_ASSERT_EQUALS(host.count(kYawnReactionFollow),1U);TS_ASSERT_EQUALS(host.count(kYawnReactionCanAdvance),0U);
  TS_ASSERT_EQUALS(host.calls[host.calls.size()-1],kYawnReactionEffects);
 }
 void testHeadHitUsesSignedSideClipAndHasAbsentPlayerEarlyReturn(){
  using namespace Reevengi::HD;CampaignRandom random;
  for(float heading:{-.7853981852531433f,-2.356194496154785f,-2.4f,0.f,1.f}){
   YawnControlState s;s.damage.primary=2;s.damage.substate=1;ReactionHost host;host.heading=heading;
   TS_ASSERT(advanceYawnReaction(s,1,random,host));const bool side=fabsf(heading)>=.7853981852531433f && fabsf(heading)<=2.356194496154785f;
   TS_ASSERT_EQUALS(host.motion,side ? 16U:14U);TS_ASSERT_EQUALS(host.motionFlags,side && heading<=0 ? 0x80000100U:0x80000000U);TS_ASSERT_EQUALS(s.damage.headBone,26U);
  }
  YawnControlState s;s.damage.primary=2;s.damage.substate=1;ReactionHost host;host.player=false;
  TS_ASSERT(advanceYawnReaction(s,1,random,host));TS_ASSERT_EQUALS(s.commonFlags,0U);TS_ASSERT(host.calls.empty());TS_ASSERT_EQUALS(s.damage.phase,0U);
 }
 void testDeathReactionKeepsSourceRandomOrderingAndAlternateRecovery(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.primary=2;s.damage.substate=2;s.damage.health=0;CampaignRandom random,expected=random;const byte choice=expected.nextByte();ReactionHost host;host.clear=host.finished=true;host.marker=true;
  TS_ASSERT(advanceYawnReaction(s,3,random,host));TS_ASSERT_EQUALS(host.motion,37U);TS_ASSERT(s.damage.flags&0x100000);TS_ASSERT_EQUALS(s.damage.attackCount,choice%3+2);TS_ASSERT_EQUALS(s.damage.primary,1U);TS_ASSERT_EQUALS(s.damage.substate,0U);TS_ASSERT_EQUALS(host.count(kYawnReactionCanAdvance),1U);TS_ASSERT_EQUALS(host.count(kYawnReactionDust),1U);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],expected.words[i]);
 }
 void testReactionMarkerGateAndVelocityDecayHaveOriginalTiming(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.primary=2;s.damage.substate=3;s.damage.phase=1;s.damage.flags=4;s.movementClock=.5f;s.localVelocity=Math::Vector3d(10,20,30);CampaignRandom random;ReactionHost host;host.suppressed=true;host.marker=true;
  TS_ASSERT(advanceYawnReaction(s,3,random,host));TS_ASSERT_EQUALS(s.movementClock,2.5f);TS_ASSERT_EQUALS(s.localVelocity.x(),8.5f);TS_ASSERT_EQUALS(s.localVelocity.y(),20.f);TS_ASSERT_EQUALS(host.count(kYawnReactionSample),1U);TS_ASSERT_EQUALS(host.count(kYawnReactionFollow),0U);TS_ASSERT_EQUALS(host.count(kYawnReactionMarker),0U);
  host.calls.clear();host.suppressed=false;TS_ASSERT(advanceYawnReaction(s,0,random,host));TS_ASSERT_EQUALS(host.count(kYawnReactionMarker),1U);TS_ASSERT_EQUALS(host.count(kYawnOwnedEffect),1U);
 }
 void testUnownedReactionAndInvalidTimeInvokeNoBoundaries(){
  using namespace Reevengi::HD;YawnControlState s;CampaignRandom random;ReactionHost host;TS_ASSERT(!advanceYawnReaction(s,1,random,host));s.damage.primary=2;TS_ASSERT(!advanceYawnReaction(s,NAN,random,host));TS_ASSERT(host.calls.empty());TS_ASSERT_EQUALS(s.commonFlags,0U);
 }
 void testReactionBlendRetainsOriginalSinglePrecisionRoundingInReleaseBuild(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.primary=2;s.damage.substate=0;s.damage.phase=1;s.damage.flags=0xffffffff;s.bendLimit=.6898730443092033f;s.bodyScale=1.525300478541658f;CampaignRandom random;ReactionHost host;host.waveSpeed=1.3980984033580182f+.25f;
  TS_ASSERT(advanceYawnReaction(s,1,random,host));TS_ASSERT_EQUALS(s.bendLimit,.6614636778831482f);
 }
 void testYawnSourceDifficultySetupSeparatesAtticFromLaterRetreat(){
  using namespace Reevengi::HD;CampaignRandom random,expected=random;YawnControlState s;const Math::Vector3d spawn(5,6,7);
  const byte choice=expected.nextByte();TS_ASSERT(initializeYawnControl(0x210,0,3,spawn,.5f,random,s));TS_ASSERT_EQUALS(s.damage.health,2250);TS_ASSERT_EQUALS(s.maximumHealth,2250);TS_ASSERT_EQUALS(s.damage.flags,0x20U);TS_ASSERT_EQUALS(s.damage.attackCount,choice%3+2);TS_ASSERT_EQUALS(s.damage.stamina,90.f);TS_ASSERT_EQUALS(s.position,spawn);TS_ASSERT_EQUALS(s.front.heading,.5f);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],expected.words[i]);
  TS_ASSERT(initializeYawnControl(0x220,1,0,spawn,.5f,random,s));TS_ASSERT_EQUALS(s.damage.health,4000);TS_ASSERT_EQUALS(s.damage.flags,0x80U);TS_ASSERT_EQUALS(s.damage.stamina,150.f);TS_ASSERT_EQUALS(s.position,Math::Vector3d(-130,400,110));TS_ASSERT_EQUALS(s.front.heading,-1.535889744758606f);for(const auto &joint:s.joints)TS_ASSERT(joint.enabled);
 }
 void testYawnRecoilIntegratesPerUpdateAndRetainsNegativeDuration(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.shake=.5f;s.damage.recoil=4;s.damage.recoilSpeed=2;
  TS_ASSERT(advanceYawnSharedTimers(s,3));TS_ASSERT_EQUALS(s.damage.shake,-2.5f);TS_ASSERT_EQUALS(s.damage.recoil,6.f);TS_ASSERT_EQUALS(s.damage.recoilSpeed,-18.f);
  TS_ASSERT(advanceYawnSharedTimers(s,3));TS_ASSERT_EQUALS(s.damage.recoil,6.f);TS_ASSERT_EQUALS(s.damage.recoilSpeed,-18.f);
  s.damage.shake=5;s.damage.recoil=4;s.damage.recoilSpeed=-10;TS_ASSERT(advanceYawnSharedTimers(s,0));TS_ASSERT_EQUALS(s.damage.recoil,0.f);TS_ASSERT_EQUALS(s.damage.recoilSpeed,-30.f);TS_ASSERT_EQUALS(s.damage.shake,5.f);
 }
 void testYawnSharedTimersRespectSettingAndRetreatOwnership(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.stamina=1;s.damage.voiceClock=2;s.damage.damageTotal=3;s.lowHealthClock=2;s.bodyClock=1;s.damage.retreatClock=2;s.damage.flags=0x20;
  TS_ASSERT(advanceYawnSharedTimers(s,3));TS_ASSERT_EQUALS(s.damage.stamina,0.f);TS_ASSERT_EQUALS(s.damage.voiceClock,0.f);TS_ASSERT_EQUALS(s.damage.damageTotal,0.f);TS_ASSERT_EQUALS(s.lowHealthClock,0.f);TS_ASSERT_EQUALS(s.bodyClock,0.f);TS_ASSERT_EQUALS(s.damage.retreatClock,2.f);TS_ASSERT_EQUALS(s.damage.health,3000);
  s.damage.setting=1;s.lowHealthClock=2;s.damage.flags=0x80;TS_ASSERT(advanceYawnSharedTimers(s,3));TS_ASSERT_EQUALS(s.lowHealthClock,2.f);TS_ASSERT_EQUALS(s.damage.retreatClock,0.f);TS_ASSERT_EQUALS(s.damage.health,0);
 }
 void testYawnFrameResetPreservesPersistentJointDataAndDamagePulses(){
  using namespace Reevengi::HD;YawnControlState s;s.bodyMarker=true;s.damage.bodyPulse[3]=true;auto &j=s.joints[3];j.enabled=true;j.positionOverride=j.rotationOverride=j.yawEnabled=true;j.yaw=.5f;j.position=Math::Vector3d(1,2,3);j.rotation=Math::Vector3d(4,5,6);
  TS_ASSERT(advanceYawnSharedTimers(s,0));TS_ASSERT(!s.bodyMarker);TS_ASSERT(s.damage.bodyPulse[3]);TS_ASSERT(j.enabled);TS_ASSERT(!j.positionOverride);TS_ASSERT(!j.rotationOverride);TS_ASSERT(!j.yawEnabled);TS_ASSERT_EQUALS(j.yaw,0.f);TS_ASSERT_EQUALS(j.position,Math::Vector3d(1,2,3));TS_ASSERT_EQUALS(j.rotation,Math::Vector3d(4,5,6));
 }
 void testYawnSharedControlRefusesInvalidInputAtomically(){
  using namespace Reevengi::HD;CampaignRandom random,before=random;YawnControlState s;s.damage.health=123;
  TS_ASSERT(!initializeYawnControl(0x210,0,4,Math::Vector3d(),0,random,s));TS_ASSERT_EQUALS(s.damage.health,123);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],before.words[i]);
  s.damage.recoil=7;s.damage.shake=NAN;TS_ASSERT(!advanceYawnSharedTimers(s,1));TS_ASSERT_EQUALS(s.damage.recoil,7.f);s.damage.shake=1;TS_ASSERT(!advanceYawnSharedTimers(s,-1));TS_ASSERT_EQUALS(s.damage.recoil,7.f);
 }

	void testOriginalJointRotationOrderAndTranslationConservation(){
		using namespace Reevengi::HD;Math::Matrix4 local;local.setPosition(Math::Vector3d(4,5,6));YawnJointControl q;
		q.enabled=q.yawEnabled=true;q.yaw=.5f;TS_ASSERT(applyYawnJoint(local,q));TS_ASSERT_EQUALS(local.getPosition(),Math::Vector3d(4,5,6));TS_ASSERT_DELTA(local(0,2),sinf(.5f),.000001f);
		q.positionOverride=q.rotationOverride=true;q.position=Math::Vector3d(7,8,9);q.rotation=Math::Vector3d(.3f,.4f,.5f);
		TS_ASSERT(applyYawnJoint(local,q));TS_ASSERT_EQUALS(local.getPosition(),q.position);
		// Original505850: complete Euler replacement wins over the prior yaw.
		TS_ASSERT_DELTA(local(0,0),.8634797931f,.000001f);TS_ASSERT_DELTA(local(0,2),.3720255494f,.000001f);TS_ASSERT_DELTA(local(1,2),-.2955202162f,.000001f);TS_ASSERT_DELTA(local(2,0),-.2112508863f,.000001f);
		const auto before=local;q.yaw=NAN;TS_ASSERT(!applyYawnJoint(local,q));for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)TS_ASSERT_EQUALS(local(r,c),before(r,c));
		q.enabled=false;TS_ASSERT(applyYawnJoint(local,q));
	}
	void testFrontTurnIsDistributedAndRootCounterTurnBalancesIt(){
		using namespace Reevengi::HD;YawnFrontState f;YawnDamageState d;d.flags|=0x1000;YawnFrontPlan p;
		TS_ASSERT(prepareYawnFront(f,d,Math::Vector3d(),Math::Vector3d(100,0,0),Math::Vector3d(0,0,100),p));
		TS_ASSERT_DELTA(f.angles[16],-.0058904863f,.000001f);TS_ASSERT_EQUALS(f.angles[16],f.angles[17]);TS_ASSERT_DELTA(p.controls[0].yaw,-f.angles[16]-f.angles[17],.000001f);
		TS_ASSERT(p.controls[16].yawEnabled);TS_ASSERT(p.controls[17].yawEnabled);TS_ASSERT(!p.controls[18].yawEnabled);
		d.setting=1;const float previous=f.angles[16];TS_ASSERT(prepareYawnFront(f,d,Math::Vector3d(),Math::Vector3d(100,0,0),Math::Vector3d(),p));TS_ASSERT_DELTA(f.angles[16],previous*.97f,.000001f);
		const auto saved=f;d.headBone=49;TS_ASSERT(!prepareYawnFront(f,d,Math::Vector3d(),Math::Vector3d(),Math::Vector3d(),p));TS_ASSERT_EQUALS(f.turn,saved.turn);
	}
	void testFrontRebuildCompensatesHeadInsteadOfPivotingWholeSnake(){
		using namespace Reevengi::HD;Common::Array<PlayerBone> bones;Common::Array<Math::Matrix4> sampled;YawnBodyState body;bodyFixture(bones,sampled,body);
		EnemyActor actor;actor.position=Math::Vector3d(10,12,20);actor.bonePose=sampled;YawnFrontState front;YawnDamageState damage;damage.flags|=0x1000;YawnMovementInput input;input.player=Math::Vector3d(500,12,0);Common::Array<Math::Matrix4> world;Common::String error;
		const auto old=sampled[18].getPosition()+actor.position;
		TS_ASSERT(moveYawnFront(bones,sampled,actor,damage,front,input,1,world,error));TS_ASSERT_EQUALS(world.size(),49U);
		TS_ASSERT_DELTA(world[18].getPosition().x(),old.x(),.0001f);TS_ASSERT_DELTA(world[18].getPosition().z(),old.z(),.0001f);TS_ASSERT_EQUALS(actor.position.y(),12);
		TS_ASSERT((actor.position-Math::Vector3d(10,12,20)).length()>.001f);TS_ASSERT(front.motionFlags&0x40);
	}
	void testRootQueryUsesVerticalVelocityOnlyForHeightAndBlendsWallCorrection(){
		using namespace Reevengi::HD;class Query : public YawnMotionCollision {public:mutable uint calls=0;mutable float height=0;
		 bool sweep(const Math::Vector3d &from,const Math::Vector3d &to,float radius,Math::Vector3d &out,bool &hit) const override {++calls;height=from.y();if(from.y()!=to.y() || radius!=50)return false;out=to-Math::Vector3d(100,999,40);hit=true;return true;}
		};
		Common::Array<PlayerBone> bones;Common::Array<Math::Matrix4> sampled;YawnBodyState body;bodyFixture(bones,sampled,body);YawnDamageState damage;YawnMovementInput input;input.player=Math::Vector3d(500,0,0);input.velocity=Math::Vector3d(0,9,2);Common::String error;
		EnemyActor base;base.position=Math::Vector3d(10,12,20);base.bonePose=sampled;EnemyActor free=base,wall=base;YawnFrontState a,b;a.heading=b.heading=float(M_PI/2);Common::Array<Math::Matrix4> wa,wb;Query query;
		TS_ASSERT(moveYawnFront(bones,sampled,free,damage,a,input,1,wa,error));TS_ASSERT(moveYawnFront(bones,sampled,wall,damage,b,input,1,wb,error,&query));
		TS_ASSERT_EQUALS(query.calls,1U);TS_ASSERT_DELTA(query.height,71,.00001f);TS_ASSERT_EQUALS(wall.position.y(),12);TS_ASSERT_EQUALS(b.velocity.y(),9);
		TS_ASSERT_DELTA(wall.position.x(),free.position.x()-30,.0001f);TS_ASSERT_DELTA(wall.position.z(),free.position.z()-12,.0001f);
		damage.flags|=0x10000;wall=base;b=YawnFrontState();TS_ASSERT(moveYawnFront(bones,sampled,wall,damage,b,input,1,wb,error,&query));TS_ASSERT_EQUALS(query.calls,1U);
	}
	void testSuspendedOrAbsentPlayerDoesNotMoveActorOrReleaseRootQueries(){
		using namespace Reevengi::HD;Common::Array<PlayerBone> bones;Common::Array<Math::Matrix4> sampled;YawnBodyState body;bodyFixture(bones,sampled,body);EnemyActor actor;actor.bonePose=sampled;actor.position=Math::Vector3d(10,12,20);YawnFrontState f;f.velocity=Math::Vector3d(4,5,6);YawnDamageState damage;YawnMovementInput input;input.suspendMovement=true;input.velocity=Math::Vector3d(100,100,100);Common::Array<Math::Matrix4> world;Common::String error;
		TS_ASSERT(moveYawnFront(bones,sampled,actor,damage,f,input,1,world,error));TS_ASSERT_EQUALS(actor.position,Math::Vector3d(10,12,20));TS_ASSERT_EQUALS(f.velocity,Math::Vector3d(4,5,6));TS_ASSERT_EQUALS(f.motionFlags,0U);
		const auto saved=world;input.playerPresent=false;const float turn=f.turn;TS_ASSERT(moveYawnFront(bones,sampled,actor,damage,f,input,1,world,error));TS_ASSERT_EQUALS(f.turn,turn);for(uint b=0;b<49;++b)TS_ASSERT_EQUALS(world[b].getPosition(),saved[b].getPosition());
	}
	void testFailedRootQueryPreservesPoseSteeringAndActorPosition(){
		using namespace Reevengi::HD;class Query : public YawnMotionCollision {public:bool sweep(const Math::Vector3d &,const Math::Vector3d &,float,Math::Vector3d &,bool &) const override {return false;}} query;
		Common::Array<PlayerBone> bones;Common::Array<Math::Matrix4> sampled;YawnBodyState body;bodyFixture(bones,sampled,body);EnemyActor actor;actor.bonePose=sampled;actor.position=Math::Vector3d(10,12,20);YawnFrontState f;f.heading=.3f;YawnDamageState damage;YawnMovementInput input;Common::Array<Math::Matrix4> world=sampled;Common::String error;
		TS_ASSERT(!moveYawnFront(bones,sampled,actor,damage,f,input,1,world,error,&query));TS_ASSERT_EQUALS(actor.position,Math::Vector3d(10,12,20));TS_ASSERT_EQUALS(actor.yaw,0);TS_ASSERT_EQUALS(f.turn,0);TS_ASSERT_EQUALS(f.motionFlags,0U);for(uint b=0;b<49;++b)TS_ASSERT_EQUALS(world[b].getPosition(),sampled[b].getPosition());
	}
	void testWallEndpointRetainsHeightAndOriginalThreeDimensionalClamp(){
		using namespace Reevengi::HD;Math::Vector3d point(4,12,5);
		TS_ASSERT(resolveYawnWallPoint(point,Math::Vector3d(),10,Math::Vector3d(100,999,0)));
		TS_ASSERT_EQUALS(point.y(),12);TS_ASSERT_DELTA(point.x(),14.893153190612793f,.00002f);TS_ASSERT_EQUALS(point.z(),0);
		point=Math::Vector3d(1,12,3);TS_ASSERT(resolveYawnWallPoint(point,Math::Vector3d(0,12,0),10,Math::Vector3d(6,-999,8)));TS_ASSERT_EQUALS(point,Math::Vector3d(6,12,8));
		const auto before=point;TS_ASSERT(!resolveYawnWallPoint(point,Math::Vector3d(),NAN,Math::Vector3d()));TS_ASSERT_EQUALS(point,before);
	}
	void testWallBendChangesParentOnlyWhenOriginalComponentExists(){
		using namespace Reevengi::HD;const Math::Vector3d current(0,5,0),grand(0,8,40);Math::Vector3d parent(20,7,0);bool changed=true;
		TS_ASSERT(correctYawnWallBend(current,parent,grand,false,changed));TS_ASSERT(!changed);TS_ASSERT_EQUALS(parent,Math::Vector3d(20,7,0));
		TS_ASSERT(correctYawnWallBend(current,parent,grand,true,changed));TS_ASSERT(changed);TS_ASSERT_DELTA(parent.x(),5.176380902050415f,.00001f);TS_ASSERT_DELTA(parent.z(),19.31851652578137f,.00001f);TS_ASSERT_EQUALS(parent.y(),7);
		const auto saved=parent;TS_ASSERT(!correctYawnWallBend(Math::Vector3d(NAN,0,0),parent,grand,true,changed));TS_ASSERT_EQUALS(parent,saved);TS_ASSERT(changed);
	}
	void testBodyQueriesRetainBaseSegmentHeightRadiusAndOriginalDisableFlag(){
		using namespace Reevengi::HD;
		class Query : public YawnBodyCollision {public:
			mutable uint calls=0;mutable float firstHeight=0;mutable bool valid=true;
			bool sweep(const Math::Vector3d &from,const Math::Vector3d &to,float radius,Math::Vector3d &,bool &hit) const override {
				if(!calls)firstHeight=from.y();++calls;valid&=from.y()==to.y() && radius==50;hit=false;return true;
			}
		};
		for(bool disabled:{false,true}){Common::Array<PlayerBone> bones;Common::Array<Math::Matrix4> world;YawnBodyState body;bodyFixture(bones,world,body);auto noWall=world;auto savedBody=body;
			YawnDamageState damage;damage.headBone=0;damage.flags=disabled ? 0x30 : 0x20;auto noWallDamage=damage;uint32 flags=8,noWallFlags=8;CampaignRandom rng,noWallRng;Query query;
			TS_ASSERT(solveYawnBody(savedBody,bones,noWall,noWallDamage,0,noWallFlags,1,noWallRng));
			TS_ASSERT(solveYawnBody(body,bones,world,damage,0,flags,1,rng,&query));TS_ASSERT(query.valid);TS_ASSERT_EQUALS(query.calls,disabled ? 0U : 33U);if(!disabled)TS_ASSERT_DELTA(query.firstHeight,86.4f,.00001f);
			for(uint i=0;i<49;++i)TS_ASSERT_EQUALS(world[i].getPosition(),noWall[i].getPosition());for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(rng.words[i],noWallRng.words[i]);
		}
	}
	void testBodyQueryFailureOrBadContactRollsBackPosePointsFlagsAndRandom(){
		using namespace Reevengi::HD;
		class Query : public YawnBodyCollision {public:
			uint mode=0;mutable uint calls=0;
			bool sweep(const Math::Vector3d &,const Math::Vector3d &to,float,Math::Vector3d &out,bool &hit) const override {
				++calls;hit=true;out=to+Math::Vector3d(20,0,10);if(calls==4){out.x()=NAN;return mode!=0;}return true;
			}
		};
		for(uint mode=0;mode<2;++mode){Common::Array<PlayerBone> bones;Common::Array<Math::Matrix4> world;YawnBodyState body;bodyFixture(bones,world,body);const auto before=world;const auto saved=body;
			YawnDamageState damage;damage.bodyPulse[3]=true;uint32 flags=8;CampaignRandom rng;const auto random=rng;Query query;query.mode=mode;
			TS_ASSERT(!solveYawnBody(body,bones,world,damage,0,flags,1,rng,&query));TS_ASSERT_EQUALS(flags,8U);TS_ASSERT(damage.bodyPulse[3]);
			for(uint i=0;i<49;++i)TS_ASSERT_EQUALS(world[i].getPosition(),before[i].getPosition());for(uint i=0;i<33;++i)TS_ASSERT_EQUALS(body.previous[i],saved.previous[i]);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(rng.words[i],random.words[i]);
		}
	}
	void testOriginalSegmentLengthBendAndPulseFacts(){
		using namespace Reevengi::HD;
		for(uint pulse=0;pulse<2;++pulse){YawnSegmentState segment;segment.position=Math::Vector3d(0,0,-36);segment.pulse=pulse;
			CampaignRandom rng;for(uint i=0;i<4;++i)rng.words[i]=i+1;
			TS_ASSERT(advanceYawnSegment(segment,Math::Vector3d(),Math::Vector3d(0,0,18),18,0,.1f,rng));TS_ASSERT(!segment.pulse);
			TS_ASSERT_DELTA(segment.position.x(),pulse ? -6.776823997497559f : 0,.00001f);TS_ASSERT_DELTA(segment.position.z(),pulse ? -16.667673110961914f : -18,.00001f);
			TS_ASSERT_EQUALS(rng.words[3],pulse ? 34821U : 4U);
		}
		YawnSegmentState close;close.position=Math::Vector3d(0,0,-2);CampaignRandom rng;
		TS_ASSERT(advanceYawnSegment(close,Math::Vector3d(),Math::Vector3d(0,0,18),18,0,1,rng));TS_ASSERT_DELTA(close.position.z(),-16.2f,.00001f);
	}
	void testOriginalCompleteNoWallBodyPassRetainsHeightFramesAndClearsEntryFlag(){
		using namespace Reevengi::HD;Common::Array<PlayerBone> bones;Common::Array<Math::Matrix4> world;YawnBodyState body;bodyFixture(bones,world,body);
		YawnDamageState damage;uint32 flags=8;CampaignRandom rng;for(uint i=0;i<4;++i)rng.words[i]=i+1;
		TS_ASSERT(solveYawnBody(body,bones,world,damage,0,flags,1,rng));TS_ASSERT_EQUALS(flags,0U);
		// Captured from original5d2200 with the same explicit bone fixture.
		TS_ASSERT_DELTA(world[18].getPosition().x(),8,.00001f);TS_ASSERT_DELTA(world[18].getPosition().y(),37.96448516845703f,.0001f);
		TS_ASSERT_DELTA(world[18](0,0),.9637577533721924f,.00001f);TS_ASSERT_DELTA(world[18](1,2),-.04045424982905388f,.00001f);
		TS_ASSERT_DELTA(world[48].getPosition().y(),11.927772521972656f,.0001f);TS_ASSERT_DELTA(world[48].getPosition().z(),-582.8209838867188f,.0001f);
		TS_ASSERT_EQUALS(world[17].getPosition(),Math::Vector3d(8,36.4f,-26));
		for(uint i=0;i<33;++i)TS_ASSERT_EQUALS(body.previous[i],world[i+16].getPosition());
		for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(rng.words[i],i+1);
	}
	void testBadOrPausedBodyInputsPreserveAllPublishedState(){
		using namespace Reevengi::HD;
		for(uint mode=0;mode<4;++mode){Common::Array<PlayerBone> bones;Common::Array<Math::Matrix4> world;YawnBodyState body;bodyFixture(bones,world,body);
			if(mode==1)bones[20].length=NAN;if(mode==2)bones[20].parent=0;if(mode==3)body.previous[5].x()=INFINITY;
			const auto before=world;const auto saved=body;YawnDamageState damage;damage.bodyPulse[7]=true;uint32 flags=0x108;CampaignRandom rng;const auto random=rng;
			TS_ASSERT(!solveYawnBody(body,bones,world,damage,0,flags,mode==0 ? 0 : 1,rng));TS_ASSERT_EQUALS(flags,0x108U);TS_ASSERT(damage.bodyPulse[7]);
			for(uint i=0;i<49;++i)TS_ASSERT_EQUALS(world[i].getPosition(),before[i].getPosition());for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(rng.words[i],random.words[i]);
			TS_ASSERT_EQUALS(body.previous[0],saved.previous[0]);
		}
	}
	void testHeadBodyFlagAndHeightDamageMatchesOriginalHandler() {
		using namespace Reevengi::HD;
		// Numeric facts from isolated5d7a90, including strict +/-100 height.
		const float cases[][6]={
			{2,0,1,0,0,180},{2,18,1,0,0,91},{2,18,2,0,0,46},
			{2,0,1,100,0,180},{2,0,1,100.001f,0,46},{2,0,1,-100.001f,0,46},
			{1,0,1,0,1,91},{1,18,2,0,1,22},{16,0,1,0,0,400},
			{16,18,1,0,0,201},{17,0,1,0,0,0},{17,18,1,0,0,1}
		};
		for(const auto &row:cases){YawnDamageState state;YawnHit hit;CampaignRandom rng;YawnDamageResult result;
			hit.weapon=uint(row[0]);hit.bone=uint(row[1]);hit.flags=uint(row[2]);hit.actorY=row[3];hit.attackerFemale=row[4]!=0;
			TS_ASSERT(applyYawnHit(state,hit,rng,result));TS_ASSERT(result.consumed);TS_ASSERT_EQUALS(result.damage,int(row[5]));TS_ASSERT_EQUALS(state.health,3000-int(row[5]));
		}
	}
	void testLethalHitRequestsDefeatWithoutZombieCriticalOrHeadDestruction() {
		using namespace Reevengi::HD;YawnDamageState state;state.health=150;state.flags=0x21;state.primary=1;state.substate=7;state.phase=2;state.parameter=3;
		YawnHit hit;hit.flags=1;hit.weapon=2;CampaignRandom rng;YawnDamageResult result;
		TS_ASSERT(applyYawnHit(state,hit,rng,result));TS_ASSERT_EQUALS(state.health,-30);TS_ASSERT_EQUALS(result.defeats,1U);
		TS_ASSERT_EQUALS(state.primary,2U);TS_ASSERT_EQUALS(state.substate,2U);TS_ASSERT_EQUALS(state.phase,0U);TS_ASSERT_EQUALS(state.parameter,0U);
		TS_ASSERT_EQUALS(state.damageTotal,180);TS_ASSERT_EQUALS(state.stamina,0);TS_ASSERT(result.blood);
		TS_ASSERT_EQUALS(result.sounds.size(),1U);if(!result.sounds.empty()){TS_ASSERT_EQUALS(result.sounds[0].cue,19U);TS_ASSERT_EQUALS(result.sounds[0].bone,0);}
	}
	void testScriptedAndRetreatHpFloorsRemainDistinct() {
		using namespace Reevengi::HD;
		for(uint mode=0;mode<2;++mode){YawnDamageState state;state.health=150;state.setting=mode==0 ? 1 : 0;state.flags=mode==0 ? 0x20 : 0x80;
			YawnHit hit;hit.flags=1;CampaignRandom rng;YawnDamageResult result;TS_ASSERT(applyYawnHit(state,hit,rng,result));TS_ASSERT_EQUALS(state.health,1);
			TS_ASSERT_EQUALS(result.defeats,mode);TS_ASSERT_EQUALS(state.retreatClock,mode==0 ? 0 : 10);TS_ASSERT_EQUALS(bool(state.flags&0x1000000),mode!=0);
			TS_ASSERT_EQUALS(state.damageTotal,mode==0 ? 0 : 180);TS_ASSERT_EQUALS(state.stamina,mode==0 ? 90 : 0);
		}
	}
	void testBodyPulseUsesClampedSegmentAndRetainsOriginalSmallWeaponDifference() {
		using namespace Reevengi::HD;
		for(uint weapon:{2U,3U}){YawnDamageState state;YawnHit hit;hit.flags=1;hit.bone=18;hit.weapon=weapon;CampaignRandom rng;YawnDamageResult result;
			TS_ASSERT(applyYawnHit(state,hit,rng,result));TS_ASSERT_EQUALS(state.hitBone,19U);TS_ASSERT(state.bodyPulse[3]);TS_ASSERT_EQUALS(state.bodyPulse[4],weapon==3);
			TS_ASSERT_EQUALS(state.shake,weapon==2 ? 8 : 10);TS_ASSERT_EQUALS(state.recoil,weapon==2 ? 4 : 6);TS_ASSERT_EQUALS(state.recoilSpeed,weapon==2 ? 2 : 4);
		}
	}
	void testInactivePacketsAndInvalidInputsConserveStateAndRandomness() {
		using namespace Reevengi::HD;
		for(uint mode=0;mode<3;++mode){YawnDamageState state;state.damageScale=.5f;YawnHit hit;hit.flags=mode==0 ? 0 : 1;hit.attackerAlive=mode!=1;if(mode==2)hit.actorY=NAN;
			CampaignRandom rng;const CampaignRandom before=rng;YawnDamageResult result;result.damage=77;
			TS_ASSERT_EQUALS(applyYawnHit(state,hit,rng,result),mode!=2);TS_ASSERT_EQUALS(state.health,3000);TS_ASSERT_EQUALS(state.damageScale,.5f);
			for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(rng.words[i],before.words[i]);TS_ASSERT_EQUALS(result.damage,mode==2 ? 77 : 0);
		}
	}
	void testSourceReactionPriorityAndHeadVoiceCooldown() {
		using namespace Reevengi::HD;
		for(uint mode=0;mode<3;++mode){YawnDamageState state;state.flags=mode==0 ? 0 : mode==1 ? 0x800 : 1;state.attackCount=0;
			YawnHit hit;hit.flags=1;hit.weapon=2;CampaignRandom rng;for(uint &word:rng.words)word=0;YawnDamageResult result;
			TS_ASSERT(applyYawnHit(state,hit,rng,result));TS_ASSERT_EQUALS(state.primary,2U);TS_ASSERT_EQUALS(state.substate,mode==0 ? 0U : mode==1 ? 3U : 2U);
			TS_ASSERT_EQUALS(result.sounds.size(),mode==0 ? 2U : 1U);TS_ASSERT_EQUALS(state.voiceClock,mode==0 ? 120 : 0);
			if(mode==0 && result.sounds.size()==2){TS_ASSERT_EQUALS(result.sounds[0].cue,47U);TS_ASSERT_EQUALS(result.sounds[0].bone,-1);TS_ASSERT_EQUALS(result.sounds[1].cue,19U);}
		}
	}
};
