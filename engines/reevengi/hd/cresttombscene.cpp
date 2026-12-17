/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/debug.h"
#include "common/system.h"
namespace Reevengi { namespace HD {
static Math::Vector3d pitchTomb(Math::Vector3d v,float pitch){const float y=v.y(),z=v.z();v.y()=y*cosf(pitch)-z*sinf(pitch);v.z()=y*sinf(pitch)+z*cosf(pitch);return v;}
int ProbeEngine::currentCrestTomb() const {
 if(_customRoom || !_crestTombs.loaded || crestTombsBusy())return -1;
 for(uint i:{8U,15U})if(i<_events.size() && canReachEvent(_events[i],_playerPosition,_playerYaw))return i;
 return -1;
}
bool ProbeEngine::interactCrestTombs(){
 const int area=currentCrestTomb();if(area<0)return false;auto &s=_crestTombs;
 uint message=area==8 ? 0:2,item=0;
 if(area==8){
  if(_progress.campaign.get(1,56)){
   for(uint candidate:{59U,56U,58U})if(!_progress.campaign.get(3,crestProfile(candidate)->collected)){item=candidate;break;}
   if(!item){if(_progress.campaign.get(1,61))item=57;else message=5;}
  }else if(_progress.campaign.get(1,61))item=57;
 }else if(_progress.campaign.get(1,57)){if(!_progress.campaign.get(3,109))item=11;else message=5;}
 s.returnCut=_cameraIndex;s.item=item;s.slot=area;s.dialog=item ? 2:3;
 if(!loadBackground(area==8 ? 6:5)){s.dialog=0;return true;}
 const auto *text=item ? itemMessage(item):findMessageById(_roomMessages,message);
 if(!text || !showMessage(item ? "Take the "+text->text+"?":text->text)){s.dialog=0;loadBackground(s.returnCut);}
 return true;
}
bool ProbeEngine::useCrestTombItem(uint item){
 if(_customRoom || !_crestTombs.loaded || (item!=57 && !crestProfile(item)))return false;
 auto &s=_crestTombs;if(crestTombsBusy() || s.dialog)return true;
 uint area=3;bool back=false;
 if(item!=57){
  const auto *c=crestProfile(item);area=item==56 ? 0:item==58 ? 1:2;
  const uint returnArea=9+area;
  if(returnArea<_events.size() && canReachEvent(_events[returnArea],_playerPosition,_playerYaw)){area=returnArea;back=true;}
  if(!back && !_progress.campaign.get(6,c->item)){
   if(canReachEvent(_events[area],_playerPosition,_playerYaw)){const auto *m=findMessageById(_roomMessages,3);if(m){_inventoryOpen=false;showMessage(m->text);}}return true;
  }
 }
 if(area>=_events.size() || !canReachEvent(_events[area],_playerPosition,_playerYaw))return true;
 auto candidate=_progress;if(!fitTombCrest(candidate,_inventorySelection,back))return true;
 s.item=item;s.slot=_inventorySelection;s.targetArea=area;s.returnCut=_cameraIndex;s.dialog=1;
 const auto *name=itemMessage(item);if(!name || !showMessage("Place the "+name->text+"?")){s.dialog=0;return true;}
 _inventoryOpen=false;return true;
}
bool ProbeEngine::crestTombsDialog(bool accept){
 auto &s=_crestTombs;if(!s.dialog)return false;
 if(accept && _dialogPage+1<_dialogPages.size())return false;
 const uint dialog=s.dialog;s.dialog=0;_dialogPages.clear();_dialogPage=0;
 const uint area=dialog==1 ? s.targetArea:s.slot;
 const bool reachable=area<_events.size() && canReachEvent(_events[area],_playerPosition,_playerYaw);
 bool changed=false;
 if(accept && reachable && dialog==1){
  const bool back=area>=9;changed=fitTombCrest(_progress,s.slot,back);
  if(changed){s.action=s.item==57 ? 1:2;s.phase=0;s.clock=0;s.frame=0;loadBackground(back || s.item==57 ? 6:5);}
 }else if(accept && reachable && dialog==2){
  changed=takeTombItem(_progress,s.item);
  debug("HD crest pickup attempt: item%u area%u reachable%u changed%u bag%u box%u open%u",s.item,area,reachable,changed,_progress.inventory.count(s.item),_progress.itemBox.count(s.item),_progress.campaign.get(1,56));
  if(changed && s.item==57){s.action=4;s.phase=0;s.clock=0;s.frame=0;}
  else if(!changed){_notice="There is no room to take this item.";_noticeUntil=_system->getMillis()+4000;}
 }
 if(changed){configureCrestTombs(_events,_progress,_status);if(_sound)_sound->pickup();}
 if(!s.action)loadBackground(selectCamera(_cameraRegions,_playerPosition,s.returnCut));
 memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();_running=false;return true;
}
bool ProbeEngine::updateCrestTombs(uint32 elapsed){
 auto &s=_crestTombs;
 if(!s.loaded || !s.action || !elapsed || _paused || _focusPaused || _gameMenuOpen || _inventoryOpen || _boxOpen || _examineOpen || _filesOpen || _mapOpen || !_dialogPages.empty() || _saveMenuMode!=kSaveMenuNone || _doorTransition.active())return false;
 s.clock+=MIN<uint32>(elapsed,100)*.03f;
 while(s.clock>=1 && s.action){s.clock-=1;
  if(s.action==2){
   if(++s.frame<30)continue;
   if(fittedTombCrests(_progress)==3 && !_progress.campaign.get(1,57)){s.action=3;s.phase=0;s.frame=0;}
   else s.action=0;
  }else if(s.action==4){
   if(s.phase==0){if(++s.frame<10)continue;s.phase=1;}
   if(s.phase==1){if(!stepCrestTombPitch(s.pitch[1],false))continue;s.phase=2;s.frame=0;}
   if(++s.frame<30)continue;_progress.campaign.set(1,56,false);s.action=0;
  }else{
   const uint panel=s.action==1 ? 1:0;
   if(!s.phase){if(++s.frame<10)continue;s.phase=panel ? 1:2;s.frame=0;if(_sound)_sound->roomCue(panel ? 0x15:0x14);}
   if(s.phase==1){if(++s.frame<15)continue;s.phase=2;s.frame=0;if(_sound)_sound->roomCue(0x14);}
   if(s.phase==2){if(!stepCrestTombPitch(s.pitch[panel],true))continue;s.phase=3;s.frame=0;}
   if(++s.frame<(panel ? 1U:30U))continue;
   _progress.campaign.set(1,panel ? 56:57);s.action=0;
  }
  if(!s.action){s.frame=0;configureCrestTombs(_events,_progress,_status);loadBackground(selectCamera(_cameraRegions,_playerPosition,3));debug("HD crest tombs: original panels/flags complete; wind%u crests%u weapon%u",_progress.campaign.get(1,56),fittedTombCrests(_progress),_progress.campaign.get(1,57));}
 }
 return true;
}
void ProbeEngine::drawCrestTombs(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash){
 const auto &s=_crestTombs;if(_customRoom || !s.loaded)return;
 RoomDiffuseLighting light;if(!prepareRoomDiffuseLighting(_roomGeometry,_cameraIndex,0x13,light,_status))return;
 for(uint panel=0;panel<2;++panel){const auto &m=s.panels[panel];auto pose=s.pose[panel],normals=s.normals[panel];
  for(auto &v:pose)v=pitchTomb(v,s.pitch[panel]);for(auto &n:normals)n=pitchTomb(n,s.pitch[panel]);
  drawPlayer(screen,m.mesh,projection,crestPanelOrigin(panel),0,depth,&m.materials,&m.textures,&pose,&flash,&normals,nullptr,0,&light);
 }
 for(uint prop=0;prop<5;++prop){uint panel=1,bone=1;bool visible=false;
  const uint ids[]={56,59,58,57,11};const auto *c=crestProfile(ids[prop]);
  if(c){visible=!_progress.campaign.get(3,c->collected) || _progress.campaign.get(1,c->placed);panel=_progress.campaign.get(1,c->placed) ? 0:1;bone=panel ? c->bone:c->placed==58 ? 2:c->placed==59 ? 4:3;}
  else if(prop==3)visible=_progress.campaign.get(1,61);
  else {panel=0;visible=!_progress.campaign.get(3,109);}
  if(!visible || bone>=s.joints[panel].size())continue;
  const auto &m=s.props[prop];auto pose=m.mesh.vertices,normals=m.mesh.normals;
  for(uint i=0;i<pose.size();++i){auto &v=pose[i];auto &n=normals[i];
   // Original child binding44: crest Z=pi, parent bone, panel Euler X.
   if(prop<4){v.x()=-v.x();v.y()=-v.y();n.x()=-n.x();n.y()=-n.y();}
   s.joints[panel][bone].transform(&v,true);s.joints[panel][bone].transform(&n,false);v=pitchTomb(v,s.pitch[panel]);n=pitchTomb(n,s.pitch[panel]);
  }
  drawPlayer(screen,m.mesh,projection,crestPanelOrigin(panel),0,depth,&m.materials,&m.textures,&pose,&flash,&normals,nullptr,0,&light);
 }
}
} }
