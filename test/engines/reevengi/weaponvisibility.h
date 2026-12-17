/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/weaponvisibility.h"
#include <limits>
class HDWeaponVisibilityTestSuite:public CxxTest::TestSuite {
 struct Publication:Reevengi::HD::CollisionLineScenePublicationHost {
  uint calls=0;
  bool notifyPrimaryLineSceneSelection(Reevengi::HD::CollisionLineSceneIdentity &,bool &,uint32)override{++calls;return false;}
  bool notifyFallbackLineSceneSelection(Reevengi::HD::CollisionLineSceneResult &,bool &,uint32)override{++calls;return false;}
  bool finalLineSceneCategory(const Reevengi::HD::CollisionLineSceneIdentity &,uint32 &)override{++calls;return false;}
 };
 struct Visibility:Reevengi::HD::WeaponTargetVisibility {
  mutable Common::Array<uint> actors;
  mutable Common::Array<Math::Vector3d> from,to;
  bool valid=true;uint blocked=~0U,fail=~0U;
  bool targetClear(uint actor,const Math::Vector3d &origin,const Math::Vector3d &midpoint,bool &clear)const override {
   actors.push_back(actor);from.push_back(origin);to.push_back(midpoint);
   if(!valid || actor==fail)return false;clear=actor!=blocked;return true;
  }
 };
 static Reevengi::HD::KnifeTarget target(uint id,float z=80){
  using namespace Reevengi::HD;KnifeTarget t;t.actor=id;t.position=Math::Vector3d(0,0,z);
  KnifeCapsule c;c.bottom=Math::Vector3d(0,80,z);c.height=40;c.radius=10;t.capsules.push_back(c);return t;
 }
 struct Scene {
  Reevengi::HD::SbcCollision wall;Reevengi::HD::CollisionStaticRegistry roots;
  Reevengi::HD::CollisionExtendedScene registry;Reevengi::HD::CollisionLineScene scene;
  Scene(){
   using namespace Reevengi::HD;registry.bound=registry.c8Enabled=registry.c9Enabled=true;registry.roots=&roots;scene.registries=&registry;
   wall.objectBounds={Math::Vector3d(-10,-10,-1),Math::Vector3d(10,10,1)};wall.trees[0].bounds=wall.objectBounds;wall.trees[0].nodes.resize(1);
   auto &node=wall.trees[0].nodes[0];node.flags=0x10;node.bounds[0]=wall.objectBounds;
   wall.mesh.vertices.push_back(Math::Vector3d(-10,-10,0));wall.mesh.vertices.push_back(Math::Vector3d(10,-10,0));wall.mesh.vertices.push_back(Math::Vector3d(0,10,0));
   SceneTriangle triangle;triangle.vertex[0]=0;triangle.vertex[1]=1;triangle.vertex[2]=2;triangle.surfaceNormal=Math::Vector3d(0,0,1);wall.mesh.triangles.push_back(triangle);
   CollisionPair pair;pair.face[1]=65535;pair.category=0x400;wall.pairs.push_back(pair);
   CollisionStaticProxy p;p.identity=11;p.objectIdentity=12;p.enabled=p.objectEnabled=true;p.resource=&wall;p.groupMask=2;p.bucketMask=1;uint handle;addCollisionProxy(roots,p,0,handle);
  }
 };
public:
 void testOriginUsesOnlyMappedBoneHeightAndMissingIdRetainsActorHeight(){
  using namespace Reevengi::HD;Common::Array<PlayerBone> bones;bones.resize(2);bones[0].animationId=0;bones[1].animationId=2;
  Common::Array<Math::Matrix4> pose;pose.resize(2);pose[0].setPosition(Math::Vector3d(900,200,900));pose[1].setPosition(Math::Vector3d(-800,120,-800));
  Math::Vector3d origin;TS_ASSERT(prepareWeaponVisibilityOrigin(Math::Vector3d(10,5,20),2,bones,pose,origin));TS_ASSERT_EQUALS(origin,Math::Vector3d(10,125,20));
  TS_ASSERT(prepareWeaponVisibilityOrigin(Math::Vector3d(10,5,20),9,bones,pose,origin));TS_ASSERT_EQUALS(origin,Math::Vector3d(10,5,20));
  pose[1].setPosition(Math::Vector3d(std::numeric_limits<float>::quiet_NaN(),120,0));TS_ASSERT(prepareWeaponVisibilityOrigin(Math::Vector3d(10,5,20),2,bones,pose,origin));TS_ASSERT_EQUALS(origin,Math::Vector3d(10,125,20));
 }
 void testMalformedPoseRefusesAtomically(){
  using namespace Reevengi::HD;Common::Array<PlayerBone> bones;bones.resize(2);bones[0].animationId=bones[1].animationId=2;Common::Array<Math::Matrix4> pose;pose.resize(2);
  Math::Vector3d origin(7,8,9);TS_ASSERT(!prepareWeaponVisibilityOrigin(Math::Vector3d(),2,bones,pose,origin));TS_ASSERT_EQUALS(origin,Math::Vector3d(7,8,9));
  pose.pop_back();TS_ASSERT(!prepareWeaponVisibilityOrigin(Math::Vector3d(),2,bones,pose,origin));TS_ASSERT_EQUALS(origin,Math::Vector3d(7,8,9));
 }
 void testCandidateQueriesOriginalMidpointAndShortCircuitsAcceptedCapsules(){
  using namespace Reevengi::HD;Common::Array<KnifeTarget> targets;targets.push_back(target(30));targets[0].capsules.push_back(targets[0].capsules[0]);
  const Math::Vector3d origin(4,110,8);Common::Array<uint> selected;Visibility visibility;
  TS_ASSERT(selectKnifeTargets(1,Math::Vector3d(),0,origin,visibility,targets,selected));TS_ASSERT_EQUALS(selected.size(),1U);TS_ASSERT_EQUALS(selected[0],30U);
  TS_ASSERT_EQUALS(visibility.actors.size(),1U);TS_ASSERT_EQUALS(visibility.actors[0],30U);TS_ASSERT_EQUALS(visibility.from[0],origin);TS_ASSERT_EQUALS(visibility.to[0],Math::Vector3d(0,100,80));
  visibility.blocked=30;visibility.actors.clear();TS_ASSERT(selectHandgunTargets(1,Math::Vector3d(),0,origin,visibility,targets,selected));TS_ASSERT(selected.empty());TS_ASSERT_EQUALS(visibility.actors.size(),2U);
 }
 void testSceneRefusalDoesNotPublishEarlierCandidatesOrAim(){
  using namespace Reevengi::HD;Common::Array<KnifeTarget> targets;targets.push_back(target(30));targets.push_back(target(31,90));Visibility visibility;visibility.fail=31;Common::Array<uint> selected;selected.push_back(777);
  TS_ASSERT(!selectShotgunTargets(1,Math::Vector3d(),0,Math::Vector3d(0,100,0),visibility,targets,selected));TS_ASSERT_EQUALS(selected.size(),1U);TS_ASSERT_EQUALS(selected[0],777U);TS_ASSERT_EQUALS(visibility.actors.size(),2U);
  int aim=77;float heading=9;TS_ASSERT(!selectFirearmAim(1,false,Math::Vector3d(),0,Math::Vector3d(0,100,0),visibility,targets,-1,aim,heading));TS_ASSERT_EQUALS(aim,77);TS_ASSERT_EQUALS(heading,9.f);
 }
 void testSourceGroupAndSurfaceMaskAndPublication(){
  using namespace Reevengi::HD;Scene fixture;Publication host;WeaponSceneVisibility visibility(fixture.scene,sourceCollisionLineConfig(),host);bool clear=true;
  TS_ASSERT(visibility.targetClear(11,Math::Vector3d(0,0,10),Math::Vector3d(0,0,-10),clear));TS_ASSERT(!clear);TS_ASSERT_EQUALS(host.calls,0U);
  fixture.roots.proxies[0].groupMask=1;TS_ASSERT(visibility.targetClear(11,Math::Vector3d(0,0,10),Math::Vector3d(0,0,-10),clear));TS_ASSERT(clear);
  fixture.roots.proxies[0].groupMask=2;fixture.wall.pairs[0].category=0x100;TS_ASSERT(visibility.targetClear(11,Math::Vector3d(0,0,10),Math::Vector3d(0,0,-10),clear));TS_ASSERT(clear);
 }
 void testUnboundSceneIsNotClearButOriginalTinyRayGateNeedsNoScene(){
  using namespace Reevengi::HD;CollisionLineScene scene;Publication host;WeaponSceneVisibility visibility(scene,sourceCollisionLineConfig(),host);bool clear=false;
  TS_ASSERT(!visibility.targetClear(1,Math::Vector3d(0,0,10),Math::Vector3d(0,0,-10),clear));TS_ASSERT(!clear);
  TS_ASSERT(visibility.targetClear(1,Math::Vector3d(),Math::Vector3d(),clear));TS_ASSERT(clear);TS_ASSERT_EQUALS(host.calls,0U);
 }
 void testC8TargetOwnerIsNotExcludedAndMissingTerrainOwnerRefuses(){
  using namespace Reevengi::HD;Scene fixture;fixture.roots.proxies[0].groupMask=0;
  CollisionExtendedShape registered;registered.identity=77;registered.owner=30;registered.flags=0x402;fixture.registry.shapes.push_back(registered);
  CollisionBox bounds={Math::Vector3d(-2,-2,-2),Math::Vector3d(2,2,2)};uint handle;TS_ASSERT(insertCollisionRegistryLeaf(fixture.registry.shapeTrees[0][0],bounds,0,handle));
  CollisionLineShapeResource resource;resource.identity=77;resource.groupMask=2;resource.bucketMask=1;resource.bounds=bounds;
  CollisionLineShapePrimitive p;p.enabled=true;p.category=0x400;p.bounds=bounds;p.shape.kind=5;p.shape.data.push_back(0);p.shape.data.push_back(0);p.shape.data.push_back(0);p.shape.data.push_back(1);resource.primitives.push_back(p);fixture.scene.shapes.push_back(resource);
  Publication host;WeaponSceneVisibility visibility(fixture.scene,sourceCollisionLineConfig(),host);bool clear=true;
  TS_ASSERT(visibility.targetClear(30,Math::Vector3d(0,0,10),Math::Vector3d(0,0,-10),clear));TS_ASSERT(!clear);
  CollisionExtendedFinalEntry final;final.identity=99;final.enabled=final.resourcePresent=true;fixture.registry.finalEntries.push_back(final);clear=true;
  TS_ASSERT(!visibility.targetClear(30,Math::Vector3d(0,0,10),Math::Vector3d(0,0,-10),clear));TS_ASSERT(clear);
 }
};
