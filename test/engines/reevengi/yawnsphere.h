/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/yawnsphere.h"
class HDYawnSphereTestSuite:public CxxTest::TestSuite {
 Reevengi::HD::SbcCollision surface(bool wall,uint32 category=0x6100){
  using namespace Reevengi::HD;SbcCollision s;
  s.mesh.vertices.push_back(Math::Vector3d());
  s.mesh.vertices.push_back(wall ? Math::Vector3d(20,0,0):Math::Vector3d(0,0,20));
  s.mesh.vertices.push_back(wall ? Math::Vector3d(0,20,0):Math::Vector3d(20,0,0));
  SceneTriangle t;t.vertex[0]=0;t.vertex[1]=1;t.vertex[2]=2;t.surfaceNormal=wall ? Math::Vector3d(0,0,1):Math::Vector3d(0,1,0);s.mesh.triangles.push_back(t);
  s.objectBounds.maximum=s.mesh.maximum=wall ? Math::Vector3d(20,20,0):Math::Vector3d(20,0,20);
  s.trees[0].bounds=s.objectBounds;CollisionTreeNode node;node.flags=0x10;node.bounds[0]=s.objectBounds;s.trees[0].nodes.push_back(node);
  CollisionPair pair;pair.face[1]=65535;pair.category=category;s.pairs.push_back(pair);return s;
 }
 bool add(Reevengi::HD::RoomCollisionScene &scene,const Reevengi::HD::SbcCollision &resource){
  using namespace Reevengi::HD;CollisionStaticProxy p;p.identity=1;p.objectIdentity=101;p.resource=&resource;p.enabled=p.objectEnabled=true;p.groupMask=1;uint handle;
  scene.lineRegistries.bound=true;return addCollisionProxy(scene.registry,p,0,handle);
 }
 struct Notices {
  uint primary=0,fallback=0;uint32 argument=0;
  static void accept(void *owner,Reevengi::HD::CollisionSelectionScope &,uint32 argument){auto &n=*static_cast<Notices *>(owner);++n.primary;n.argument=argument;}
  static void alternative(void *owner,Reevengi::HD::CollisionSelectionContext &,Reevengi::HD::CollisionSelectionScope &,uint32){++static_cast<Notices *>(owner)->fallback;}
 };
public:
 void testSourceManagerAndTwoDistinctProfiles(){
  using namespace Reevengi::HD;const auto m=sourceYawnSphereManager();const auto b=sourceYawnSegmentSphereProfile(),r=sourceYawnConstructedRootSphereProfile();
  TS_ASSERT(m.bound && b.bound && r.bound);TS_ASSERT_EQUALS(m.rules.upperY,.5f);TS_ASSERT_EQUALS(m.rules.middleY,.1736481785774231f);TS_ASSERT_EQUALS(m.rules.lowerY,-.1736481785774231f);
  TS_ASSERT_EQUALS(m.rules.masks[1],0x80000000U);TS_ASSERT_EQUALS(m.staticStop,.0625f);TS_ASSERT_EQUALS(m.speedBoundary,15.f);TS_ASSERT_EQUALS(m.smallMotionSquared,5.f);
  TS_ASSERT_EQUALS(b.filter.groupMask,1U);TS_ASSERT_EQUALS(b.filter.bucketMask,1U);TS_ASSERT_EQUALS(b.filter.options,15U);TS_ASSERT_EQUALS(b.filter.triangleMask,0x6100U);TS_ASSERT_EQUALS(r.filter.triangleMask,0U);
  TS_ASSERT_EQUALS(b.motion.iterations,10U);TS_ASSERT_EQUALS(b.motion.overlapRetries,3U);TS_ASSERT(b.frontOnly && b.adjustContact && b.c8 && b.c9 && b.motion.optionCB);
  TS_ASSERT_EQUALS(b.motion.overlapAllowance,.1f);TS_ASSERT_EQUALS(r.motion.overlapAllowance,0.f);TS_ASSERT(!b.callbacks.owner);
 }
 void testFreeRegisteredScenePublishesOnlyAfterSuccessfulTwoPass(){
  using namespace Reevengi::HD;RoomCollisionScene scene;scene.lineRegistries.bound=true;auto manager=sourceYawnSphereManager();auto profile=sourceYawnSegmentSphereProfile();YawnSphereFrames frames;frames.slotA=2;frames.slotB=1;YawnSceneSphere query(scene,manager,profile,frames);
  Math::Vector3d out(99,98,97);bool hit=true;TS_ASSERT(query.sweep(Math::Vector3d(1,2,3),Math::Vector3d(5,6,7),1,out,hit));TS_ASSERT_EQUALS(out,Math::Vector3d(5,6,7));TS_ASSERT(!hit);TS_ASSERT_EQUALS(frames.slotA,0U);TS_ASSERT_EQUALS(frames.slotB,2U);
 }
 void testActualRegisteredWallChangesXZAndTracksLiveEnable(){
  using namespace Reevengi::HD;auto wall=surface(true);RoomCollisionScene scene;TS_ASSERT(add(scene,wall));auto manager=sourceYawnSphereManager();auto profile=sourceYawnSegmentSphereProfile();YawnSphereFrames frames;YawnSceneSphere query(scene,manager,profile,frames);Math::Vector3d out;bool hit=false;
  const Math::Vector3d from(5,3,3),to(5,3,-7);TS_ASSERT(query.sweep(from,to,1,out,hit));TS_ASSERT(hit);TS_ASSERT(out.z()>0 && out.z()<2);TS_ASSERT_EQUALS(out.y(),3.f);
  scene.registry.proxies[0].objectEnabled=false;TS_ASSERT(query.sweep(from,to,1,out,hit));TS_ASSERT(!hit);TS_ASSERT_EQUALS(out,to);
 }
 void testVerticalCorrectionDoesNotReportYawnWallHit(){
  using namespace Reevengi::HD;auto floor=surface(false);RoomCollisionScene scene;TS_ASSERT(add(scene,floor));auto manager=sourceYawnSphereManager();auto profile=sourceYawnSegmentSphereProfile();YawnSphereFrames frames;YawnSceneSphere query(scene,manager,profile,frames);Math::Vector3d out;bool hit=true;
  TS_ASSERT(query.sweep(Math::Vector3d(5,3,5),Math::Vector3d(5,-7,5),1,out,hit));TS_ASSERT(out.y()>=1 && out.y()<2);TS_ASSERT(!hit);TS_ASSERT_EQUALS(out.x(),5.f);TS_ASSERT_EQUALS(out.z(),5.f);
 }
 void testRootAndBodyKeepDistinctMutableMaterialProfiles(){
  using namespace Reevengi::HD;auto wall=surface(true,0x100);RoomCollisionScene scene;TS_ASSERT(add(scene,wall));auto manager=sourceYawnSphereManager();auto profile=sourceYawnConstructedRootSphereProfile();YawnSphereFrames frames;YawnSceneSphere query(scene,manager,profile,frames);Math::Vector3d out;bool hit=true;
  const Math::Vector3d from(5,3,3),to(5,3,-7);TS_ASSERT(query.sweep(from,to,1,out,hit));TS_ASSERT(!hit);TS_ASSERT_EQUALS(profile.filter.triangleMask,0U);
  profile.filter.triangleMask=0x100;TS_ASSERT(query.sweep(from,to,1,out,hit));TS_ASSERT(hit);TS_ASSERT_EQUALS(profile.filter.triangleMask,0x100U);TS_ASSERT_EQUALS(profile.motion.overlapAllowance,0.f);TS_ASSERT_EQUALS(profile.motion.slide.flags,0U);
 }
 void testExplicitSelectedOwnerRunsPrimaryBeforeFallback(){
  using namespace Reevengi::HD;auto wall=surface(true);RoomCollisionScene scene;TS_ASSERT(add(scene,wall));auto manager=sourceYawnSphereManager();auto profile=sourceYawnSegmentSphereProfile();Notices staged;profile.callbacks.owner=&staged;profile.callbacks.primary=Notices::accept;profile.callbacks.fallback=Notices::alternative;profile.callbacks.argument=77;YawnSphereFrames frames;YawnSceneSphere query(scene,manager,profile,frames);Math::Vector3d out;bool hit=false;
  TS_ASSERT(query.sweep(Math::Vector3d(5,3,3),Math::Vector3d(5,3,-7),1,out,hit));TS_ASSERT(hit);TS_ASSERT(staged.primary>0);TS_ASSERT_EQUALS(staged.fallback,0U);TS_ASSERT_EQUALS(staged.argument,77U);
 }
 void testUnsupportedPopulatedFamiliesAndMissingBindingsRefuseAtomically(){
  using namespace Reevengi::HD;RoomCollisionScene scene;auto manager=sourceYawnSphereManager();auto profile=sourceYawnSegmentSphereProfile();YawnSphereFrames frames;frames.slotA=1;YawnSceneSphere query(scene,manager,profile,frames);Math::Vector3d out(99,98,97);bool hit=true;
  TS_ASSERT(!query.sweep(Math::Vector3d(),Math::Vector3d(1,2,3),1,out,hit));scene.lineRegistries.bound=true;
  for(uint family=0;family<4;++family){
   if(family==0)scene.lineRegistries.secondary.push_back(CollisionSecondaryObject());if(family==1)scene.lineRegistries.shapes.push_back(CollisionExtendedShape());if(family==2)scene.lineRegistries.models.push_back(CollisionExtendedModel());if(family==3)scene.lineRegistries.finalEntries.push_back(CollisionExtendedFinalEntry());
   TS_ASSERT(!query.sweep(Math::Vector3d(),Math::Vector3d(1,2,3),1,out,hit));scene.lineRegistries.secondary.clear();scene.lineRegistries.shapes.clear();scene.lineRegistries.models.clear();scene.lineRegistries.finalEntries.clear();
  }
  profile.motion.frameKind=1;TS_ASSERT(!query.sweep(Math::Vector3d(),Math::Vector3d(1,2,3),1,out,hit));TS_ASSERT_EQUALS(out,Math::Vector3d(99,98,97));TS_ASSERT(hit);TS_ASSERT_EQUALS(frames.slotA,1U);
 }
 void testAreaAddsExactly100AndUsesStationarySceneRecovery(){
  using namespace Reevengi::HD;auto wall=surface(true);RoomCollisionScene scene;TS_ASSERT(add(scene,wall));auto manager=sourceYawnSphereManager();auto profile=sourceYawnConstructedRootSphereProfile();YawnSphereFrames frames;YawnSceneSphere query(scene,manager,profile,frames);
  bool clear=true;TS_ASSERT(query.clearArea(Math::Vector3d(5,-97,.25f),1,clear));TS_ASSERT(!clear);
  // SameXZ at the supplied Y rather than Y+100 would hit this short wall.
  TS_ASSERT(query.clearArea(Math::Vector3d(5,3,.25f),1,clear));TS_ASSERT(clear);
  TS_ASSERT_EQUALS(profile.filter.triangleMask,0U);TS_ASSERT_EQUALS(frames.slotA,0U);TS_ASSERT_EQUALS(frames.slotB,2U);
 }
 void testAreaVerticalCorrectionRemainsClearAndUsesRootMaterialProfile(){
  using namespace Reevengi::HD;auto floor=surface(false);RoomCollisionScene scene;TS_ASSERT(add(scene,floor));auto manager=sourceYawnSphereManager();auto profile=sourceYawnConstructedRootSphereProfile();Notices notices;profile.callbacks.owner=&notices;profile.callbacks.primary=Notices::accept;YawnSphereFrames frames;YawnSceneSphere query(scene,manager,profile,frames);bool clear=false;
  Math::Vector3d resolved;bool changedXZ=true;const Math::Vector3d center(5,.25f,5);
  TS_ASSERT(query.sweep(center,center,1,resolved,changedXZ));TS_ASSERT(resolved.y()>.25f);TS_ASSERT(!changedXZ);
  TS_ASSERT(query.clearArea(Math::Vector3d(5,-99.75f,5),1,clear));TS_ASSERT(clear);TS_ASSERT(notices.primary>0);
  auto wall=surface(true,0x100);RoomCollisionScene masked;TS_ASSERT(add(masked,wall));YawnSceneSphere mutableQuery(masked,manager,profile,frames);
  TS_ASSERT(mutableQuery.clearArea(Math::Vector3d(5,-97,.25f),1,clear));TS_ASSERT(clear);
  profile.filter.triangleMask=0x100;TS_ASSERT(mutableQuery.clearArea(Math::Vector3d(5,-97,.25f),1,clear));TS_ASSERT(!clear);
 }
 void testAreaMissingOwnerAndInvalidRadiusPreserveOutputAndFrames(){
  using namespace Reevengi::HD;RoomCollisionScene scene;auto manager=sourceYawnSphereManager();auto profile=sourceYawnConstructedRootSphereProfile();YawnSphereFrames frames;frames.slotA=1;frames.slotB=2;YawnSceneSphere query(scene,manager,profile,frames);bool clear=true;
  TS_ASSERT(!query.clearArea(Math::Vector3d(),1,clear));TS_ASSERT(clear);TS_ASSERT_EQUALS(frames.slotA,1U);
  scene.lineRegistries.bound=true;TS_ASSERT(!query.clearArea(Math::Vector3d(),-1,clear));TS_ASSERT(clear);TS_ASSERT_EQUALS(frames.slotA,1U);
  clear=false;manager.bound=false;TS_ASSERT(!query.clearArea(Math::Vector3d(),1,clear));TS_ASSERT(!clear);TS_ASSERT_EQUALS(frames.slotA,1U);
 }
};
