/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/motionresources.h"
#include "common/endian.h"
class HDMotionResourcesTestSuite:public CxxTest::TestSuite {
 Common::Array<byte> resource(){
  Common::Array<byte>b;b.resize(640);memset(b.data(),0,b.size());memcpy(b.data(),"LMT\0",4);
  WRITE_LE_UINT16(b.data()+4,67);WRITE_LE_UINT16(b.data()+6,2);WRITE_LE_UINT32(b.data()+12,32);
  WRITE_LE_UINT32(b.data()+40,51);WRITE_LE_UINT32(b.data()+44,0xffffffff);
  WRITE_LE_FLOAT32(b.data()+48,2);WRITE_LE_FLOAT32(b.data()+52,3);WRITE_LE_FLOAT32(b.data()+56,-4);
  WRITE_LE_FLOAT32(b.data()+76,1);WRITE_LE_UINT16(b.data()+80,3);WRITE_LE_UINT16(b.data()+82,128);
  WRITE_LE_UINT32(b.data()+84,128);
  for(uint lane=0;lane<4;++lane){WRITE_LE_UINT32(b.data()+128+lane*72+64,1);WRITE_LE_UINT32(b.data()+128+lane*72+68,448+lane*8);WRITE_LE_UINT32(b.data()+448+lane*8,lane*2);WRITE_LE_UINT32(b.data()+452+lane*8,51);}
  return b;
 }
public:
 void testSparseResourcePreservesFourStreamsAndRawRootAuxiliaryFields(){
  using namespace Reevengi::HD;auto b=resource();Common::Array<MotionChannelResource>r;Common::String error;
  TS_ASSERT(decodeMotionChannelResources(b,r,error));TS_ASSERT(error.empty());TS_ASSERT_EQUALS(r.size(),2U);TS_ASSERT(!r[0].bound);TS_ASSERT(r[1].bound);
  TS_ASSERT_EQUALS(r[1].frames,51U);TS_ASSERT_EQUALS(r[1].loopFrame,-1);TS_ASSERT_EQUALS(r[1].motionFlags,3);TS_ASSERT_EQUALS(r[1].auxiliaryFlags,128);TS_ASSERT_EQUALS(r[1].auxiliaryCount,0U);TS_ASSERT_EQUALS(r[1].auxiliaryOffset,0U);
  TS_ASSERT_EQUALS(r[1].rootTranslationDelta.x(),2.f);TS_ASSERT_EQUALS(r[1].rootTranslationDelta.y(),3.f);TS_ASSERT_EQUALS(r[1].rootTranslationDelta.z(),-4.f);TS_ASSERT_EQUALS(r[1].rootRotationDelta.w(),1.f);
  for(uint lane=0;lane<4;++lane){TS_ASSERT_EQUALS(r[1].markerRuns[lane].size(),1U);TS_ASSERT_EQUALS(r[1].markerRuns[lane][0].duration,51);TS_ASSERT_EQUALS(r[1].markerRuns[lane][0].value,lane*2);}
 }
 void testBindingChangesOnlyTheResourceOwnedClockFields(){
  using namespace Reevengi::HD;auto b=resource();Common::Array<MotionChannelResource>r;Common::String error;TS_ASSERT(decodeMotionChannelResources(b,r,error));MotionChannelSlot slot;slot.id=17;slot.status=0x100;slot.previousStatus=5;slot.options=0x20;slot.frame=4;slot.previous=3;slot.weight=.5;slot.speed=2;slot.blend=.25;slot.markers[0]=77;
  TS_ASSERT(bindMotionChannelResource(r[1],slot));TS_ASSERT_EQUALS(slot.end,50.f);TS_ASSERT_EQUALS(slot.loop,0.f);TS_ASSERT_EQUALS(slot.options,0x104024U);TS_ASSERT(slot.markerStreamsBound);
  TS_ASSERT_EQUALS(slot.id,17);TS_ASSERT_EQUALS(slot.status,0x100);TS_ASSERT_EQUALS(slot.previousStatus,5);TS_ASSERT_EQUALS(slot.frame,4.f);TS_ASSERT_EQUALS(slot.previous,3.f);TS_ASSERT_EQUALS(slot.weight,.5f);TS_ASSERT_EQUALS(slot.speed,2.f);TS_ASSERT_EQUALS(slot.blend,.25f);TS_ASSERT_EQUALS(slot.markers[0],77U);
  r[1].loopFrame=7;r[1].motionFlags=0;slot.options=0;TS_ASSERT(bindMotionChannelResource(r[1],slot));TS_ASSERT_EQUALS(slot.loop,7.f);TS_ASSERT_EQUALS(slot.options,0U);
 }
 void testUnsupportedDescriptorPrefixRefusesWithoutReplacingPriorResources(){
  using namespace Reevengi::HD;auto b=resource();Common::Array<MotionChannelResource>r;Common::String error;TS_ASSERT(decodeMotionChannelResources(b,r,error));b[128+72+63]=1;
  TS_ASSERT(!decodeMotionChannelResources(b,r,error));TS_ASSERT_EQUALS(error,Common::String("Unsupported LMT channel descriptor prefix"));TS_ASSERT_EQUALS(r.size(),2U);TS_ASSERT_EQUALS(r[1].frames,51U);TS_ASSERT_EQUALS(r[1].markerRuns[1][0].value,2U);
 }
 void testAuxiliaryCountMasksOnlyLowFiveBitsAndRetainsItsSourceOffset(){
  using namespace Reevengi::HD;auto b=resource();WRITE_LE_UINT16(b.data()+82,0x83);WRITE_LE_UINT32(b.data()+88,512);Common::Array<MotionChannelResource>r;Common::String error;
  TS_ASSERT(decodeMotionChannelResources(b,r,error));TS_ASSERT_EQUALS(r[1].auxiliaryCount,3U);TS_ASSERT_EQUALS(r[1].auxiliaryFlags,0x83);TS_ASSERT_EQUALS(r[1].auxiliaryOffset,512U);
  WRITE_LE_UINT32(b.data()+88,639);TS_ASSERT(!decodeMotionChannelResources(b,r,error));TS_ASSERT_EQUALS(r[1].auxiliaryOffset,512U);
 }
 void testMalformedRangesDurationsAndHeadersCannotPublishABinding(){
  using namespace Reevengi::HD;Common::Array<MotionChannelResource>r;Common::String error;auto b=resource();WRITE_LE_UINT32(b.data()+128+68,637);TS_ASSERT(!decodeMotionChannelResources(b,r,error));TS_ASSERT(r.empty());
  b=resource();WRITE_LE_UINT32(b.data()+452,0xffffffff);TS_ASSERT(!decodeMotionChannelResources(b,r,error));TS_ASSERT(r.empty());
  b=resource();WRITE_LE_UINT32(b.data()+44,51);TS_ASSERT(!decodeMotionChannelResources(b,r,error));
  b=resource();WRITE_LE_UINT32(b.data()+48,0x7fc00000);TS_ASSERT(!decodeMotionChannelResources(b,r,error));
  b=resource();WRITE_LE_UINT32(b.data()+84,0);TS_ASSERT(!decodeMotionChannelResources(b,r,error));
  MotionChannelSlot slot;slot.end=99;slot.options=8;slot.markerStreamsBound=false;MotionChannelResource missing;TS_ASSERT(!bindMotionChannelResource(missing,slot));TS_ASSERT_EQUALS(slot.end,99.f);TS_ASSERT_EQUALS(slot.options,8U);TS_ASSERT(!slot.markerStreamsBound);
 }
 void testActualClipFourMultiwrapKeepsTheOriginalForwardAndReverseRounding(){
  using namespace Reevengi::HD;const Math::Vector3d delta(0,0,-0.5991663932800293f);Math::Vector3d p(3.7f,-2.1f,10.3f);
  TS_ASSERT(advanceIdentityMotionRootTranslation(p,delta,false,3));TS_ASSERT_EQUALS(p.x(),3.7f);TS_ASSERT_EQUALS(p.y(),-2.1f);TS_ASSERT_EQUALS(p.z(),12.097498893737793f);
  p=Math::Vector3d(3.7f,-2.1f,10.3f);TS_ASSERT(advanceIdentityMotionRootTranslation(p,delta,false,5));TS_ASSERT_EQUALS(p.z(),13.295831680297852f);
  p=Math::Vector3d(3.7f,-2.1f,10.3f);TS_ASSERT(advanceIdentityMotionRootTranslation(p,delta,true,5));TS_ASSERT_EQUALS(p.z(),7.304168224334717f);
  p=Math::Vector3d(3.7f,-2.1f,10.3f);TS_ASSERT(advanceIdentityMotionRootTranslation(p,delta,true,17));TS_ASSERT_EQUALS(p.z(),0.11417102813720703f);
 }
 void testRootTranslationRefusalPublishesNoPartialAxisOrOverflow(){
  using namespace Reevengi::HD;Math::Vector3d p(1,2,3),delta(4,5,6);
  TS_ASSERT(advanceIdentityMotionRootTranslation(p,delta,false,0));TS_ASSERT_EQUALS(p.x(),1.f);TS_ASSERT_EQUALS(p.z(),3.f);
  TS_ASSERT(!advanceIdentityMotionRootTranslation(p,delta,false,100001));TS_ASSERT_EQUALS(p.x(),1.f);
  delta.z()=NAN;TS_ASSERT(!advanceIdentityMotionRootTranslation(p,delta,false,2));TS_ASSERT_EQUALS(p.x(),1.f);TS_ASSERT_EQUALS(p.y(),2.f);TS_ASSERT_EQUALS(p.z(),3.f);
  p.z()=3e38f;delta=Math::Vector3d(4,5,-3e38f);TS_ASSERT(!advanceIdentityMotionRootTranslation(p,delta,false,2));TS_ASSERT_EQUALS(p.x(),1.f);TS_ASSERT_EQUALS(p.y(),2.f);TS_ASSERT_EQUALS(p.z(),3e38f);
 }
};
