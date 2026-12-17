/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/beebody.h"
using namespace Reevengi::HD;
class BeeCenterRadiusTestSuite:public CxxTest::TestSuite{
public:
 void testMappedCenterUsesRadiusAndIgnoresDistinctLower(){BeeBodyState s;s.actorPosition=Math::Vector3d(10,120,20);s.radius=25;s.lower=0;s.bone=1;s.flags=1;Math::Vector3d p;TS_ASSERT(sourceBeeRootBodyCenter(s,true,Math::Vector3d(8,160,22),p));TS_ASSERT_EQUALS(p,Math::Vector3d(8,145,22));s.lower=40;TS_ASSERT(sourceBeeRootBodyCenter(s,true,Math::Vector3d(8,160,22),p));TS_ASSERT_EQUALS(p.y(),145.f);}
 void testFlag10PreservesAuthoredBoneHeight(){BeeBodyState s;s.actorPosition=Math::Vector3d(10,120,20);s.radius=25;s.lower=40;s.bone=1;s.flags=0x11;Math::Vector3d p;TS_ASSERT(sourceBeeRootBodyCenter(s,true,Math::Vector3d(8,160,22),p));TS_ASSERT_EQUALS(p,Math::Vector3d(8,160,22));}
 void testMissingOrZeroBoneUsesRootPlusRadius(){BeeBodyState s;s.actorPosition=Math::Vector3d(10,120,20);s.radius=25;s.lower=40;s.bone=1;s.flags=1;Math::Vector3d p;TS_ASSERT(sourceBeeRootBodyCenter(s,false,Math::Vector3d(),p));TS_ASSERT_EQUALS(p,Math::Vector3d(10,145,20));s.bone=0;TS_ASSERT(sourceBeeRootBodyCenter(s,true,Math::Vector3d(8,160,22),p));TS_ASSERT_EQUALS(p,Math::Vector3d(10,145,20));}
};
