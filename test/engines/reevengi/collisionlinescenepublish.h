/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisionlinescenepublish.h"
#include <limits>
class HDCollisionLineScenePublishTestSuite:public CxxTest::TestSuite {
 struct Fixture {
  Reevengi::HD::CollisionStaticRegistry roots;Reevengi::HD::CollisionExtendedScene registry;
  Reevengi::HD::CollisionLineScene scene;Reevengi::HD::SbcCollision root,secondary;
  Reevengi::HD::CollisionLineModelResource model;
  Fixture(){
   using namespace Reevengi::HD;registry.bound=true;registry.roots=&roots;scene.registries=&registry;
   CollisionPair p;p.category=1;root.pairs.push_back(p);p.category=2;secondary.pairs.push_back(p);
   CollisionStaticProxy proxy;proxy.identity=11;proxy.objectIdentity=12;proxy.resource=&root;roots.proxies.push_back(proxy);
   CollisionSecondaryObject object;object.identity=22;object.proxy=0;object.object=3;registry.secondary.push_back(object);
   CollisionLineSecondaryResource binding;binding.identity=22;binding.proxy=11;binding.object=3;binding.resource=&secondary;scene.secondary.push_back(binding);
   CollisionExtendedShape shape;shape.identity=33;registry.shapes.push_back(shape);CollisionLineShapeResource shapes;shapes.identity=33;CollisionLineShapePrimitive primitive;primitive.category=8;shapes.primitives.push_back(primitive);scene.shapes.push_back(shapes);
   CollisionExtendedModel m;m.identity=44;m.modelPresent=true;m.flags=2;registry.models.push_back(m);model.primitives.resize(2);model.primitives[0].material=0;model.primitives[1].material=1;model.materialCategories.push_back(4);model.materialCategories.push_back(16);model.meshes.resize(1);model.meshes[0].primitiveMap.push_back(1);CollisionLineModelBinding mb;mb.identity=44;mb.resource=&model;scene.models.push_back(mb);
   CollisionExtendedFinalEntry final;final.identity=55;registry.finalEntries.push_back(final);
  }
  Reevengi::HD::CollisionLineSceneIdentity owner(Reevengi::HD::CollisionLineSceneKind kind){
   using namespace Reevengi::HD;CollisionLineSceneIdentity o;o.kind=kind;o.pair=o.primitive=o.rawPrimitive=o.globalIndex=0;
   if(kind==kCollisionLineRoot){o.identity=o.proxy=11;o.subobject=12;o.object=0;}
   if(kind==kCollisionLineSecondary){o.identity=o.subobject=22;o.proxy=11;o.object=3;}
   if(kind==kCollisionLineC8)o.identity=33;if(kind==kCollisionLineC9){o.identity=44;o.geometryPrimitive=1;o.material=1;}
   if(kind==kCollisionLineFinal)o.identity=55;return o;
  }
  Reevengi::HD::CollisionLineSceneResult contact(){
   using namespace Reevengi::HD;CollisionLineSceneResult c;c.owner=owner(kCollisionLineRoot);c.contact.selected.hit=true;
   c.contact.selected.point=Math::Vector3d(1,2,3);c.contact.selected.normal=Math::Vector3d(0,0,-1);c.contact.selected.plane.normal=Math::Vector3d(0,.25f,0);c.contact.selected.plane.offset=-.5f;c.contact.selected.fraction=.25f;c.contact.travel=9;return c;
  }
 };
 struct Host:Reevengi::HD::CollisionLineScenePublicationHost {
  uint primary=0,fallback=0,final=0;bool valid=true,replace=false,changeRaw=false,unowned=false;
  Reevengi::HD::CollisionLineSceneIdentity replacement;
  bool notifyPrimaryLineSceneSelection(Reevengi::HD::CollisionLineSceneIdentity &scope,bool &sourceFallback,uint32 argument)override{
   ++primary;TS_ASSERT_EQUALS(argument,77U);TS_ASSERT_EQUALS(scope.identity,11U);if(replace)scope=replacement;if(unowned){scope=Reevengi::HD::CollisionLineSceneIdentity();sourceFallback=true;}return valid;
  }
  bool notifyFallbackLineSceneSelection(Reevengi::HD::CollisionLineSceneResult &selected,bool &sourceFallback,uint32 argument)override{
   ++fallback;TS_ASSERT_EQUALS(argument,77U);TS_ASSERT_EQUALS(selected.contact.selected.point,Math::Vector3d(1,2,3));if(replace)selected.owner=replacement;
   if(changeRaw){selected.contact.selected.point=Math::Vector3d(2,3,4);selected.contact.travel=19;selected.contact.initialContact=true;}
   if(unowned){selected.owner=Reevengi::HD::CollisionLineSceneIdentity();sourceFallback=true;}return valid;
  }
  bool finalLineSceneCategory(const Reevengi::HD::CollisionLineSceneIdentity &scope,uint32 &category)override{
   ++final;TS_ASSERT_EQUALS(scope.identity,55U);category=32;return valid;
  }
 };
 static Reevengi::HD::CollisionLineSceneNotification notification(){Reevengi::HD::CollisionLineSceneNotification n;n.bound=n.ownerPresent=n.primaryPresent=n.fallbackPresent=true;n.argument=77;return n;}
public:
 void testEveryBoundFamilyResolvesActualSelectedMetadata(){
  using namespace Reevengi::HD;Fixture f;Host h;const uint32 expected[]={1,2,8,4,32};uint n=0;
  for(auto kind:{kCollisionLineRoot,kCollisionLineSecondary,kCollisionLineC8,kCollisionLineC9,kCollisionLineFinal}){
   uint32 category=99;TS_ASSERT(resolveCollisionLineSceneCategory(f.scene,f.owner(kind),false,h,category));TS_ASSERT_EQUALS(category,expected[n++]);
  }
  TS_ASSERT_EQUALS(h.final,1U);
 }
 void testPrimaryTakesPrecedenceAndCanReplaceScopeBeforeConversion(){
  using namespace Reevengi::HD;Fixture f;Host h;h.replace=true;h.replacement=f.owner(kCollisionLineSecondary);h.replacement.variant=1;h.replacement.frame.transformed=true;h.replacement.frame.matrix[0].value[5]=3;h.replacement.frame.matrix[0].value[13]=10;
  auto c=f.contact();uint32 bits=99;TS_ASSERT(publishCollisionLineSceneContact(f.scene,sourceCollisionLineConfig().rules,notification(),h,c,bits));
  TS_ASSERT_EQUALS(h.primary,1U);TS_ASSERT_EQUALS(h.fallback,0U);TS_ASSERT_EQUALS(c.owner.identity,22U);TS_ASSERT_EQUALS(c.contact.selected.category,2U);TS_ASSERT_EQUALS(c.contact.selected.point,Math::Vector3d(1,16,3));TS_ASSERT_EQUALS(c.contact.selected.plane.normal,Math::Vector3d(0,.75f,0));TS_ASSERT_EQUALS(c.contact.selected.plane.offset,-12.f);TS_ASSERT(bits&0x20);TS_ASSERT_EQUALS(c.contact.travel,9.f);
 }
 void testFallbackMutatesFullResultBeforeWorldPublication(){
  using namespace Reevengi::HD;Fixture f;Host h;h.changeRaw=h.replace=true;h.replacement=f.owner(kCollisionLineC8);h.replacement.frame.transformed=true;h.replacement.frame.matrix[0].value[0]=2;
  auto n=notification();n.primaryPresent=false;auto c=f.contact();uint32 bits=99;TS_ASSERT(publishCollisionLineSceneContact(f.scene,sourceCollisionLineConfig().rules,n,h,c,bits));
  TS_ASSERT_EQUALS(h.fallback,1U);TS_ASSERT_EQUALS(c.contact.selected.point,Math::Vector3d(4,3,4));TS_ASSERT_EQUALS(c.contact.travel,19.f);TS_ASSERT(c.contact.initialContact);TS_ASSERT_EQUALS(c.contact.selected.category,8U);
 }
 void testConfirmedOwnerAbsenceGatesBothHandlers(){
  using namespace Reevengi::HD;Fixture f;Host h;auto n=notification();n.ownerPresent=false;auto c=f.contact();uint32 bits=99;
  TS_ASSERT(publishCollisionLineSceneContact(f.scene,sourceCollisionLineConfig().rules,n,h,c,bits));TS_ASSERT_EQUALS(h.primary+h.fallback,0U);TS_ASSERT_EQUALS(c.contact.selected.category,1U);
  n.bound=false;bits=99;TS_ASSERT(!publishCollisionLineSceneContact(f.scene,sourceCollisionLineConfig().rules,n,h,c,bits));TS_ASSERT_EQUALS(bits,99U);
 }
 void testUnownedFallbackRequiresExplicitScopeProvenance(){
  using namespace Reevengi::HD;Fixture f;Host h;uint32 category=99;CollisionLineSceneIdentity empty;
  TS_ASSERT(!resolveCollisionLineSceneCategory(f.scene,empty,false,h,category));TS_ASSERT_EQUALS(category,99U);TS_ASSERT(resolveCollisionLineSceneCategory(f.scene,empty,true,h,category));TS_ASSERT_EQUALS(category,0x3fffffffU);
  category=99;TS_ASSERT(!resolveCollisionLineSceneCategory(f.scene,f.owner(kCollisionLineRoot),true,h,category));TS_ASSERT_EQUALS(category,99U);
  h.unowned=true;auto c=f.contact();uint32 bits=99;TS_ASSERT(publishCollisionLineSceneContact(f.scene,sourceCollisionLineConfig().rules,notification(),h,c,bits));TS_ASSERT_EQUALS(c.owner.kind,kCollisionLineNone);TS_ASSERT_EQUALS(c.contact.selected.category,0x3fffffffU);
 }
 void testMissingAmbiguousAndStaleRawMetadataRefuse(){
  using namespace Reevengi::HD;Fixture f;Host h;uint32 category=99;auto owner=f.owner(kCollisionLineRoot);f.roots.proxies.push_back(f.roots.proxies[0]);TS_ASSERT(!resolveCollisionLineSceneCategory(f.scene,owner,false,h,category));TS_ASSERT_EQUALS(category,99U);f.roots.proxies.pop_back();owner.subobject=99;TS_ASSERT(!resolveCollisionLineSceneCategory(f.scene,owner,false,h,category));
  owner=f.owner(kCollisionLineC9);owner.primitive=99;TS_ASSERT(!resolveCollisionLineSceneCategory(f.scene,owner,false,h,category));owner.primitive=0;owner.rawPrimitive=99;owner.geometryPrimitive=99;owner.material=99;TS_ASSERT(resolveCollisionLineSceneCategory(f.scene,owner,false,h,category));TS_ASSERT_EQUALS(category,4U);
  f.scene.models.push_back(f.scene.models[0]);category=99;TS_ASSERT(!resolveCollisionLineSceneCategory(f.scene,owner,false,h,category));TS_ASSERT_EQUALS(category,99U);
 }
 void testModelPublicationUsesLeafWhileFilteringUsesBasePlusLeaf(){
  using namespace Reevengi::HD;Fixture f;Host h;auto owner=f.owner(kCollisionLineC9);
  f.model.primitives.resize(5);f.model.primitives[4].material=1;
  owner.primitive=0;owner.rawPrimitive=4;owner.material=1;uint32 category=99;
  TS_ASSERT(resolveCollisionLineSceneCategory(f.scene,owner,false,h,category));TS_ASSERT_EQUALS(category,4U);
  owner.primitive=1;TS_ASSERT(resolveCollisionLineSceneCategory(f.scene,owner,false,h,category));TS_ASSERT_EQUALS(category,16U);
  // Only proven absence may choose the default. A malformed modeled owner
  // cannot silently turn into a clear/unowned selected scope.
  f.registry.models[0].modelPresent=false;category=99;
  TS_ASSERT(!resolveCollisionLineSceneCategory(f.scene,owner,false,h,category));TS_ASSERT_EQUALS(category,99U);
  f.registry.models[0].modelPresent=true;f.registry.models[0].flags=3;
  TS_ASSERT(!resolveCollisionLineSceneCategory(f.scene,owner,false,h,category));TS_ASSERT_EQUALS(category,99U);
 }
 void testRefusalIsAtomicAfterIssuedNotificationAndWorldArithmetic(){
  using namespace Reevengi::HD;Fixture f;Host h;h.replace=true;h.replacement=f.owner(kCollisionLineFinal);h.replacement.globalIndex=99;h.replacement.frame.transformed=true;h.replacement.frame.matrix[0].value[0]=3;
  auto c=f.contact();uint32 bits=99;TS_ASSERT(!publishCollisionLineSceneContact(f.scene,sourceCollisionLineConfig().rules,notification(),h,c,bits));TS_ASSERT_EQUALS(h.primary,1U);TS_ASSERT_EQUALS(h.final,0U);TS_ASSERT_EQUALS(c.owner.identity,11U);TS_ASSERT_EQUALS(c.contact.selected.point,Math::Vector3d(1,2,3));TS_ASSERT_EQUALS(bits,99U);
  h.replacement=f.owner(kCollisionLineFinal);h.valid=false;TS_ASSERT(!publishCollisionLineSceneContact(f.scene,sourceCollisionLineConfig().rules,notification(),h,c,bits));TS_ASSERT_EQUALS(h.final,0U);TS_ASSERT_EQUALS(bits,99U);
 }
 void testInvalidWorldConversionPrecedesMetadataAndMissNeedsNoOwner(){
  using namespace Reevengi::HD;Fixture f;Host h;auto c=f.contact();c.owner=f.owner(kCollisionLineFinal);c.owner.frame.transformed=true;c.owner.frame.matrix[0].value[0]=std::numeric_limits<float>::quiet_NaN();auto n=notification();n.ownerPresent=false;uint32 bits=99;
  TS_ASSERT(!publishCollisionLineSceneContact(f.scene,sourceCollisionLineConfig().rules,n,h,c,bits));TS_ASSERT_EQUALS(h.final,0U);TS_ASSERT_EQUALS(bits,99U);
  CollisionLineScene scene;c.contact.selected.hit=false;n.bound=false;TS_ASSERT(publishCollisionLineSceneContact(scene,sourceCollisionLineConfig().rules,n,h,c,bits));TS_ASSERT_EQUALS(bits,0U);TS_ASSERT_EQUALS(h.primary+h.fallback+h.final,0U);
 }
};
