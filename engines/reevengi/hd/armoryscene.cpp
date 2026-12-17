/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/debug.h"
#include "common/system.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::interactArmory(){
 if(_customRoom || !_armory.loaded || armoryBusy() || _armory.pushing.active())return false;
 if(canReachEvent(_events[1],_playerPosition,_playerYaw)){
  const auto *text=findMessageById(_roomMessages,0);if(!text)return true;Common::String plain=text->text;const auto at=plain.find("<NS>");if(at!=Common::String::npos)plain=plain.substr(0,at)+plain.substr(at+4);
  const uint cut=_cameraIndex;if(!loadBackground(4))return true;if(showMessage(plain,true)){_armory.dialog=1;_armory.returnCut=cut;}else loadBackground(cut);return true;
 }
 for(uint i:{0U,7U,8U,9U,10U,11U,12U,13U,14U,15U})if(canReachEvent(_events[i],_playerPosition,_playerYaw)){
  const auto *text=findMessageById(_roomMessages,_events[i].number);if(text)showMessage(text->text);return true;
 }
 return false;
}
bool ProbeEngine::armoryDialog(bool accept){
 if(!_armory.dialog)return false;if(accept && _dialogPage+1<_dialogPages.size())return false;
 _armory.dialog=0;_dialogPages.clear();_dialogPage=0;
 if(!accept){loadBackground(_armory.returnCut);return true;}
 if(!_armory.loaded || _armory.solved || _armory.gas || !canReachEvent(_events[1],_playerPosition,_playerYaw))return true;
 if(_sound)_sound->roomCue(0x15);
 if(_armory.mask==15){_armory.action=3;_armory.time=0;_armory.cue=false;loadBackground(3);}
 else {_armory.gas=true;_armory.gasTime=0;_armory.nextGasHit=70;_notice="Gas is filling the room!";_noticeUntil=_system->getMillis()+5000;loadBackground(_armory.returnCut);}
 configureArmoryEvents(_events,_armory.mask,_armory.solved,_progress.campaign.get(3,322),_armory.gas,_status);return true;
}
bool ProbeEngine::updatePlayerArmoryKnight(uint32 elapsed,bool &changed){
 auto &s=_armory;if(_customRoom || !s.loaded || s.solved || s.gas || armoryBusy())return false;
 if(_paused || !elapsed)return s.pushing.active();if(_knifeInput.ready || _knife.phase!=KnifeState::kLowered || _handgun.phase!=HandgunState::kLowered){cancelShelfPush();return false;}
 if(!s.pushing.active()){s.selected=-1;for(uint i=0;i<4;++i)if(!(s.mask&(1U<<i)) && armoryKnightContact(i,s.positions[i],_playerPosition,_playerYaw)){s.selected=i;break;}if(s.selected<0){s.pushing.dwell=0;return false;}}
 const uint i=s.selected;const auto b=armoryKnightBody(i);bool handled=s.pushing.active();float remaining=MIN<uint32>(elapsed,100)*.03f;
 const bool held=_keys[0] && !_keys[1] && !_keys[2] && !_keys[3] && !_keys[4] && !_keys[5];
 while(remaining>.00001f){const float units=MIN(remaining,1.f);remaining-=units;auto next=s.pushing;Math::Vector3d delta;
  if(!advanceShelfPush(next,units,held,armoryKnightContact(i,s.positions[i],_playerPosition,_playerYaw),false,delta))break;
  if(!s.pushing.active() && !next.active()){s.pushing=next;continue;}handled=true;
  const float target=armoryKnightPosition(i,true).z(),sign=i==0 || i==2 ? 1.f:-1.f;delta.z()=sign*MIN(fabsf(delta.z()),fabsf(target-s.positions[i].z()));
  Math::Vector3d feet=_playerPosition;if(next.active()){const auto center=s.positions[i]+delta+b.center;Math::Vector3d anchor(center.x(),_playerPosition.y(),center.z()-sign*(b.halfZ+30));moveInRoom(s.baseCollision,feet,anchor-_playerPosition);if((feet-anchor).length()>2){cancelShelfPush();break;}}
  const bool cue=next.phase==3 && (s.pushing.phase==2 || next.frame<s.pushing.frame);s.positions[i]+=delta;s.pushing=next;_playerPosition=feet;
  if(next.active()){_playerYaw=sign>0 ? 0:float(M_PI);_motionIndex=next.motion;_motionFrame=next.frame;_animate=true;s.frames[i]=MIN(29.f,s.frames[i]+units);}
  if(_sound && cue)_sound->roomCue(0x14);changed=true;
  if(fabsf(target-s.positions[i].z())<.01f){
   s.mask=armoryPushResult(s.mask,i);for(uint j=0;j<4;++j)s.targets[j]=armoryKnightPosition(j,(s.mask&(1U<<j))!=0);
   cancelShelfPush();s.action=2;s.time=0;memset(_keys,0,sizeof(_keys));if(_sound)_sound->roomCue(0x18);configureArmoryEvents(_events,s.mask,false,false,false,_status);
   debug("HD armory: knight%u pushed; original linked mask%u",i,s.mask);break;
  }
 }
 if(changed){poseArmory(s,_status);buildArmoryCollision(s,_collisionMesh);updatePose();}return handled;
}
bool ProbeEngine::updateArmory(uint32 elapsed){
 auto &s=_armory;if(!s.loaded || !elapsed || _customRoom || !_roomMode || _paused || _focusPaused || _gameMenuOpen || _gameOver.active || !_dialogPages.empty() || _inventoryOpen || _boxOpen || _examineOpen || _saveMenuMode!=kSaveMenuNone || _doorTransition.active())return false;
 const float units=MIN<uint32>(elapsed,100)*.03f;
 if(s.gas){s.gasTime+=units;if(s.gasTime>=s.nextGasHit && _progress.health){_progress.health-=MIN<uint>(200,_progress.health);s.nextGasHit=s.nextGasHit==70 ? 180:s.nextGasHit+150;if(_sound)_sound->roomCue(0x19);debug("HD armory: original gas hit200, health%u",_progress.health);return true;}return false;}
 if(!s.action)return false;const float old=s.time;s.time+=units;
 if(s.action==3){
  if(s.time>=60){if(!s.cue){s.cue=true;if(_sound)_sound->roomCue(0x16);}const float moving=MAX(0.f,MIN(s.time,180.f)-MAX(old,60.f));s.gratePosition+=Math::Vector3d(0,.199725911f,.01046719216f)*moving;}
  if(s.time>=180){s.solved=true;s.action=0;s.gratePosition=Math::Vector3d(-378.51101685f,151.41999817f,-46);_progress.campaign.set(1,134);configureArmoryEvents(_events,15,true,_progress.campaign.get(3,322),false,_status);loadBackground(selectCamera(_cameraRegions,_playerPosition,s.returnCut));debug("HD armory: original bank1/134 set; Jewelry Box remains a pickup");}return true;
 }
 if(s.action==1){if(old==0)loadBackground(1);if(s.time<30)return true;for(uint i=0;i<4;++i)s.targets[i]=armoryKnightPosition(i,false);if(!s.cue){s.cue=true;if(_sound)_sound->roomCue(0x14);}}
 bool moving=false;for(uint i=0;i<4;++i){const float distance=s.targets[i].z()-s.positions[i].z(),step=MIN(fabsf(distance),units*.6f);s.positions[i].z()+=(distance<0 ? -step:step);if(fabsf(s.positions[i].z()-s.targets[i].z())>.001f)moving=true;}
 buildArmoryCollision(s,_collisionMesh);
 if(!moving){s.action=0;if(_sound)_sound->roomCue(0x18);loadBackground(selectCamera(_cameraRegions,_playerPosition,s.returnCut));}
 return true;
}
void ProbeEngine::skipArmory(){for(uint i=0;i<120 && armoryBusy();++i)updateArmory(100);}
void ProbeEngine::drawArmory(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash){
 if(_customRoom || !_armory.loaded)return;RoomDiffuseLighting lighting;if(!prepareRoomDiffuseLighting(_roomGeometry,_cameraIndex,0x13,lighting,_status))return;
 const bool cached=_staticRaster.enabled;_staticRaster.enabled=cached && !armoryBusy() && !_armory.pushing.active();
 for(uint i=0;i<4;++i){const auto &m=_armory.knights[i];_staticRaster.draw(screen,m.mesh,projection,_armory.positions[i],i==0 || i==3 ? float(M_PI):0,depth,&m.materials,&m.textures,&_armory.pose[i],&flash,&_armory.normals[i],nullptr,0,&lighting);}
 const auto &m=_armory.grate;_staticRaster.draw(screen,m.mesh,projection,_armory.gratePosition,0,depth,&m.materials,&m.textures,&_armory.gratePose,&flash,&_armory.grateNormals,nullptr,0,&lighting);
 if(!_armory.solved && !_progress.campaign.get(3,322))for(const auto &p:_pickups)if(p.item==103)for(const auto &model:_pickupModels)if(model.item==103){Common::Array<Math::Vector3d> pose,normals;for(auto v:model.mesh.vertices)pose.push_back(rotatePickupLocal(p,v));for(auto n:model.mesh.normals)normals.push_back(rotatePickupLocal(p,n));_staticRaster.draw(screen,model.mesh,projection,p.position,p.yaw,depth,&model.materials,&model.textures,&pose,&flash,&normals,nullptr,0,&lighting);break;}
 _staticRaster.enabled=cached;
}
} }
