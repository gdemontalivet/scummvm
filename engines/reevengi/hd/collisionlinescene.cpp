/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/collisionlinescene.h"
namespace Reevengi { namespace HD {
static bool finite(float value){return value>=-3.4028234663852886e+38f && value<=3.4028234663852886e+38f;}
static bool vector(const Math::Vector3d &v){return finite(v.x()) && finite(v.y()) && finite(v.z());}
static bool meets(const CollisionPreparedLine &line,const CollisionBox &box,bool &hit){
 if(line.cullingKind==2)return collisionLineIntersectsBox(box,line.endpoints[0],line.endpoints[1],hit);
 if(line.cullingKind!=7)return false;bool next=true;
 for(uint a=0;a<3;++a){const float lo=box.minimum.getData()[a],hi=box.maximum.getData()[a];
  if(!finite(lo) || !finite(hi) || lo>hi)return false;
  if(line.bounds.minimum.getData()[a]>hi || lo>line.bounds.maximum.getData()[a])next=false;
 }
 hit=next;return true;
}
static bool enumerate(const CollisionRegistryTree &tree,const CollisionPreparedLine &shape,uint count,Common::Array<uint> &ids){
 return shape.cullingKind==7 ? queryCollisionRegistryTree(tree,shape.bounds,count,ids):
  shape.cullingKind==2 && queryCollisionLineRegistryTree(tree,shape.endpoints[0],shape.endpoints[1],count,ids);
}
static bool predicate(const CollisionExtendedQuery &query,CollisionLineSceneHost *host,
 const CollisionLineScenePrimitive &primitive,bool &accepted){
 if(!query.primitiveFilter){accepted=true;return true;}
 return host && host->acceptLinePrimitive(primitive,accepted);
}
static bool sbc(const SbcCollision &resource,const CollisionPreparedLine &local,const CollisionPreparedLine &culling,
 const CollisionExtendedQuery &query,CollisionLineSceneHost *host,CollisionLineSceneIdentity owner,
 CollisionLineSceneResult &state,uint32 &returned){
 bool overlap=false;if(!meets(culling,resource.trees[0].bounds,overlap))return false;if(!overlap){returned=0;return true;}
 Common::Array<uint> leaves;
 const bool valid=culling.cullingKind==7 ? queryCollisionTree(resource.trees[0],culling.bounds,resource.pairs.size(),leaves):
  culling.cullingKind==2 && queryCollisionLineTree(resource.trees[0],culling.endpoints[0],culling.endpoints[1],resource.pairs.size(),leaves);
 if(!valid)return false;uint32 bits=0;
 for(uint id:leaves){
  if(id>=resource.pairs.size())return false;const auto &pair=resource.pairs[id];
  if(!collisionAttributeMatches(query.filter.triangleMask,pair.category))continue;
  const uint count=pair.face[1]==65535 ? 1:2;bool allowed[2]={true,true};
  owner.pair=owner.primitive=owner.rawPrimitive=id;owner.material=pair.attribute;
  // a43590 evaluates both faces before the paired/singleton route. The
  // predicate receives source metadata even if it vetoes malformed geometry.
  if(query.primitiveFilter)for(uint side=0;side<count;++side){
   CollisionLineScenePrimitive p;p.owner=owner;p.owner.face=pair.face[side];p.owner.geometryPrimitive=pair.face[side];p.sbc=&resource;
   if(!predicate(query,host,p,allowed[side]))return false;
  }
  if(!allowed[0] && (count==1 || !allowed[1]))continue;
  auto selected=state.contact.selected;bool accepted=false;uint side=allowed[0] ? 0:1;
  Math::Vector3d vertices[6],normal;
  if(count==2 && allowed[0] && allowed[1]){
   for(uint face=0;face<2;++face){
    if(pair.face[face]>=resource.mesh.triangles.size())return false;const auto &triangle=resource.mesh.triangles[pair.face[face]];
    if(!face)normal=triangle.surfaceNormal;
    for(uint v=0;v<3;++v){if(triangle.vertex[v]>=resource.mesh.vertices.size())return false;vertices[face*3+v]=resource.mesh.vertices[triangle.vertex[v]];}
   }
   const byte seam[]={byte(pair.edgeData[0]),byte(pair.edgeData[0]>>8),byte(pair.edgeData[1]),byte(pair.edgeData[1]>>8)};
   if(!accumulateCollisionLinePair(vertices,normal,seam,local.query,selected,side,accepted))return false;
  }else{
   if(pair.face[side]>=resource.mesh.triangles.size())return false;const auto &triangle=resource.mesh.triangles[pair.face[side]];normal=triangle.surfaceNormal;
   for(uint v=0;v<3;++v){if(triangle.vertex[v]>=resource.mesh.vertices.size())return false;vertices[v]=resource.mesh.vertices[triangle.vertex[v]];}
   if(!accumulateCollisionLineTriangle(vertices,normal,local.query,selected,accepted))return false;
  }
  if(accepted){selected.category=pair.category;state.contact.selected=selected;state.contact.customScope=true;
   owner.face=owner.geometryPrimitive=pair.face[side];state.owner=owner;bits|=1;}
 }
 returned=bits;return true;
}
static bool roots(const CollisionStaticRegistry &registry,const CollisionExtendedQuery &query,
 const Math::Vector3d &padding,CollisionLineSceneHost *host,CollisionLineSceneResult &state,uint32 &returned){
 const auto &filter=query.filter;if(!(filter.options&4)){returned=0;return true;}
 // Reuse the separately proven ordinary path for its exact supported owner.
 if(!query.primitiveFilter && !query.overrideShape){
  CollisionRootLineResult root;root.object.selected=state.contact.selected;
  if(!queryCollisionRootLine(registry,filter,*query.shape,query.slotA,query.slotB,padding,root))return false;
  if(root.proxy){CollisionLineSceneIdentity owner;owner.kind=kCollisionLineRoot;owner.identity=owner.proxy=root.proxy;owner.subobject=root.subobject;owner.object=0;
   owner.pair=owner.primitive=owner.rawPrimitive=root.object.pair;owner.face=owner.geometryPrimitive=root.object.face;
   owner.frame=root.frame;owner.variant=root.variant;
   // Resolve the selected material from the actual selected registration.
   const SbcCollision *resource=nullptr;for(const auto &p:registry.proxies)if(p.identity==root.proxy){if(resource)return false;resource=p.resource;}
   if(!resource || owner.pair>=resource->pairs.size())return false;owner.material=resource->pairs[owner.pair].attribute;
   state.contact.selected=root.object.selected;state.contact.customScope=true;state.owner=owner;returned=1;
  }else returned=0;
  return true;
 }
 const auto &broad=query.overrideShape ? *query.registryOverride:*query.shape;uint32 bits=0;
 for(uint stage=0;stage<2;++stage)for(uint bucket=0;bucket<32;++bucket){
  if(!(filter.bucketMask&(1U<<bucket)) || (!stage && !(filter.options&2)))continue;
  const CollisionRegistryTree *families[]={stage ? &registry.stationary[bucket]:&registry.buckets[bucket],&registry.moving[bucket]};
  for(uint family=0;family<(stage ? 2U:1U);++family){
   Common::Array<uint> ids;if(!enumerate(*families[family],broad,registry.proxies.size(),ids))return false;
   for(uint id:ids){
    const auto &p=registry.proxies[id];
    if(!p.enabled || (p.owner && p.owner==filter.owner) || (filter.ignoreKind==1 && p.identity==filter.ignoredProxy) ||
     !(p.groupMask&filter.groupMask) || !(p.bucketMask&filter.bucketMask) || !p.resource ||
     (stage && !(filter.options&(p.frame.stationary ? 2:1))) || !p.objectEnabled || p.objectExcluded ||
     (filter.ignoreKind==1 && p.objectIdentity==filter.ignoredObject))continue;
    if(!p.identity || !p.objectIdentity)return false;
    CollisionLineSceneIdentity owner;owner.kind=kCollisionLineRoot;owner.identity=owner.proxy=p.identity;owner.subobject=p.objectIdentity;owner.object=0;
    CollisionPreparedLine local;
    if(stage && !bindCollisionQueryFrame(p.frame,query.slotA,query.slotB,owner.frame))return false;
    if(!prepareCollisionLineFrame(*query.shape,stage ? &owner.frame:nullptr,padding,local))return false;
    const auto &culling=query.overrideShape ? *query.geometryOverride:local;
    bool overlap=false;if(!meets(culling,p.resource->objectBounds,overlap))return false;if(!overlap)continue;
    uint32 accepted=0;if(!sbc(*p.resource,local,culling,query,host,owner,state,accepted))return false;bits|=accepted;
   }
  }
 }
 returned=bits;return true;
}
class SceneExecutor:public CollisionExtendedExecutor {
 const CollisionLineScene &_scene;const Math::Vector3d &_padding;CollisionLineSceneHost *_host;CollisionLineSceneResult &_state;
 class ModelHost:public CollisionLineModelHost {
  CollisionLineSceneHost *_host;CollisionLineScenePrimitive _primitive;
 public:
  ModelHost(CollisionLineSceneHost *host,const CollisionLineScenePrimitive &p):_host(host),_primitive(p){}
  bool acceptModelPrimitive(uint mesh,uint tree,uint primitive,uint raw,uint material,bool &accepted)override{
   auto p=_primitive;p.owner.mesh=mesh;p.owner.tree=tree;p.owner.primitive=primitive;p.owner.rawPrimitive=raw;p.owner.material=material;
   return _host && _host->acceptLinePrimitive(p,accepted);
  }
 };
public:
 SceneExecutor(const CollisionLineScene &scene,const Math::Vector3d &padding,CollisionLineSceneHost *host,CollisionLineSceneResult &state):_scene(scene),_padding(padding),_host(host),_state(state){}
 bool executeExtended(const CollisionExtendedQuery &query,const CollisionExtendedCandidate &c,uint32 &returned)override{
  if(!c.geometryShape || !query.shape)return false;
  CollisionLineSceneIdentity owner;owner.identity=c.identity;owner.proxy=c.proxy;owner.object=c.object;owner.mesh=c.mesh;owner.tree=c.tree;owner.primitive=c.primitive;owner.globalIndex=c.globalIndex;
  if(c.kind==kCollisionFinal)return _host && _host->executeFinalLineTerrain(query,c,_padding,_state,returned);
  CollisionPreparedLine local;
  if(c.kind==kCollisionSecondary){
   owner.kind=kCollisionLineSecondary;owner.subobject=c.identity;
   const SbcCollision *resource=nullptr;
   for(const auto &r:_scene.secondary)if(r.identity==c.identity && r.proxy==c.proxy && r.object==c.object){if(resource || !r.resource)return false;resource=r.resource;}
   if(!resource || !c.frame || !bindCollisionQueryFrame(*c.frame,c.slotA,c.slotB,owner.frame) ||
    !prepareCollisionLineFrame(*query.shape,&owner.frame,_padding,local))return false;
   // Object+20 is also the selected scope byte49. Its registry filter
   // value is explicit and may differ from a generic frame classification.
   for(const auto &object:_scene.registries->secondary)if(&object.frame==c.frame)owner.frame.stationary=object.stationary;
   const auto &culling=query.overrideShape ? *c.geometryShape:local;
   return sbc(*resource,local,culling,query,_host,owner,_state,returned);
  }
  if(c.kind==kCollisionC8){
   owner.kind=kCollisionLineC8;owner.variant=c.identity;
   if(query.filter.ignoreKind==2 && query.filter.ignoredProxy==c.identity){returned=0;return true;}
   const CollisionLineShapeResource *resource=nullptr;for(const auto &r:_scene.shapes)if(r.identity==c.identity){if(resource)return false;resource=&r;}
   if(!resource)return false;
   if(!(resource->groupMask&query.filter.groupMask) || !(resource->bucketMask&query.filter.bucketMask)){returned=0;return true;}
   bool overlap=false;if(!meets(*c.broadShape,resource->bounds,overlap))return false;if(!overlap){returned=0;return true;}
   if(!bindCollisionQueryFrame(resource->frame,c.slotA,c.slotB,owner.frame) || !prepareCollisionLineFrame(*query.shape,&owner.frame,_padding,local))return false;
   const auto &culling=query.overrideShape ? *c.geometryShape:local;uint32 bits=0;
   for(uint id=0;id<resource->primitives.size();++id){
    const auto &p=resource->primitives[id];if(!p.enabled || !collisionAttributeMatches(query.filter.triangleMask,p.category))continue;
    owner.primitive=id;CollisionLineScenePrimitive primitive;primitive.owner=owner;primitive.shape=resource;bool allowed=true;
    if(!predicate(query,_host,primitive,allowed))return false;if(!allowed)continue;
    if(!meets(culling,p.bounds,overlap))return false;if(!overlap)continue;
    bool accepted=false;if(!accumulateCollisionLineCustom(p.shape,local,_state.contact,accepted))return false;
    if(accepted){_state.owner=owner;bits|=1;}
   }
   returned=bits;return true;
  }
  if(c.kind==kCollisionC9){
   owner.kind=kCollisionLineC9;const CollisionLineModelResource *resource=nullptr;
   for(const auto &r:_scene.models)if(r.identity==c.identity){if(resource || !r.resource)return false;resource=r.resource;}
   if(!resource)return false;
   CollisionLineScenePrimitive primitive;primitive.owner=owner;primitive.model=resource;ModelHost host(_host,primitive);
   CollisionLineModelResult result;result.contact=_state.contact;bool accepted=false;
   if(!executeCollisionLineModelPrimitive(*resource,c.mesh,c.tree,c.primitive,*query.shape,_padding,query.filter.triangleMask,
    query.primitiveFilter,query.primitiveFilter ? &host:nullptr,result,accepted))return false;
   if(accepted){_state.contact=result.contact;owner.rawPrimitive=result.rawPrimitive;owner.geometryPrimitive=result.geometryPrimitive;owner.material=result.material;_state.owner=owner;}
   returned=accepted ? 1:0;return true;
  }
  return false;
 }
};
bool queryCollisionLineScene(const CollisionLineScene &scene,const CollisionExtendedQuery &query,
 const Math::Vector3d &padding,CollisionLineSceneHost *host,CollisionLineSceneResult &result,uint32 &returned){
 if(!scene.registries || !scene.registries->bound || !query.shape || query.slotA>2 || query.slotB>2 ||
  (query.overrideShape && (!query.registryOverride || !query.geometryOverride)))return false;
 const auto &q=query.shape->query;
 if(q.edgeContact || !vector(q.origin) || !vector(q.movement) || !vector(q.direction) || !finite(q.length) || q.length<=0 ||
  !finite(result.contact.selected.fraction) || !finite(result.contact.separation))return false;
 CollisionPreparedLine validated;if(!prepareCollisionLineFrame(*query.shape,nullptr,padding,validated))return false;
 auto next=result;uint32 bits=0;
 if(query.filter.options&4){if(!scene.registries->roots || !roots(*scene.registries->roots,query,padding,host,next,bits))return false;}
 SceneExecutor executor(scene,padding,host,next);uint32 extended=0;
 if(!queryCollisionExtended(*scene.registries,query,executor,extended))return false;
 result=next;returned=bits|extended;return true;
}
} }
