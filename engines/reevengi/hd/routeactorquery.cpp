/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/routeactorquery.h"
#include <cmath>
namespace Reevengi { namespace HD {
static float product(float a,float b){volatile float value=a*b;return value;}
bool queryRouteActors(const RouteActorRegistry &registry,const Math::Vector3d &from,
 const Math::Vector3d &to,RouteActorQueryResult &result){
 for(const auto &p:{from,to})for(float v:{p.x(),p.y(),p.z()})if(!(fabsf(v)<=100000))return false;
 Common::Array<uint32> identities;
 if(!enumerateRouteActors(registry,5,6,0xffffffffU,0,true,identities))return false;
 RouteActorQueryResult next;next.point=to;float prior=10000.f;
 for(uint32 identity:identities){
  const RouteActorRegistryEntry *entry=nullptr;
  if(!lookupRouteActor(registry,identity,entry))return false;
  if(!(entry->queryFlags&1))continue;
  if(!entry->body)return false;
  bool hit=false;Math::Vector3d point;
  if(!queryRouteActorBox(*entry->body,from,to,hit,point))return false;
  if(!hit)continue;
  const float dx=point.x()-from.x(),dy=point.y()-from.y(),dz=point.z()-from.z();
  const float distance=(product(dy,dy)+product(dx,dx))+product(dz,dz);
  if(distance<product(prior,prior)){
   prior=distance;next.hit=true;next.identity=identity;next.point=point;
  }
 }
 result=next;return true;
}
} }
