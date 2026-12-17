/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/playerscript.h"
#include "engines/reevengi/hd/cabinplayercontrol.h"
#include "engines/reevengi/hd/sourceeuler.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
namespace Reevengi { namespace HD {
namespace {
bool world(ScriptedPlayerState&s,SourceActorWorldState&w,Common::String&e){
 for(uint i=0;i<3;++i){w.position[i]=s.motion.actor.position.getData()[i];w.scale[i]=s.motion.actor.scale.getData()[i];}
 for(uint i=0;i<4;++i)w.quaternion[i]=s.motion.actor.rotation.getData()[i];
 return sourceLocalMatrix78DFE0(w,e)&&sourceModelWorld7F41D0(w,nullptr,s.motion.updateEpoch,&s.bounds,e);
}
bool modelPass(ScriptedPlayerState&s,float units,Common::String&e){
 SourceActorWorldState w;
 return beginCabinPlayerMotionFrame(s.motion,units,e)&&maintainCabinPlayerMotionFrame(*s.assets,s.motion,e)&&
  snapshotCabinPlayerMotionPrevious(s.motion,e)&&sampleCabinPlayerMotionModel(*s.assets,s.motion,e)&&
  advanceCabinPlayerMotionClock(*s.assets,s.motion,e)&&blendCabinPlayerMotionTransitions(*s.assets,s.motion,e)&&
  world(s,w,e)&&publishCabinPlayerMotionSourceWorld(s.motion,w,s.motion.updateEpoch,e)&&
  publishCabinPlayerMotionControllerFrame(s.motion,e);
}
}
bool ProbeEngine::playerScriptOwned()const{return bool(_playerScript);}
bool ProbeEngine::publishPlayerScript(bool worldPublished){
 if(!_playerScript||!_playerScript->motion.published)return false;
 const auto&m=_playerScript->motion;const auto&p=*m.published;
 if(p.modelVertices.size()!=_playerScript->assets->body.mesh.vertices.size()||p.modelJoints.size()!=_bones.size())return false;
 _playerPosition=m.actor.position;
 if(worldPublished){_nativePlayer.home10C0=_playerPosition;_nativePlayer.bodyFlags1440|=0x40;}
 Math::Vector3d angles;if(!sourceEuler78D2B0(kSourceActorConstructorOrder38,m.actor.rotation,angles,_status))return false;_playerYaw=angles.y();
 _pose=p.modelVertices;_playerBonePose=p.modelJoints;
 _motionIndex=m.controller.motion;_motionFrame=m.controller.frame;
 return !_playerMesh.streams||prepareModelJointRows(*_playerMesh.streams,_playerBonePose,_playerJointRows,_status);
}
bool ProbeEngine::assignPlayerScript(uint motion,uint start,uint flags,uint blend){
 if(!_roomMode||_customRoom||!_roomCollision||!_progress.health||cabinLedgeBusy()||_capture.active()||_playerDamage.reaction>=0)return false;
 if(motion>=_motions.size()||!_motions[motion].frames||start>=_motions[motion].frames){_status="Requested player script motion/frame has no current native owner";return false;}
 if(!_playerScript){
  // The caller is interrupting the current motion with an explicitly authored
  // assignment. A captured transition from the old model is not implemented;
  // refuse it instead of blending from a fabricated idle/bind pose.
  if(blend){_status="Initial player script assignment requires its real zero-blend handoff";return false;}
  Common::SharedPtr<ScriptedPlayerState> candidate(new ScriptedPlayerState());
  // These are the bank objects actually selected by loadKnife/Handgun/Shotgun:
  // native2 ->wep?1, native3 ->wep?2, native6 ->wep?4.
  Common::SharedPtr<CabinPlayerAssets> assets(new CabinPlayerAssets());candidate->assets=assets;
  // Unarmed common motions share the player's original common bank; loading
  // its knife-bank container does not equip or instantiate a weapon.
  const uint resource=(_activeWeaponBank==11||_activeWeaponBank==15)?3:(_activeWeaponBank==6||_activeWeaponBank==13||(_activeWeaponBank>=7&&_activeWeaponBank<=10)||_activeWeaponBank==12||_activeWeaponBank==14)?4:(_activeWeaponBank>=3&&_activeWeaponBank<=5)?2:1;
  if(!resource||!loadCabinPlayerAssets(ConfMan.getPath("path"),_playerCharacter,resource,*assets,_status)||
     !decodeSourceModelBounds210(candidate->assets->sourceMod,candidate->bounds,_status))return false;
  if(candidate->assets->body.bones.size()!=_bones.size()||candidate->assets->body.mesh.vertices.size()!=_playerMesh.vertices.size()){_status="Current player/script physical model differs";return false;}
  SceneActorTransform actor;actor.position=_playerPosition;
  if(!sourceEuler78D510(kSourceActorConstructorOrder38,Math::Vector3d(0,_playerYaw,0),kSourceModernPacked,actor.rotation,_status))return false;
  // Native movement has no registered player spatial proxy; this is a known
  // absent binding, not an invented original address or a claimed IK owner.
  candidate->fields.queryFF4=_nativePlayer.life.query;
  candidate->fields.querySpatialBindingKnown=true;candidate->fields.querySpatialBound=false;
  if(!initializeCabinPlayerMotionRuntime(*candidate->assets,actor,candidate->motion,_status)||
     !beginCabinPlayerScript6A4FE0(candidate->fields,_status)||
     !scriptCabinPlayerMotion571E20(*candidate->assets,candidate->motion,candidate->fields,motion,start,flags,blend,_status)||
     !modelPass(*candidate,0,_status))return false;
  _playerScript=candidate;
 }else{
  auto candidate=*_playerScript;
  if(!scriptCabinPlayerMotion571E20(*candidate.assets,candidate.motion,candidate.fields,motion,start,flags,blend,_status)||!modelPass(candidate,0,_status))return false;
  candidate.directControl=false;
  *_playerScript=candidate;
 }
 _motionBlend=LocomotionBlend();_animate=true;_running=false;
 memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();
 return publishPlayerScript(true);
}
bool ProbeEngine::assignPlayerControlledMotion(uint motion,uint start,uint flags,uint blend){
 if(!_roomMode||_customRoom||!_roomCollision||!_progress.health||cabinLedgeBusy()||_capture.active()||_playerDamage.reaction>=0||
    !_nativePlayer.controllerKnown||_knife.phase!=KnifeState::kLowered||_handgun.phase!=HandgunState::kLowered||motion>=_motions.size()||!_motions[motion].frames||start>=_motions[motion].frames)return false;
 const auto live=_nativeActorLives.resolve4EC610(_nativePlayer.life.handle);
 if(live.owner!=this||live.life!=&_nativePlayer.life)return false;
 if(_playerScript){
  if(!_playerScript->directControl)return false;
  auto candidate=*_playerScript;
  if(!assignCabinPlayerMotion(*candidate.assets,candidate.motion,motion,start,flags,float(blend),_status))return false;
  *_playerScript=candidate;
 }else{
  Common::SharedPtr<ScriptedPlayerState> candidate(new ScriptedPlayerState());
  Common::SharedPtr<CabinPlayerAssets> assets(new CabinPlayerAssets());candidate->assets=assets;
  const uint resource=(_activeWeaponBank==11||_activeWeaponBank==15)?3:(_activeWeaponBank==6||_activeWeaponBank==13||(_activeWeaponBank>=7&&_activeWeaponBank<=10)||_activeWeaponBank==12||_activeWeaponBank==14)?4:(_activeWeaponBank>=3&&_activeWeaponBank<=5)?2:1;
  if(!resource||!loadCabinPlayerAssets(ConfMan.getPath("path"),_playerCharacter,resource,*assets,_status)||!decodeSourceModelBounds210(assets->sourceMod,candidate->bounds,_status))return false;
  if(assets->body.bones.size()!=_bones.size()||assets->body.mesh.vertices.size()!=_playerMesh.vertices.size()){_status="Current direct player/model physical resources differ";return false;}
  SceneActorTransform actor;actor.position=_playerPosition;actor.rotation=_nativePlayer.normalRotation;
  if(!_nativePlayer.normalPhysical){_status="Direct player handoff has no actual current normal physical world";return false;}
  CabinPlayerMotionWorldPlacement placement;placement.sourceWorldBound=true;placement.sampledEpoch=0;
  for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)placement.world(r,c)=_nativePlayer.normalPhysical->root.words[c*4+r];
  if(!initializeCabinPlayerMotionRuntimeWithWorld(*assets,actor,placement,candidate->motion,_status)||
     !adoptCabinPlayerPhysicalPose(*assets,candidate->motion,_playerBonePose,_pose,_status)||
     !adoptCabinPlayerCurrentPhysicalWorld(*assets,candidate->motion,*_nativePlayer.normalPhysical,_status))return false;
  const auto*oldBank=cabinPlayerBank(*assets,(_motionIndex>>8)&15);const uint oldClip=_motionIndex&255;
  if(!oldBank||oldClip>=oldBank->clips.size()||_motionIndex>=_motions.size()||!oldBank->clips[oldClip].frames||oldBank->clips[oldClip].frames!=_motions[_motionIndex].frames)return false;
  //7FE290 distinguishes a FIRST assignment(idFFFF) from replacement of an
  //existing reader. Transfer the actual current native reader's identity so
  //the new assignment captures the physical pose above. The old channel is
  //never sampled, sought or clocked in this runtime:680FB0 immediately
  //replaces it and initializes all reached channel/cache/timing fields.
  candidate->motion.model.slots[0].id=uint16(_motionIndex);
  if(!assignCabinPlayerMotion(*assets,candidate->motion,motion,start,flags,float(blend),_status))return false;
  candidate->fields.queryFF4=_nativePlayer.life.query;
  candidate->fields.querySpatialBindingKnown=_nativePlayer.life.spatialBindingKnown;candidate->fields.querySpatialBound=_nativePlayer.life.spatialBound;candidate->fields.querySpatialFlags10=_nativePlayer.life.spatialFlags10;
  candidate->fields.primary1430=_nativePlayer.primary1430;candidate->fields.action1434=_nativePlayer.action1434;candidate->fields.phase1438=_nativePlayer.phase1438;candidate->fields.parameter143C=_nativePlayer.parameter143C;
  candidate->fields.motionSource15EC=_nativePlayer.motionSource15EC;candidate->fields.motionSource15F0=_nativePlayer.motionSource15F0;candidate->fields.motionSource15F4=_nativePlayer.motionSource15F4;
  candidate->directControl=true;candidate->equipmentVisible=true;_playerScript=candidate;
 }
 //680FB0 changes the assigned reader, not model time, input or source class.
 //The actual normal-control pose remains displayed until the ONE model pass.
 _motionBlend=LocomotionBlend();_animate=true;return publishPlayerScript();
}
bool ProbeEngine::placePlayerScript(const Math::Vector3d&position,const Math::Vector3d&euler){
 if(!_playerScript)return false;auto candidate=*_playerScript;
 candidate.motion.actor.position=position;
 if(!sourceEuler78D510(kSourceActorConstructorOrder38,euler,kSourceModernPacked,candidate.motion.actor.rotation,_status))return false;
 SourceActorWorldState w;
 if(!world(candidate,w,_status)||!reposeCabinPlayerMotionWithoutClock(*candidate.assets,candidate.motion,w,_status))return false;
 *_playerScript=candidate;return publishPlayerScript(true);
}
bool ProbeEngine::advancePlayerScript(uint32 elapsed){
 if(!_playerScript||!elapsed||_paused||_focusPaused||_gameMenuOpen||_inventoryOpen||_boxOpen||_examineOpen||_filesOpen||!_dialogPages.empty()||_saveMenuMode!=kSaveMenuNone)return false;
 auto candidate=*_playerScript;
 if(!modelPass(candidate,MIN<uint32>(elapsed,100)*.03f,_status))return false;
 *_playerScript=candidate;if(!publishPlayerScript(true))return false;
 const auto&f=_playerScript->fields;publishNativePlayerClass(f.primary1430,f.action1434,f.phase1438,f.parameter143C);return true;
}
bool ProbeEngine::releasePlayerScript(){
 if(!_playerScript)return false;
 // A real normal-control assignment ends the script. It does not heal,
 // grant equipment, reset room position, or change persistent story flags.
 const uint motion=playerLocomotionMotion(_progress.health,_progress.maxHealth,_progress.poisonFlags,0,false);
 if(motion>=_motions.size()||!_motions[motion].frames)return false;
 const auto&m=_playerScript->motion.published->actorWorld;
 if(fabsf(m(1,0))>.001f||fabsf(m(1,2))>.001f||fabsf(m(0,1))>.001f||fabsf(m(2,1))>.001f){_status="Place the scripted player upright before normal control resumes";return false;}
 const auto owner=_playerScript;const auto pose=_pose;const auto bones=_playerBonePose;const auto rows=_playerJointRows;
 const uint oldMotion=_motionIndex;const float oldFrame=_motionFrame;const auto blend=_motionBlend;
 _playerScript.reset();_motionIndex=motion;_motionFrame=0;_motionBlend=LocomotionBlend();
 if(updatePose())return true;
 _playerScript=owner;_pose=pose;_playerBonePose=bones;_playerJointRows=rows;_motionIndex=oldMotion;_motionFrame=oldFrame;_motionBlend=blend;return false;
}
bool ProbeEngine::playerScriptWorldJoint(int32 animationId,bool previous,Math::Matrix4&matrix){
 if(!_playerScript)return false;const auto&s=_playerScript->motion;bool fallback=false;
 return cabinPlayerMotionWorldJoint(s,previous,animationId,previous?s.snapshotEpoch:s.worldEpoch,matrix,fallback,_status);
}
bool ProbeEngine::showPlayerScriptEquipment(bool visible){
 if(!_playerScript)return false;_playerScript->equipmentVisible=visible;return true;
}
void ProbeEngine::drawPlayerScript(Graphics::Surface&screen,const RoomProjection&projection,Common::Array<float>&depth,const ActorFlash&flash){
 if(!_playerScript||!_playerScript->motion.published)return;
 const auto&p=*_playerScript->motion.published;
 drawPlayer(screen,_playerScript->assets->body.mesh,projection,Math::Vector3d(),0,depth,_showTextures?&_playerScript->assets->body.materials:nullptr,_showTextures?&_playerScript->assets->body.textures:nullptr,&p.worldVertices,&flash,&p.worldNormals);
 if(_playerScript->equipmentVisible){drawKnife(screen,projection,depth,flash);drawHandgun(screen,projection,depth,flash);}
}
} }
