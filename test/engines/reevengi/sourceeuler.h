#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/sourceeuler_cabin.h"
#include <cstring>
#include <limits>
class HDSourceEulerTestSuite:public CxxTest::TestSuite {
 uint32 word(float f){uint32 b;memcpy(&b,&f,4);return b;}
public:
 void testOriginalBothBackendsKeepTheirDifferentZeroAngleQuaternionWords(){
  using namespace Reevengi::HD;Common::String error;Math::Vector4d q;
  for(uint order=0;order<6;++order)for(auto backend:{kSourceLegacyPacked,kSourceModernPacked}){
   TS_ASSERT(sourceEuler78D510(order,Math::Vector3d(),backend,q,error));
   TS_ASSERT_EQUALS(word(q.x()),0U);TS_ASSERT_EQUALS(word(q.y()),0U);TS_ASSERT_EQUALS(word(q.z()),0U);
   TS_ASSERT_EQUALS(word(q.w()),backend==kSourceLegacyPacked ? 0x3f800000U:0x3f7fffffU);
  }
 }
 void testOnlyLowOrderWordSelectsTheOriginalSixEulerCases(){
  using namespace Reevengi::HD;Common::String error;const Math::Vector3d angles(1,2,3);Math::Vector4d a,b;
  for(uint order=0;order<6;++order){TS_ASSERT(sourceEuler78D510(order,angles,kSourceLegacyPacked,a,error));TS_ASSERT(sourceEuler78D510(0xffff0000|order,angles,kSourceLegacyPacked,b,error));TS_ASSERT_SAME_DATA(a.getData(),b.getData(),16);}
 }
 void testUnboundLargeReductionAndMalformedInputsCannotPublishPartialOutputs(){
  using namespace Reevengi::HD;Common::String error;const Math::Vector4d before(11,12,13,14);Math::Vector4d q=before;SourceEulerMatrix matrix;for(float &v:matrix.words)v=25;
  for(const auto &angles:{Math::Vector3d(10000,0,0),Math::Vector3d(0,10000,0),Math::Vector3d(0,0,10000),Math::Vector3d(std::numeric_limits<float>::quiet_NaN(),0,0),Math::Vector3d(0,std::numeric_limits<float>::infinity(),0)}){
   TS_ASSERT(!sourceEuler78D510(4,angles,kSourceLegacyPacked,q,error,&matrix));TS_ASSERT_SAME_DATA(before.getData(),q.getData(),16);for(float v:matrix.words)TS_ASSERT_EQUALS(v,25.f);
  }
  TS_ASSERT(!sourceEuler78D510(6,Math::Vector3d(),kSourceLegacyPacked,q,error));TS_ASSERT_SAME_DATA(before.getData(),q.getData(),16);
  TS_ASSERT(!sourceEuler78D510(4,Math::Vector3d(),SourcePackedTrigBackend(2),q,error));TS_ASSERT_SAME_DATA(before.getData(),q.getData(),16);
 }
 void testConcreteSetterPreservesPositionScaleAndOrderRatherThanInventingCacheWrites(){
  using namespace Reevengi::HD;CabinChildLocalTransform local;local.eulerOrder=kSourceActorConstructorOrder38;local.position[0]=17;local.position[3]=42;local.scale[0]=-2;local.scale[3]=99;
  CabinPackedEulerHost host(kSourceLegacyPacked);TS_ASSERT(host.setEuler78D510(local,Math::Vector3d(1,2,3)));
  TS_ASSERT_EQUALS(local.position[0],17.f);TS_ASSERT_EQUALS(local.position[3],42.f);TS_ASSERT_EQUALS(local.scale[0],-2.f);TS_ASSERT_EQUALS(local.scale[3],99.f);TS_ASSERT_EQUALS(local.eulerOrder,0x30004U);TS_ASSERT_EQUALS(host.successfulCalls,1U);
 }
 void testChildMotionFourRunsSecondRealZeroEulerSetterAndKeepsItsLocalProfile(){
  using namespace Reevengi::HD;CabinChildPresentation child;child.index=2;child.motionOwnerMode=4;child.scaleY=-2;child.local.eulerOrder=kSourceActorConstructorOrder38;child.local.scale[0]=-1;child.local.scale[2]=3;
  CabinPackedEulerHost host(kSourceModernPacked);TS_ASSERT(publishCabinChildLocal(child,host));TS_ASSERT_EQUALS(host.successfulCalls,2U);
  TS_ASSERT_EQUALS(child.local.position[0],6.f);TS_ASSERT_EQUALS(child.local.position[1],5.f);TS_ASSERT_EQUALS(child.local.position[2],-5.f);TS_ASSERT_EQUALS(child.local.position[3],0.f);
  TS_ASSERT_EQUALS(child.local.scale[0],-1.f);TS_ASSERT_EQUALS(child.local.scale[1],-2.f);TS_ASSERT_EQUALS(child.local.scale[2],3.f);TS_ASSERT_EQUALS(child.local.scale[3],0.f);
  TS_ASSERT_EQUALS(word(child.local.quaternion[0]),0U);TS_ASSERT_EQUALS(word(child.local.quaternion[1]),0U);TS_ASSERT_EQUALS(word(child.local.quaternion[2]),0U);TS_ASSERT_EQUALS(word(child.local.quaternion[3]),0x3f7fffffU);
 }
};
