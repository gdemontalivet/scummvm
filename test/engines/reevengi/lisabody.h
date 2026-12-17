/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/lisabodyqueries.h"
#include "engines/reevengi/hd/lisabodypair.h"
#include "engines/reevengi/hd/lisabodyframe.h"
using namespace Reevengi::HD;
class LisaBodyTestSuite:public CxxTest::TestSuite{
 class Ground:public LisaGroundHost{public:uint floors=0,moves=0,spheres=0;bool sphereBound=true,floorHit=false;float height=0;Math::Vector3d bonePoint=Math::Vector3d(5,100,6);
  bool bone(uint16,bool&mapped,Math::Vector3d&p)override{mapped=true;p=bonePoint;return true;}
  bool segment(const CollisionExtendedQuery&,const Math::Vector3d&,const Math::Vector3d&b,bool&hit,Math::Vector3d&p,Math::Vector3d&n)override{hit=false;p=b;n=Math::Vector3d();return true;}
  bool sphere(const CollisionExtendedQuery&p,const Math::Vector3d&,const Math::Vector3d&b,float radius,Math::Vector3d&out)override{++spheres;if(!sphereBound||p.filter.triangleMask!=0x6200||radius!=35)return false;out=b;return true;}
  bool floor(const CollisionExtendedQuery&p,const Math::Vector3d&,const Math::Vector3d&,LisaGroundHit&hit)override{++floors;if(p.filter.triangleMask!=0x8200||p.filter.groupMask!=1||p.filter.bucketMask!=1||!p.c8)return false;hit.classification=floorHit?2:0;hit.point=Math::Vector3d(0,height,0);hit.normal=Math::Vector3d(0,1,0);hit.category=0x1234;return true;}
  bool attached(uint32,uint32,LisaBodyAttached&a)override{a.present=false;return true;}
  bool move(LisaGroundState&s,const Math::Vector3d&d)override{++moves;s.position+=d;return true;}
  bool defer(uint32,const Math::Vector3d&)override{return false;}
 };
 class Pair:public LisaPairHost{public:LisaPairActor*a=nullptr,*b=nullptr;uint bones=0,moves=0,deferred=0,yawReads=0,attachedReads=0;Math::Vector3d queued;
  bool yawAvailable=false,eulerAvailable=false,attachmentAvailable=false,attachmentPresent=false;uint32 attachmentActor=300;float yaw=0;Common::String anglesTrace;
  bool bone(uint32 actor,uint16,bool&mapped,Math::Vector3d&p)override{++bones;mapped=true;p=actor==a->body.actor?a->body.position:b->body.position;return true;}
  bool attached(uint32,uint32,LisaBodyAttached&out)override{++attachedReads;out.present=attachmentPresent;out.identity=attachmentActor;return attachmentAvailable;}
  bool moveOwn(LisaGroundState&s,const Math::Vector3d&d)override{++moves;s.position+=d;return true;}
  bool defer(uint32,const Math::Vector3d&d)override{++deferred;queued=d;return true;}
  bool boxYaw(uint32 actor,float&out)override{++yawReads;anglesTrace+=actor==a->body.actor?'1':'3';out=yaw;return yawAvailable;}
  bool boxEuler(uint32 actor,Math::Vector3d&out)override{anglesTrace+=actor==a->body.actor?'2':'4';out=actor==a->body.actor?a->body.angles:b->body.angles;return eulerAvailable;}
 };
 static LisaGroundState body(){LisaGroundState s;s.bound=true;s.actor=1;s.queryFlags=12;s.profile=sourceLisaInitializedBodyProfile();s.normal=Math::Vector3d(1,2,3);s.category=7;s.floorClass=9;return s;}
 static LisaPairActor pair(uint id,uint priority,const Math::Vector3d&p){LisaPairActor a;a.body=body();a.body.actor=id;a.body.queryFlags=13;a.body.position=p;a.body.root.offset=Math::Vector3d();a.addressOrder=id;a.packedCategory=priority<<3;return a;}
 class CommonFrame:public LisaBodyCommonHost{public:uint calls=0;bool available=true,present=true;bool actorBaseBone(byte,Math::Vector3d&p,bool&mapped)override{calls=calls*10+1;mapped=true;p=Math::Vector3d(4,5,6);return true;}bool playerPosition(bool&has,Math::Vector3d&p)override{calls=calls*10+2;has=present;p=Math::Vector3d(3,100,4);return available;}};
public:
 void testMovementGateConsumesOnlyForcedBitAndUsesStrictSquaredThreshold(){
  Common::String e;bool changed=false;uint32 flags=0x50;
  TS_ASSERT(sourceLisaMoved681390(Math::Vector3d(),Math::Vector3d(),flags,changed,e));TS_ASSERT(changed);TS_ASSERT_EQUALS(flags,0x40U);
  TS_ASSERT(sourceLisaMoved681390(Math::Vector3d(),Math::Vector3d(),flags,changed,e));TS_ASSERT(!changed);
  TS_ASSERT(sourceLisaMoved681390(Math::Vector3d(.0001f,0,0),Math::Vector3d(),flags,changed,e));TS_ASSERT(!changed);
  TS_ASSERT(sourceLisaMoved681390(Math::Vector3d(0,.001f,0),Math::Vector3d(),flags,changed,e));TS_ASSERT(changed);TS_ASSERT_EQUALS(flags,0x40U);
 }
 void testActualLisaInitializerUsesEnemyProfileAndMappedRadius(){Ground h;LisaGroundState s;Common::String e;TS_ASSERT(initializeLisaGroundState(s,1,12,Math::Vector3d(10,0,20),Math::Vector3d(),kSourceLegacyPacked,h,e));TS_ASSERT_EQUALS(s.profile.filter.triangleMask,0x200U);TS_ASSERT_EQUALS(s.profile.filter.groupMask,1U);TS_ASSERT_EQUALS(s.profile.filter.bucketMask,1U);TS_ASSERT_EQUALS(s.profile.filter.options,15U);TS_ASSERT(s.profile.c8&&s.profile.c9);TS_ASSERT_EQUALS(s.root.offset,Math::Vector3d(0,-100,30));TS_ASSERT_EQUALS(s.root.radius,35.f);TS_ASSERT_EQUALS(s.root.lower,35.f);TS_ASSERT_EQUALS(s.root.storedCenter,Math::Vector3d(5,35,36));}
 void testBodySkipClearsOnly100WithoutInvokingGeometry(){auto s=body();s.flags1684=0x120;Ground h;Common::String e;TS_ASSERT(resolveLisaBodySkipOwner(s,h,e));TS_ASSERT_EQUALS(s.flags1684,0x20U);TS_ASSERT_EQUALS(h.spheres,0U);TS_ASSERT_EQUALS(h.floors,0U);}
 void testGroundMissPreservesNormalCategoryAndPublishesMiss(){auto s=body();Ground h;Common::String e;uint32 r=99;TS_ASSERT(resolveLisaGroundContact(s,h,r,e));TS_ASSERT_EQUALS(s.normal,Math::Vector3d(1,2,3));TS_ASSERT_EQUALS(s.category,7U);TS_ASSERT_EQUALS(s.floorClass,0U);TS_ASSERT_EQUALS(s.facingNormal,3.f);TS_ASSERT_EQUALS(r,0U);}
 void testStrict100VerticalSnapStillPublishesNormal(){auto s=body();Ground h;h.floorHit=true;h.height=100;Common::String e;uint32 r;TS_ASSERT(resolveLisaGroundContact(s,h,r,e));TS_ASSERT_EQUALS(s.position.y(),0.f);TS_ASSERT_EQUALS(s.normal,Math::Vector3d(0,1,0));TS_ASSERT_EQUALS(s.category,0x1234U);h.height=99;TS_ASSERT(resolveLisaGroundContact(s,h,r,e));TS_ASSERT_EQUALS(s.position.y(),99.f);}
 void testFlag4SkipsFloorWithoutInventingContact(){auto s=body();s.root.flags|=4;Ground h;Common::String e;uint32 r;TS_ASSERT(resolveLisaGroundContact(s,h,r,e));TS_ASSERT_EQUALS(h.floors,0U);TS_ASSERT_EQUALS(s.floorClass,9U);TS_ASSERT_EQUALS(s.category,7U);}
 void testUnboundSphereRefusesWithoutPublishingLocalBody(){auto s=body(),before=s;Ground h;h.sphereBound=false;Common::String e;uint32 r=99;TS_ASSERT(!resolveLisaGroundContact(s,h,r,e));TS_ASSERT_EQUALS(s.position,before.position);TS_ASSERT_EQUALS(s.normal,before.normal);TS_ASSERT_EQUALS(s.floorClass,before.floorClass);TS_ASSERT_EQUALS(r,99U);TS_ASSERT_EQUALS(h.moves,0U);}
 void testPhysicalCachedBonesMoveWithW1AndActorHome(){LisaBodyMoveState s;s.position=Math::Vector3d(1,2,3);s.home10C0=Math::Vector3d(9,9,9);s.flags1440=2;s.currentBonePoints.push_back(Math::Vector4d(10,20,30,.5));TS_ASSERT(moveLisaBodyCachedWorld(s,Math::Vector3d(1,0,-2),false));TS_ASSERT_EQUALS(s.position,Math::Vector3d(2,2,1));TS_ASSERT_EQUALS(s.home10C0,s.position);TS_ASSERT_EQUALS(s.flags1440,0x42U);TS_ASSERT_EQUALS(s.currentBonePoints[0],Math::Vector4d(11,20,28,1));}
 void testTinyMovementPreservesHomeAndPhysicalCache(){LisaBodyMoveState s;s.home10C0=Math::Vector3d(9,9,9);s.currentBonePoints.push_back(Math::Vector4d(10,20,30,.5));TS_ASSERT(moveLisaBodyCachedWorld(s,Math::Vector3d(.0001,0,0),false));TS_ASSERT_EQUALS(s.home10C0,Math::Vector3d(9,9,9));TS_ASSERT_EQUALS(s.flags1440,0U);TS_ASSERT_EQUALS(s.currentBonePoints[0].w(),.5f);}
 void testCacheOnlyMovementDoesNotMoveActorPosition(){LisaBodyMoveState s;s.position=Math::Vector3d(1,2,3);s.currentBonePoints.push_back(Math::Vector4d(10,20,30,0));TS_ASSERT(moveLisaBodyCachedWorld(s,Math::Vector3d(1,0,0),true));TS_ASSERT_EQUALS(s.position,Math::Vector3d(1,2,3));TS_ASSERT_EQUALS(s.home10C0,s.position);TS_ASSERT_EQUALS(s.currentBonePoints[0].x(),11.f);}
 void testPrioritySuppressesOtherMovementButStillSeparatesSelf(){auto a=pair(100,2,Math::Vector3d()),b=pair(200,1,Math::Vector3d(10,0,0));a.body.root.lower=35;b.body.root.lower=25;Pair h;h.a=&a;h.b=&b;Common::String e;uint32 r;TS_ASSERT(resolveLisaCirclePair(a,b,h,r,e));TS_ASSERT_EQUALS(r,1U);TS_ASSERT_EQUALS(a.body.position.x(),-50.f);TS_ASSERT_EQUALS(h.deferred,0U);}
 void testImmovableSelfDefersFullCorrectionToOther(){auto a=pair(100,1,Math::Vector3d()),b=pair(200,2,Math::Vector3d(10,0,0));a.body.root.lower=35;b.body.root.lower=25;a.body.root.flags|=8;Pair h;h.a=&a;h.b=&b;Common::String e;uint32 r;TS_ASSERT(resolveLisaCirclePair(a,b,h,r,e));TS_ASSERT_EQUALS(h.moves,0U);TS_ASSERT_EQUALS(h.deferred,1U);TS_ASSERT_EQUALS(h.queued.x(),50.f);}
 void testAdmittedBoxContactRequiresItsActualYawAndIdentityBeforeMovement(){auto a=pair(100,1,Math::Vector3d()),b=pair(200,2,Math::Vector3d(10,0,0));b.body.root.flags|=2;Pair h;h.a=&a;h.b=&b;Common::String e;uint32 r=55;TS_ASSERT(!resolveOriginalBodyPair(a,b,h,r,e));TS_ASSERT_EQUALS(r,55U);TS_ASSERT_EQUALS(h.bones,1U);TS_ASSERT_EQUALS(h.moves,0U);TS_ASSERT_EQUALS(h.deferred,0U);h.yawAvailable=true;TS_ASSERT(!resolveOriginalBodyPair(a,b,h,r,e));TS_ASSERT_EQUALS(h.moves,0U);}
 void testRealBoxContactPublishesSideAndGenerationAfterPhysicalCorrection(){
  auto a=pair(100,1,Math::Vector3d(35,0,0)),b=pair(200,2,Math::Vector3d());
  a.body.root.radius=30;a.body.root.storedCenter=a.body.position;b.body.root.flags=3;b.body.root.radius=b.body.root.lower=10;
  b.identityBound=true;b.identityLow=0xa0;b.identityHigh=0x12340000;
  Pair h;h.a=&a;h.b=&b;h.yawAvailable=h.attachmentAvailable=true;Common::String e;uint32 r=55;
  TS_ASSERT(resolveOriginalBodyPair(a,b,h,r,e));TS_ASSERT_EQUALS(r,1U);TS_ASSERT_EQUALS(a.body.position,Math::Vector3d(40,0,0));
  TS_ASSERT_EQUALS(a.body.pairContact11B0,1U);TS_ASSERT_EQUALS(a.body.pairLow11B4,0xa0U);TS_ASSERT_EQUALS(a.body.pairHigh11B8,0x12340000U);
  TS_ASSERT_EQUALS(h.yawReads,1U);TS_ASSERT_EQUALS(h.attachedReads,1U);TS_ASSERT_EQUALS(h.moves,1U);TS_ASSERT_EQUALS(h.deferred,0U);
 }
 void testBoxContactDefersTheSameDeltaToAnActuallyResolvedAttachment(){
  auto a=pair(100,1,Math::Vector3d(35,0,0)),b=pair(200,2,Math::Vector3d());a.body.root.radius=30;b.body.root.flags=3;b.body.root.radius=b.body.root.lower=10;b.identityBound=true;
  Pair h;h.a=&a;h.b=&b;h.yawAvailable=h.attachmentAvailable=h.attachmentPresent=true;Common::String e;uint32 r=55;
  TS_ASSERT(resolveOriginalBodyPair(a,b,h,r,e));TS_ASSERT_EQUALS(h.deferred,1U);TS_ASSERT_EQUALS(h.queued,Math::Vector3d(5,0,0));
 }
 void testBoxAgainstNonboxIsAValidMissAndDoesNotAcquireBones(){
  auto a=pair(100,1,Math::Vector3d()),b=pair(200,2,Math::Vector3d());a.body.root.flags|=2;Pair h;h.a=&a;h.b=&b;Common::String e;uint32 r=55;
  TS_ASSERT(resolveOriginalBodyPair(a,b,h,r,e));TS_ASSERT_EQUALS(r,0U);TS_ASSERT_EQUALS(h.bones,0U);TS_ASSERT_EQUALS(h.moves,0U);
  b.body.root.flags|=2;r=55;TS_ASSERT(!resolveOriginalBodyPair(a,b,h,r,e));TS_ASSERT_EQUALS(r,55U);TS_ASSERT_EQUALS(h.moves,0U);
 }
 void testMovingBoxSeparationUsesActualPreviousRootAndIndependentEulerReads(){
  auto a=pair(100,1,Math::Vector3d()),b=pair(200,2,Math::Vector3d(10,0,0));
  for(auto*p:{&a,&b}){p->body.root.flags=3;p->body.root.radius=p->body.root.lower=10;}
  a.previousRootBound=true;a.previousRoot=Math::Vector3d(-1,0,0);a.body.pairContact11B0=99;
  Pair h;h.a=&a;h.b=&b;h.yawAvailable=h.eulerAvailable=true;Common::String e;uint32 r=55;
  TS_ASSERT(resolveOriginalBodyPair(a,b,h,r,e));TS_ASSERT_EQUALS(r,1U);TS_ASSERT_DELTA(a.body.position.x(),-10.1f,.00001f);
  TS_ASSERT_EQUALS(h.anglesTrace,"1234");TS_ASSERT_EQUALS(h.moves,1U);TS_ASSERT_EQUALS(h.deferred,0U);TS_ASSERT_EQUALS(a.body.pairContact11B0,99U);
 }
 void testImmovableBoxCanQueueOtherSeparationWhileReturningZero(){
  auto a=pair(100,1,Math::Vector3d()),b=pair(200,2,Math::Vector3d(10,0,0));
  for(auto*p:{&a,&b}){p->body.root.flags=3;p->body.root.radius=p->body.root.lower=10;}
  a.body.root.flags|=8;a.previousRootBound=true;a.previousRoot=Math::Vector3d(-1,0,0);
  Pair h;h.a=&a;h.b=&b;h.yawAvailable=h.eulerAvailable=true;Common::String e;uint32 r=55;
  TS_ASSERT(resolveOriginalBodyPair(a,b,h,r,e));TS_ASSERT_EQUALS(r,0U);TS_ASSERT_EQUALS(a.body.position,Math::Vector3d());
  TS_ASSERT_EQUALS(h.moves,0U);TS_ASSERT_EQUALS(h.deferred,1U);TS_ASSERT_DELTA(h.queued.x(),10.1f,.00001f);
 }
 void testExactHeightBiasAndUnknownAreaRefusal(){int32 band=55;TS_ASSERT(sourceLisaHeightBand(Math::Vector3d(0,-50,0),band));TS_ASSERT_EQUALS(band,0);TS_ASSERT(sourceLisaHeightBand(Math::Vector3d(0,43.75,0),band));TS_ASSERT_EQUALS(band,1);bool inside=true;TS_ASSERT(!sourceLisaArea(0,Math::Vector3d(),inside));TS_ASSERT(inside);}
 void testNegativeAndImmediateBodyRefreshKeepFieldsDistinct(){YawnBodyDimensions s;TS_ASSERT(refreshLisaBodyDimensions(s,35,20,-5));TS_ASSERT_EQUALS(s.radius,10.f);TS_ASSERT_EQUALS(s.offset,10.f);TS_ASSERT_EQUALS(s.targetRadius,35.f);TS_ASSERT_EQUALS(s.targetOffset,20.f);TS_ASSERT_EQUALS(s.updates,5);TS_ASSERT(refreshLisaBodyDimensions(s,25,0,0));TS_ASSERT_EQUALS(s.radius,25.f);TS_ASSERT_EQUALS(s.offset,0.f);TS_ASSERT_EQUALS(s.updates,0);}
 void testCommonFrameOrdersAnchorsBeforePlayerAndPreservesBodyInterpolation(){LisaBodyCommonFrame s;s.base.boneIds[0]=8;s.base.boneIds[1]=13;s.base.body=sourceLisaInitializedBodyDimensions();s.timer13E0=10;s.units=3;CommonFrame h;Common::String e;TS_ASSERT(advanceLisaBodyCommonFrame(s,h,e));TS_ASSERT_EQUALS(h.calls,112U);TS_ASSERT_EQUALS(s.distanceSquared1584,25.f);TS_ASSERT_EQUALS(s.distance1588,5.f);TS_ASSERT_EQUALS(s.timer13E0,7.f);TS_ASSERT_EQUALS(s.base.body.updates,5);TS_ASSERT_EQUALS(s.base.body.radius,35.f);}
 void testCommonTimerStrict18000SentinelDoesNotDecrease(){float t=18000;TS_ASSERT(advanceSourceBodyTimer(t,10));TS_ASSERT_EQUALS(t,18000.f);t=17999;TS_ASSERT(advanceSourceBodyTimer(t,10));TS_ASSERT_EQUALS(t,17989.f);t=1;TS_ASSERT(advanceSourceBodyTimer(t,3));TS_ASSERT_EQUALS(t,0.f);}
 void testAbsentPlayerKeepsCachedDistanceAndStillTicksTimer(){LisaBodyCommonFrame s;s.distanceSquared1584=11;s.distance1588=12;s.timer13E0=10;CommonFrame h;h.present=false;Common::String e;TS_ASSERT(advanceLisaBodyCommonFrame(s,h,e));TS_ASSERT_EQUALS(s.distanceSquared1584,11.f);TS_ASSERT_EQUALS(s.distance1588,12.f);TS_ASSERT_EQUALS(s.timer13E0,9.f);}
 void testUnboundPlayerLookupDoesNotPublishPartiallyUpdatedAnchors(){LisaBodyCommonFrame s;s.base.boneIds[0]=8;CommonFrame h;h.available=false;Common::String e;TS_ASSERT(!advanceLisaBodyCommonFrame(s,h,e));TS_ASSERT_EQUALS(h.calls,12U);TS_ASSERT_EQUALS(s.base.points[0],Math::Vector4d());}
};
