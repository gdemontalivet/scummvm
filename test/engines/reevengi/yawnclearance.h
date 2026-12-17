/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/yawnclearance.h"
#include <limits>
class HDYawnClearanceTestSuite:public CxxTest::TestSuite {
 Reevengi::HD::SbcCollision wall(float z,uint32 category){
  using namespace Reevengi::HD;SbcCollision s;s.mesh.vertices.push_back(Math::Vector3d(-1000,0,z));s.mesh.vertices.push_back(Math::Vector3d(0,200,z));s.mesh.vertices.push_back(Math::Vector3d(1000,0,z));
  SceneTriangle t;t.vertex[0]=0;t.vertex[1]=1;t.vertex[2]=2;t.surfaceNormal=Math::Vector3d(0,0,-1);s.mesh.triangles.push_back(t);
  s.mesh.minimum=s.objectBounds.minimum=Math::Vector3d(-1000,0,z);s.mesh.maximum=s.objectBounds.maximum=Math::Vector3d(1000,200,z);s.trees[0].bounds=s.objectBounds;
  CollisionTreeNode node;node.flags=0x10;node.bounds[0]=s.objectBounds;s.trees[0].nodes.push_back(node);CollisionPair p;p.face[1]=65535;p.category=category;s.pairs.push_back(p);return s;
 }
 bool add(Reevengi::HD::RoomCollisionScene &scene,const Reevengi::HD::SbcCollision &resource){
  using namespace Reevengi::HD;CollisionStaticProxy p;p.identity=1;p.objectIdentity=101;p.resource=&resource;p.enabled=p.objectEnabled=true;p.groupMask=1;uint handle;return addCollisionProxy(scene.registry,p,0,handle);
 }
public:
 void testEmptyBoundSceneAndAllRequiredOwners(){
  using namespace Reevengi::HD;RoomCollisionScene scene;scene.lineRegistries.bound=true;auto manager=sourceYawnSphereManager();auto sphereProfile=sourceYawnConstructedRootSphereProfile();YawnSphereFrames frames;YawnSceneSphere sphere(scene,manager,sphereProfile,frames);
  auto lineProfile=sourceYawnPathLineProfile();CollisionLineSceneNotification notification;notification.bound=true;YawnSceneLineQueries lines(scene.lineScene,lineProfile,notification,sourceCollisionLineConfig());bool clear=false;
  TS_ASSERT(queryYawnReactionClearance(0,0,Math::Vector3d(),sphere,lines,clear));TS_ASSERT(clear);
  TS_ASSERT(queryYawnReactionClearance(3.1f,-.2f,Math::Vector3d(25,400,-80),sphere,lines,clear));TS_ASSERT(clear);
  CollisionLineScene absent;YawnSceneLineQueries missing(absent,lineProfile,notification,sourceCollisionLineConfig());clear=false;
  TS_ASSERT(!queryYawnReactionClearance(0,0,Math::Vector3d(),sphere,missing,clear));TS_ASSERT(!clear);
 }
 void testEachSphereStageCanBlockBeforeUnavailableLine(){
  using namespace Reevengi::HD;
  for(float z:{125.f,225.f,325.f}){
   auto obstacle=wall(z,0x6000);RoomCollisionScene scene;scene.lineRegistries.bound=true;TS_ASSERT(add(scene,obstacle));auto manager=sourceYawnSphereManager();auto sphereProfile=sourceYawnConstructedRootSphereProfile();YawnSphereFrames frames;YawnSceneSphere sphere(scene,manager,sphereProfile,frames);
   CollisionLineScene absent;auto lineProfile=sourceYawnPathLineProfile();CollisionLineSceneNotification notification;notification.bound=true;YawnSceneLineQueries missing(absent,lineProfile,notification,sourceCollisionLineConfig());bool clear=true;
   TS_ASSERT(queryYawnReactionClearance(0,0,Math::Vector3d(),sphere,missing,clear));TS_ASSERT(!clear);
  }
 }
 void testFinalLineUsesActualMutableProfileAfterThreeClearSpheres(){
  using namespace Reevengi::HD;auto obstacle=wall(350,0x200);RoomCollisionScene scene;scene.lineRegistries.bound=true;TS_ASSERT(add(scene,obstacle));auto manager=sourceYawnSphereManager();auto sphereProfile=sourceYawnConstructedRootSphereProfile();YawnSphereFrames frames;YawnSceneSphere sphere(scene,manager,sphereProfile,frames);
  auto lineProfile=sourceYawnPathLineProfile();CollisionLineSceneNotification notification;notification.bound=true;YawnSceneLineQueries lines(scene.lineScene,lineProfile,notification,sourceCollisionLineConfig());bool clear=false;
  TS_ASSERT(queryYawnReactionClearance(0,0,Math::Vector3d(),sphere,lines,clear));TS_ASSERT(clear);
  lineProfile.filter.triangleMask=0x200;TS_ASSERT(queryYawnReactionClearance(0,0,Math::Vector3d(),sphere,lines,clear));TS_ASSERT(!clear);
  TS_ASSERT_EQUALS(sphereProfile.filter.triangleMask,0U);TS_ASSERT_EQUALS(lineProfile.filter.triangleMask,0x200U);
 }
 void testRefusalPreservesOutputAndUsesSuppliedActualHeadPoint(){
  using namespace Reevengi::HD;RoomCollisionScene scene;auto manager=sourceYawnSphereManager();auto sphereProfile=sourceYawnConstructedRootSphereProfile();YawnSphereFrames frames;frames.slotA=1;YawnSceneSphere sphere(scene,manager,sphereProfile,frames);auto lineProfile=sourceYawnPathLineProfile();CollisionLineSceneNotification notification;notification.bound=true;YawnSceneLineQueries lines(scene.lineScene,lineProfile,notification,sourceCollisionLineConfig());bool clear=true;
  TS_ASSERT(!queryYawnReactionClearance(0,0,Math::Vector3d(),sphere,lines,clear));TS_ASSERT(clear);TS_ASSERT_EQUALS(frames.slotA,1U);
  scene.lineRegistries.bound=true;TS_ASSERT(!queryYawnReactionClearance(std::numeric_limits<float>::quiet_NaN(),0,Math::Vector3d(),sphere,lines,clear));TS_ASSERT(clear);TS_ASSERT_EQUALS(frames.slotA,1U);
  auto obstacle=wall(125,0x6000);TS_ASSERT(add(scene,obstacle));TS_ASSERT(queryYawnReactionClearance(0,0,Math::Vector3d(0,400,0),sphere,lines,clear));TS_ASSERT(clear);
  TS_ASSERT(queryYawnReactionClearance(0,0,Math::Vector3d(),sphere,lines,clear));TS_ASSERT(!clear);
 }
};
