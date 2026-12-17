#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/capsulepair.h"
#include <cmath>
#include <limits>
class HDCapsulePairTestSuite:public CxxTest::TestSuite {
 Reevengi::HD::SourceContactCapsule player(){Reevengi::HD::SourceContactCapsule c;c.end=Math::Vector3d(0,160,0);c.radius=40;return c;}
 Reevengi::HD::SourceContactCapsule limb(float x){Reevengi::HD::SourceContactCapsule c;c.start=Math::Vector3d(x,80,-100);c.end=Math::Vector3d(x,80,100);c.radius=15;return c;}
public:
 void testOriginalSweptLimbTangentIsInclusiveAtAdjacentFloatBoundary(){
  using namespace Reevengi::HD;const auto a=player();bool hit=false;
  TS_ASSERT(sourceCapsulePairContact(a,limb(55),hit));TS_ASSERT(hit);
  TS_ASSERT(sourceCapsulePairContact(a,limb(std::nextafter(55.f,100.f)),hit));TS_ASSERT(!hit);
  TS_ASSERT(sourceCapsulePairContact(a,limb(-55),hit));TS_ASSERT(hit);
  TS_ASSERT(sourceCapsulePairContact(a,limb(std::nextafter(-55.f,-100.f)),hit));TS_ASSERT(!hit);
 }
 void testOriginalParallelClampUsesBothEndPointsRatherThanGenericNearestSegments(){
  using namespace Reevengi::HD;auto a=player(),b=a;b.radius=15;b.end.y()=80;bool hit=true;
  // Full original46D7D0 returns false here even though the segments overlap.
  // Its0/0 parameters both become1 through SSE MINSS; preserve that contract.
  TS_ASSERT(sourceCapsulePairContact(a,b,hit));TS_ASSERT(!hit);
  b.end.y()=160;TS_ASSERT(sourceCapsulePairContact(a,b,hit));TS_ASSERT(hit);
 }
 void testOriginalStationaryLimbKeepsItsDegenerateSourceBehavior(){
  using namespace Reevengi::HD;auto a=player(),b=limb(0);b.start=b.end=Math::Vector3d(0,80,0);bool hit=true;
  TS_ASSERT(sourceCapsulePairContact(a,b,hit));TS_ASSERT(!hit);
  b.start=b.end=Math::Vector3d(0,160,0);TS_ASSERT(sourceCapsulePairContact(a,b,hit));TS_ASSERT(hit);
  b.start=b.end=Math::Vector3d(55,160,0);TS_ASSERT(sourceCapsulePairContact(a,b,hit));TS_ASSERT(hit);
 }
 void testInvalidNativeInputsCannotReplacePriorContactAnswer(){
  using namespace Reevengi::HD;auto a=player(),b=limb(0);bool hit=true;
  b.radius=-1;TS_ASSERT(!sourceCapsulePairContact(a,b,hit));TS_ASSERT(hit);
  b=limb(0);b.start.x()=std::numeric_limits<float>::quiet_NaN();TS_ASSERT(!sourceCapsulePairContact(a,b,hit));TS_ASSERT(hit);
  b=limb(0);b.end.z()=std::numeric_limits<float>::infinity();TS_ASSERT(!sourceCapsulePairContact(a,b,hit));TS_ASSERT(hit);
  b=limb(0);b.radius=std::numeric_limits<float>::infinity();TS_ASSERT(!sourceCapsulePairContact(a,b,hit));TS_ASSERT(hit);
 }
};
