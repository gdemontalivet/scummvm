/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/beebody.h"
using namespace Reevengi::HD;
class BeeBodyTestSuite:public CxxTest::TestSuite{
 class Owner:public BeeBodyOwner{
 public:
  uint actorQueries=0,pairs=0,lines=0,spheres=0,heights=0,moves=0,separations=0;
  bool sphereBound=true,firstHit=false,heightHit=false,attachedPresent=false,refusePair=false;
  uint32 attachedId=0;float reference=0;Math::Vector3d correction,requested;
  Common::Array<BeeBodyActor> entries;CollisionExtendedQuery sphereProfile;
  bool actors(uint c,uint m,uint32 self,Common::Array<BeeBodyActor>&out)override{++actorQueries;if(c!=3 || m!=6 || self!=262)return false;out=entries;return true;}
  bool actorPair(BeeBodyState&s,const BeeBodyActor&a,uint32&r)override{++pairs;if(refusePair)return false;s.pairContact=7;s.pairActor=a.identity;r=1;return true;}
  bool center(const BeeBodyState&s,Math::Vector3d&p)override{p=s.actorPosition+Math::Vector3d(0,25,0);return true;}
  bool segment(const CollisionExtendedQuery&,const Math::Vector3d&,const Math::Vector3d&to,bool&hit,Math::Vector3d&p,Math::Vector3d&n)override{hit=firstHit && !lines;++lines;p=hit ? Math::Vector3d(50,145,20):to;n=Math::Vector3d(-1,0,0);return true;}
  bool sphere(const CollisionExtendedQuery&p,const Math::Vector3d&,const Math::Vector3d&to,float radius,Math::Vector3d&out)override{++spheres;sphereProfile=p;if(!sphereBound || radius!=25)return false;out=to+correction;return true;}
  bool height(const BeeBodyState&,float y,const Math::Vector3d&p,bool&hit,float&h,Math::Vector3d&normal)override{++heights;reference=y;requested=p;hit=heightHit;h=hit ? 100:-10000;if(hit)normal=Math::Vector3d(0,1,0);return true;}
  bool attached(const BeeBodyState&,bool&present,uint32&id)override{present=attachedPresent;id=attachedId;return true;}
  bool separateOther(BeeBodyState&,uint32,const Math::Vector3d&)override{++separations;return true;}
  bool move(BeeBodyState&s,const Math::Vector3d&d)override{++moves;const float sq=d.x()*d.x()+d.y()*d.y()+d.z()*d.z();if(sq>1.1920928955078125e-7f)s.actorPosition+=d;return true;}
 };
 static BeeBodyState body(){BeeBodyState s;s.actor=262;s.queryFlags=12;s.actorPosition=Math::Vector3d(10,120,20);s.previousActorPosition=Math::Vector3d(10,100,20);s.storedCenter=Math::Vector3d(10,145,20);s.profile.filter.groupMask=s.profile.filter.bucketMask=1;s.profile.filter.triangleMask=0x100;return s;}
public:
 void testActualMappedBoneCenterUsesActorRadiusWithoutFlag10(){auto s=body();Math::Vector3d p;TS_ASSERT(sourceBeeRootBodyCenter(s,true,Math::Vector3d(8,160,22),p));TS_ASSERT_EQUALS(p.x(),8.f);TS_ASSERT_EQUALS(p.y(),145.f);TS_ASSERT_EQUALS(p.z(),22.f);s.flags|=0x10;TS_ASSERT(sourceBeeRootBodyCenter(s,true,Math::Vector3d(8,160,22),p));TS_ASSERT_EQUALS(p.y(),160.f);TS_ASSERT(sourceBeeRootBodyCenter(s,false,Math::Vector3d(),p));TS_ASSERT_EQUALS(p.x(),10.f);TS_ASSERT_EQUALS(p.y(),145.f);s.bone=0;TS_ASSERT(sourceBeeRootBodyCenter(s,true,Math::Vector3d(8,160,22),p));TS_ASSERT_EQUALS(p.x(),10.f);}
 void testAuthoredBeePairProfileStillEnumeratesPopulatedActors(){auto s=body();Owner o;for(uint i=0;i<3;++i){BeeBodyActor a;a.identity=10+i;a.queryFlags=9;a.lower=20;o.entries.push_back(a);}uint32 result=123;TS_ASSERT(queryBeeBodyActors(s,o,result));TS_ASSERT_EQUALS(o.actorQueries,1U);TS_ASSERT_EQUALS(o.pairs,0U);TS_ASSERT_EQUALS(result,0U);TS_ASSERT_EQUALS(s.pairContact,0U);}
 void testEligiblePairRequiresOwnerAndLastSourceResultWins(){auto s=body();s.lower=1;Owner o;BeeBodyActor a;a.identity=8;a.queryFlags=9;a.lower=1;o.entries.push_back(a);uint32 result=3;TS_ASSERT(queryBeeBodyActors(s,o,result));TS_ASSERT_EQUALS(o.pairs,1U);TS_ASSERT_EQUALS(result,1U);TS_ASSERT_EQUALS(s.pairActor,8U);a.identity=9;a.lower=0;o.entries.push_back(a);TS_ASSERT(queryBeeBodyActors(s,o,result));TS_ASSERT_EQUALS(result,0U);TS_ASSERT_EQUALS(s.pairActor,8U);o.refusePair=true;result=5;TS_ASSERT(!queryBeeBodyActors(s,o,result));TS_ASSERT_EQUALS(result,5U);TS_ASSERT_EQUALS(s.pairActor,8U);}
 void testSceneHeightNormalIsPublishedSeparatelyFromMovement(){auto s=body();Owner o;o.correction=Math::Vector3d(-2,0,3);o.heightHit=true;TS_ASSERT(resolveBeeBodyScene(s,o));TS_ASSERT_EQUALS(o.lines,2U);TS_ASSERT_EQUALS(o.spheres,1U);TS_ASSERT_EQUALS(o.reference,75.f);TS_ASSERT_EQUALS(o.requested.y(),120.f);TS_ASSERT_EQUALS(s.actorPosition.x(),8.f);TS_ASSERT_EQUALS(s.actorPosition.y(),100.f);TS_ASSERT_EQUALS(s.actorPosition.z(),23.f);TS_ASSERT_EQUALS(s.contactNormal.y(),1.f);TS_ASSERT_EQUALS(s.resolvedDelta.y(),0.f);TS_ASSERT_DELTA(s.movementDirection.x(),-2.f/sqrtf(13.f),.000001f);TS_ASSERT_EQUALS(o.sphereProfile.filter.triangleMask,0x6100U);TS_ASSERT_EQUALS(s.profile.filter.triangleMask,0x100U);}
 void testHeightMissCannotInventGroundAndUsesAscendingReference(){auto s=body();s.previousActorPosition.y()=140;Owner o;TS_ASSERT(resolveBeeBodyScene(s,o));TS_ASSERT_EQUALS(o.reference,165.f);TS_ASSERT_EQUALS(s.actorPosition.y(),120.f);TS_ASSERT_EQUALS(s.contactNormal.y(),0.f);TS_ASSERT_EQUALS(s.movementDirection.x(),0.f);}
 void testOriginalLineSphereLineOrderAndFlagGate(){auto s=body();Owner o;o.firstHit=true;Math::Vector3d target(10,145,20);TS_ASSERT(sweepBeeBody(s,o,s.storedCenter,target));TS_ASSERT_EQUALS(target.x(),25.f);TS_ASSERT_EQUALS(o.lines,2U);s.flags=0;Owner p;target=Math::Vector3d(10,145,20);TS_ASSERT(sweepBeeBody(s,p,s.storedCenter,target));TS_ASSERT_EQUALS(p.lines,0U);TS_ASSERT_EQUALS(p.spheres,1U);}
 void testMissingSphereOwnerRefusesWithoutPublishingClear(){auto s=body();s.contactNormal=Math::Vector3d(1,2,3);Owner o;o.sphereBound=false;TS_ASSERT(!resolveBeeBodyScene(s,o));TS_ASSERT_EQUALS(s.actorPosition.y(),120.f);TS_ASSERT_EQUALS(s.contactNormal.y(),2.f);TS_ASSERT_EQUALS(o.heights,0U);TS_ASSERT_EQUALS(o.moves,0U);}
 void testAttachedActorSeparationRequiresResolvedOwner(){auto s=body();Owner o;o.attachedPresent=true;o.attachedId=99;TS_ASSERT(resolveBeeBodyScene(s,o));TS_ASSERT_EQUALS(o.separations,1U);TS_ASSERT(s.attachedActorPresent);TS_ASSERT_EQUALS(s.attachedActor,99U);o.attachedId=262;TS_ASSERT(resolveBeeBodyScene(s,o));TS_ASSERT_EQUALS(o.separations,1U);}
 void testDisabledSceneAndActorQueriesPreserveNormal(){auto s=body();s.queryFlags=0;s.contactNormal=Math::Vector3d(2,3,4);Owner o;TS_ASSERT(resolveBeeBodyScene(s,o));TS_ASSERT_EQUALS(o.lines,0U);TS_ASSERT_EQUALS(s.contactNormal.y(),3.f);uint32 result=9;TS_ASSERT(queryBeeBodyActors(s,o,result));TS_ASSERT_EQUALS(o.actorQueries,0U);TS_ASSERT_EQUALS(result,0U);}
};
