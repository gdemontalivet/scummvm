/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/fuelrefill.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
// Original item136 creates model i134p. These AEVs invoke the separate fuel
// event; the supply can never becomes an inventory pickup.
static int fuelEvent(uint stage,uint room,const Common::Array<RoomEvent> &events){
 const int supply=fuelSupplyIndex(stage,room);if(supply<0)return -1;
 static const uint indices[]={5,0,10,7,6};const uint index=indices[supply];
 const uint type=supply==1 ? 9:0,number=supply==1 ? 4:1;
 if(index>=events.size())return -1;const auto &event=events[index];
 return event.type==type && event.number==number && event.areaType==17 && event.polygon.size()==4 ? int(index):-1;
}
int ProbeEngine::currentFuelRefill() const{
 if(_customRoom)return -1;const int event=fuelEvent(_stage,_room,_events);
 return event>=0 && canReachEvent(_events[event],_playerPosition,_playerYaw) ? event:-1;
}
void ProbeEngine::drawFuelSupply(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash){
 if(_customRoom || !_fuelSupplyScene.loaded)return;const auto &s=_fuelSupplyScene;
 _staticRaster.draw(screen,s.model.mesh,projection,s.position,s.yaw,depth,&s.model.materials,&s.model.textures,&s.pose,&flash,&s.normals);
}
bool ProbeEngine::interactFuelRefill(){
 if(currentFuelRefill()<0)return false;
 const int supply=fuelSupplyIndex(_stage,_room);uint initial=0,message=0;
 if(!initialFuelSupply(_progress.supplyDifficulty,initial) || _progress.fuelTaken[supply]>initial)return true;
 const bool carried=_progress.inventory.count(27)==1;const uint charges=carried ? _progress.fuelCanteenCharges:0;
 const uint remaining=initial-_progress.fuelTaken[supply];
 const bool question=carried && charges<2 && remaining;
 if(fuelSupplyMessage(carried,charges,remaining,message) && showDoorMessage(message,question)){
  _pendingFuelRefill=question ? supply:-1;_pendingPickup=false;_pendingWorldPickup=-1;_pendingUseItem=0;
 }
 return true;
}
bool ProbeEngine::fuelRefillDialog(bool accept){
 if(_pendingFuelRefill<0)return false;
 if(accept && _dialogPage+1<_dialogPages.size())return false;
 const int supply=_pendingFuelRefill;_pendingFuelRefill=-1;
 _dialogPages.clear();_dialogPage=0;
 if(!accept || !_progress.health || currentFuelRefill()<0 || fuelSupplyIndex(_stage,_room)!=supply)return true;
 uint initial=0;if(!initialFuelSupply(_progress.supplyDifficulty,initial) || _progress.fuelTaken[supply]>initial)return true;
 uint remaining=initial-_progress.fuelTaken[supply],charges=_progress.fuelCanteenCharges,amount=0;
 if(!refillFuelCanteen(_progress.inventory.count(27)==1,true,charges,remaining,amount) || !amount)return true;
 _progress.fuelCanteenCharges=charges;_progress.fuelTaken[supply]=initial-remaining;
 showDoorMessage(108);
 debug("HD kerosene: tank%u r%u%02x transferred%u, canteen%u/2, remaining%u",supply,_stage,_room,amount,charges,remaining);
 return true;
}
} }
