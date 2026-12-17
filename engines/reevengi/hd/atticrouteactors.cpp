/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/atticrouteactors.h"
#include "engines/reevengi/hd/gameplay.h"
namespace Reevengi { namespace HD {
static bool authoredPickup(const RoomPickup &p,uint index){
 if(!p.hasModel || p.gateBank!=~0U || p.gateBit || p.searchCut!=-1 || p.pitch!=0 || p.roll!=0 || p.scale!=1)return false;
 if(!index)return p.item==127 && p.quantity==1 && p.collectedBit==17 && p.event==0 && p.sourceMask==0x37 && p.sourceFlags==0x1c &&
  p.position==Math::Vector3d(-179.5f,100.5f,-506.6000061035156f) && p.yaw==.5199999809265137f;
 return p.item==18 && p.quantity==6 && p.collectedBit==20 && p.event==4 && p.sourceMask==0x33 && p.sourceFlags==0x44 &&
  p.position==Math::Vector3d(-246.40000915527344f,152.5f,540) && p.yaw==0;
}
bool AtticRouteActors::synchronize(const Common::Array<RoomPickup> &pickups,const ProgressState &progress){
 if(progress.character!=0 || progress.stage!=2 || progress.room!=0x10 || progress.supplyDifficulty>3)return false;
 const bool ammunition=originalPickupAllowed(0x33,progress.supplyDifficulty,0);
 const RoomPickup *owners[2]={nullptr,nullptr};
 for(const auto &p:pickups){
  uint index;if(p.item==127)index=0;else if(p.item==18)index=1;else return false;
  if(owners[index] || !authoredPickup(p,index) || (index && !ammunition))return false;
  owners[index]=&p;
 }
 const bool collected[]={progress.campaign.get(3,17),progress.campaign.get(3,20)};
 if((!collected[0] && !owners[0]) || (ammunition && !collected[1] && !owners[1]))return false;
 RouteActorBox bodies[2];RouteActorRegistry registry;registry.bound=true;
 for(uint index=0;index<2;++index){
  if((index && !ammunition) || collected[index])continue;
  const auto &p=*owners[index];bodies[index].position=p.position;bodies[index].yaw=p.yaw;
  // Actual pickup owner680cf0/4819e0 body defaults: zero offset, three
  // extent10 fields,111e0. In mode1 this is an explicit nonbox miss.
  bodies[index].extentX=bodies[index].extentZ=bodies[index].extentY=10;bodies[index].shapeFlags=0;
  RouteActorRegistryEntry entry;entry.identity=0x21000000U|(p.collectedBit+1);entry.packedCategory=6U<<5;
  entry.queryFlags=0x2a3;entry.slot=0;entry.stateLow3=2;entry.body=&_bodies[index];
  if(!registerRouteActor(registry,entry))return false;
 }
 _bodies[0]=bodies[0];_bodies[1]=bodies[1];_registry=registry;return true;
}
} }
