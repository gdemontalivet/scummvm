/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/cabinchildsweeps.h"
#include <cstring>
#include <limits>
using namespace Reevengi::HD;
class CabinChildSweepsTest:public CxxTest::TestSuite {
 static CabinChildBoneSweeps fixture(){CabinChildBoneSweeps s;s.currentAndPreviousPosesBound=true;s.targetHeight1118=160;s.targetRadius1114=40;s.sourceRadius=10;s.previousA=Math::Vector3d(50,0,0);s.currentA=Math::Vector3d(50,160,0);s.previousB=Math::Vector3d(1000,0,0);s.currentB=Math::Vector3d(1000,160,0);return s;}
public:
 void testMissingPoseOwnerConservesOutputs(){auto s=fixture();s.currentAndPreviousPosesBound=false;bool hit=true;uint count=99;TS_ASSERT(!testCabinChildBoneSweeps(s,hit,count));TS_ASSERT(hit);TS_ASSERT_EQUALS(count,99U);}
 void testSourceInclusiveTangentAndAdjacentFloatMiss(){auto s=fixture();bool hit=false;uint count=0;TS_ASSERT(testCabinChildBoneSweeps(s,hit,count));TS_ASSERT(hit);TS_ASSERT_EQUALS(count,1U);s.previousA.x()=s.currentA.x()=std::nextafter(50.f,100.f);TS_ASSERT(testCabinChildBoneSweeps(s,hit,count));TS_ASSERT(!hit);TS_ASSERT_EQUALS(count,6U);}
 void testActualOriginalSixthSweepFirstContactSnapshot(){
  //Literal float32 input from original5E0FB0 instructions; all earlier
  //five46DA40 calls miss and the final currentA→currentB call contacts.
  const uint32 words[18]={0x00000000U,0x00000000U,0x00000000U,0x43200000U,0x42200000U,0x41200000U,0xc296b0b0U,0x43011329U,0xc22829a1U,0xc28b7255U,0x42ba3230U,0xc1a39914U,0xc2143447U,0x42d6c710U,0xc32da358U,0x43272749U,0x4317956bU,0xc3080beaU};float f[18];memcpy(f,words,sizeof(f));CabinChildBoneSweeps s;s.currentAndPreviousPosesBound=true;s.targetPosition=Math::Vector3d(f[0],f[1],f[2]);s.targetHeight1118=f[3];s.targetRadius1114=f[4];s.sourceRadius=f[5];s.previousA=Math::Vector3d(f[6],f[7],f[8]);s.currentA=Math::Vector3d(f[9],f[10],f[11]);s.previousB=Math::Vector3d(f[12],f[13],f[14]);s.currentB=Math::Vector3d(f[15],f[16],f[17]);bool hit=false;uint count=0;TS_ASSERT(testCabinChildBoneSweeps(s,hit,count));TS_ASSERT(hit);TS_ASSERT_EQUALS(count,6U);
 }
 void testReachedMalformedGeometryConservesOutputs(){auto s=fixture();s.currentA.x()=std::numeric_limits<float>::quiet_NaN();bool hit=true;uint count=99;TS_ASSERT(!testCabinChildBoneSweeps(s,hit,count));TS_ASSERT(hit);TS_ASSERT_EQUALS(count,99U);}
};
