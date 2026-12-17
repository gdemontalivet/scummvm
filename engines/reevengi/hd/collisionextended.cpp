/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/collisionextended.h"
namespace Reevengi { namespace HD {
static bool enumerate(const CollisionRegistryTree &tree,const CollisionPreparedLine *shape,uint count,Common::Array<uint> &ids) {
 if(!shape)return false;
 if(shape->cullingKind==7)return queryCollisionRegistryTree(tree,shape->bounds,count,ids);
 if(shape->cullingKind==2)return queryCollisionLineRegistryTree(tree,shape->endpoints[0],shape->endpoints[1],count,ids);
 return false;
}
static bool treeBoundsMeet(const CollisionPreparedLine &shape,const CollisionBox &box,bool &hit) {
 if(shape.cullingKind==2)return collisionLineIntersectsBox(box,shape.endpoints[0],shape.endpoints[1],hit);
 if(shape.cullingKind!=7)return false;
 bool next=true;
 for(uint a=0;a<3;++a) {
  const float lo=box.minimum.getData()[a],hi=box.maximum.getData()[a];
  if(!(lo>=-1.e30f && hi<=1.e30f && lo<=hi))return false;
  if(shape.bounds.minimum.getData()[a]>hi || lo>shape.bounds.maximum.getData()[a])next=false;
 }
 hit=next;return true;
}
static bool supported(uint kind) {return kind==2 || kind==7;}
static bool call(const CollisionExtendedQuery &q,CollisionExtendedCandidate &c,CollisionExtendedExecutor &executor,uint32 &result) {
 c.slotA=q.slotA;c.slotB=q.slotB;c.primitiveFilter=q.primitiveFilter;
 uint32 bits=0;if(!executor.executeExtended(q,c,bits))return false;
 // a43860 publishes only AL after row+5; other families return full EAX.
 result|=c.kind==kCollisionC8 ? bits&0xffU:bits;return true;
}
bool queryCollisionExtended(const CollisionExtendedScene &scene,const CollisionExtendedQuery &q,
 CollisionExtendedExecutor &executor,uint32 &returned) {
 if(!scene.bound || !q.shape || q.slotA>2 || q.slotB>2 ||
  (q.overrideShape && (!q.registryOverride || !q.geometryOverride)))return false;
 const auto &f=q.filter;const auto *broad=q.overrideShape ? q.registryOverride:q.shape;
 const auto *geometry=q.overrideShape ? q.geometryOverride:q.shape;
 if(!supported(broad->cullingKind) || !supported(geometry->cullingKind))return false;
 uint32 result=0;
 if(f.options&4) {
  if(!scene.roots)return false;
  for(uint bucket=0;bucket<32;++bucket)if(f.bucketMask&(1U<<bucket))for(uint family=0;family<2;++family) {
   Common::Array<uint> ids;if(!enumerate(scene.secondaryTrees[family][bucket],broad,scene.secondary.size(),ids))return false;
   for(uint id:ids) {
    const auto &o=scene.secondary[id];if(o.proxy>=scene.roots->proxies.size())return false;
    const auto &p=scene.roots->proxies[o.proxy];
    if(!p.enabled || (p.owner && p.owner==f.owner) || (f.ignoreKind==1 && p.identity==f.ignoredProxy) ||
     !(p.groupMask&f.groupMask) || !(p.bucketMask&f.bucketMask) ||
     !(f.options&(o.stationary ? 2:1)) || (f.ignoreKind==1 && o.identity==f.ignoredObject) || !o.enabled)continue;
    if(!o.identity || !p.identity || !p.resource)return false;
    CollisionExtendedCandidate c;c.kind=kCollisionSecondary;c.identity=o.identity;c.proxy=p.identity;c.object=o.object;
    c.bucket=bucket;c.family=family;c.broadShape=broad;c.geometryShape=geometry;c.frame=&o.frame;c.resource=p.resource;
    if(!call(q,c,executor,result))return false;
   }
  }
 }
 if(q.c8 && (f.options&8) && scene.c8Enabled) {
  for(uint bucket=0;bucket<32;++bucket)if(f.bucketMask&(1U<<bucket))for(uint family=0;family<2;++family) {
   Common::Array<uint> ids;if(!enumerate(scene.shapeTrees[family][bucket],broad,scene.shapes.size(),ids))return false;
   for(uint id:ids) {
    const auto &s=scene.shapes[id];if((s.flags&7)!=2 || !(s.flags&0x400) || (s.owner && s.owner==f.owner))continue;
    if(!s.identity)return false;
    CollisionExtendedCandidate c;c.kind=kCollisionC8;c.identity=s.identity;c.primitive=id;c.bucket=bucket;c.family=family;
    c.broadShape=broad;c.geometryShape=geometry;if(!call(q,c,executor,result))return false;
   }
  }
 }
 if(q.c9 && scene.c9Enabled) {
  Common::Array<uint> ids;if(!enumerate(scene.modelTree,broad,scene.models.size(),ids))return false;
  for(uint id:ids) {
   const auto &m=scene.models[id];
   if(!m.modelPresent || !m.renderDataPresent || !m.enabled || (m.flags&7)!=2 || !(m.flags&0x400) ||
    !(f.groupMask&m.groupMask) || !(f.bucketMask&m.bucketMask) || m.owner==f.owner ||
    (f.ignoreKind==3 && f.ignoredProxy==m.identity))continue;
   if(!m.identity)return false;
   for(uint mesh=0;mesh<m.meshes.size();++mesh)if(m.meshes[mesh].enabled) {
    const auto &part=m.meshes[mesh];
    for(uint tree=0;tree<part.trees.size();++tree) {
     bool overlap=false;
     //8742e0 first applies shape virtual44 to the subtree global bounds,
     // before its specialized87c400/8782e0 lane predicates.
     if(!treeBoundsMeet(*broad,part.trees[tree].bounds,overlap))return false;
     if(!overlap)continue;
     Common::Array<uint> leaves;
     const bool valid=broad->cullingKind==7 ? queryCollisionTree(part.trees[tree],broad->bounds,part.primitiveCount,leaves):
      broad->cullingKind==2 && queryCollisionLineTree(part.trees[tree],broad->endpoints[0],broad->endpoints[1],part.primitiveCount,leaves);
     if(!valid)return false;
     for(uint leaf:leaves) {
      CollisionExtendedCandidate c;c.kind=kCollisionC9;c.identity=m.identity;c.mesh=mesh;c.tree=tree;c.primitive=leaf;
      c.broadShape=broad;c.geometryShape=geometry;if(!call(q,c,executor,result))return false;
     }
    }
   }
  }
 }
 for(uint index=0;index<scene.finalEntries.size();++index) {
  const auto &entry=scene.finalEntries[index];if(!entry.enabled || !entry.resourcePresent)continue;
  if(!entry.identity)return false;
  CollisionExtendedCandidate c;c.kind=kCollisionFinal;c.identity=entry.identity;c.globalIndex=index;
  c.broadShape=geometry;c.geometryShape=geometry;if(!call(q,c,executor,result))return false;
 }
 returned=result;return true;
}
} }
