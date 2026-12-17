/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/debug.h"
#include "common/system.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::interactTiger(){
 if(_customRoom || !_tiger.loaded || _events.size()!=8 || tigerBusy() || tigerOpenSide(_progress) || !canReachEvent(_events[3],_playerPosition,_playerYaw))return false;
 const auto *message=findMessageById(_roomMessages,0);if(!message)return true;
 // Source text has a camera request and F command. Present its inscription;
 // source bank1/0 is an examination bit, never an unlock or item reward.
 Common::String text=message->text;const auto line=text.find("\r\n");if(line==Common::String::npos)return true;text=text.substr(line+2);
 if(showMessage(text)){_progress.campaign.set(1,0);_tiger.returnCut=_cameraIndex;loadBackground(1);_tiger.inspect=true;}
 return true;
}
bool ProbeEngine::useTigerGem(uint item){
 if(!_tiger.loaded || _customRoom || tigerBusy() || (item!=73 && item!=74) || _events.size()!=8)return false;
 const uint area=item==73 ? 1:2;if(!canReachEvent(_events[area],_playerPosition,_playerYaw))return false;
 const auto *name=itemMessage(item);if(name && showMessage("Place the "+name->text+" in the tiger's eye?")){_tiger.pendingGem=item;_pendingUseItem=item;_inventoryOpen=false;return true;}return false;
}
bool ProbeEngine::confirmTigerGem(uint item){
 if(!_tiger.loaded || tigerBusy() || _inventorySelection>=_progress.inventory.capacity || _progress.inventory.slots[_inventorySelection].item!=item)return false;
 const uint area=item==73 ? 1:2;if(!canReachEvent(_events[area],_playerPosition,_playerYaw))return false;
 const uint previous=_cameraIndex;if(!loadBackground(1))return false;auto next=_progress;if(!placeTigerGem(next,_inventorySelection)){loadBackground(previous);return false;}
 _progress=next;_tiger.action=item;_tiger.returnCut=previous;_tiger.frame=0;_tiger.startYaw=_tiger.yaw;_tiger.targetYaw=item==73 ? -1.799999952f:1.799999952f;_tiger.soundStarted=false;_cameraPan.reset();memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();
 configureTigerEvents(_events,_progress,_status);if(_sound)_sound->roomCue(0x14);debug("HD tiger: item%u inserted, source bank1/%u set",item,item==73 ? 129:130);return true;
}
bool ProbeEngine::updateTiger(uint32 elapsed){
 if(!_tiger.loaded || _customRoom || !_roomMode || !elapsed || _paused || _focusPaused || _gameMenuOpen || _gameOver.active || _boxOpen || _inventoryOpen || _examineOpen || _filesOpen || !_dialogPages.empty() || _saveMenuMode!=kSaveMenuNone || _doorTransition.active())return false;
 auto &s=_tiger;
 if(!s.action){const uint open=tigerOpenSide(_progress);if(!open || !_progress.campaign.get(3,open==73 ? 321:345))return false;
  s.action=1;s.returnCut=_cameraIndex;s.startYaw=s.yaw;s.targetYaw=0;s.frame=0;s.soundStarted=false;if(!loadBackground(1)){s.action=0;return false;}
 }
 const float old=s.frame;s.frame+=MIN<uint32>(elapsed,100)*.03f;
 if(!s.soundStarted && s.frame>=59){s.soundStarted=true;if(_sound)_sound->roomCue(s.action==1 ? 0x17:0x15);}
 const float direction=s.targetYaw<s.startYaw ? -1.f:1.f;
 s.yaw=s.startYaw+tigerTurnOffset(MAX(0.f,s.frame-59),direction);
 if(s.frame>=272){
  const uint action=s.action;s.yaw=s.targetYaw;s.action=0;
  if(action==73 || action==74)_progress.campaign.set(1,action==73 ? 133:132);
  else {_progress.campaign.set(1,132,false);_progress.campaign.set(1,133,false);}
  configureTigerEvents(_events,_progress,_status);loadBackground(selectCamera(_cameraRegions,_playerPosition,s.returnCut));_cameraPan.reset();if(_sound)_sound->roomCue(0x17);
  debug("HD tiger: source turn finished action%u, shell/disc reveal%u/%u",action,_progress.campaign.get(1,133),_progress.campaign.get(1,132));
 }
 return s.frame!=old;
}
void ProbeEngine::drawTiger(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash){
 if(_customRoom || !_tiger.loaded)return;const auto &s=_tiger;RoomDiffuseLighting lighting;if(!prepareRoomDiffuseLighting(_roomGeometry,_cameraIndex,0x13,lighting,_status))return;
 const bool cacheEnabled=_staticRaster.enabled;_staticRaster.enabled=cacheEnabled && !tigerBusy();
 _staticRaster.draw(screen,s.statue.mesh,projection,Math::Vector3d(-27.4394989f,0,-.24f),s.yaw,depth,&s.statue.materials,&s.statue.textures,&s.pose,&flash,&s.normals,nullptr,0,&lighting);
 for(uint item:{73U,74U}){if(!_progress.campaign.get(1,item==73 ? 129:130))continue;
  for(const auto &model:_pickupModels)if(model.item==item){const Math::Vector3d local(31.3507576f,157.976837f,item==73 ? -6.65625906f:6.65625906f);RoomPickup r;r.pitch=float(-M_PI/2);Common::Array<Math::Vector3d> vertices,normals;for(auto v:model.mesh.vertices)vertices.push_back(rotatePickupLocal(r,v));for(auto n:model.mesh.normals)normals.push_back(rotatePickupLocal(r,n));_staticRaster.draw(screen,model.mesh,projection,tigerAttachment(local,s.yaw),s.yaw,depth,&model.materials,&model.textures,&vertices,&flash,&normals,nullptr,0,&lighting);break;}
 }
 _staticRaster.enabled=cacheEnabled;
}
} }
