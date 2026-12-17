/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/movableboxactors.h"
#include "common/array.h"
#include "common/str.h"
#include <limits>
using namespace Reevengi::HD;
class MovableBoxActorsTestSuite:public CxxTest::TestSuite {
public:
 static MovableBoxActorGeometry rectangle(float x,float z){MovableBoxActorGeometry g;g.box.halfX=x;g.box.halfZ=z;g.box.halfY=10;return g;}
 void testBoxesUseActualShapeAndOriginalPackedTrigAtTheBoundary(){
  auto a=rectangle(10,10),b=a;bool hit=false;
  b.position.x()=19.999f;TS_ASSERT(intersectOriginalMovableBoxes(a,b,hit));TS_ASSERT(hit);
  // C00970's packed cos(pi/2) polynomial slightly contracts these authored
  // ten-unit corners. A nominal root spacing20 is not exact quad contact.
  b.position.x()=20;TS_ASSERT(intersectOriginalMovableBoxes(a,b,hit));TS_ASSERT(!hit);
  b.position.x()=20.001f;TS_ASSERT(intersectOriginalMovableBoxes(a,b,hit));TS_ASSERT(!hit);
  b.position=Math::Vector3d(5,0,5);TS_ASSERT(intersectOriginalMovableBoxes(a,b,hit));TS_ASSERT(hit);
 }
 void testOriginalVertexOnlyRuleDoesNotBecomeGenericSatIntersection(){
  auto a=rectangle(10,1),b=rectangle(1,10);bool hit=true;
  TS_ASSERT(intersectOriginalMovableBoxes(a,b,hit));TS_ASSERT(!hit);
 }
 void testActorRootFloorBandsGateOverlappingContours(){
  auto a=rectangle(10,10),b=a;bool hit=true;b.position.y()=50;
  TS_ASSERT(intersectOriginalMovableBoxes(a,b,hit));TS_ASSERT(!hit);
  b.position.y()=1;TS_ASSERT(intersectOriginalMovableBoxes(a,b,hit));TS_ASSERT(hit);
 }
 void testInvalidActualTransformRefusesAndPreservesResult(){
  auto a=rectangle(10,10),b=a;bool hit=true;b.angles.x()=std::numeric_limits<float>::quiet_NaN();
  TS_ASSERT(!intersectOriginalMovableBoxes(a,b,hit));TS_ASSERT(hit);
 }
 void testPlayerContactProducesTheOriginalFaceAndRootCorrection(){
  const auto box=rectangle(10,10);PlayerBoxContact contact;
  const Math::Vector3d points[]={Math::Vector3d(35,0,0),Math::Vector3d(0,0,35),Math::Vector3d(-35,0,0),Math::Vector3d(0,0,-35)};
  const Math::Vector3d corrections[]={Math::Vector3d(5,0,0),Math::Vector3d(0,0,5),Math::Vector3d(-5,0,0),Math::Vector3d(0,0,-5)};
  for(uint i=0;i<4;++i){TS_ASSERT(queryOriginalPlayerBoxContact(points[i],points[i],30,box,0,contact));TS_ASSERT_EQUALS(contact.direction,i+1);TS_ASSERT_EQUALS(contact.delta,corrections[i]);TS_ASSERT_EQUALS(contact.deltaW,0.f);}
 }
 void testPlayerSweptMidpointIsTestedWithoutInventingAProximityContact(){
  const auto box=rectangle(10,10);PlayerBoxContact contact;
  TS_ASSERT(queryOriginalPlayerBoxContact(Math::Vector3d(-100,0,0),Math::Vector3d(100,0,0),30,box,0,contact));
  //46E1E0 admits the midpoint, then selects the nearest face using the
  //CURRENT center. It does not clamp along the direction of travel.
  TS_ASSERT_EQUALS(contact.direction,4U);TS_ASSERT_EQUALS(contact.delta,Math::Vector3d(0,0,-40));
  TS_ASSERT(queryOriginalPlayerBoxContact(Math::Vector3d(100,0,100),Math::Vector3d(100,0,0),30,box,0,contact));TS_ASSERT_EQUALS(contact.direction,0U);TS_ASSERT_EQUALS(contact.delta,Math::Vector3d());
 }
 void testPlayerContactUsesCurrentRootFloorAndIndependentYawRead(){
  auto box=rectangle(10,20);PlayerBoxContact contact;const Math::Vector3d point(35,0,0);
  TS_ASSERT(queryOriginalPlayerBoxContact(point,point,30,box,0,contact));TS_ASSERT_EQUALS(contact.delta.x(),5.f);
  TS_ASSERT(queryOriginalPlayerBoxContact(point,point,30,box,1.5707963705f,contact));TS_ASSERT_EQUALS(contact.delta.x(),15.f);
  TS_ASSERT(queryOriginalPlayerBoxContact(Math::Vector3d(),Math::Vector3d(0,50,0),30,box,0,contact));TS_ASSERT_EQUALS(contact.direction,0U);
  contact.direction=99;contact.delta=Math::Vector3d(1,2,3);box.angles.x()=std::numeric_limits<float>::quiet_NaN();
  TS_ASSERT(!queryOriginalPlayerBoxContact(point,point,30,box,0,contact));TS_ASSERT_EQUALS(contact.direction,99U);TS_ASSERT_EQUALS(contact.delta,Math::Vector3d(1,2,3));
 }
 struct Host:MovableBoxActorsHost {
  struct Candidate{MovableBoxActorReference ref;uint32 first=9,second=9;bool hit=false;};
  MovableBoxActorReference owner;Common::Array<Candidate> candidates;uint32 ownerFlags=8;uint index=0,read=0,queries=0;
  bool present=true,available=true;Common::String trace;
  Host(){owner.actor=this;owner.shapeFlags=3;owner.geometry.box.halfZ=20;}
  bool currentBoxOwner(MovableBoxActorReference*&o)override{o=present?&owner:nullptr;return available;}
  bool boxActorQueryFlags(const MovableBoxActorReference&a,uint32&out)override{
   if(a.actor==owner.actor){trace+='O';out=ownerFlags;}else{trace+='F';out=read++?candidates[index].second:candidates[index].first;}return true;
  }
  bool beginOtherBoxes(const MovableBoxActorReference&)override{trace+='I';index=read=0;return true;}
  bool currentOtherBox(MovableBoxActorReference*&o)override{o=index<candidates.size()?&candidates[index].ref:nullptr;return true;}
  bool nextOtherBox()override{trace+='N';++index;read=0;return true;}
  bool otherBoxesIntersect(const MovableBoxActorReference&,const MovableBoxActorReference&,bool&hit)override{trace+='Q';++queries;hit=candidates[index].hit;return true;}
  void add(uint32 first,uint32 second,uint16 shape,float radius,bool hit){Candidate c;c.ref.actor=reinterpret_cast<void*>(uintptr_t(candidates.size()+1));c.ref.shapeFlags=shape;c.ref.geometry.box.halfZ=radius;c.first=first;c.second=second;c.hit=hit;candidates.push_back(c);}
 };
 void testActualOwnerQueryBitsRadiiAndBoxModeControlTraversal(){
  Host h;h.add(0,9,3,20,true);h.add(9,9,1,20,true);h.add(9,9,3,0,true);h.add(9,9,3,20,false);uint32 result=99;
  TS_ASSERT(queryOriginalMovableBoxActors(h,result));TS_ASSERT_EQUALS(result,0U);TS_ASSERT_EQUALS(h.queries,1U);TS_ASSERT_EQUALS(h.index,4U);
  Host missing;missing.available=false;result=99;TS_ASSERT(!queryOriginalMovableBoxActors(missing,result));TS_ASSERT_EQUALS(result,99U);
 }
 void testFirstRealHitStopsBeforeAnotherRegisteredActor(){
  Host h;h.add(9,9,3,20,true);h.add(9,9,3,20,true);uint32 result=0;
  TS_ASSERT(queryOriginalMovableBoxActors(h,result));TS_ASSERT_EQUALS(result,1U);TS_ASSERT_EQUALS(h.trace,"OIFOFQ");TS_ASSERT_EQUALS(h.queries,1U);TS_ASSERT_EQUALS(h.index,0U);
 }
};
