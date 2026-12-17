/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/collision.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
static bool ladderWorldStep(const SceneMesh &mesh,const Math::Vector3d &position,const Math::Vector3d &delta){
 if(delta.getSquareMagnitude()<.000001f)return true;const auto b=artLadderBody();
 for(float x:{-b.halfX,0.f,b.halfX})for(float z:{-b.halfZ,0.f,b.halfZ}){
  if(!x && !z)continue;const auto point=position+b.center+Math::Vector3d(x,0,z);
  for(const auto &face:mesh.triangles){if(fabsf(face.surfaceNormal.y())>=.5f)continue;
   const Math::Vector3d tri[]={mesh.vertices[face.vertex[0]],mesh.vertices[face.vertex[1]],mesh.vertices[face.vertex[2]]};bool candidate=true;
   for(uint a=0;a<3;++a){float lo=tri[0].getData()[a],hi=lo;for(uint i=1;i<3;++i){lo=MIN(lo,tri[i].getData()[a]);hi=MAX(hi,tri[i].getData()[a]);}const float p=point.getData()[a],q=p+delta.getData()[a];if(MAX(p,q)+1<lo || MIN(p,q)-1>hi)candidate=false;}
   if(!candidate)continue;SphereSweepContact contact;bool hit=false,changed=false;
   if(!querySphereTriangle(tri,face,point,1,delta,contact,hit,changed) || (hit && Math::Vector3d::dotProduct(delta,contact.normal)>.000001f))return false;
  }
 }return true;
}
bool ProbeEngine::updatePlayerArtLadder(uint32 elapsed,bool &changed){
 if(_customRoom || _stage!=1 || _room!=7 || !_artRoom.loaded)return false;
 auto &s=_artRoom;if(s.climbing || s.encounter)return true;
 if(s.onLadder){
  if(!_paused && elapsed && (_keys[2] || _keys[3])){_playerYaw+=(_keys[2] ? 1 : -1)*MIN<uint32>(elapsed,100)*.002f;changed=true;updatePose();}
  return true;
 }
 auto &state=s.pushing;if(_paused || !elapsed)return state.active();
 if(_knifeInput.ready || _knife.phase!=KnifeState::kLowered || _handgun.phase!=HandgunState::kLowered){cancelShelfPush();return false;}
 bool handled=state.active();float remaining=MIN<uint32>(elapsed,100)*.03f;const auto b=artLadderBody();
 const bool held=_keys[0] && !_keys[1] && !_keys[2] && !_keys[3] && !_keys[4] && !_keys[5];
 while(remaining>.00001f){const float units=MIN(remaining,1.f);remaining-=units;ShelfPushState next=state;Math::Vector3d delta;
  if(!advanceShelfPush(next,units,held,artLadderContact(s.position,_playerPosition,_playerYaw),false,delta))break;
  if(!state.active() && !next.active()){state=next;continue;}handled=true;
  if(!ladderWorldStep(s.baseCollision,s.position,delta)){cancelShelfPush();state.dwell=0;changed=true;break;}
  const auto center=s.position+delta+b.center;Math::Vector3d target=_playerPosition;
  if(next.active()){
   const bool axisX=next.direction==1 || next.direction==3;const uint lateral=axisX ? 2 : 0,normal=axisX ? 0 : 2;const float half=axisX ? b.halfZ : b.halfX;
   const float d=target.getData()[lateral]-center.getData()[lateral];if(fabsf(d)>1.1f){if(d<-(half-30))target.getData()[lateral]+=units;else if(d>half-30)target.getData()[lateral]-=units;}
   target.getData()[normal]=center.getData()[normal]+((next.direction==1 || next.direction==2) ? 1 : -1)*((axisX ? b.halfX : b.halfZ)+30);
  }
  auto feet=_playerPosition;moveInRoom(s.baseCollision,feet,target-_playerPosition);
  if((feet-target).length()>2){cancelShelfPush();state.dwell=0;changed=true;break;}
  const bool cue=next.phase==3 && (state.phase==2 || next.frame<state.frame),stop=state.active() && !next.active();
  s.position+=delta;_playerPosition=feet;state=next;buildArtRoomCollision(s,_collisionMesh);
  if(state.active()){const float headings[]={0,float(-M_PI/2),float(M_PI),float(M_PI/2),0};_playerYaw=headings[state.direction];_motionIndex=state.motion;_motionFrame=state.frame;_animate=true;}else{_motionIndex=0;_motionFrame=0;}
  if(_sound && cue)_sound->shelfCue();if(_sound && stop)_sound->stopShelfCue();changed=true;
 }
 if(handled){updatePose();if(_automaticCamera){const uint cut=selectCamera(_cameraRegions,_playerPosition,_cameraIndex);if(cut!=_cameraIndex)loadBackground(cut);}}return handled;
}
bool ProbeEngine::interactArtRoom(){
 if(_customRoom || _stage!=1 || _room!=7 || !_artRoom.loaded)return false;auto &s=_artRoom;
 if(s.climbing || s.encounter)return true;
 if(s.onLadder && !_progress.campaign.get(3,464) && _events.size()>2 && canReachEvent(_events[2],_playerPosition,_playerYaw)){
  const auto *message=findMessageById(_roomMessages,0);
  if(message && loadMapArt(1) && showMessage(message->text+"\nTake the map of Mansion 1F?"))_pendingArtMap=true;return true;
 }
 const auto b=artLadderBody();const auto center=s.position+b.center;
 if(!s.onLadder && !artLadderContact(s.position,_playerPosition,_playerYaw))return false;
 const uint first=s.onLadder ? 11 : 8,last=s.onLadder ? 13 : 10;
 if(last>=_motions.size() || !_motions[first].frames || !_motions[last].frames)return true;
 s.descending=s.onLadder;s.climbing=true;s.climbPhase=0;s.climbFrame=0;s.clock=0;s.climbStart=_playerPosition;
 if(s.descending)s.climbTarget=s.groundReturn;
 else{s.groundReturn=_playerPosition;s.returnYaw=_playerYaw;s.climbTarget=Math::Vector3d(center.x(),s.position.y()+100,center.z()+25);}
 cancelShelfPush();_motionBlend=LocomotionBlend();_motionIndex=first;_motionFrame=0;_animate=true;updatePose();
 memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();_running=false;return true;
}
bool ProbeEngine::collectArtMap(){
 if(_customRoom || _stage!=1 || _room!=7 || !_artRoom.onLadder || _progress.campaign.get(3,464) || _events.size()<=2 || !canReachEvent(_events[2],_playerPosition,_playerYaw))return false;
 auto flags=_progress.campaign;if(!_mapData.revealMansionFirstFloor(flags))return false;
 flags.set(3,464);_progress.campaign=flags;if(_sound)_sound->pickup();return true;
}
bool ProbeEngine::finishArtEncounter(){
 if(!_artRoom.encounter || _enemies.actors.size()!=1)return false;
 auto &a=_enemies.actors[0];a.position=Math::Vector3d(628.4000244f,0,-348.3999939f);a.yaw=-1.9896754026412964f;
 a.controller=1;a.motion=a.walkMotion;a.frame=0;a.secondaryWeight=0;a.pursuitInitialized=false;a.activationFlags|=0x80000000U;
 if(!poseEnemy(_enemies.models[a.model],a,_status))return false;
 _playerPosition=Math::Vector3d(356.6000061f,0,-379.5f);_playerYaw=1.4137167930603027f;
 _artRoom.encounter=0;_motionBlend=LocomotionBlend();_motionIndex=0;_motionFrame=0;memset(_keys,0,sizeof(_keys));
 _progress.campaign.set(1,46);rememberZombieAwareness(a,_progress);loadBackground(6);updatePose();return true;
}
bool ProbeEngine::updateArtRoom(uint32 elapsed){
 if(_customRoom || _stage!=1 || _room!=7 || !_artRoom.loaded || !elapsed || _paused || _focusPaused || _gameMenuOpen || _inventoryOpen || _boxOpen || _examineOpen || _filesOpen || !_dialogPages.empty() || _saveMenuMode!=kSaveMenuNone || _doorTransition.active())return false;
 auto &s=_artRoom;const float units=MIN<uint32>(elapsed,100)*.03f;
 if(s.climbing){
  const uint motion=s.descending ? (s.climbPhase ? 13 : 11) : (s.climbPhase ? 10 : 8);const auto &clip=_motions[motion];
  s.climbFrame=MIN(float(clip.frames-1),s.climbFrame+units);s.clock+=units;
  // Original clips8/10 and11/13; native alignment interpolates between the
  // supported floor and ladder platform, rather than a general climb query.
  const float total=_motions[s.descending ? 11 : 8].frames+_motions[s.descending ? 13 : 10].frames-2;
  const float t=CLIP(s.clock/MAX(1.f,total),0.f,1.f);_playerPosition=s.climbStart+(s.climbTarget-s.climbStart)*t;
  _motionIndex=motion;_motionFrame=s.climbFrame;updatePose();
  if(s.climbFrame>=clip.frames-1){if(!s.climbPhase){s.climbPhase=1;s.climbFrame=0;}else{s.climbing=false;s.onLadder=!s.descending;_playerPosition=s.climbTarget;if(s.onLadder)_playerYaw=atan2f(-40-_playerPosition.x(),18-_playerPosition.z());_motionIndex=0;_motionFrame=0;updatePose();}}
  if(_automaticCamera){const uint cut=selectCamera(_cameraRegions,_playerPosition,_cameraIndex);if(cut!=_cameraIndex)loadBackground(cut);}return true;
 }
 if(s.encounter){
  static const float waits[]={20,15,70,39,5,25,10,24,35,85};
  static const uint cuts[]={6,6,6,7,7,7,7,8,8,8};
  const uint phase=s.encounter-1;s.clock+=units;
  const uint motion=phase==4 || phase==5 || phase==6 ? 60 : 0x206;
  if(motion<_motions.size() && _motions[motion].frames){_motionIndex=motion;_motionFrame=MIN(float(_motions[motion].frames-1),_motionFrame+units*.7f);updatePose();}
  auto &actor=_enemies.actors[0];const auto &model=_enemies.models[actor.model];
  if(actor.motion<model.motions.size()){actor.frame=MIN(float(model.motions[actor.motion].frames-1),actor.frame+units*.7f);poseEnemy(model,actor,_status);}
  if(s.clock<waits[phase])return true;s.clock=0;
  if(++s.encounter>ARRAYSIZE(waits)){finishArtEncounter();return true;}
  const uint next=s.encounter-1;loadBackground(cuts[next]);_motionFrame=0;
  if(next==3){_playerPosition=Math::Vector3d(713.4000244f,0,-365.1000061f);_playerYaw=1.5707963705f;actor.position=Math::Vector3d(880,0,-358.3000183f);actor.yaw=-1.5707963705f;}
  if(next==7){_playerPosition=Math::Vector3d(605.5f,0,-342.3999939f);_playerYaw=1.1693706512f;actor.position=Math::Vector3d(712.4000244f,0,-284.3000183f);actor.yaw=-1.8151425123f;}
  if(_sound && next==5)_sound->roomCue(0x14);if(_sound && next==6){_sound->roomCue(5);}if(_sound && next==9)_sound->zombieCue(0,0x2c,100,true);
  return true;
 }
 if(_progress.campaign.get(3,82) && !_progress.campaign.get(1,46) && _events.size()>1 && insideAutomaticEvent(_events[1],_playerPosition)){
  EnemyScene scene;CampaignRandom rng=_campaignRandom;
  if(!prepareEnemies(1,7,_enemySpawns,_progress,scene,rng,16) || scene.actors.size()!=1)return false;
  auto &a=scene.actors[0];a.position=Math::Vector3d(708.7463989f,0,-98.3615112f);a.yaw=-float(M_PI);a.motion=102;a.frame=0;
  if(a.motion>=scene.models[a.model].motions.size() || !poseEnemy(scene.models[a.model],a,_status) || !loadBackground(6))return false;
  _enemies=scene;_campaignRandom=rng;s.encounter=1;s.clock=0;_progress.campaign.set(1,46);
  _playerPosition=Math::Vector3d(716.5f,0,-179.1999969f);_playerYaw=.2617993951f;_motionFrame=0;_motionBlend=LocomotionBlend();
  memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();return true;
 }return false;
}
void ProbeEngine::drawArtRoom(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash){
 if(_customRoom || _stage!=1 || _room!=7 || !_artRoom.loaded)return;
 RoomDiffuseLighting lighting;if(!prepareRoomDiffuseLighting(_roomGeometry,_cameraIndex,0x13,lighting,_status))return;
 const auto &s=_artRoom;drawPlayer(screen,s.ladder.mesh,projection,s.position,float(-M_PI/2),depth,&s.ladder.materials,&s.ladder.textures,&s.pose,&flash,&s.normals,nullptr,0,&lighting);
 if(!_progress.campaign.get(3,464))drawPlayer(screen,s.map.mesh,projection,Math::Vector3d(-40,243,-1.1f),-1.29154372215271f,depth,&s.map.materials,&s.map.textures,&s.mapPose,&flash,&s.mapNormals,nullptr,0,&lighting);
}
} }
