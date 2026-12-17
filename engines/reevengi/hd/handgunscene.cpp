/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/weaponvisibility.h"
#include "engines/reevengi/hd/render.h"
#include "common/system.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::beginHallReturn(bool verification,bool verifySkip) {
	if (_customRoom || _stage!=1 || _room!=6 || !_hallReturnPending || !_progress.health ||
	    !_progress.campaign.get(1,3) || _progress.campaign.get(0,3)) return false;
	// Original event 0x6d (5ffa00) requests e106_03, then opens bank0
	// bit3 and creates item3/15 rounds at AEV1. c455e0 is its explicit
	// gameplay placement; never reinterpret the scene's pelvis as feet.
	Math::Vector3d position(57.8f,200,147); float ground;
	if (!floorHeight(_collisionMesh,position.x(),position.z(),position.y(),40,40,ground)) { _status="Hall return handoff has no walkable floor"; return false; }
	position.y()=ground;
	Common::Array<Math::Vector3d> pose; Common::Array<Math::Matrix4> bones;
	if (!posePlayer(_playerMesh,_bones,&_motions[0],0,pose,_status,false,&bones)) return false;
	if (!playCinematicScene("e106_03",verification,verifySkip) || shouldQuit()) return false;
	_progress.campaign.set(0,3); _hallReturnPending=false;
	_playerPosition=position; _playerYaw=0; _motionIndex=0; _motionFrame=0; _pose=pose; _playerBonePose=bones;
	_knife=KnifeState(); _knifeInput=KnifeInput(); _knifePose.clear();
	_handgun=HandgunState(); _handgunPose.clear(); _handgunReload=false; _playerDamage=PlayerDamageState();
	if (_automaticCamera) loadBackground(selectCamera(_cameraRegions,position,_cameraIndex));
	_notice="The handgun is on the floor. Enter: examine / take. I: equip."; _noticeUntil=_system->getMillis()+10000;
	debug("HD hall return: e106_03 completed/skipped, bank0 bit3 set, item3 with 15 rounds available at AEV1; not yet collected");
	return true;
}
bool ProbeEngine::loadHandgun(uint character) {
	Common::File file; ArcIndex archive;
	if (!file.open(Common::FSNode(ConfMan.getPath("path").join(Common::String::format("nativePC/arc/wep/wep%u2.arc",character)))) || !archive.load(file,_status)) return false;
	SceneMesh mesh; Common::Array<MotionClip> clips;Common::Array<Common::Array<EnemyModel::Signal> > signals;
 Common::Array<MotionChannelResource> channels;
	const Common::String name=Common::String::format("model\\wep\\wep%u0\\wep%u2",character,character);
	for (uint i=0;i<archive.entries().size();++i) {
		const ArcEntry &entry=archive.entries()[i]; Common::Array<byte> data;
		if (entry.path==name && entry.type==0x58a15856) {
			if (!archive.readEntry(file,i,data,_status) || !decodePlayerMesh(data,mesh,_status)) return false;
		} else if (entry.path==Common::String::format("motion\\pl\\pl%02u\\pl%02u_2w02",character,character) && entry.type==0x76820d81) {
			if (!archive.readEntry(file,i,data,_status) || !decodeMotions(data,clips,_status) || !decodeMotionChannelResources(data,channels,_status)) return false;
		}
	}
 for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path==Common::String::format("motseq\\pl\\pl%02u\\pl%02u_2w02",character,character)){Common::Array<byte> data;if(!archive.readEntry(file,i,data,_status) || !decodeEnemySignals(data,signals,_status))return false;break;}
 if(signals.empty() || channels.size()!=clips.size()){_status="Original weapon MSL or motion descriptors are absent";return false;}
	if (mesh.vertices.empty() || clips.size()!=(character ? 84U:82U)) { _status="Handgun model or motion bank is absent"; return false; }
	for (uint c=32;c<=50;++c) if ((c<=41 || c>=48) && !clips[c].frames) { _status="Required original handgun motion is empty"; return false; }
	if (!clips[52].frames) { _status="Original handgun reload motion is empty"; return false; }
	Common::Array<SceneMaterial> materials; Common::Array<SceneTexture> textures;
	if (!loadModelMaterials(file,archive,name,mesh.materialNames,materials,textures,_status)) return false;
	_handgunMesh=mesh; _handgunMaterials=materials; _handgunTextures=textures; _handgunMotions=clips;_handgunSignals=signals;_handgunMotionChannels=channels;
	debug("HD handgun: original model %u vertices/%u triangles, %u player motions",mesh.vertices.size(),mesh.triangles.size(),clips.size());
	return true;
}
bool ProbeEngine::loadShotgun(uint character) {
	Common::File file;ArcIndex archive;
	if(!file.open(Common::FSNode(ConfMan.getPath("path").join(Common::String::format("nativePC/arc/wep/wep%u4.arc",character)))) || !archive.load(file,_status))return false;
	SceneActorModel model;Common::Array<MotionClip> clips,weapon;Common::Array<Common::Array<EnemyModel::Signal> > signals;
 Common::Array<MotionChannelResource> channels;
	if(!loadSceneActorModel(file,archive,Common::String::format("model\\wep\\wep%u0\\wep%u4",character,character),model,_status))return false;
	for(uint i=0;i<archive.entries().size();++i){
		const ArcEntry &entry=archive.entries()[i];if(entry.type!=0x76820d81)continue;
		Common::Array<byte> data;
		if(entry.path==Common::String::format("motion\\pl\\pl%02u\\pl%02u_2w04",character,character)){
			if(!archive.readEntry(file,i,data,_status) || !decodeMotions(data,clips,_status) || !decodeMotionChannelResources(data,channels,_status))return false;
		}else if(entry.path==Common::String::format("motion\\wep\\wep%u0\\wep%u4_000",character,character)){
			if(!archive.readEntry(file,i,data,_status) || !decodeMotions(data,weapon,_status))return false;
		}
	}
 for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path==Common::String::format("motseq\\pl\\pl%02u\\pl%02u_2w04",character,character)){Common::Array<byte> data;if(!archive.readEntry(file,i,data,_status) || !decodeEnemySignals(data,signals,_status))return false;break;}
 if(signals.empty() || channels.size()!=clips.size()){_status="Original Shotgun MSL or motion descriptors are absent";return false;}
	if(clips.size()!=82 || weapon.size()!=(character ? 3U:5U) || !weapon[0].frames || !weapon[1].frames || !weapon[2].frames){_status="Original Shotgun motion banks are absent";return false;}
	for(uint c=32;c<=52;++c)if((c<=41 || (c>=48 && c<=50) || c==52) && !clips[c].frames){_status="Required Shotgun player motion is empty";return false;}
	Common::Array<Math::Vector3d> rest;
	if(!posePlayer(model.mesh,model.bones,&weapon[0],0,rest,_status))return false;
	_shotgunModel=model;_shotgunMotions=clips;_shotgunSignals=signals;_shotgunMotionChannels=channels;_shotgunWeaponMotions=weapon;_shotgunRestPose=rest;
	debug("HD Shotgun: original model %u vertices/%u triangles, %u bones, %u player clips, %u weapon clips",model.mesh.vertices.size(),model.mesh.triangles.size(),model.bones.size(),clips.size(),weapon.size());return true;
}
bool ProbeEngine::selectWeaponBank(uint item) {
	const bool useMagnum=(item==11 || item==15);
	const bool useShotgun=(item==6 || item==13 || (item>=7 && item<=10) || item==12 || item==14);
	const bool useHandgun=(item>=3 && item<=5);
	if(useMagnum && !loadMagnum(_playerCharacter==1 || _playerCharacter==14 ? 1:0))return false;
	if(useShotgun && _shotgunMotions.empty() && !loadShotgun(_playerCharacter))return false;
	const Common::Array<MotionClip> &bank=useMagnum ? _magnum.motions:useShotgun ? _shotgunMotions : useHandgun ? _handgunMotions : _knifeMotions;
 const auto &channels=useMagnum ? _magnum.channels:useShotgun ? _shotgunMotionChannels:useHandgun ? _handgunMotionChannels:_knifeMotionChannels;
	if (bank.size()<82 || bank.size()>84 || _motions.size()<0x200 || channels.size()!=bank.size() || _playerMotionChannels.size()<0x200) { _status="Weapon motion bank is incomplete"; return false; }
	_motions.resize(0x200+bank.size());for (uint i=0;i<bank.size();++i) _motions[0x200+i]=bank[i];
 _playerMotionChannels.resize(0x200+channels.size());for(uint i=0;i<channels.size();++i)_playerMotionChannels[0x200+i]=channels[i];
	if(useMagnum && _activeWeaponBank!=item){_magnum.reloading=false;_magnum.reloadFrame=0;_magnum.reloadClock=0;}
	_activeWeaponBank=firearmItem(item) ? item:2; return true;
}
bool ProbeEngine::updatePlayerHandgun(uint32 elapsed) {
	if (!elapsed || _paused) return false;
	const uint weapon=_progress.equippedWeapon;const bool shotgun=(weapon==6 || weapon==13 || (weapon>=7 && weapon<=10) || weapon==12 || weapon==14),magnum=(weapon==11 || weapon==15);
	if (!firearmItem(weapon) || !_progress.inventory.count(weapon)) {
		_handgun=HandgunState(); _handgunPose.clear(); _handgunReload=false; _motionIndex=0; _motionFrame=0; if(!updatePose())return false;publishNativePlayerClass(1,0);return true;
	}
	HandgunInput input; input.ready=_knifeInput.ready; input.attack=_knifeInput.attack; input.height=_knifeInput.height;
	input.walk=int(_keys[0])-int(_keys[1]); input.reload=_handgunReload;
	Math::Vector3d visibilityOrigin;
	if(!prepareWeaponVisibilityOrigin(_playerPosition,2,_bones,_playerBonePose,visibilityOrigin))return false;
	if(!_roomCollision)return false;
	WeaponSceneVisibility visibility(_roomCollision->lineScene,sourceCollisionLineConfig());
	// Choose an attainable low aim before advancing the weapon controller,
	// so its original down-aim animation and the shot query agree. Explicit
	// vertical aim and manual turning retain player control.
	if(input.ready && input.height==1 && !_handgun.manualAim &&
	   !_keys[2] && !_keys[3] && !_keys[4] && !_keys[5]) {
		Common::Array<KnifeTarget> dogs;
		for(uint i=0;i<_enemies.actors.size();++i){
			const EnemyActor &actor=_enemies.actors[i];KnifeTarget target;
			if(actor.dog.active && actor.model<_enemies.models.size() && dogWeaponTarget(_enemies.models[actor.model],actor,target)){
				target.actor=i;dogs.push_back(target);
			}
		}
		KnifeTarget beeTarget;if(specimenBeeTarget(beeTarget))dogs.push_back(beeTarget);
  collectResidenceBeeTargets(dogs,_enemies.actors.size()+3);
 KnifeTarget yawnTarget;if(yawnWeaponTarget(yawnTarget))dogs.push_back(yawnTarget);
 KnifeTarget lisaTarget;if(cabinEncounterTarget(lisaTarget))dogs.push_back(lisaTarget);
		int target=-1;float yaw;
		if(!selectFirearmAim(1,shotgun,_playerPosition,_playerYaw,visibilityOrigin,visibility,dogs,_handgun.aimTarget,target,yaw))return false;
		if(target<0){
			if(!selectFirearmAim(2,shotgun,_playerPosition,_playerYaw,visibilityOrigin,visibility,dogs,_handgun.aimTarget,target,yaw))return false;
			if(target>=0)input.height=2;
		}
	}
	HandgunState next=_handgun; HandgunStep step;
	if (!advanceHandgun(next,_motions,elapsed,input,_progress.firearmRounds(weapon),_progress.inventory.count(firearmAmmunition(weapon)),step,firearmCapacity(weapon),magnum)) return false;
	Math::Vector3d position=_playerPosition;
	const float turn=float(_keys[3] || _keys[5])-float(_keys[2] || _keys[4]);
	float yaw=_playerYaw-turn*MIN<uint32>(elapsed,100)*0.002f;
	if(!input.ready){next.aimTarget=-1;next.manualAim=false;}
	else if(turn){next.aimTarget=-1;next.manualAim=true;}
	else if(!next.manualAim && (next.phase==HandgunState::kDraw || next.phase==HandgunState::kReady || step.shot)){
		Common::Array<KnifeTarget> targets;
		for(uint i=0;i<_enemies.actors.size();++i){
			const EnemyActor &actor=_enemies.actors[i];if(actor.model>=_enemies.models.size())continue;
			const EnemyModel &model=_enemies.models[actor.model];KnifeTarget target;
			if(actor.dog.active ? dogWeaponTarget(model,actor,target) :
			   (crimsonZombieModel(model.name) || ordinaryZombieProfile(_stage,_room,actor.persistentId,model.name)) && crimsonKnifeTarget(model,actor,target)){
				target.actor=i;targets.push_back(target);
			}
		}
		KnifeTarget beeTarget;if(specimenBeeTarget(beeTarget))targets.push_back(beeTarget);
  collectResidenceBeeTargets(targets,_enemies.actors.size()+3);
 KnifeTarget yawnTarget;if(yawnWeaponTarget(yawnTarget))targets.push_back(yawnTarget);
 KnifeTarget lisaTarget;if(cabinEncounterTarget(lisaTarget))targets.push_back(lisaTarget);
		float aim;
		if(!selectFirearmAim(next.height,shotgun,position,yaw,visibilityOrigin,visibility,targets,next.aimTarget,next.aimTarget,aim))return false;
		if(next.aimTarget>=0){
			float difference=atan2f(sinf(aim-yaw),cosf(aim-yaw));
			const float limit=MIN<uint32>(elapsed,100)*0.0036f;
			yaw+=CLIP(difference,-limit,limit);
		}
	}
	const float s=sinf(yaw),c=cosf(yaw);
	moveInRoom(_collisionMesh,position,Math::Vector3d(step.translation.x()*c+step.translation.z()*s,step.translation.y(),step.translation.z()*c-step.translation.x()*s));
	Common::Array<Math::Vector3d> pose,gun; Common::Array<Math::Matrix4> bones,shotBones;
	if (!posePlayer(_playerMesh,_bones,&_motions[next.motion],next.frame,pose,_status,false,&bones))return false;
	if(next.phase!=HandgunState::kLowered){
		if(shotgun){
			SceneMesh mesh;
			if(next.phase==HandgunState::kReload || next.phase==HandgunState::kFire){const MotionClip &clip=_shotgunWeaponMotions[next.phase==HandgunState::kFire ? 1 : 2];if(!posePlayer(_shotgunModel.mesh,_shotgunModel.bones,&clip,MIN<float>(next.frame,clip.frames-1),mesh.vertices,_status))return false;}
			else mesh.vertices=_shotgunRestPose;
			if(!attachKnife(mesh,_bones,bones,gun))return false;
		}else if(magnum){
   SceneMesh mesh;const uint clip=step.reload || _magnum.reloading ? 2:0;const float frame=step.reload ? next.frame:_magnum.reloadFrame;
   if(!posePlayer(_magnum.model.mesh,_magnum.model.bones,&_magnum.weaponMotions[clip],MIN<float>(frame,_magnum.weaponMotions[clip].frames-1),mesh.vertices,_status) || !attachKnife(mesh,_bones,bones,gun))return false;
  }else if(!attachKnife(_handgunMesh,_bones,bones,gun))return false;
	}
	Math::Vector3d shotPosition=_playerPosition;
	if (step.shot) {
		Common::Array<Math::Vector3d> shotPose;
		if (!posePlayer(_playerMesh,_bones,&_motions[step.shotMotion],0,shotPose,_status,false,&shotBones)) return false;
		moveInRoom(_collisionMesh,shotPosition,Math::Vector3d(step.shotTranslation.x()*c+step.shotTranslation.z()*s,step.shotTranslation.y(),step.shotTranslation.z()*c-step.shotTranslation.x()*s));
	}
	ProgressState progress=_progress;
	if ((step.shot && !progress.fireFirearm()) || (step.reload && !progress.reloadFirearm())) return false;
	if(magnum && step.reload){_magnum.reloading=true;_magnum.reloadFrame=next.frame;_magnum.reloadClock=next.clock;}
	_progress=progress; _handgun=next; _playerPosition=position; _playerYaw=fmodf(yaw+step.yaw,float(2*M_PI));
	_motionIndex=next.motion; _motionFrame=next.frame; _pose=pose; _playerBonePose=bones; _handgunPose=gun; _animate=true;
 if(!publishNativePlayerNormalWorld())return false;
 // Publish69E3BB from the controller that actually completed this update.
 // Native fire already executed its initialization; reload is action6/phase4,
 // not the unrelated source pushing action7/class11. Common027 stow is phase5.
 switch(next.phase){
 case HandgunState::kLowered:publishNativePlayerClass(1,0);break;
 case HandgunState::kDraw:publishNativePlayerClass(1,6,0);break;
 case HandgunState::kReady:publishNativePlayerClass(1,6,1);break;
 case HandgunState::kFire:publishNativePlayerClass(1,6,2,1);break;
 case HandgunState::kReload:publishNativePlayerClass(1,6,4);break;
 case HandgunState::kLower:publishNativePlayerClass(1,6,5);break;
 }
	if (step.shot) { applyHandgunContact(next.height,shotPosition,yaw+step.shotYaw,shotBones); _sound->firearmCue(weapon,0); }
	if (step.reloadSound) _sound->firearmCue(weapon,1);
	for(uint cue=0;cue<step.shellSounds;++cue)_sound->firearmCue(weapon,8);
	if (step.empty) _sound->firearmCue(weapon,2);
	if (_customRoom) {
		const uint cut=selectCustomCamera(_customData,_playerPosition,_cameraIndex); if (cut!=_cameraIndex) loadBackground(cut);
	} else if (_automaticCamera) {
		const int cut=selectCamera(_cameraRegions,_playerPosition,_cameraIndex); if (cut!=int(_cameraIndex)) loadBackground(cut);
	}
	return true;
}
void ProbeEngine::drawHandgun(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash) {
	if (_playerDamage.reaction>=0 || !_progress.health || !firearmItem(_progress.equippedWeapon)) return;
	if(_progress.equippedWeapon==11){
  Common::Array<Math::Vector3d> lowered;const auto *pose=&_handgunPose;
  if(_handgun.phase==HandgunState::kLowered){SceneMesh mesh;if(_magnum.reloading){if(!posePlayer(_magnum.model.mesh,_magnum.model.bones,&_magnum.weaponMotions[2],MIN<float>(_magnum.reloadFrame,_magnum.weaponMotions[2].frames-1),mesh.vertices,_status))return;}else mesh.vertices=_magnum.restPose;if(!attachKnife(mesh,_bones,_playerBonePose,lowered))return;pose=&lowered;}
  if(pose->empty())return;drawPlayer(screen,_magnum.model.mesh,projection,_playerPosition,_playerYaw,depth,_showTextures ? &_magnum.model.materials:nullptr,_showTextures ? &_magnum.model.textures:nullptr,pose,&flash);return;
 }
 if(_progress.equippedWeapon==6){
		Common::Array<Math::Vector3d> lowered;const Common::Array<Math::Vector3d> *pose=&_handgunPose;
		if(_handgun.phase==HandgunState::kLowered){SceneMesh mesh;mesh.vertices=_shotgunRestPose;if(!attachKnife(mesh,_bones,_playerBonePose,lowered))return;pose=&lowered;}
		if(pose->empty())return;
		drawPlayer(screen,_shotgunModel.mesh,projection,_playerPosition,_playerYaw,depth,
		_showTextures ? &_shotgunModel.materials : nullptr,_showTextures ? &_shotgunModel.textures : nullptr,pose,&flash);return;}
	Common::Array<Math::Vector3d> lowered;const Common::Array<Math::Vector3d> *pose=&_handgunPose;
	// Equipped firearms stay in the hand during ordinary locomotion and after
	// room/save restoration, when the ready controller has no cached gun pose.
	if(_handgun.phase==HandgunState::kLowered){if(!attachKnife(_handgunMesh,_bones,_playerBonePose,lowered))return;pose=&lowered;}
	if(pose->empty())return;
	drawPlayer(screen,_handgunMesh,projection,_playerPosition,_playerYaw,depth,
		_showTextures ? &_handgunMaterials : nullptr,_showTextures ? &_handgunTextures : nullptr,pose,&flash);
}
} // namespace HD
} // namespace Reevengi
