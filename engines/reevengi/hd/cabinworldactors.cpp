/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "cabinnative.h"
#include "lisanative.h"
#include "lisanativechain.h"
namespace Reevengi { namespace HD {
CabinNativeOwner::~CabinNativeOwner(){retireWorldActors();}
bool CabinNativeOwner::retireWorldActors(){
 _worldBound=false;bool result=true;
 for(auto&actor:_world)result=retireWorldActor(actor)&&result;
 return result;
}
bool CabinNativeOwner::retireWorldActor(WorldActor&a){
 if((a.life.handle.high>>16)!=0xffffU){
  if(!_engine._nativeActorLives.unregister4EC260(a.life,_engine._status))return false;
  a.life.handle.high|=0xffff0000U;
 }
 cabinNativeMarkRemovedFlags5356A0(a.life);a.life.present=false;return true;
}
uint CabinNativeOwner::worldActorCount()const{uint count=0;for(const auto&a:_world)count+=a.life.present;return count;}
bool CabinNativeOwner::initializeWorldActors(const ProgressState&progress){
 if(!valid()||_worldBound||!_engine._itemBoxScene.loaded||_engine._pickups.size()!=3)return false;
 // Original4BD390 factory order: File229, ido012, Crank60, map304.
 const uint items[]={229,0,60,304},bits[]={502,0,96,468},events[]={0,0,6,11},flags[]={4,0,0x18,0};
 for(uint i=0;i<4;++i){
  auto&a=_world[i];
  if(items[i]){
   for(uint p=0;p<_engine._pickups.size();++p)if(_engine._pickups[p].item==items[i]){if(a.pickup!=~0U)return false;a.pickup=p;}
   if(a.pickup==~0U)return false;const auto&p=_engine._pickups[a.pickup];
   if(p.collectedBit!=bits[i]||p.event!=events[i]||p.sourceFlags!=flags[i]||!p.hasModel)return false;
   if(progress.campaign.get(3,p.collectedBit))continue;
  }
  cabinNativeConstructIdentity5F66C0(_engine._nativeActorSerial,a.life);
  //6982D0 uDoor base -> category6.6945F0 changes ONLY ido012 to9.
  cabinNativeIdentityBits(a.life,0xfffffcdfU,0xc0);
  if(!items[i])cabinNativeIdentityBits(a.life,0xfffffd3fU,0x120);
  a.life.present=true;a.life.flags0C=2|0xc00;a.life.query=0x2a3;
  //46C6A0's actual nonbox body: zero offset, extents10,111E=0.
  a.body.extentX=a.body.extentY=a.body.extentZ=10;
  if(items[i]){a.body.position=_engine._pickups[a.pickup].position;a.body.yaw=_engine._pickups[a.pickup].yaw;}
  else{a.body.position=_engine._itemBoxScene.position;a.body.yaw=_engine._itemBoxScene.yaw;}
  bool registered=false;
  if(!_engine._nativeActorLives.register4EC3A0(a.life,&a,a.life.handle.low,0,registered,_engine._status)||!registered)return false;
 }
 // Incoming disk/door progress is committed by loadRoom's caller. Do not
 // retire these new owners using the outgoing player's collection flags.
 _worldBound=true;return true;
}
bool CabinNativeOwner::synchronizeWorldActors(){
 if(!valid()||!_worldBound)return false;
 for(auto&a:_world){
  if(!a.life.present)continue;
  if(a.pickup==~0U){if(!_engine._itemBoxScene.loaded)return false;a.body.position=_engine._itemBoxScene.position;a.body.yaw=_engine._itemBoxScene.yaw;}
  else{
   if(a.pickup>=_engine._pickups.size())return false;const auto&p=_engine._pickups[a.pickup];
   if(_engine._progress.campaign.get(3,p.collectedBit)){if(!retireWorldActor(a))return false;continue;}
   a.body.position=p.position;a.body.yaw=p.yaw;
  }
 }
 return true;
}
bool CabinNativeOwner::routeActors(RouteActorRegistry&out){
 if(!synchronizeWorldActors())return false;
 RouteActorRegistry next;next.bound=true;const auto&manager=_engine._nativeActorLives;
 for(uint category=5;category<=6;++category){
  for(uint level=0;level<3;++level)for(uint index:manager.levelOrder(category,level)){
   const auto&node=manager.node(index);WorldActor*actual=nullptr;
   for(auto&a:_world)if(node.binding.life==&a.life&&node.binding.owner==&a){actual=&a;break;}
   if(!node.binding.life)return false;
   RouteActorRegistryEntry entry;entry.identity=node.low;entry.packedCategory=node.low;entry.slot=level;
   entry.queryFlags=node.binding.life->query;entry.stateLow3=node.binding.life->stateLow3();
   // Preserve every real registration. Original iterator state/query gates
   // decide whether its body is reached. A missing reached body refuses in
   // queryRouteActors; an unreached body must not block the whole snapshot.
   entry.body=actual&&actual->life.present?&actual->body:nullptr;
   for(const auto&parent:_engine._lisaNative)if(parent&&parent->chain()){
    const auto*chain=parent->chain();
    if(node.binding.life==&chain->life()&&node.binding.owner==chain)entry.body=chain->routeBody();
   }
   if(!registerRouteActor(next,entry))return false;
  }
  // Copy the REAL manager's occupied-range history, including removal quirks.
  next.minimumSlot[category]=manager.categoryMinimum(category);next.maximumSlot[category]=manager.categoryMaximum(category);
 }
 out=next;return true;
}
} }
