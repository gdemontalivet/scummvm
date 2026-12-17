/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/sourceeuler.h"
#include <cstring>
#include <limits>
using namespace Reevengi::HD;
class HDSourceEulerReadTestSuite:public CxxTest::TestSuite {
 uint32 word(float value){uint32 bits;memcpy(&bits,&value,4);return bits;}
public:
 void testActorGetterAndYawSetterMatchOriginalInstructions(){
  // Original78D2B0/78DF50 executed by lisa-yaw-oracle.py. Only external
  //CRT asinf is native; original quaternion matrix/gimbals/x87/packed setter
  //instructions run. This is not a Windows CRT asin bit-parity claim.
  const uint32 rows[][12]={
   {0x00000000U,0x00000000U,0x00000000U,0x3f800000U,0x3f400000U,0x80000000U,0x00000000U,0x00000000U,0x00000000U,0x3ebb8812U,0x00000000U,0x3f6e35bfU},
   {0x80000000U,0x80000000U,0x80000000U,0x3f800000U,0xc0333333U,0x80000000U,0x00000000U,0x00000000U,0x80000000U,0xbf7c466fU,0x00000000U,0x3e2e0bdfU},
   {0x00000000U,0x00000000U,0x00000000U,0x00000000U,0x00000000U,0x80000000U,0x00000000U,0x00000000U,0x00000000U,0x00000000U,0x00000000U,0x3f7fffffU},
   {0x3f800000U,0x00000000U,0x00000000U,0x3f800000U,0x3f400000U,0x3fc90fdbU,0x00000000U,0x00000000U,0x3f28709aU,0x3e849ad5U,0xbe849ad5U,0x3f28709bU},
   {0xbf800000U,0x00000000U,0x00000000U,0x3f800000U,0xc0333333U,0xbfc90fdbU,0x00000000U,0x00000000U,0xbdf62384U,0xbf3262adU,0xbf3262acU,0x3df62386U},
   {0x3f000000U,0x00000000U,0x00000000U,0x3f800000U,0x00000000U,0x3fc90fdbU,0x00000000U,0x00000000U,0x3f3504f3U,0x80000000U,0x80000000U,0x3f3504f2U},
   {0xbf000000U,0x00000000U,0x00000000U,0x3f800000U,0x3f400000U,0xbfc90fdbU,0x00000000U,0x00000000U,0xbf28709aU,0x3e849ad6U,0x3e849ad5U,0x3f28709bU},
   {0x3e99999aU,0x3e4ccccdU,0xbdcccccdU,0x3f333333U,0xc0333333U,0x3ef4bbcaU,0x3e93f496U,0xbcccc1dfU,0x3d55cdc0U,0xbf74f4dfU,0x3e6cc055U,0x3e2c1246U},
   {0x00000000U,0xbf39b222U,0x00000000U,0x3f303801U,0x00000000U,0x00000000U,0xbfcfc394U,0x00000000U,0x00000000U,0x00000000U,0x00000000U,0x3f7fffffU},
   {0x3e33a61fU,0xbf320354U,0xbd0646edU,0x3f323680U,0x3f400000U,0x3e4ccccdU,0xbfcccccdU,0xbe99999aU,0x3d19274bU,0x3ebf9b6bU,0xbe32b3dfU,0x3f68f5a3U},
   {0x3f2b4e32U,0xbf1359d8U,0x3ee35bbaU,0x3e1dbe6bU,0xc0333333U,0x3f4cccceU,0x40200000U,0xc0000001U,0x3f4cae0bU,0xbede92eeU,0x3d9ad94aU,0x3ed0a3f0U},
   {0xbf4b74e7U,0xbee8b939U,0xbdec7e49U,0x3ec5416dU,0x00000000U,0xbf4cccceU,0xc039999aU,0x40000000U,0xbe57740cU,0x3ea7c63cU,0x3f46696cU,0x3efecc27U},
   {0x3b7a9f56U,0xbb5318a9U,0x3f24eaebU,0x3f43cc12U,0x3f400000U,0x3c23d708U,0x00000000U,0x3fb33332U,0x3e754356U,0x3e8de54aU,0x3f191939U,0x3f367e27U},
   {0x3f3504f3U,0x80000000U,0x80000000U,0x3f3504f2U,0xc0333333U,0x3fc8ffdbU,0x80000000U,0x80000000U,0x3df61422U,0xbf326dd3U,0x3f325785U,0x3df632e5U},
   {0xbf2cef33U,0x3e55fabfU,0x3e55fabfU,0x3f2cef33U,0x00000000U,0xbfc9048aU,0x00000000U,0x00000000U,0xbf34fcf3U,0x00000000U,0x00000000U,0x3f350cf3U},
  };
  for(const auto&r:rows){Math::Vector4d q;memcpy(q.getData(),r,16);float yaw;memcpy(&yaw,r+4,4);Common::String error;Math::Vector3d angles;Math::Vector4d turned;
   TS_ASSERT(sourceEuler78D2B0(kSourceActorConstructorOrder38,q,angles,error));
   for(uint i=0;i<3;++i)TS_ASSERT_EQUALS(word(angles.getData()[i]),r[5+i]);
   TS_ASSERT(sourceYaw78DF50(kSourceActorConstructorOrder38,q,yaw,kSourceModernPacked,turned,error));
   for(uint i=0;i<4;++i){TS_ASSERT_EQUALS(word(turned.getData()[i]),r[8+i]);TS_ASSERT_EQUALS(word(q.getData()[i]),r[i]);}
  }
 }
 void testUnboundOrderOrInvalidInputCannotPublishPartialEulerOrRotation(){
  Common::String error;Math::Vector3d angles(7,8,9);Math::Vector4d q(0,0,0,1),turned(1,2,3,4);
  TS_ASSERT(!sourceEuler78D2B0(3,q,angles,error));TS_ASSERT_EQUALS(angles,Math::Vector3d(7,8,9));
  q.x()=std::numeric_limits<float>::quiet_NaN();TS_ASSERT(!sourceEuler78D2B0(4,q,angles,error));TS_ASSERT_EQUALS(angles,Math::Vector3d(7,8,9));
  q=Math::Vector4d(0,0,0,1);TS_ASSERT(!sourceYaw78DF50(4,q,std::numeric_limits<float>::quiet_NaN(),kSourceModernPacked,turned,error));TS_ASSERT_EQUALS(turned,Math::Vector4d(1,2,3,4));
 }
};
