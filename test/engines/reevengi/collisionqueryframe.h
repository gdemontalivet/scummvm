/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisionqueryframe.h"
#include "engines/reevengi/hd/collisionregistry.h"
class HDCollisionQueryFrameTestSuite : public CxxTest::TestSuite {
public:
 void testExplicitHistorySlotsAreOwnedAndInvalidSlotsPreserveScope() {
  using namespace Reevengi::HD;CollisionFrame frame;frame.transformed=true;frame.stationary=2;
  for(uint i=0;i<3;++i){frame.matrix[i].value[12]=10+i;frame.inverse[i].value[12]=-10-float(i);}
  CollisionQueryFrame scope;TS_ASSERT(bindCollisionQueryFrame(frame,1,2,scope));TS_ASSERT(scope.transformed);TS_ASSERT_EQUALS(scope.stationary,2);TS_ASSERT_EQUALS(scope.matrix[0].value[12],11);TS_ASSERT_EQUALS(scope.inverse[1].value[12],-12);
  frame.matrix[1].value[12]=99;TS_ASSERT_EQUALS(scope.matrix[0].value[12],11);TS_ASSERT(!bindCollisionQueryFrame(frame,3,0,scope));TS_ASSERT_EQUALS(scope.matrix[0].value[12],11);
 }
 void testOriginIsPointOffsetAndMotionAreVectorsAndRadiusDoesNotScale() {
  using namespace Reevengi::HD;CollisionQueryFrame scope;scope.inverse[0].value[0]=2;scope.inverse[0].value[5]=3;scope.inverse[0].value[12]=-100;scope.inverse[0].value[13]=-200;
  CollisionSphereQuery q;q.position=Math::Vector3d(10,20,30);q.offset=Math::Vector3d(1,2,3);q.movement=Math::Vector3d(-4,5,6);q.radius=7;CollisionPreparedSphere p;
  TS_ASSERT(prepareCollisionSphereQuery(q,&scope,p));TS_ASSERT_EQUALS(p.position,Math::Vector3d(-80,-140,30));TS_ASSERT_EQUALS(p.offset,Math::Vector3d(2,6,3));TS_ASSERT_EQUALS(p.movement,Math::Vector3d(-8,15,6));TS_ASSERT_EQUALS(p.radius,7);
  TS_ASSERT_EQUALS(p.bounds.minimum,Math::Vector3d(-93,-141,26));TS_ASSERT_EQUALS(p.bounds.maximum,Math::Vector3d(-71,-112,46));
  TS_ASSERT(prepareCollisionSphereQuery(q,nullptr,p));TS_ASSERT_EQUALS(p.position,q.position);TS_ASSERT_EQUALS(p.bounds.minimum,Math::Vector3d(0,15,26));TS_ASSERT_EQUALS(p.bounds.maximum,Math::Vector3d(18,34,46));
 }
 void testAdditionalSegmentUsesAbsolutePointsAndExtendsBounds() {
  using namespace Reevengi::HD;CollisionSphereQuery q;q.radius=1;q.frameKind=1;q.endpoints[0]=Math::Vector3d(-100,2,3);q.endpoints[1]=Math::Vector3d(4,200,6);CollisionQueryFrame s;s.inverse[0].value[12]=10;CollisionPreparedSphere p;
  TS_ASSERT(prepareCollisionSphereQuery(q,&s,p));TS_ASSERT_EQUALS(p.endpoints[0].x(),-90);TS_ASSERT_EQUALS(p.bounds.minimum,Math::Vector3d(-90,-1,-1));TS_ASSERT_EQUALS(p.bounds.maximum,Math::Vector3d(14,200,6));
 }
 void testAdditionalSphereUsesOriginalNormalizeTransformRescaleIncludingTinyMotion() {
  using namespace Reevengi::HD;CollisionSphereQuery q;q.radius=1;q.frameKind=2;q.extraCenter=Math::Vector3d(50,0,0);q.extraRadius=2;q.extraMovement=Math::Vector3d(3,4,0);CollisionQueryFrame s;s.inverse[0].value[0]=2;CollisionPreparedSphere p;
  TS_ASSERT(prepareCollisionSphereQuery(q,&s,p));TS_ASSERT_EQUALS(p.extraRadius,2);TS_ASSERT_EQUALS(p.extraCenter.x(),100);TS_ASSERT_EQUALS(p.extraMovement,Math::Vector3d(6,4,0));TS_ASSERT_EQUALS(p.bounds.maximum,Math::Vector3d(108,6,2));
  q.extraMovement=Math::Vector3d(1.e-8f,0,0);TS_ASSERT(prepareCollisionSphereQuery(q,&s,p));TS_ASSERT(p.extraMovement.x()>0);TS_ASSERT(p.extraMovement.x()<1.e-14f);TS_ASSERT(prepareCollisionSphereQuery(q,nullptr,p));TS_ASSERT_EQUALS(p.extraMovement.x(),1.e-8f);
 }
 void testSelectedNormalIsNormalizedAfterWorldTransformWithoutTranslation() {
  using namespace Reevengi::HD;CollisionQueryFrame s;s.transformed=true;s.matrix[0].value[0]=0;s.matrix[0].value[2]=-2;s.matrix[0].value[8]=3;s.matrix[0].value[10]=0;s.matrix[0].value[12]=999;Math::Vector3d n;
  TS_ASSERT(collisionQueryWorldNormal(s,Math::Vector3d(1,0,0),n));TS_ASSERT_EQUALS(n,Math::Vector3d(0,0,-1));s.transformed=false;TS_ASSERT(collisionQueryWorldNormal(s,Math::Vector3d(2,0,0),n));TS_ASSERT_EQUALS(n,Math::Vector3d(2,0,0));
  s.transformed=true;TS_ASSERT(collisionQueryWorldNormal(s,Math::Vector3d(),n));TS_ASSERT_EQUALS(n,Math::Vector3d());
 }
 void testOriginalExtraSphereUpperBoundRounding() {
  using namespace Reevengi::HD;CollisionSphereQuery q;q.frameKind=2;q.extraCenter=Math::Vector3d(365.9126892089844f,1590.9222412109375f,868.8897094726562f);q.extraRadius=3.9941465854644775f;q.extraMovement=Math::Vector3d(13.148603439331055f,-3.694809675216675f,2.6124308109283447f);CollisionQueryFrame s;CollisionPreparedSphere p;
  TS_ASSERT(prepareCollisionSphereQuery(q,&s,p));TS_ASSERT_EQUALS(p.bounds.maximum.x(),383.055419921875f);
 }
 void testMalformedShapePreservesPreparedOutput() {
  using namespace Reevengi::HD;CollisionSphereQuery q;q.radius=1;CollisionPreparedSphere p;p.position=Math::Vector3d(7,8,9);q.frameKind=3;TS_ASSERT(!prepareCollisionSphereQuery(q,nullptr,p));TS_ASSERT_EQUALS(p.position,Math::Vector3d(7,8,9));q.frameKind=2;q.extraRadius=-1;TS_ASSERT(!prepareCollisionSphereQuery(q,nullptr,p));TS_ASSERT_EQUALS(p.position,Math::Vector3d(7,8,9));q.frameKind=0;q.position.x()=NAN;TS_ASSERT(!prepareCollisionSphereQuery(q,nullptr,p));
 }
 void testDynamicOrderAndRawStationaryOptionGates() {
  using namespace Reevengi::HD;CollisionStaticRegistry r;SbcCollision resource;CollisionBox box{Math::Vector3d(-1,-1,-1),Math::Vector3d(1,1,1)};
  for(uint i=0;i<4;++i){CollisionStaticProxy p;p.identity=i+1;p.resource=&resource;p.enabled=true;p.groupMask=p.bucketMask=1;p.frame.stationary=i; r.proxies.push_back(p);}
  // A nonzero hint in the moving family must still use options2.
  for(uint i=0;i<2;++i){auto &t=i ? r.moving[0]:r.stationary[0];t.root=0;t.nodes.resize(3);for(auto &n:t.nodes)n.bounds=box;t.nodes[0].left=1;t.nodes[0].right=2;t.nodes[1].left=i*2;t.nodes[2].left=i*2+1;}
  r.moving[31]=r.moving[0];CollisionRegistryFilter f;f.options=3;f.groupMask=1;f.bucketMask=0x80000001U;Common::Array<uint> ids;
  TS_ASSERT(selectCollisionDynamicProxies(r,f,box,ids));const uint expected[]={1,0,3,2,3,2};TS_ASSERT_EQUALS(ids.size(),6U);for(uint i=0;i<ids.size();++i)TS_ASSERT_EQUALS(ids[i],expected[i]);
  f.options=1;TS_ASSERT(selectCollisionDynamicProxies(r,f,box,ids));TS_ASSERT_EQUALS(ids.size(),1U);TS_ASSERT_EQUALS(ids[0],0U);f.options=2;TS_ASSERT(selectCollisionDynamicProxies(r,f,box,ids));TS_ASSERT_EQUALS(ids.size(),5U);
 }
 void testDynamicOwnerIgnoreMasksAndRefusalDoNotErasePriorList() {
  using namespace Reevengi::HD;CollisionStaticRegistry r;SbcCollision resource;CollisionBox box{Math::Vector3d(-1,-1,-1),Math::Vector3d(1,1,1)};CollisionStaticProxy p;p.identity=77;p.resource=&resource;p.enabled=true;p.groupMask=p.bucketMask=1;p.owner=42;r.proxies.push_back(p);auto &t=r.stationary[0];t.root=0;t.nodes.resize(1);t.nodes[0].left=0;t.nodes[0].bounds=box;CollisionRegistryFilter f;f.options=2;f.groupMask=f.bucketMask=1;Common::Array<uint> ids;
  f.owner=42;TS_ASSERT(selectCollisionDynamicProxies(r,f,box,ids));TS_ASSERT(ids.empty());f.owner=0;f.ignoreKind=1;f.ignoredProxy=77;TS_ASSERT(selectCollisionDynamicProxies(r,f,box,ids));TS_ASSERT(ids.empty());f.ignoreKind=2;TS_ASSERT(selectCollisionDynamicProxies(r,f,box,ids));TS_ASSERT_EQUALS(ids.size(),1U);
  t.nodes[0].left=99;ids[0]=123;TS_ASSERT(!selectCollisionDynamicProxies(r,f,box,ids));TS_ASSERT_EQUALS(ids[0],123U);
 }
};
