/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/residencebees.h"
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cabinitems.h"
#include "common/config-manager.h"
#include "common/file.h"
#include <cmath>
namespace Reevengi { namespace HD {
bool ResidenceBeesOwner::eligible(uint32 elapsed)const{
 const auto &e=_e;
 return elapsed&&!_failed&&!e._customRoom&&e._stage==4&&(e._room==5||e._room==8)&&e._progress.health&&!e._paused&&!e._focusPaused&&!e._gameMenuOpen&&!e._inventoryOpen&&!e._examineOpen&&!e._filesOpen&&!e._boxOpen&&!e._mapOpen&&e._saveMenuMode==ProbeEngine::kSaveMenuNone&&!e._doorTransition.active();
}
bool ResidenceBeesOwner::captured()const{
 for(const auto &b:_bees)if(b.active&&b.playerCapture.primary1430==5)return true;
 return false;
}
bool ResidenceBeesOwner::loadBeeAsset(){
 if(_beeModelLoaded)return true;
 Common::File f;ArcIndex arc;
 if(!f.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/em/em03.arc")))||!arc.load(f,_e._status)||!loadEnemyModel(f,arc,"em03",_beeModel,_e._status))return false;
 _beeModelLoaded=true;return true;
}
bool ResidenceBeesOwner::load(const ProgressState &p){
 _room=_e._room;
 if(_room==5)return load405(p);
 if(_room==8)return load408(p);
 return false;
}
bool ResidenceBeesOwner::load405(const ProgressState &p){
 auto &e=_e;
 if(e._events.size()<8||e._doors.size()<3)return false;
 e._events[7].enabled=false;
 e._events[3].enabled=false;
 if(p.campaign.get(0,131))e._events[2].enabled=false;
 const bool hasMap=p.campaign.get(3,471);
 const bool sprayed=p.campaign.get(1,168);
 e._events[0].enabled=!sprayed;
 e._events[1].enabled=hasMap&&!sprayed;
 _mapPickup=RoomPickup();
 _mapPickup.item=307;_mapPickup.quantity=1;_mapPickup.collectedBit=471;_mapPickup.event=7;_mapPickup.sourceFlags=0x10;
 _mapPickup.position=Math::Vector3d(-465.3000183105469f,141.8000030517578f,70.0f);
 if(!hasMap){
  e._pickups.push_back(_mapPickup);
  if(!e.loadPickupModels(e._pickups))return false;
 }
 if(!sprayed){
  if(!loadBeeAsset())return false;
  const auto &sp=e._enemySpawns.spawns;
  if(sp.size()<20)return false;
  _bees.reserve(13);
  for(uint i=0;i<10;++i){
   BeeSceneState b;
   if(!setupResidenceBee(e,b,_beeModel,&_bees,0,sp[i].setting,1+i,sp[i].position,sp[i].angles.y(),true))return false;
   _bees.push_back(b);
  }
  const bool woke=p.campaign.get(1,188);
  const uint ids[3]={586,587,588};
  for(uint i=0;i<3;++i){
   if(p.campaign.get(2,ids[i]))continue;
   const uint spIdx=woke?(10+i):(17+i);
   BeeSceneState b;
   if(!setupResidenceBee(e,b,_beeModel,&_bees,ids[i],sp[spIdx].setting,11+i,sp[spIdx].position,sp[spIdx].angles.y(),true))return false;
   _bees.push_back(b);
  }
 }
 return true;
}
bool ResidenceBeesOwner::load408(const ProgressState &p){
 auto &e=_e;
 if(e._events.size()<12||e._doors.size()<4)return false;
 // Bookcase passage from r40a (1/55) -> Plant 42 room r40c (ADR 3)
 if(p.campaign.get(1,55)){
  e._doors[3].enabled=true;e._events[11].enabled=false;
  e._progress.campaign.set(4,71);
 }else{
  e._doors[3].enabled=false;e._events[11].enabled=true;
 }
 // Passcode door to r409 (ADR 1)
 if(p.campaign.get(1,169)){
  e._doors[1].enabled=true;e._events[4].enabled=false;
 }else{
  e._doors[1].enabled=false;e._events[4].enabled=true;
 }
 // Billiard passcode variant (default index 0 -> 5, 6, 3 matching cRoom404_chris.c)
 _keypadTarget[0]=5;_keypadTarget[1]=6;_keypadTarget[2]=3;
 const bool sprayed=p.campaign.get(1,168);
 // 003 Key (item 50, col 355, AEV 2, relative (0, 85, 0), flags 0x18)
 _key003Pickup=RoomPickup();
 _key003Pickup.item=50;_key003Pickup.quantity=1;_key003Pickup.collectedBit=355;_key003Pickup.event=2;_key003Pickup.sourceFlags=0x18;
 _key003Pickup.position=Math::Vector3d(0,85.0f,0);
 for(const auto &pt:e._events[2].polygon)_key003Pickup.position+=Math::Vector3d(pt.getX()*.25f,0,pt.getY()*.25f);
 _key003Pickup.position.y()+=e._events[2].floor*50.f;
 e._events[2].areaType|=0x40;e._events[2].number=355;e._events[2].work[0]=(50U<<16)|1;
 e._events[2].enabled=sprayed&&!p.campaign.get(3,355);
 if(!p.campaign.get(3,355))e._pickups.push_back(_key003Pickup);
 // Insecticide Spray (item 100, col 354, AEV 3, abs (-758.7, 27.8, 113.9), flags 0x11)
 _sprayPickup=RoomPickup();
 _sprayPickup.item=100;_sprayPickup.quantity=1;_sprayPickup.collectedBit=354;_sprayPickup.event=3;_sprayPickup.sourceFlags=0x11;
 _sprayPickup.position=Math::Vector3d(-758.7000122070312f,27.80000114440918f,113.9000015258789f);
 e._events[3].areaType|=0x40;e._events[3].number=354;e._events[3].work[0]=(100U<<16)|1;
 if(!sprayed){
  const bool hasSpray=p.campaign.get(3,354);
  e._events[0].enabled=!hasSpray;
  e._events[3].enabled=!hasSpray;
  e._events[1].enabled=true;
  if(!hasSpray)e._pickups.push_back(_sprayPickup);
  if(!loadBeeAsset())return false;
  const auto &sp=e._enemySpawns.spawns;
  if(sp.size()<15)return false;
  _bees.reserve(15);
  for(uint i=0;i<15;++i){
   BeeSceneState b;
   if(!setupResidenceBee(e,b,_beeModel,&_bees,0,sp[i].setting,1+i,sp[i].position,sp[i].angles.y(),true))return false;
   _bees.push_back(b);
  }
 }else{
  e._events[0].enabled=false;
  e._events[3].enabled=false;
  e._events[1].enabled=false;
 }
 return e.loadPickupModels(e._pickups);
}
bool ResidenceBeesOwner::interact(){
 auto &e=_e;
 if(busy()||!e._dialogPages.empty())return false;
 if(_room==5){
  if(e._events[0].enabled&&canReachEvent(e._events[0],e._playerPosition,e._playerYaw)){
   if(!e._progress.campaign.get(3,471)){
    const auto *m=findMessageById(e._roomMessages,4);
    if(!m||!e.showMessage(m->text,true))return false;
    _pendingMapConfirm=true;return true;
   }
   if(!e._progress.campaign.get(1,168)){
    const auto *m=findMessageById(e._roomMessages,0);
    if(!m||!e.showMessage(m->text,false))return false;
    if(!e._progress.campaign.get(1,188)){
     e._progress.campaign.set(1,188);
     for(auto &b:_bees)if(b.actor.setting>=6&&b.actor.setting<=8)b.actor.flags1444|=1;
    }
    return true;
   }
  }
  return false;
 }
 if(_room==8){
  // Researcher corpse AEV 0 -> RoomMes 0 -> take Insecticide Spray (item 100)
  if(e._events[0].enabled&&!e._progress.campaign.get(3,354)&&canReachEvent(e._events[0],e._playerPosition,e._playerYaw)){
   const auto *m=findMessageById(e._roomMessages,0);
   if(!m||!e.showMessage(m->text,false))return false;
   _pendingCorpseSpray=true;return true;
  }
  // Keypad lock mechanism AEV 4 -> RoomMes 2 -> 3-digit passcode UI
  if(e._events[4].enabled&&!e._progress.campaign.get(1,169)&&canReachEvent(e._events[4],e._playerPosition,e._playerYaw)){
   const auto *m=findMessageById(e._roomMessages,2);
   if(!m||!e.showMessage(m->text,true))return false;
   _pendingKeypadPrompt=true;return true;
  }
 }
 return false;
}
bool ResidenceBeesOwner::dialog(bool accept){
 auto &e=_e;
 if(_pendingMapConfirm){
  _pendingMapConfirm=false;
  e._dialogPages.clear();e._dialogPage=0;
  if(!accept)return true;
  e._progress.campaign.set(3,471);
  e._mapData.revealMapItem(307,e._progress.campaign);
  e._events[1].enabled=!e._progress.campaign.get(1,168);
  e._staticRaster.clear();
  const auto *m=findMessageById(e._roomMessages,3);
  if(m)e.showMessage(m->text,false);
  return true;
 }
 if(_pendingCorpseSpray){
  _pendingCorpseSpray=false;
  e._dialogPages.clear();e._dialogPage=0;
  if(!e._progress.campaign.get(3,354)){
   const GameMessage *name=e.itemMessage(100);
   if(name&&e.showMessage("Take the "+name->text+"?"))_pendingCorpseSprayTake=true;
  }
  return true;
 }
 if(_pendingCorpseSprayTake){
  _pendingCorpseSprayTake=false;
  e._dialogPages.clear();e._dialogPage=0;
  if(!accept)return true;
  if(e.loadInventoryIcon(100)&&e._progress.collectPickup(100,1,354,1)){
   e._events[0].enabled=false;e._events[3].enabled=false;
   if(e._sound)e._sound->pickup();
  }else{
   e._notice="There is no room in your inventory.";
   e._noticeUntil=e._system->getMillis()+4000;
  }
  return true;
 }
 if(_pendingKeypadPrompt){
  _pendingKeypadPrompt=false;
  e._dialogPages.clear();e._dialogPage=0;
  if(!accept)return true;
  _keypadSavedCut=e._cameraIndex;
  if(8<e._cameras.size())e.loadBackground(8);
  _keypadDigits[0]=_keypadDigits[1]=_keypadDigits[2]=1;
  _keypadCursor=0;_keypadOpen=true;
  return true;
 }
 return false;
}
bool ResidenceBeesOwner::useItem(uint item){
 auto &e=_e;
 if(_room!=5||item!=100||e._progress.campaign.get(1,168)||!e._events[1].enabled)return false;
 if(!canReachEvent(e._events[1],e._playerPosition,e._playerYaw)&&!insidePolygon(e._events[1].polygon,e._playerPosition.x(),e._playerPosition.z()))return false;
 // Consume Insecticide Spray (100) and start st04_ev_649770 on cut 7!
 for(uint i=0;i<e._progress.inventory.capacity;++i)if(e._progress.inventory.slots[i].item==100){
  e._progress.inventory.remove(i);break;
 }
 e._inventoryOpen=false;
 _spraySavedCut=e._cameraIndex;
 if(7<e._cameras.size())e.loadBackground(7);
 _sprayPhase=1;_sprayBeeCursor=0;_sprayTimer=8.f;
 return true;
}
bool ResidenceBeesOwner::handleKey(Common::KeyCode key,bool pressed,bool repeat){
 auto &e=_e;
 if(captured()){
  if(pressed&&!repeat&&(key==Common::KEYCODE_w||key==Common::KEYCODE_s||key==Common::KEYCODE_a||key==Common::KEYCODE_d)){
   for(auto &b:_bees)if(b.active&&b.playerCapture.primary1430==5)b.playerMashPressed=true;
  }
  return true;
 }
 if(!_keypadOpen)return false;
 if(!pressed||repeat)return true;
 if(key==Common::KEYCODE_ESCAPE||key==Common::KEYCODE_BACKSPACE){
  _keypadOpen=false;
  if(_keypadSavedCut<e._cameras.size())e.loadBackground(_keypadSavedCut);
  return true;
 }
 if(key==Common::KEYCODE_LEFT||key==Common::KEYCODE_a)_keypadCursor=(_keypadCursor+2)%3;
 else if(key==Common::KEYCODE_RIGHT||key==Common::KEYCODE_d)_keypadCursor=(_keypadCursor+1)%3;
 else if(key==Common::KEYCODE_UP||key==Common::KEYCODE_w)_keypadDigits[_keypadCursor]=(_keypadDigits[_keypadCursor]%9)+1;
 else if(key==Common::KEYCODE_DOWN||key==Common::KEYCODE_s)_keypadDigits[_keypadCursor]=((_keypadDigits[_keypadCursor]+7)%9)+1;
 else if(key>=Common::KEYCODE_1&&key<=Common::KEYCODE_9){
  _keypadDigits[_keypadCursor]=uint(key-Common::KEYCODE_0);
  if(_keypadCursor<2)++_keypadCursor;
 }else if(key==Common::KEYCODE_RETURN||key==Common::KEYCODE_KP_ENTER||key==Common::KEYCODE_SPACE){
  _keypadOpen=false;
  if(_keypadSavedCut<e._cameras.size())e.loadBackground(_keypadSavedCut);
  if(_keypadDigits[0]==_keypadTarget[0]&&_keypadDigits[1]==_keypadTarget[1]&&_keypadDigits[2]==_keypadTarget[2]){
   e._progress.campaign.set(1,169);
   e._progress.campaign.set(4,70);
   e._doors[1].enabled=true;
   e._events[4].enabled=false;
   if(e._sound)e._sound->cabinEncounterSound(1,0x14,e._status);
  }
 }
 return true;
}
bool ResidenceBeesOwner::update(uint32 elapsed){
 auto &e=_e;
 if(!eligible(elapsed))return false;
 const float units=MIN<uint32>(elapsed,100)*.03f;
 // Keep r408 corpse AEV 0 synced if Spray 100 was picked up directly via AEV 3
 if(_room==8&&e._progress.campaign.get(3,354))e._events[0].enabled=false;
 // r405 Insecticide Spray cutscene (st04_ev_649770)
 if(_sprayPhase==1){
  _sprayTimer-=units;
  if(_sprayTimer<=0){
   if(_sprayBeeCursor<_bees.size()){
    auto &b=_bees[_sprayBeeCursor++];
    assignResidenceBeeMotion(e,b,_beeModel,&_bees,2,0,0,0);
    b.actor.health=0;b.enabled=false;
    _sprayTimer=4.f;
   }else{
    e._progress.campaign.set(1,168);
    e._events[0].enabled=false;
    e._events[1].enabled=false;
    _bees.clear();
    if(_spraySavedCut<e._cameras.size())e.loadBackground(_spraySavedCut);
    _sprayPhase=0;
   }
  }
  for(auto &b:_bees)if(b.active&&!b.failed)advanceResidenceBeeFrame(e,b,_beeModel,&_bees,units);
  return true;
 }
 // r408 hornet danger zone AEV 1 (st04_ev_64bae0 / 64c040)
 if(_room==8&&!e._progress.campaign.get(1,168)&&e._events[1].enabled&&e._dialogPages.empty()){
  if(_swarmPhase==0&&insidePolygon(e._events[1].polygon,e._playerPosition.x(),e._playerPosition.z())){
   _swarmSavedCut=e._cameraIndex;
   if(7<e._cameras.size())e.loadBackground(7);
   for(auto &b:_bees)b.actor.flags1444|=1;
   _swarmTimer=e._progress.campaign.get(1,170)?15.f:45.f;
   _swarmPhase=1;
   memset(e._keys,0,sizeof(e._keys));
  }else if(_swarmPhase==1){
   _swarmTimer-=units;
   if(_swarmTimer<=0){
    for(auto &b:_bees)b.actor.flags1444=(b.actor.flags1444&~1U)|2U;
    e._progress.campaign.set(1,170);
    // Step player safely back out of AEV 1 toward main lab floor
    Math::Vector3d retreat=e._playerPosition+Math::Vector3d(0,0,90.f);
    moveInRoom(e._collisionMesh,e._playerPosition,retreat-e._playerPosition);
    e._playerYaw=0.f;e.updatePose();
    if(_swarmSavedCut<e._cameras.size())e.loadBackground(_swarmSavedCut);
    for(auto &b:_bees)b.actor.flags1444&=~1U;
    _swarmPhase=0;
    const auto *m=findMessageById(e._roomMessages,3);
    if(m)e.showMessage(m->text,false);
   }
  }
 }
 if(!e._dialogPages.empty()||_keypadOpen)return false;
 for(auto &b:_bees){
  if(!b.active||b.failed)continue;
  if(!advanceResidenceBeeFrame(e,b,_beeModel,&_bees,units)){_failed=true;return false;}
 }
 if(e._beeBroadcastPending){
  if(e._beeBroadcastPending&0x10){
   for(auto &b:_bees)if(b.active&&b.actor.family==12)b.actor.flags15a8|=1;
  }
  e._beeBroadcastPending=0;
 }
 return true;
}
void ResidenceBeesOwner::draw(Graphics::Surface &surface,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash){
 if(_e._customRoom||_e._stage!=4||(_e._room!=5&&_e._room!=8)||!_beeModelLoaded||_bees.empty())return;
 bool any=false;
 for(const auto &b:_bees)if(b.active&&(b.actor.queryFlags&2)&&!b.pose.empty()){any=true;break;}
 if(!any)return;
 RoomDiffuseLighting lighting;if(!prepareRoomDiffuseLighting(_e._roomGeometry,flash.roomCut,flash.lightGroup,lighting,_e._status))return;
 SceneActorModel model;model.mesh=_beeModel.mesh;model.materials=_beeModel.materials;model.textures=_beeModel.textures;
 for(const auto &b:_bees){
  if(!b.active||!(b.actor.queryFlags&2)||b.pose.empty())continue;
  drawRoomModelBanded(surface,model,projection,Math::Vector3d(),0,depth,b.pose,b.normals,lighting,flash);
 }
 if(captured()&&!_e._specimenPlayerPose.empty())
  drawPlayer(surface,_e._playerMesh,projection,Math::Vector3d(),0,depth,_e._showTextures?&_e._playerMaterials:nullptr,_e._showTextures?&_e._playerTextures:nullptr,&_e._specimenPlayerPose,&flash,&_e._specimenPlayerNormals);
}
void ResidenceBeesOwner::drawOverlay(Graphics::Surface &screen)const{
 if(!_keypadOpen)return;
 const float uiScale=screen.w/800.0f;
 const auto sc=[&](int v){return int(roundf(v*uiScale));};
 const int boxW=sc(360),boxH=sc(130),left=(screen.w-boxW)/2,top=(screen.h-boxH)/2;
 for(int y=MAX(0,top);y<MIN<int>(screen.h,top+boxH);++y){
  for(int x=MAX(0,left);x<MIN<int>(screen.w,left+boxW);++x){
   byte r,g,b;screen.format.colorToRGB(READ_UINT32(screen.getBasePtr(x,y)),r,g,b);
   WRITE_UINT32(screen.getBasePtr(x,y),screen.format.RGBToColor(r*70/255,g*75/255,b*80/255));
  }
 }
 const uint32 white=screen.format.RGBToColor(215,220,224),green=screen.format.RGBToColor(115,225,170),amber=screen.format.RGBToColor(240,195,95);
 _e._dialogFont.drawString(&screen,Common::U32String("DOOR PASSCODE"),left+sc(24),top+sc(16),boxW-sc(48),white);
 for(uint i=0;i<3;++i){
  const Common::String slot=Common::String::format(_keypadCursor==i?"[%u]":" %u ",_keypadDigits[i]);
  _e._dialogFont.drawString(&screen,Common::U32String(slot),left+sc(64+int(i)*88),top+sc(52),sc(80),_keypadCursor==i?amber:white);
 }
 _e._dialogFont.drawString(&screen,Common::U32String("Left/Right: slot   Up/Down or 1-9: digit   Enter: OK"),left+sc(20),top+sc(94),boxW-sc(40),green);
}
void ResidenceBeesOwner::collectTargets(Common::Array<KnifeTarget> &targets,uint baseActor)const{
 if(!_beeModelLoaded)return;
 for(uint i=0;i<_bees.size();++i){
  KnifeTarget t;
  if(residenceBeeTarget(_bees[i],_beeModel,baseActor+i,t))targets.push_back(t);
 }
}
bool ResidenceBeesOwner::hitTarget(uint relativeIndex,uint weaponClass){
 if(relativeIndex>=_bees.size())return false;
 return hitResidenceBee(_bees[relativeIndex],weaponClass);
}
} }
