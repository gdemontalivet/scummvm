/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "common/util.h"
#include "engines/reevengi/hd/fuelrefill.h"
class HDFuelRefillTestSuite:public CxxTest::TestSuite {
public:
 void testFiveSourceRoomsHaveIndependentTankIdentities(){
  using namespace Reevengi::HD;
  TS_ASSERT_EQUALS(fuelSupplyIndex(1,2),0);TS_ASSERT_EQUALS(fuelSupplyIndex(1,0x14),1);TS_ASSERT_EQUALS(fuelSupplyIndex(1,0x18),2);
  TS_ASSERT_EQUALS(fuelSupplyIndex(4,3),3);TS_ASSERT_EQUALS(fuelSupplyIndex(5,3),4);TS_ASSERT_EQUALS(fuelSupplyIndex(1,0x19),-1);TS_ASSERT_EQUALS(fuelSupplyIndex(2,3),-1);
 }
 void testDifficultyCapacityAndInvalidDifficultyPreserveOutput(){
  using namespace Reevengi::HD;uint capacity=99;
  for(uint level=0;level<4;++level){TS_ASSERT(initialFuelSupply(level,capacity));TS_ASSERT_EQUALS(capacity,level==0 || level==3 ? 5U:4U);}
  TS_ASSERT(!initialFuelSupply(4,capacity));TS_ASSERT_EQUALS(capacity,5U);
 }
 void testSourceMessageGroupsPreserveRemainingSupplyDescriptions(){
  using namespace Reevengi::HD;const uint groups[]={3,2,1,1,0,0};uint message=0;
  for(uint remaining=0;remaining<=5;++remaining){
   TS_ASSERT(fuelSupplyMessage(false,0,remaining,message));TS_ASSERT_EQUALS(message,100U+groups[remaining]);
   for(uint fuel=0;fuel<2;++fuel){TS_ASSERT(fuelSupplyMessage(true,fuel,remaining,message));TS_ASSERT_EQUALS(message,96U+groups[remaining]);}
   TS_ASSERT(fuelSupplyMessage(true,2,remaining,message));TS_ASSERT_EQUALS(message,104U+groups[remaining]);
  }
 }
 void testEmptyAndHalfFullCanteensUseOnlyAvailableFuel(){
  using namespace Reevengi::HD;
  for(uint start=0;start<=2;++start)for(uint remaining=0;remaining<=5;++remaining){uint fuel=start,tank=remaining,amount=99;
   TS_ASSERT(refillFuelCanteen(true,true,fuel,tank,amount));const uint expected=MIN(2-start,remaining);
   TS_ASSERT_EQUALS(amount,expected);TS_ASSERT_EQUALS(fuel,start+expected);TS_ASSERT_EQUALS(tank,remaining-expected);
  }
 }
 void testDeclineOrAbsentCanteenCannotConsumeTankFuel(){
  using namespace Reevengi::HD;uint fuel=1,tank=5,amount=99;
  TS_ASSERT(refillFuelCanteen(true,false,fuel,tank,amount));TS_ASSERT_EQUALS(fuel,1U);TS_ASSERT_EQUALS(tank,5U);TS_ASSERT_EQUALS(amount,0U);
  TS_ASSERT(refillFuelCanteen(false,true,fuel,tank,amount));TS_ASSERT_EQUALS(fuel,1U);TS_ASSERT_EQUALS(tank,5U);
  uint message=0;TS_ASSERT(fuelSupplyMessage(false,fuel,tank,message));TS_ASSERT_EQUALS(message,100U); // Charged canteen stored in the box is not carried.
 }
 void testInvalidStateRefusesWithoutPublishing(){
  using namespace Reevengi::HD;uint fuel=3,tank=4,amount=99,message=77;
  TS_ASSERT(!refillFuelCanteen(true,true,fuel,tank,amount));TS_ASSERT_EQUALS(fuel,3U);TS_ASSERT_EQUALS(tank,4U);TS_ASSERT_EQUALS(amount,99U);
  TS_ASSERT(!fuelSupplyMessage(true,fuel,tank,message));TS_ASSERT_EQUALS(message,77U);
  fuel=1;tank=6;TS_ASSERT(!refillFuelCanteen(true,true,fuel,tank,amount));
 }
};
