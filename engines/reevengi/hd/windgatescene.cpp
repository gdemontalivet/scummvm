/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::interactWindGate(){
 if(_customRoom || !_windGate.loaded)return false;
 if(windGateBusy() || _windGate.dialog)return true;
 for(uint area=0;area<6 && area<_events.size();++area){
  if(!canReachEvent(_events[area],_playerPosition,_playerYaw))continue;
  const bool vane=area==1 || area==2;
  if(vane && _progress.campaign.get(1,76))return true;
  if(area==3 && _progress.campaign.get(1,76)){useDoor();return true;}
  const uint messages[]={1,3,2,4,5,6};const uint message=messages[area];
  const auto *text=findMessageById(_roomMessages,message);if(!text)return true;
  // Original r311 event102 examines the sign with camera8/message1 and
  // restores the saved camera after the message settles.
  const uint returnCut=_cameraIndex;
  const uint cut=area==0 ? 8:area==1 ? 9:area==2 ? 10:area==4 ? 11:area==5 ? 12:returnCut;
  if(cut!=returnCut && !loadBackground(cut))return true;
  if(showMessage(text->text,vane)){_windGate.returnCut=returnCut;_windGate.dialog=vane ? (area==2 ? 1:2):3;}
  else if(cut!=returnCut)loadBackground(returnCut);
  return true;
 }
 return false;
}
bool ProbeEngine::windGateDialog(bool accept){
 auto &s=_windGate;if(!s.dialog)return false;
 if(accept && _dialogPage+1<_dialogPages.size())return false;
 const uint dialog=s.dialog;s.dialog=0;_dialogPages.clear();_dialogPage=0;
 if(dialog==3){loadBackground(s.returnCut);return true;}
 if(!accept){loadBackground(selectCamera(_cameraRegions,_playerPosition,s.returnCut));return true;}
 const uint vane=dialog-1;
 if(_events.size()!=8 || !canReachEvent(_events[vane ? 1:2],_playerPosition,_playerYaw)){loadBackground(selectCamera(_cameraRegions,_playerPosition,s.returnCut));return true;}
 s.action=vane+1;s.phase=0;s.frame=0;
 if(s.stopped[vane]){s.stopped[vane]=false;s.wind[vane]=WindGateScene::Wind();s.action=0;const auto *text=findMessageById(_roomMessages,vane ? 3:2);if(text && showMessage(text->text,true))s.dialog=dialog;return true;}
 const float degrees=s.yaw[vane]*180.f/float(M_PI);
 const uint next=degrees<=90 ? 90:degrees<=180 ? 180:degrees<=270 ? 270:360;
 s.direction[vane]=next%360;s.start=s.yaw[vane];s.target=next*float(M_PI)/180;s.wait=(next-degrees)/windGateDegreesPerUnit(s.wind[vane].speed)+31;
 memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();return true;
}
bool ProbeEngine::updateWindGate(uint32 elapsed){
 auto &s=_windGate;
 if(!s.loaded || _customRoom || !_roomMode || !elapsed || _paused || _focusPaused || _gameMenuOpen || _inventoryOpen || _boxOpen || _filesOpen || _examineOpen || _mapOpen || _saveMenuMode!=kSaveMenuNone || _doorTransition.active() || (!_dialogPages.empty() && !s.dialog))return false;
 const float units=MIN<uint32>(elapsed,100)*.03f;
 s.weatherFrame=fmodf(s.weatherFrame+units,180000.f);
 // Draw free vanes on every gameplay sample rather than accumulating a
 // whole30Hz unit before moving the arrow. Gust state still advances below.
 for(uint vane=0;vane<2;++vane)if(!s.stopped[vane] && s.action!=vane+1){
  s.yaw[vane]=fmodf(s.yaw[vane]+units*windGateDegreesPerUnit(s.wind[vane].speed)*float(M_PI)/180,float(2*M_PI));
 }
 s.clock+=units;
 while(s.clock>=1){s.clock-=1;
  for(uint vane=0;vane<2;++vane){if(s.stopped[vane] || s.action==vane+1)continue;
   auto &w=s.wind[vane];if(--w.countdown<0){w.target=int(s.random.next()%18+3)*10;w.step=(w.target-w.speed)/30;w.countdown=int(s.random.next()%90)+30;}
   if(w.speed<w.target)w.speed+=w.step;else if(w.speed>w.target)w.speed-=2;w.speed=MAX(10,w.speed);s.random.next();
  }
  if(!s.action)continue;
  const uint vane=s.action-1;++s.frame;
  if(!s.phase){
   if(s.frame<s.wait-30)s.yaw[vane]=MIN(s.target,s.yaw[vane]+windGateDegreesPerUnit(s.wind[vane].speed)*float(M_PI)/180);
   else {s.yaw[vane]=s.direction[vane]*float(M_PI)/180;s.stopped[vane]=true;}
   if(s.frame<s.wait)continue;
   s.phase=1;s.frame=0;s.start=s.yaw[vane+2];s.target=(s.direction[vane]+(vane ? 270:180))*float(M_PI)/180;
   float delta=fmodf(s.target-s.start+float(4*M_PI),float(2*M_PI));if(delta>M_PI)delta-=float(2*M_PI);s.target=s.start+delta;
   // 63a840 uses a signed 1.5-degree sample and 30-frame settle.
   s.wait=fabsf(delta)*180.f/float(M_PI)/1.5f+30;
   loadBackground(vane ? 12:11);if(_sound && fabsf(delta)>.01f)_sound->roomCue(fabsf(delta)>M_PI/2 ? 0x18:0x17);
  }else if(s.phase==1){
   const float step=float(M_PI)/120;s.yaw[vane+2]=s.start+(s.target<s.start ? -1:1)*MIN(fabsf(s.target-s.start),s.frame*step);
   if(s.frame<s.wait)continue;
   s.yaw[vane+2]=s.target;
   if(s.stopped[0] && s.stopped[1] && s.direction[0]==0 && s.direction[1]==90){
    _progress.campaign.set(1,76);_progress.campaign.set(4,68);s.phase=2;s.frame=0;loadBackground(7);
   }else{s.action=0;loadBackground(vane ? 9:10);const auto *text=findMessageById(_roomMessages,vane ? 3:2);if(text && showMessage(text->text,true))s.dialog=vane+1;}
  }else{
   if(s.frame==20 && _sound)_sound->roomCue(0x29);
   if(s.frame>=60){s.action=0;loadBackground(selectCamera(_cameraRegions,_playerPosition,s.returnCut));debug("HD wind gate: source1/76 and4/68 set; both guards satisfied");}
  }
 }
 return true;
}
void ProbeEngine::drawWindGate(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash){
 if(_customRoom || !_windGate.loaded)return;
 for(uint slot=0;slot<4;++slot){const auto &m=_windGate.models[slot];RoomDiffuseLighting light;if(!prepareWindGateLighting(_roomGeometry,_cameraIndex,slot,light,_status))continue;
  if(slot<2 || (_windGate.action && _windGate.phase==1))drawRoomModelBanded(screen,m,projection,windGateOrigin(slot),_windGate.yaw[slot],depth,_windGate.pose[slot],_windGate.normals[slot],light,flash);
  else _staticRaster.draw(screen,m.mesh,projection,windGateOrigin(slot),_windGate.yaw[slot],depth,&m.materials,&m.textures,&_windGate.pose[slot],&flash,&_windGate.normals[slot],nullptr,0,&light);
 }
}
} }
