#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/playerclassification.h"
class HDPlayerClassificationTestSuite:public CxxTest::TestSuite {
public:
 void testOriginalPrimaryActionTableAndSignedHealth(){
  using namespace Reevengi::HD;
  const uint32 source[17]={0,1,2,3,1,1,4,11,1,1,9,10,9,10,1,9,10};
  for(uint32 a=0;a<17;++a)TS_ASSERT_EQUALS(sourcePlayerState1a40(1400,1,a,0,0),source[a]);
  for(uint32 p=0;p<8;++p)for(uint32 a=0;a<20;++a){
   TS_ASSERT_EQUALS(sourcePlayerState1a40(-100,p,a,2,1),12U);
   TS_ASSERT_EQUALS(sourcePlayerState1a40(0,p,a,2,1),12U);
   if(p!=1)TS_ASSERT_EQUALS(sourcePlayerState1a40(1,p,a,2,1),p==2||p==5?8U:p==4?13U:0U);
  }
  TS_ASSERT_EQUALS(sourcePlayerState1a40(1400,1,0xffffffff,0,0),1U);
  TS_ASSERT_EQUALS(sourcePlayerState1a40(1400,0xffffffff,6,2,1),0U);
 }
 void testSourceWeaponSubphasesAndPushAreDistinct(){
  using namespace Reevengi::HD;
  TS_ASSERT_EQUALS(sourcePlayerState1a40(960,1,6,2,0),5U);
  TS_ASSERT_EQUALS(sourcePlayerState1a40(960,1,6,2,1),6U);
  TS_ASSERT_EQUALS(sourcePlayerState1a40(960,1,6,2,0xffffffff),6U);
  TS_ASSERT_EQUALS(sourcePlayerState1a40(960,1,6,3,0),7U);
  TS_ASSERT_EQUALS(sourcePlayerState1a40(960,1,6,4,1),4U);
  TS_ASSERT_EQUALS(sourcePlayerState1a40(960,1,7,4,1),11U);
 }
};
