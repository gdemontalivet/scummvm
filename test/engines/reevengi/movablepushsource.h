/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/movablepushsource.h"
#include "common/str.h"
class HDMovablePushSourceTestSuite:public CxxTest::TestSuite {
 struct Host:Reevengi::HD::MovablePushAdmissionHost {
  Common::String trace;bool obstacle=false,lateral=true,contacts=true;uint calls=0;float pending=99;
  Math::Vector3d queried;uint direction=0,category=0,identity=0;
  bool query471c20(const Reevengi::HD::MovablePushActor &a){trace+='A';queried=a.position;++calls;return obstacle;}
  bool query471b10(const Reevengi::HD::MovablePushActor &a){trace+='B';queried=a.position;return false;}
  bool lateralFacing68dfa0(uint32){trace+='L';return lateral;}
  bool actorContacts68ccc0(uint32){trace+='C';return contacts;}
  void requestPlayerYaw(float delta){trace+='Y';pending=delta;}
  void enterPlayerPush(uint32 d,uint32 c,uint32 i){trace+='P';direction=d;category=c;identity=i;}
 };
 void setup(Reevengi::HD::MovablePushActor &a,Reevengi::HD::MovablePushPlayer &p){
  a.units=1;a.category=0xa0;a.identity=0xf1234567;p.contactCategory=a.category;p.contactVersion=int16(0xf123);p.contactDirection=4;p.yaw=.2f;
 }
public:
 void testResidenceBodyConstructorsUseSourceShapesRatherThanRenderBounds(){
  using namespace Reevengi::HD;MovablePushBox a,b;
  TS_ASSERT(originalResidenceBookcaseBox(0x3a,a));TS_ASSERT(originalResidenceBookcaseBox(0x3b,b));
  TS_ASSERT_EQUALS(a.center,Math::Vector3d(13.699999809265137f,96.0999984741211f,30.399999618530273f));
  TS_ASSERT_EQUALS(a.halfX,52.900001525878906f);TS_ASSERT_EQUALS(a.halfZ,32.5f);TS_ASSERT_EQUALS(a.halfY,93.69999694824219f);
  TS_ASSERT_EQUALS(b.center,Math::Vector3d(.30000001192092896f,103.30000305175781f,33.099998474121094f));
  TS_ASSERT_EQUALS(b.halfX,70.5f);TS_ASSERT_EQUALS(b.halfZ,32.599998474121094f);TS_ASSERT_EQUALS(b.halfY,101.4000015258789f);
  const auto saved=a;TS_ASSERT(!originalResidenceBookcaseBox(0x38,a));TS_ASSERT_EQUALS(a.center,saved.center);TS_ASSERT_EQUALS(a.halfX,saved.halfX);
 }
 void testControllerDetectsPhysicsMovementAndPreservesItsPreviousRoot(){
  using namespace Reevengi::HD;MovablePushActor a;a.position=Math::Vector3d(100,0,-200);a.flags=0xffffffff;a.controller=0;a.dwell=8;
  auto step=prepareOriginalMovableController(a,a.position);TS_ASSERT_EQUALS(a.flags,0xfffffeffU);TS_ASSERT_EQUALS(a.controller,1U);TS_ASSERT_EQUALS(a.dwell,0.f);TS_ASSERT_EQUALS(step.dispatch,kMovableNoDispatch);TS_ASSERT_EQUALS(step.queryPreviousPosition,a.position);TS_ASSERT_EQUALS(step.queryPreviousW,0.f);
  step=prepareOriginalMovableController(a,Math::Vector3d(100,0,-201));TS_ASSERT_EQUALS(a.flags,0xffffffffU);TS_ASSERT_EQUALS(step.dispatch,kMovableAdmission);TS_ASSERT_EQUALS(step.queryPreviousPosition,Math::Vector3d(100,0,-201));
  a.controller=2;step=prepareOriginalMovableController(a,a.position);TS_ASSERT_EQUALS(step.dispatch,kMovablePushing);TS_ASSERT_EQUALS(a.flags,0xfffffeffU);
  a.controller=99;step=prepareOriginalMovableController(a,a.position);TS_ASSERT_EQUALS(step.dispatch,kMovableNoDispatch);TS_ASSERT_EQUALS(a.controller,99U);
 }
 void testStoredContactRequiresCategoryAndSignedHighVersionNotAProximityGuess(){
  using namespace Reevengi::HD;MovablePushActor a;MovablePushPlayer p;setup(a,p);TS_ASSERT_EQUALS(storedMovableContact(a,p),4U);
  a.identity^=0xffff;TS_ASSERT_EQUALS(storedMovableContact(a,p),4U);++p.contactVersion;TS_ASSERT_EQUALS(storedMovableContact(a,p),0U);
  --p.contactVersion;++p.contactCategory;TS_ASSERT_EQUALS(storedMovableContact(a,p),0U);--p.contactCategory;p.present=false;TS_ASSERT_EQUALS(storedMovableContact(a,p),0U);
 }
 void testBodyYawQuadrantAndLateralGatesPreserveSourceInclusiveEdges(){
  using namespace Reevengi::HD;
  TS_ASSERT_EQUALS(originalMovableYawQuadrant(.7853981852531433f),0U);TS_ASSERT_EQUALS(originalMovableYawQuadrant(.7853983f),1U);
  TS_ASSERT_EQUALS(originalMovableYawQuadrant(-.7853981852531433f),0U);TS_ASSERT_EQUALS(originalMovableYawQuadrant(-.7853983f),3U);
  TS_ASSERT_EQUALS(originalMovableYawQuadrant(2.356194496154785f),1U);TS_ASSERT_EQUALS(originalMovableYawQuadrant(2.356195f),2U);
  const MovablePushBox b=originalR20cStatueBox();const Math::Vector3d center(0,400,0);
  TS_ASSERT(originalMovableLateralFacing(4,true,center,b,0,Math::Vector3d(b.halfX+b.halfZ,0,10000),.7853981852531433f));
  TS_ASSERT(!originalMovableLateralFacing(4,true,center,b,0,Math::Vector3d(b.halfX+b.halfZ+.001f,0,0),0));
  TS_ASSERT(originalMovableLateralFacing(1,true,center,b,0,Math::Vector3d(10000,0,b.halfZ*2),-1.57079637f));
  TS_ASSERT(!originalMovableLateralFacing(1,true,center,b,1.57079637f,Math::Vector3d(10000,0,b.halfX+b.halfZ+.001f),-1.57079637f));
 }
 void testProbeTemporarilyMovesActualRootAndAlwaysRestoresXYZAndClearsW(){
  using namespace Reevengi::HD;MovablePushActor a;MovablePushPlayer p;setup(a,p);a.position=Math::Vector3d(10,400,20);a.positionW=7;Host h;
  TS_ASSERT(originalMovableStepProbe(a,3,p,2,12,h));TS_ASSERT_EQUALS(h.queried,Math::Vector3d(12,400,20));TS_ASSERT_EQUALS(h.trace,"AB");TS_ASSERT_EQUALS(a.position,Math::Vector3d(10,400,20));TS_ASSERT_EQUALS(a.positionW,0);
  h=Host();h.obstacle=true;TS_ASSERT(!originalMovableStepProbe(a,2,p,3,21,h));TS_ASSERT_EQUALS(h.queried,Math::Vector3d(10,400,19));TS_ASSERT_EQUALS(h.trace,"A");TS_ASSERT_EQUALS(a.position,Math::Vector3d(10,400,20));
 }
 void testAdmissionDwellAndDeferredYawRetainExactQueryOrder(){
  using namespace Reevengi::HD;MovablePushActor a;MovablePushPlayer p;setup(a,p);a.dwell=14;Host h;
  originalMovablePushAdmission(a,p,2,12,h);TS_ASSERT_EQUALS(h.trace,"ABYABLCP");TS_ASSERT_EQUALS(a.dwell,15);TS_ASSERT_EQUALS(a.controller,2U);TS_ASSERT_EQUALS(a.direction,4U);
  TS_ASSERT_EQUALS(h.direction,4U);TS_ASSERT_EQUALS(h.category,0xa0U);TS_ASSERT_EQUALS(h.identity,0xf1234567U);TS_ASSERT_EQUALS(p.yaw,.2f);TS_ASSERT_DELTA(h.pending,-.10471975803375244f,.00000001f);
  setup(a,p);a.controller=1;a.dwell=14;p.input=0x2c;h=Host();originalMovablePushAdmission(a,p,2,12,h);TS_ASSERT_EQUALS(h.trace,"ABLCP");
 }
 void testRefusalAndAbsencePreserveSourceDwellDistinctions(){
  using namespace Reevengi::HD;MovablePushActor a;MovablePushPlayer p;setup(a,p);Host h;a.dwell=7;p.present=false;
  originalMovablePushAdmission(a,p,2,12,h);TS_ASSERT_EQUALS(a.dwell,7);TS_ASSERT(h.trace.empty());p.present=true;a.flags=32;
  originalMovablePushAdmission(a,p,2,12,h);TS_ASSERT_EQUALS(a.dwell,7);TS_ASSERT(h.trace.empty());a.flags=0;p.busyClock=1;
  originalMovablePushAdmission(a,p,2,12,h);TS_ASSERT_EQUALS(a.dwell,0);TS_ASSERT(h.trace.empty());p.busyClock=.99f;
  originalMovablePushAdmission(a,p,2,12,h);TS_ASSERT_EQUALS(a.dwell,1);TS_ASSERT_EQUALS(h.trace,"ABY");
  a.dwell=14;h=Host();h.lateral=false;originalMovablePushAdmission(a,p,2,12,h);TS_ASSERT_EQUALS(h.trace,"ABYABL");TS_ASSERT_EQUALS(a.controller,1U);TS_ASSERT_EQUALS(a.dwell,15);
 }
 void testOriginalInstructionSegmentSnapshotsForTheLiteralStatueBox(){
  using namespace Reevengi::HD;MovablePushActor a;a.position=Math::Vector3d(1000,400,1000);const auto b=originalR20cStatueBox();MovablePushSegments s;
  // Captured from actual68CCC0 instructions with only the external collision
  // operations intercepted: r20c-push-contact-query-examples.json.
  TS_ASSERT(originalMovableContactSegments(a,b,0,1,0,1,s));
  TS_ASSERT_DELTA(s.bodyFrom.x(),949.9562377929688f,.0001f);TS_ASSERT_DELTA(s.bodyFrom.z(),1030.043701171875f,.0001f);TS_ASSERT_DELTA(s.bodyTo.z(),964.7999877929688f,.0001f);
  TS_ASSERT_DELTA(s.sceneTo[0].x(),909.9562377929688f,.0001f);TS_ASSERT_DELTA(s.sceneTo[0].z(),1020.2572021484375f,.0001f);TS_ASSERT_DELTA(s.sceneTo[1].z(),974.5865478515625f,.0001f);
  TS_ASSERT(originalMovableContactSegments(a,b,1,0,1,2,s));
  TS_ASSERT_DELTA(s.bodyFrom.x(),1030.043701171875f,.0001f);TS_ASSERT_DELTA(s.bodyTo.x(),964.7999877929688f,.0001f);TS_ASSERT_DELTA(s.bodyTo.z(),949.9562377929688f,.0001f);
  TS_ASSERT_DELTA(s.sceneTo[0].x(),1020.2572021484375f,.0001f);TS_ASSERT_DELTA(s.sceneTo[0].z(),909.9562377929688f,.0001f);
  const auto saved=s;TS_ASSERT(!originalMovableContactSegments(a,b,0,1,0,0,s));TS_ASSERT_EQUALS(s.bodyFrom,saved.bodyFrom);
 }
};
