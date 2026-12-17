/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/system.h"
#include "common/debug.h"
#include "engines/reevengi/hd/render.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::useFireplaceLighter(uint item) {
 if(_customRoom || _stage!=2 || _room!=0x0b || item!=77)return false;
 if(_fireplace.lit){_inventoryNotice="The fireplace is already lit.";return true;}
 if(_fireplace.busy() || _events.size()<4 || !canReachEvent(_events[3],_playerPosition,_playerYaw)){
  _inventoryNotice="Face the fireplace and move closer before using the lighter.";return true;
 }
 if(_knife.phase==KnifeState::kSwing || _handgun.phase==HandgunState::kFire || _handgun.phase==HandgunState::kReload){_inventoryNotice="Finish the attack or reload before using the lighter.";return true;}
 const uint cut=_cameraIndex;const DarkRoomLighting before=_fireplace;Common::Array<RoomEvent> events=_events;
 if(!configureFireplaceEvents(events,true,_status,_progress.campaign.get(1,144),_progress.campaign.get(3,466))){_inventoryNotice=_status;return true;}
 // Decode all paired assets before starting the transaction. A missing lit
 // image must not consume ownership or publish a saved lighting flag.
 _fireplace.lit=true;bool ready=true;for(uint view=0;view<3 && ready;++view)ready=loadBackground(view);
 const Common::String failure=_status;_fireplace=before;
 if(!loadBackground(cut) || !ready){_inventoryNotice=ready ? _status : failure;return true;}
 if(!beginDarkRoomLighting(_fireplace))return true;
 if(_sound)_sound->lighterCue();_inventoryOpen=false;_inventoryNotice.clear();
 _knife=KnifeState();_handgun=HandgunState();_knifePose.clear();_handgunPose.clear();_motionIndex=0;_motionFrame=0;updatePose();
 memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();_handgunReload=false;_running=false;
 debug("HD study fireplace: personal lighter77 accepted at authored AEV3; lighting sequence started");return true;
}
bool ProbeEngine::updateFireplace(uint32 elapsed) {
 if(_customRoom || _stage!=2 || _room!=0x0b || !fireplaceBusy() || !elapsed || _focusPaused || _paused || _gameMenuOpen || !_roomMode || _inventoryOpen || _boxOpen || _examineOpen || _filesOpen || !_dialogPages.empty() || _saveMenuMode!=kSaveMenuNone || _doorTransition.active())return false;
 if(_fireplaceMapClock>0 && !_fireplace.busy()){
  _fireplaceMapClock=MAX(0.f,_fireplaceMapClock-MIN<uint32>(elapsed,100)*.03f);
  if(!_fireplaceMapClock && !configureFireplaceEvents(_events,_fireplace.lit,_status,_progress.campaign.get(1,144),_progress.campaign.get(3,466)))return false;
  return true;
 }
 auto next=_fireplace;bool change=false;
 if(!advanceDarkRoomLighting(next,MIN<uint32>(elapsed,100)*.03f,change))return false;
 if(change){
  auto events=_events;if(!configureFireplaceEvents(events,true,_status,_progress.campaign.get(1,144),_progress.campaign.get(3,466)))return false;
  const auto before=_fireplace;_fireplace=next;if(!loadBackground(_cameraIndex)){_fireplace=before;return false;}
  _events=events;_progress.campaign.set(1,143);_roomFlames.frame=0;
  if(_progress.campaign.get(1,144) && !_progress.campaign.get(3,466)){_fireplaceMapClock=120;events[7].enabled=false;_events=events;}
  if(_sound && !_sound->fireplaceLoop(true))warning("HD study fireplace: crackling could not start");
  debug("HD study fireplace: source bank1/143 set; lit image/depth/light pairs, animated fire and authored crackling enabled");
 }
 _fireplace=next;return true;
}
bool ProbeEngine::useFireplaceMount(uint item){
 if(_customRoom || _stage!=2 || _room!=11 || item!=108)return false;
 if(fireplaceBusy() || _progress.campaign.get(1,144) || _events.size()<=4 || !canReachEvent(_events[4],_playerPosition,_playerYaw)){
  _inventoryNotice="Face the fireplace and move closer before placing the Wooden Mount.";return true;
 }
 if(!_progress.health || _playerDamage.reaction>=0 || _knife.phase==KnifeState::kSwing || _handgun.phase==HandgunState::kFire || _handgun.phase==HandgunState::kReload){_inventoryNotice="Finish the current action before placing the mount.";return true;}
 if(!_sound || !_sound->prepareFireplaceMount(_status)){_inventoryNotice="The Wooden Mount sound could not be read: "+_status;return true;}
 auto progress=_progress;auto events=_events;
 if(!placeFireplaceMount(progress,_inventorySelection) || !configureFireplaceEvents(events,_fireplace.lit,_status,true,progress.campaign.get(3,466)))return true;
 _progress=progress;_events=events;_fireplaceMapClock=_fireplace.lit ? 120 : 0;if(_fireplaceMapClock>0)_events[7].enabled=false;
 if(_sound)_sound->fireplaceMountCue();_inventoryOpen=false;_inventoryNotice.clear();_knife=KnifeState();_handgun=HandgunState();_knifePose.clear();_handgunPose.clear();_motionIndex=0;_motionFrame=0;updatePose();
 memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();_handgunReload=false;_running=false;
 debug("HD Wooden Mount: actual item108 consumed; bank1/144 placed, fire%u, reveal wait%.0f",_fireplace.lit,_fireplaceMapClock);return true;
}
bool ProbeEngine::interactFireplaceMap(){
 if(_customRoom || _stage!=2 || _room!=11 || fireplaceBusy() || !fireplaceMapAvailable(_progress) || currentInteraction()!=7)return false;
 const auto *message=findMessageById(_roomMessages,5);
 if(!message || !findMessageById(_roomMessages,4) || !loadGameFonts() || !loadMapArt(2)){_notice="The map could not be read: "+_status;_noticeUntil=_system->getMillis()+5000;return true;}
 if(message && showMessage(message->text,true)){_pendingFireplaceMap=true;_pendingPickup=false;_pendingWorldPickup=-1;}return true;
}
bool ProbeEngine::collectFireplaceMap(){
 if(_customRoom || _stage!=2 || _room!=11 || fireplaceBusy() || !fireplaceMapAvailable(_progress) || _events.size()<=7 || !canReachEvent(_events[7],_playerPosition,_playerYaw))return false;
 auto progress=_progress;auto events=_events;
 if(!_mapData.revealMansionSecondFloor(progress.campaign) || !progress.campaign.set(3,466) || !configureFireplaceEvents(events,true,_status,true,true))return false;
 _progress=progress;_events=events;if(_sound)_sound->pickup();debug("HD Wooden Mount: special item302 collected466; exact source mask2 map outlines revealed, no bag slot used");return true;
}
void ProbeEngine::drawFireplaceMount(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash){
 if(_customRoom || _stage!=2 || _room!=11 || !_progress.campaign.get(1,144) || _progress.campaign.get(3,466))return;
 // 481f10 uses the PICKUP factory4e77f0, not the IDO factory4e6170.
 // Its object138 ->67cb60/67cc10 resolves i130p, not ido138/142.
 for(const auto &model:_pickupModels)if(model.item==130){drawPlayer(screen,model.mesh,projection,Math::Vector3d(0,201.10000610351562f,138.8000030517578f),0,depth,&model.materials,&model.textures,nullptr,&flash);break;}
}
} }
