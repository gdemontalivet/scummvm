/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisionlinecustom.h"
class HDCollisionLineCustomTestSuite : public CxxTest::TestSuite {
 Reevengi::HD::CollisionPreparedLine query(const Math::Vector3d &first,const Math::Vector3d &second){
  using namespace Reevengi::HD;CollisionPreparedLine line;TS_ASSERT(prepareCollisionLine(first,second,false,false,sourceCollisionLineConfig(),line));return line;
 }
public:
 void testInitializerPreservesUnwrittenTravelAndPayload(){
  using namespace Reevengi::HD;CollisionLineCustomSelection s;s.selected.point=Math::Vector3d(1,2,3);s.selected.hit=true;s.selected.fraction=.5f;s.separation=-2;s.travel=77;s.subtriangle=8;s.initialContact=s.customScope=s.travelAssigned=true;
  initializeCollisionLineCustomSelection(s);TS_ASSERT_EQUALS(s.selected.fraction,3.4028234663852886e+38f);TS_ASSERT_EQUALS(s.separation,s.selected.fraction);TS_ASSERT_EQUALS(s.travel,77.f);TS_ASSERT_EQUALS(s.selected.point,Math::Vector3d(1,2,3));TS_ASSERT_EQUALS(s.subtriangle,8U);TS_ASSERT(!s.selected.hit);TS_ASSERT(!s.initialContact);TS_ASSERT(!s.customScope);TS_ASSERT(!s.travelAssigned);
 }
 void testPositiveTiesRefuseButDeeperZeroOverlapReplaces(){
  using namespace Reevengi::HD;bool accepted=true;TS_ASSERT(acceptCollisionLineCustom(-1,.5f,-2,.5f,accepted));TS_ASSERT(!accepted);
  TS_ASSERT(acceptCollisionLineCustom(-1,0,-2,0,accepted));TS_ASSERT(accepted);TS_ASSERT(acceptCollisionLineCustom(-2,0,-1,0,accepted));TS_ASSERT(!accepted);
 }
 void testSphereFoldPublishesPlaneAndOwnershipState(){
  using namespace Reevengi::HD;CollisionLineCustomShape shape;shape.kind=5;const float data[]={0,0,0,1};for(float value:data)shape.data.push_back(value);
  CollisionLineCustomSelection s;bool accepted=false;TS_ASSERT(accumulateCollisionLineCustom(shape,query(Math::Vector3d(-3,0,0),Math::Vector3d(3,0,0)),s,accepted));TS_ASSERT(accepted);
  TS_ASSERT_EQUALS(s.selected.point,Math::Vector3d(-1,0,0));TS_ASSERT_EQUALS(s.selected.normal,Math::Vector3d(-1,0,0));TS_ASSERT_EQUALS(s.selected.plane.normal,s.selected.normal);TS_ASSERT_EQUALS(s.selected.plane.offset,-1.f);TS_ASSERT_DELTA(s.selected.fraction,1.f/3,1e-6f);TS_ASSERT_EQUALS(s.travel,2.f);TS_ASSERT(s.initialContact && s.customScope && s.travelAssigned && s.selected.hit);
 }
 void testBoxInsideSelectionRetainsEndAndOverlapSeparation(){
  using namespace Reevengi::HD;CollisionLineCustomShape shape;shape.kind=7;const float data[]={-5,-4,-3,0,5,4,3};for(float value:data)shape.data.push_back(value);
  CollisionLineCustomSelection s;bool accepted=false;TS_ASSERT(accumulateCollisionLineCustom(shape,query(Math::Vector3d(0,0,0),Math::Vector3d(1,0,0)),s,accepted));TS_ASSERT(accepted);TS_ASSERT_EQUALS(s.selected.point,Math::Vector3d(1,0,0));TS_ASSERT_EQUALS(s.selected.fraction,1.f);TS_ASSERT_EQUALS(s.travel,1.f);TS_ASSERT_EQUALS(s.separation,-3.f);
 }
 void testHeightGridOrderingAndFlatFrontContactPreserveGenericState(){
  using namespace Reevengi::HD;CollisionLineHeightGrid grid;grid.columns=grid.rows=1;grid.stepX=10;grid.stepZ=20;grid.originX=-5;grid.originZ=-10;for(uint i=0;i<4;++i)grid.heights.push_back(0);
  CollisionLineHeightCell cell;cell.x1=cell.z1=1;cell.flat=true;CollisionPreparedLineHeightCell prepared;TS_ASSERT(prepareCollisionLineHeightCell(grid,cell,prepared));TS_ASSERT_EQUALS(prepared.corners[1],Math::Vector3d(-5,0,10));TS_ASSERT_EQUALS(prepared.corners[2],Math::Vector3d(5,0,-10));
  CollisionLineCustomSelection s;s.separation=-2;s.travel=7;s.initialContact=s.travelAssigned=s.customScope=true;bool accepted=false;TS_ASSERT(accumulateCollisionLineHeightCell(prepared,query(Math::Vector3d(0,2,0),Math::Vector3d(0,-2,0)),s,accepted));TS_ASSERT(accepted);TS_ASSERT_EQUALS(s.selected.point,Math::Vector3d(0,0,0));TS_ASSERT_EQUALS(s.selected.normal,Math::Vector3d(0,1,0));TS_ASSERT_EQUALS(s.selected.plane.normal,Math::Vector3d(0,1,0));TS_ASSERT_EQUALS(s.selected.fraction,.5f);TS_ASSERT_EQUALS(s.separation,-2.f);TS_ASSERT_EQUALS(s.travel,7.f);TS_ASSERT(s.initialContact && s.travelAssigned);TS_ASSERT(!s.customScope);
  const auto saved=s;accepted=true;TS_ASSERT(accumulateCollisionLineHeightCell(prepared,query(Math::Vector3d(0,-2,0),Math::Vector3d(0,2,0)),s,accepted));TS_ASSERT(!accepted);TS_ASSERT_EQUALS(s.selected.point,saved.selected.point);TS_ASSERT_EQUALS(s.travel,saved.travel);
 }
 void testUnsupportedKindAndInvalidGridRefuseWithoutChangingOutputs(){
  using namespace Reevengi::HD;CollisionLineCustomShape shape;shape.kind=10;CollisionLineCustomSelection s;s.travel=19;bool accepted=true;
  TS_ASSERT(!accumulateCollisionLineCustom(shape,query(Math::Vector3d(-3,0,0),Math::Vector3d(3,0,0)),s,accepted));TS_ASSERT(accepted);TS_ASSERT_EQUALS(s.travel,19.f);TS_ASSERT(!s.selected.hit);
  CollisionLineHeightGrid grid;CollisionLineHeightCell cell;cell.x1=cell.z1=1;CollisionPreparedLineHeightCell prepared;prepared.normal=Math::Vector3d(4,5,6);TS_ASSERT(!prepareCollisionLineHeightCell(grid,cell,prepared));TS_ASSERT_EQUALS(prepared.normal,Math::Vector3d(4,5,6));
 }
};
