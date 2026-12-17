/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/collisionlinequery.h"
namespace Reevengi { namespace HD {
static bool finitePoint(const Math::Vector3d &p) {
 for(uint i=0;i<3;++i)if(!(p.getData()[i]>=-1.e30f && p.getData()[i]<=1.e30f))return false;return true;
}
static bool meets(const CollisionPreparedLine &line,const CollisionBox &box,bool &hit) {
 if(line.cullingKind==2)return collisionLineIntersectsBox(box,line.endpoints[0],line.endpoints[1],hit);
 if(line.cullingKind!=7)return false;
 bool next=true;
 for(uint a=0;a<3;++a) {
  const float lo=box.minimum.getData()[a],hi=box.maximum.getData()[a];
  if(!(lo>=-1.e30f && hi<=1.e30f && lo<=hi))return false;
  if(line.bounds.minimum.getData()[a]>hi || lo>line.bounds.maximum.getData()[a])next=false;
 }
 hit=next;return true;
}
static bool enabled(const CollisionStaticProxy &p,const CollisionRegistryFilter &f,bool dynamic) {
 return p.enabled && !(p.owner && p.owner==f.owner) &&
  !(f.ignoreKind==1 && p.identity==f.ignoredProxy) && (p.groupMask&f.groupMask) &&
  (p.bucketMask&f.bucketMask) && p.resource && (!dynamic || (f.options&(p.frame.stationary ? 2:1)));
}
static bool candidates(const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
 const CollisionPreparedLine &line,uint bucket,bool dynamic,Common::Array<uint> &out) {
 Common::Array<uint> next;
 if(!(filter.bucketMask&(1U<<bucket)) || (!dynamic && !(filter.options&2))){out=next;return true;}
 const CollisionRegistryTree *trees[]={dynamic ? &registry.stationary[bucket]:&registry.buckets[bucket],&registry.moving[bucket]};
 for(uint family=0;family<(dynamic ? 2U:1U);++family) {
  Common::Array<uint> ids;
  const bool valid=line.cullingKind==7 ? queryCollisionRegistryTree(*trees[family],line.bounds,registry.proxies.size(),ids):
   line.cullingKind==2 && queryCollisionLineRegistryTree(*trees[family],line.endpoints[0],line.endpoints[1],registry.proxies.size(),ids);
  if(!valid)return false;
  for(uint id:ids)if(enabled(registry.proxies[id],filter,dynamic)) {
   if(!registry.proxies[id].identity)return false;next.push_back(id);
  }
 }
 out=next;return true;
}
bool queryCollisionRootLine(const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
 const CollisionPreparedLine &query,uint slotA,uint slotB,const Math::Vector3d &padding,CollisionRootLineResult &result) {
 if(!(filter.options&4))return true;
 if(slotA>2 || slotB>2 || (query.cullingKind!=2 && query.cullingKind!=7) || query.query.edgeContact ||
  !finitePoint(query.query.origin) || !finitePoint(query.query.movement) || !finitePoint(query.query.direction) ||
  !(query.query.length>=0 && query.query.length<=1.e30f))return false;
 // Validate/rebuild the input through the same source callback even for
 // an empty registry; malformed data cannot masquerade as a valid miss.
 CollisionPreparedLine world;if(!prepareCollisionLineFrame(query,nullptr,padding,world))return false;
 auto next=result;
 for(uint stage=0;stage<2;++stage)for(uint bucket=0;bucket<32;++bucket) {
  Common::Array<uint> ids;if(!candidates(registry,filter,world,bucket,stage!=0,ids))return false;
  for(uint id:ids) {
   const auto &proxy=registry.proxies[id];
   if(!proxy.objectEnabled || proxy.objectExcluded || (filter.ignoreKind==1 && proxy.objectIdentity==filter.ignoredObject))continue;
   if(!proxy.objectIdentity)return false;
   CollisionQueryFrame frame;CollisionPreparedLine local=world;
   if(stage && (!bindCollisionQueryFrame(proxy.frame,slotA,slotB,frame) || !prepareCollisionLineFrame(world,&frame,padding,local)))return false;
   bool overlap=false;if(!meets(local,proxy.resource->objectBounds,overlap))return false;if(!overlap)continue;
   if(!meets(local,proxy.resource->trees[0].bounds,overlap))return false;if(!overlap)continue;
   bool changed=false;
   if(!querySbcLine(*proxy.resource,local.bounds,local.endpoints,local.cullingKind,local.query,filter.triangleMask,next.object,&changed))return false;
   if(changed){next.proxy=proxy.identity;next.subobject=proxy.objectIdentity;next.frame=frame;next.variant=0;}
  }
 }
 result=next;return true;
}
} }
