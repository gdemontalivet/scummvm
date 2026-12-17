/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/armory.h"
class HDArmoryTestSuite : public CxxTest::TestSuite {
public:
 void testOriginalLinkedKnightRulesHaveTheThreePushSolution(){using namespace Reevengi::HD;
  TS_ASSERT_EQUALS(armoryPushResult(0,0),1U);TS_ASSERT_EQUALS(armoryPushResult(0,1),3U);TS_ASSERT_EQUALS(armoryPushResult(3,2),4U);TS_ASSERT_EQUALS(armoryPushResult(7,3),10U);
  uint mask=0;for(uint knight:{3U,2U,1U})mask=armoryPushResult(mask,knight);TS_ASSERT_EQUALS(mask,15U);TS_ASSERT_EQUALS(armoryPushResult(0,4),0U);
  TS_ASSERT_DELTA(armoryKnightPosition(0,false).z(),113.151f,.001f);TS_ASSERT_DELTA(armoryKnightPosition(0,true).z(),167.751f,.001f);TS_ASSERT_DELTA(armoryKnightPosition(3,true).z(),-260.025f,.001f);
 }
 void testJewelryFacesAndSelectedSlotReplacementNeedExactlyTheSunPair(){using namespace Reevengi::HD;
  TS_ASSERT_EQUALS(jewelryBoxFace(0,0),0);TS_ASSERT_EQUALS(jewelryBoxFace(0,float(M_PI)),1);TS_ASSERT_EQUALS(jewelryBoxFace(0,float(M_PI/2)),2);TS_ASSERT_EQUALS(jewelryBoxFace(0,float(-M_PI/2)),3);TS_ASSERT_EQUALS(jewelryBoxFace(float(M_PI/2),0),-2);TS_ASSERT_EQUALS(jewelryBoxFace(0,float(M_PI/4)),-1);
  ProgressState p;p.startChris();p.inventory.add(103);while(p.inventory.add(34)){}TS_ASSERT(!openJewelryBox(p,0,3));TS_ASSERT(!openJewelryBox(p,1,1));TS_ASSERT(!openJewelryBox(p,1,7));TS_ASSERT(openJewelryBox(p,1,3));TS_ASSERT_EQUALS(p.inventory.count(103),0U);TS_ASSERT_EQUALS(p.inventory.count(125),1U);TS_ASSERT_EQUALS(p.inventory.count(2),1U);TS_ASSERT(!openJewelryBox(p,1,3));TS_ASSERT(!p.campaign.get(1,53));
  Common::Array<byte> bytes;Common::String error;ProgressState q;TS_ASSERT(encodeProgress(p,bytes,error));TS_ASSERT(decodeProgress(bytes,q,error));TS_ASSERT_EQUALS(q.inventory.count(125),1U);
 }
};
