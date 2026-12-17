/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::interactGallery(){
 if(_customRoom || !_gallery.loaded || galleryBusy() || _events.size()!=8)return false;
 if(_gallery.opened)return false;
 for(uint i=1;i<=4;++i)if(canReachEvent(_events[i],_playerPosition,_playerYaw)){
  const uint id=i==4 ? 25:i+3*galleryColor(_gallery.switches,i-1);
  const auto *text=findMessageById(_roomMessages,id);if(!text)return true;
  Common::String plain=text->text;const auto marker=plain.find("<NS>");if(marker!=Common::String::npos)plain=plain.substr(0,marker)+plain.substr(marker+4);
  const uint previous=_cameraIndex;if(i==4 && !loadBackground(7))return true;
  if(showMessage(plain,true)){_gallery.dialog=i;_gallery.back=_playerPosition.z()>=0;_gallery.returnCut=previous;}
  else if(i==4)loadBackground(previous);
  return true;
 }
 return false;
}
bool ProbeEngine::galleryDialog(bool accept){
 const uint action=_gallery.dialog;if(!action)return false;
 if(accept && _dialogPage+1<_dialogPages.size())return false;
 _gallery.dialog=0;_dialogPages.clear();_dialogPage=0;
 if(action==5)return true;
 if(action==4){
  if(!accept || !gallerySolution(_gallery.switches)){
   if(accept){if(_sound)_sound->roomCue(0x14);debug("HD gallery: wrong final combination; original crow attack controller is pending");}
   loadBackground(_gallery.returnCut);return true;
  }
  // Preload the two authored replacement views before committing progress.
  if(!loadBackground(10) || !loadBackground(11)){loadBackground(_gallery.returnCut);return true;}
  _gallery.opened=true;_gallery.moving=true;_gallery.time=0;_gallery.velocity=-.075f;_gallery.wallY=100;_gallery.soundStarted=false;
  _progress.campaign.set(1,147);configureGalleryEvents(_events,true,_status);configureGalleryLights(_gallery,_roomGeometry);
  loadBackground(5);_cameraPan.reset();memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();if(_sound)_sound->roomCue(0x14);
  debug("HD gallery: orange/purple/green accepted; source bank1/147, original wall opening");return true;
 }
 if(!accept || _gallery.opened || action>3 || !canReachEvent(_events[action],_playerPosition,_playerYaw) || (_playerPosition.z()>=0)!=_gallery.back)return true;
 if(!toggleGallerySwitch(_gallery.switches,action-1,_gallery.back))return true;
 configureGalleryLights(_gallery,_roomGeometry);if(_sound)_sound->roomCue(0x14);
 const auto *report=findMessageById(_roomMessages,12+action+3*galleryColor(_gallery.switches,action-1));
 if(report && showMessage(report->text))_gallery.dialog=5;
 return true;
}
bool ProbeEngine::updateGallery(uint32 elapsed){
 if(!_gallery.moving || !elapsed || _customRoom || !_roomMode || _paused || _focusPaused || _gameMenuOpen || _gameOver.active || !_dialogPages.empty() || _inventoryOpen || _boxOpen || _saveMenuMode!=kSaveMenuNone)return false;
 const float units=MIN<uint32>(elapsed,100)*.03f;auto &s=_gallery;s.time+=units;
 if(!s.soundStarted && s.time>=5){s.soundStarted=true;if(_sound)_sound->roomCue(0x17);}
 if(!s.barrierRemoved && s.time>=100){s.barrierRemoved=true;buildGalleryCollision(s,_collisionMesh);}
 // Original610620's bounded acceleration path. Remaining event scheduler,
 // crow flight/attack and audio fades are separate, unfinished controllers.
 if(s.velocity>=.075f){s.moving=false;s.barrierRemoved=true;buildGalleryCollision(s,_collisionMesh);loadBackground(selectCamera(_cameraRegions,_playerPosition,s.returnCut));return true;}
 s.wallY+=(16.799999237f-s.velocity*s.velocity)*units*.1f;s.velocity+=units*.001f;return true;
}
void ProbeEngine::skipGallery(){for(uint i=0;i<60 && _gallery.moving;++i)updateGallery(100);}
void ProbeEngine::drawGallery(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash){
 if(_customRoom || !_gallery.loaded)return;RoomDiffuseLighting lighting;if(!prepareRoomDiffuseLighting(_roomGeometry,_cameraIndex,0x13,lighting,_status))return;
 for(uint i=0;i<3;++i){const auto &model=_gallery.pictures[i][galleryColor(_gallery.switches,i)];
  _staticRaster.draw(screen,model.mesh,projection,galleryPicturePosition(i),0,depth,&model.materials,&model.textures,nullptr,&flash,nullptr,nullptr,0,&lighting);
 }
 // Join the closed baked panel without the source actor's100-unit
 // startup jump. This bounded shot preserves its displacement curve; the
 // full original camera/actor handoff is still a separate event adapter.
 if(_gallery.moving)drawPlayer(screen,_gallery.wall.mesh,projection,Math::Vector3d(-616.610046f,_gallery.wallY-100,130.17f),0,depth,&_gallery.wall.materials,&_gallery.wall.textures,nullptr,&flash,nullptr,nullptr,0,&lighting);
}
} }
