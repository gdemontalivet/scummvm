#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisionlineframe.h"
#include <limits>
class HDCollisionLineFrameTestSuite : public CxxTest::TestSuite {
 class Host : public Reevengi::HD::CollisionLinePublicationHost {public:
  uint calls=0;bool notify=true,resolve=true,mutate=false;uint32 category=0;
  bool notifyLineSelection(Reevengi::HD::CollisionLineSelectionContext &context)override{
   TS_ASSERT_EQUALS(calls++,0U);TS_ASSERT_EQUALS(context.selected.point,Math::Vector3d(1,2,3));
   if(mutate){context.frame.transformed=true;context.frame.matrix[0].value[0]=2;context.variant=1;}return notify;
  }
  bool lineSelectionCategory(Reevengi::HD::CollisionLineSelectionContext &context,uint32 &out)override{
   TS_ASSERT_EQUALS(calls++,1U);if(mutate)TS_ASSERT_EQUALS(context.selected.point.x(),2.f);out=category;return resolve;
  }
 };
 Reevengi::HD::CollisionLineSelectionContext contact(){
  Reevengi::HD::CollisionLineSelectionContext c;c.selected.hit=true;c.selected.point=Math::Vector3d(1,2,3);
  c.selected.normal=Math::Vector3d(0,0,-1);c.selected.plane.normal=Math::Vector3d(0,.25f,0);c.selected.plane.offset=-.5f;c.selected.fraction=.25f;return c;
 }
public:
 void testRootPreparationRetainsEndpointOrderAndThresholdEqualitySelectsSegment(){
  using namespace Reevengi::HD;auto config=sourceCollisionLineConfig();CollisionPreparedLine p;
  TS_ASSERT(prepareCollisionLine(Math::Vector3d(3,4,5),Math::Vector3d(3,4,10),true,false,config,p));
  TS_ASSERT_EQUALS(p.query.origin,Math::Vector3d(3,4,5));TS_ASSERT_EQUALS(p.query.movement,Math::Vector3d(0,0,5));
  TS_ASSERT_EQUALS(p.query.direction,Math::Vector3d(0,0,1));TS_ASSERT_EQUALS(p.query.length,5.f);TS_ASSERT_EQUALS(p.lengthSquared,25.f);
  TS_ASSERT_EQUALS(p.cullingKind,7U);TS_ASSERT_EQUALS(p.bounds.minimum,Math::Vector3d(2,3,4));TS_ASSERT_EQUALS(p.bounds.maximum,Math::Vector3d(4,5,11));TS_ASSERT(p.query.twoSided);
  config.shortRaySquared=25;TS_ASSERT(prepareCollisionLine(Math::Vector3d(3,4,10),Math::Vector3d(3,4,5),false,true,config,p));
  TS_ASSERT_EQUALS(p.cullingKind,2U);TS_ASSERT_EQUALS(p.endpoints[0],Math::Vector3d(3,4,10));TS_ASSERT_EQUALS(p.endpoints[1],Math::Vector3d(3,4,5));TS_ASSERT(p.query.edgeContact);
 }
 void testTransformedFrameUsesInverseAAndKeepsRootCullingChoice(){
  using namespace Reevengi::HD;auto config=sourceCollisionLineConfig();config.shortRaySquared=2;CollisionPreparedLine world,local;
  TS_ASSERT(prepareCollisionLine(Math::Vector3d(0,0,0),Math::Vector3d(1,0,0),false,false,config,world));
  CollisionQueryFrame frame;frame.transformed=true;frame.inverse[0].value[0]=10;frame.inverse[0].value[12]=100;
  TS_ASSERT(prepareCollisionLineFrame(world,&frame,Math::Vector3d(2,3,4),local));TS_ASSERT_EQUALS(local.query.origin,Math::Vector3d(100,0,0));
  TS_ASSERT_EQUALS(local.query.movement,Math::Vector3d(10,0,0));TS_ASSERT_EQUALS(local.query.direction,Math::Vector3d(1,0,0));TS_ASSERT_EQUALS(local.query.length,10.f);
  TS_ASSERT_EQUALS(local.cullingKind,7U);TS_ASSERT_EQUALS(local.bounds.minimum,Math::Vector3d(98,-3,-4));TS_ASSERT_EQUALS(local.bounds.maximum,Math::Vector3d(112,3,4));
  frame.transformed=false;TS_ASSERT(prepareCollisionLineFrame(world,&frame,config.padding,local));TS_ASSERT_EQUALS(local.query.origin,world.query.origin);
 }
 void testNotificationPrecedesWorldPublicationAndMetadataResolution(){
  using namespace Reevengi::HD;auto c=contact();Host host;host.mutate=true;uint32 kind=99;
  const auto rules=sourceCollisionLineConfig().rules;TS_ASSERT(publishCollisionLineContact(rules,host,c,kind));
  TS_ASSERT_EQUALS(host.calls,2U);TS_ASSERT_EQUALS(c.selected.point,Math::Vector3d(2,2,3));TS_ASSERT_EQUALS(c.selected.plane.normal,Math::Vector3d(0,.25f,0));
  TS_ASSERT_EQUALS(c.selected.plane.offset,-.5f);TS_ASSERT_EQUALS(c.selected.fraction,.25f);TS_ASSERT_EQUALS(kind,0x22U);
 }
 void testBothNormalsTransformWithoutNormalizationAndPlaneOffsetIsRebuilt(){
  using namespace Reevengi::HD;auto c=contact();c.frame.transformed=true;c.frame.matrix[0].value[5]=3;c.frame.matrix[0].value[10]=4;c.frame.matrix[0].value[13]=10;
  Host host;uint32 kind=99;TS_ASSERT(publishCollisionLineContact(sourceCollisionLineConfig().rules,host,c,kind));
  TS_ASSERT_EQUALS(c.selected.point,Math::Vector3d(1,16,12));TS_ASSERT_EQUALS(c.selected.normal,Math::Vector3d(0,0,-4));
  TS_ASSERT_EQUALS(c.selected.plane.normal,Math::Vector3d(0,.75f,0));TS_ASSERT_EQUALS(c.selected.plane.offset,-12.f);TS_ASSERT_EQUALS(kind,1U);
 }
 void testCategoryMasksHavePriorityAndVariantIsIndependentOfTransform(){
  using namespace Reevengi::HD;auto rules=sourceCollisionLineConfig().rules;rules.masks[0]=1;rules.masks[1]=3;rules.masks[2]=7;
  for(uint i=0;i<3;++i){auto c=contact();c.variant=1;Host host;host.category=1U<<i;uint32 kind=0;
   TS_ASSERT(publishCollisionLineContact(rules,host,c,kind));TS_ASSERT_EQUALS(kind,(i==0 ? 0x81U:i==1 ? 0x102U:0x204U)|0x20U);}
 }
 void testMissAndRefusalConserveSelectedContactAndPublicationResult(){
  using namespace Reevengi::HD;auto c=contact();c.selected.hit=false;Host host;uint32 kind=99;
  TS_ASSERT(publishCollisionLineContact(sourceCollisionLineConfig().rules,host,c,kind));TS_ASSERT_EQUALS(kind,0U);TS_ASSERT_EQUALS(host.calls,0U);TS_ASSERT_EQUALS(c.selected.point,Math::Vector3d(1,2,3));
  c.selected.hit=true;host.notify=false;host.mutate=true;kind=99;TS_ASSERT(!publishCollisionLineContact(sourceCollisionLineConfig().rules,host,c,kind));
  TS_ASSERT_EQUALS(kind,99U);TS_ASSERT_EQUALS(c.selected.point,Math::Vector3d(1,2,3));TS_ASSERT(!c.frame.transformed);TS_ASSERT_EQUALS(c.variant,0U);
 }
 void testInvalidPreparationDoesNotReplacePublishedQuery(){
  using namespace Reevengi::HD;CollisionPreparedLine p;p.query.length=77;auto config=sourceCollisionLineConfig();
  TS_ASSERT(!prepareCollisionLine(Math::Vector3d(1,2,3),Math::Vector3d(1,2,3),false,false,config,p));TS_ASSERT_EQUALS(p.query.length,77.f);
  config.padding.x()=-1;TS_ASSERT(!prepareCollisionLine(Math::Vector3d(),Math::Vector3d(1,0,0),false,false,config,p));TS_ASSERT_EQUALS(p.query.length,77.f);
 }
};
