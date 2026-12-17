#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/itembox.h"
class HDItemBoxTestSuite : public CxxTest::TestSuite {
public:
 void testLaterItemBoxPlacementsRetainOriginalHeightAndHeading() {
  using namespace Reevengi::HD;Math::Vector3d p;float yaw=0;
  TS_ASSERT(itemBoxPlacement(3,7,p,yaw));TS_ASSERT_DELTA(p.y(),16.200000762939453f,.00001f);TS_ASSERT_DELTA(p.z(),-1288.5f,.00001f);
  TS_ASSERT(itemBoxPlacement(3,20,p,yaw));TS_ASSERT_EQUALS(p.y(),100);TS_ASSERT_DELTA(yaw,-float(M_PI/2),.00001f);
  TS_ASSERT(itemBoxPlacement(3,26,p,yaw));TS_ASSERT_DELTA(p.y(),702.7000122070312f,.00001f);TS_ASSERT_DELTA(yaw,-float(M_PI),.00001f);
  TS_ASSERT(itemBoxPlacement(4,3,p,yaw));TS_ASSERT_DELTA(p.x(),-407.1000061035156f,.00001f);
  TS_ASSERT(itemBoxPlacement(5,2,p,yaw));TS_ASSERT_DELTA(p.x(),280.1000061035156f,.00001f);
  const auto before=p;TS_ASSERT(!itemBoxPlacement(4,2,p,yaw));TS_ASSERT_EQUALS(p,before);
 }

 void testMansionChestPlacementsUseOriginalObjectInitializers() {
  using namespace Reevengi::HD;Math::Vector3d p;float yaw=0;
  TS_ASSERT(itemBoxPlacement(1,0,p,yaw));TS_ASSERT_EQUALS(p,Math::Vector3d(111,0,175.1999969482422f));TS_ASSERT_DELTA(yaw,float(M_PI),.000001f);
  TS_ASSERT(itemBoxPlacement(1,24,p,yaw));TS_ASSERT_EQUALS(p,Math::Vector3d(37,1,121));TS_ASSERT_DELTA(yaw,3.2288591861724854f,.000001f);
  const auto before=p;TS_ASSERT(!itemBoxPlacement(2,0,p,yaw));TS_ASSERT_EQUALS(p,before);TS_ASSERT(!itemBoxPlacement(1,6,p,yaw));
 }
};
