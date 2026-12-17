/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/system.h"
#include "common/debug.h"
#include "engines/reevengi/hd/beecapture.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::interactGreenhouse(){
 if(_customRoom || !_greenhouse.loaded || _events.size()!=12)return false;
 if(_progress.campaign.get(1,102))for(uint i:{0U,1U,4U,5U,6U})if(canReachEvent(_events[i],_playerPosition,_playerYaw)){const auto *text=findMessageById(_roomMessages,4);if(text)showMessage(text->text);return true;}
 if(!canReachEvent(_events[2],_playerPosition,_playerYaw))return false;
 bool herbs=false;for(const auto &p:_pickups)if(p.item==34 && pickupAvailable(p,_progress))herbs=true;
 const uint message=_progress.campaign.get(1,103) && (!herbs || _progress.campaign.get(1,102)) ? 2:0;
 const auto *text=findMessageById(_roomMessages,message);Common::String plain=text ? text->text:Common::String();const auto script=plain.find("<YNJ ");if(script!=Common::String::npos)plain=plain.substr(0,script);if(text && showMessage(plain,message==0))_greenhouse.dialog=message==0 ? 1:0;
 return true;
}
bool ProbeEngine::useGreenhouseChemical(uint item){
 if(item!=76 || !_greenhouse.loaded || _events.size()!=12 || _progress.campaign.get(1,101) || !canReachEvent(_events[3],_playerPosition,_playerYaw))return false;
 const auto *name=itemMessage(76);if(name && showMessage("Put the "+name->text+" in the pump?")){_greenhouse.dialog=4;_inventoryOpen=false;_pendingUseItem=76;}
 return true;
}
bool ProbeEngine::greenhouseDialog(bool accept){
 const uint mode=_greenhouse.dialog;if(!mode)return false;
 if(accept && _dialogPage+1<_dialogPages.size())return false;
 _greenhouse.dialog=0;_dialogPages.clear();_dialogPage=0;_pendingUseItem=0;_pendingPickup=false;_pendingWorldPickup=-1;
 if(!accept)return true;
 if(!_greenhouse.loaded || _events.size()!=12 || !canReachEvent(_events[mode==4 ? 3:2],_playerPosition,_playerYaw))return true;
 if(mode==1){
  const auto *text=findMessageById(_roomMessages,1);if(!text)return true;Common::String plain=text->text;const auto at=plain.find("<S 3>");if(at!=Common::String::npos)plain=plain.substr(0,at);
  _greenhouse.selection=0;if(showMessage(plain+"\n> Red\n  Green\n  Cancel"))_greenhouse.dialog=2;return true;
 }
 if(mode==4){
  if(addGreenhouseChemical(_progress,_inventorySelection)){configureGreenhouseEvents(_events,_progress,_status);if(_sound)_sound->roomCue(0x16);showMessage("The chemical has been added to the water.");debug("HD greenhouse: source1/101 chemical added, item76 consumed");}return true;
 }
 if(mode!=2 || _greenhouse.selection==2)return true;
 _greenhouse.action=_greenhouse.selection+1;_greenhouse.frame=0;_greenhouse.returnCut=_cameraIndex;_greenhouse.leverStart=_greenhouse.leverYaw;_greenhouse.waterStarted=false;_greenhouse.deathStarted=false;_greenhouse.waterFrame=-1;_greenhouse.plantWasDead=_progress.campaign.get(1,103);_greenhouse.herbsWereDead=_progress.campaign.get(1,102);
 // Source player setup selects close views3(red),2(green). Preserve the
 // authored projection rather than stretching a background over another cut.
 loadBackground(_greenhouse.action==1 ? 3:2);_cameraPan.reset();memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();
 if(_sound)_sound->roomCue(0x17);
 return true;
}
bool ProbeEngine::greenhouseKey(Common::KeyCode key){
 if(_greenhouse.dialog!=2)return false;
 if(key==Common::KEYCODE_ESCAPE || key==Common::KEYCODE_n){greenhouseDialog(false);return true;}
 if(key==Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER || key==Common::KEYCODE_y){if(dialogRevealing())_dialogRevealAll=true;else greenhouseDialog(true);return true;}
 if(key==Common::KEYCODE_UP || key==Common::KEYCODE_LEFT)_greenhouse.selection=(_greenhouse.selection+2)%3;
 else if(key==Common::KEYCODE_DOWN || key==Common::KEYCODE_RIGHT)_greenhouse.selection=(_greenhouse.selection+1)%3;else return true;
 const auto *text=findMessageById(_roomMessages,1);Common::String plain=text ? text->text:Common::String();const auto at=plain.find("<S 3>");if(at!=Common::String::npos)plain=plain.substr(0,at);
 const uint selection=_greenhouse.selection;showMessage(plain+Common::String::format("\n%s Red\n%s Green\n%s Cancel",selection==0 ? ">":" ",selection==1 ? ">":" ",selection==2 ? ">":" "));_greenhouse.dialog=2;_dialogRevealAll=true;return true;
}
bool ProbeEngine::updateGreenhouse(uint32 elapsed){
 if(!_greenhouse.loaded || !_roomMode || _customRoom || !elapsed || _paused || _focusPaused || _gameMenuOpen || _gameOver.active || _inventoryOpen || _boxOpen || _examineOpen || _filesOpen || !_dialogPages.empty() || _saveMenuMode!=kSaveMenuNone || _doorTransition.active())return false;
 auto &s=_greenhouse;const float units=MIN<uint32>(elapsed,100)*.03f;
 if(!s.action && _progress.campaign.get(1,103) && (s.deathFrame<0 || s.deathFrame>=370) && s.waterFrame<0)return false;
 s.idle+=units;
 if(s.waterFrame>=0){s.waterFrame+=units;if(!s.action && s.waterFrame>=30)s.waterFrame=-1;}
 if(s.deathFrame>=0)s.deathFrame=MIN(370.f,s.deathFrame+units);
 if(s.action){
  s.frame+=units;s.leverYaw=s.leverStart+(s.action==1 ? -.05f:.05f)*MIN(s.frame,30.f);
  const bool chemical=_progress.campaign.get(1,101),red=s.action==1;
  const float waterAt=chemical ? 70.f:40.f,duration=chemical ? (red ? (s.plantWasDead ? 170.f:360.f):(s.herbsWereDead ? 130.f:220.f)):140.f;
  if(!s.waterStarted && s.frame>=waterAt){s.waterStarted=true;s.waterMode=red ? (chemical ? 1:0):(chemical ? 3:2);s.waterFrame=s.frame-waterAt;
   if(_sound)_sound->greenhousePump(s.action);
  }
  if(red && chemical && !s.plantWasDead && !s.deathStarted && s.frame>=100){s.deathStarted=true;s.deathFrame=s.frame-100;_progress.campaign.set(1,103);if(_sound)_sound->greenhouseCue(36,(_playerPosition-greenhouseOrigin(0)).length());}
  if(!red && chemical && s.frame>=100)s.herbShade=MAX(15.f/255,1-(s.frame-100)*2/255);
  if(s.frame>=duration){runGreenhouseValve(_progress,red);s.action=0;s.waterFrame=0;configureGreenhouseEvents(_events,_progress,_status);buildGreenhouseCollision(s,_progress,_collisionMesh);
   loadBackground(selectCamera(_cameraRegions,_playerPosition,s.returnCut));_cameraPan.reset();if(_sound)_sound->greenhousePump(0);
   const uint id=chemical ? 4:5;const auto *message=findMessageById(_roomMessages,id);if(message)showMessage(message->text);
   debug("HD greenhouse: %s valve; chemical%u plant-dead%u herbs-dead%u",red ? "red":"green",chemical,_progress.campaign.get(1,103),_progress.campaign.get(1,102));
  }
 }else if(!_progress.campaign.get(1,103)){
  const bool busy=_playerDamage.reaction>=0 || !_progress.health || (_capture.active() && _capture.playerHeld);
  for(uint i=0;i<9;++i){const auto before=s.sections[i];
   if(!advanceGreenhouseSection(s.sections[i],i,s.motions,units,_playerPosition,busy,_campaignRandom))return false;
   auto &part=s.sections[i];
   if(!i){s.voiceClock=MAX(0.f,s.voiceClock-units);if(before.state==0 && part.state==1){if(_sound)_sound->greenhouseCue(39,(_playerPosition-greenhouseOrigin(0)).length());s.voiceClock=45;}
    else if(part.state && s.voiceClock<=0){if(_sound)_sound->greenhouseCue(37+(_campaignRandom.nextByte()&1),(_playerPosition-greenhouseOrigin(0)).length());s.voiceClock=45;}}
   if(part.state!=2 || !part.phase)continue;
   const int first=before.state==2 && before.phase && before.motion==part.motion ? int(before.frame)+1:5;
   for(const auto &signal:s.signals[part.motion])if(int(signal.frame)>=first && signal.frame<=uint(part.frame))part.signals|=signal.flags;
   if((part.signals&2) && _sound)_sound->greenhouseCue(32+(_campaignRandom.nextByte()&1),(_playerPosition-greenhouseOrigin(i)).length());
   if((part.signals&4) && greenhousePlayerClose(i,_playerPosition,busy)){part.state=1;part.phase=1;static const uint idle[9]={9,10,0,11,12,13,14,0,0};part.motion=idle[i];part.frame=0;}
  }
 }
 // The pump owns player input, but living vines still animate during water.
 if(s.action && !_progress.campaign.get(1,103))for(uint i=0;i<9;++i)
  if(!advanceGreenhouseSection(s.sections[i],i,s.motions,units,_playerPosition,true,_campaignRandom))return false;
 if(!poseGreenhouse(s,_progress,_status))return false;
 if(!s.action && !_progress.campaign.get(1,103) && _progress.health && _playerDamage.reaction<0 && _playerDamage.invulnerability<=0 && !(_capture.active() && _capture.playerHeld)){
  Math::Vector3d torso;bool found=false;for(uint b=0;b<_bones.size();++b)if(_bones[b].animationId==0 && b<_playerBonePose.size()){_playerBonePose[b].transform(&torso,true);found=true;break;}
  const float sy=sinf(_playerYaw),cy=cosf(_playerYaw);torso=_playerPosition+Math::Vector3d(torso.x()*cy+torso.z()*sy,torso.y(),torso.z()*cy-torso.x()*sy);
  for(uint i=0;i<9 && found;++i)if(s.sections[i].signals&1)for(const auto &tip:s.parts[i].tips){
   if((torso-tip).getSquareMagnitude()>=2500 || !roomSegmentClear(_collisionMesh,tip,torso))continue;
   auto progress=_progress;auto random=_campaignRandom;auto damage=_playerDamage;const uint health=progress.health;
   if(!applyGreenhouseTendrilHit(progress,damage,random,_playerYaw))continue;const uint amount=health-progress.health;
   const uint motion=damageMotion(damage.reaction);Common::Array<Math::Vector3d> pose;Common::Array<Math::Matrix4> bones;
   if(motion>=_motions.size() || !posePlayer(_playerMesh,_bones,&_motions[motion],0,pose,_status,false,&bones))return false;
   _progress=progress;_campaignRandom=random;_playerDamage=damage;_motionIndex=motion;_motionFrame=0;_pose=pose;_playerBonePose=bones;
   _knife=KnifeState();_handgun=HandgunState();_knifeInput=KnifeInput();_knifePose.clear();_handgunPose.clear();_handgunReload=false;memset(_keys,0,sizeof(_keys));
   moveInRoom(_collisionMesh,_playerPosition,Math::Vector3d(MAX(0.f,tip.x()+10-_playerPosition.x()),0,0));
   if(_sound){_sound->greenhouseCue(35,(_playerPosition-tip).length());_sound->playerCombatCue(progress.health ? playerPainCue(_campaignRandom):0);}
   debug("HD greenhouse contact: section%u, original joint radius50/marker1, damage%u health%u",i,amount,_progress.health);return true;
  }
 }

 return true;
}
void ProbeEngine::drawGreenhouse(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash){
 if(!_greenhouse.loaded || _customRoom)return;const auto &s=_greenhouse;RoomDiffuseLighting lighting;
 if(!prepareRoomDiffuseLighting(_roomGeometry,_cameraIndex,0x13,lighting,_status))return;
 for(const auto &part:s.parts)drawPlayer(screen,s.plant.mesh,projection,Math::Vector3d(),0,depth,&s.plant.materials,&s.plant.textures,&part.pose,&flash,&part.normals,nullptr,0,&lighting);
 _staticRaster.draw(screen,s.lever.mesh,projection,Math::Vector3d(368.5f,49.3f,40.8f),s.leverYaw,depth,&s.lever.materials,&s.lever.textures,nullptr,&flash,nullptr,nullptr,0,&lighting);
 if(_progress.campaign.get(1,101))_staticRaster.draw(screen,s.chemical.mesh,projection,Math::Vector3d(460.2f,16,40.3f),float(-M_PI/2),depth,&s.chemical.materials,&s.chemical.textures,nullptr,&flash,nullptr,nullptr,0,&lighting);
 _staticRaster.draw(screen,s.wall.mesh,projection,Math::Vector3d(-465.7f,46.3f,-143.2f),float(-M_PI/2),depth,&s.wall.materials,&s.wall.textures,nullptr,&flash,nullptr,nullptr,0,&lighting);
}
} }
