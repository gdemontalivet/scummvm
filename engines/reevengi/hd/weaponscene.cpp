/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "image/png.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::loadKnife(Common::Array<MotionClip> &motions,uint character) {
	Common::File file; ArcIndex archive;
	if (!file.open(Common::FSNode(ConfMan.getPath("path").join(Common::String::format("nativePC/arc/wep/wep%u1.arc",character)))) || !archive.load(file,_status)) return false;
	SceneMesh mesh; Common::Array<MotionClip> clips;Common::Array<Common::Array<EnemyModel::Signal> > signals;
 Common::Array<MotionChannelResource> channels;
	const Common::String name=Common::String::format("model\\wep\\wep%u0\\wep%u1",character,character);
	for (uint i=0;i<archive.entries().size();++i) {
		const ArcEntry &entry=archive.entries()[i]; Common::Array<byte> data;
		if (entry.path==name && entry.type==0x58a15856) {
			if (!archive.readEntry(file,i,data,_status) || !decodePlayerMesh(data,mesh,_status)) return false;
		} else if (entry.path==Common::String::format("motion\\pl\\pl%02u\\pl%02u_2w01",character,character) && entry.type==0x76820d81) {
			if (!archive.readEntry(file,i,data,_status) || !decodeMotions(data,clips,_status) || !decodeMotionChannelResources(data,channels,_status)) return false;
		}
	}
 for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path==Common::String::format("motseq\\pl\\pl%02u\\pl%02u_2w01",character,character)){Common::Array<byte> data;if(!archive.readEntry(file,i,data,_status) || !decodeEnemySignals(data,signals,_status))return false;break;}
 if(signals.empty() || channels.size()!=clips.size()){_status="Original weapon MSL or motion descriptors are absent";return false;}
	if (mesh.vertices.empty() || clips.size()!=(character ? 83U:82U) || motions.size()>0x200) { _status="Knife model or motion bank is absent"; return false; }
	for (uint c=32;c<=45;++c) if (!clips[c].frames) { _status="Required original knife motion is empty"; return false; }
	Common::Array<SceneMaterial> materials; Common::Array<SceneTexture> textures;
	if (!loadModelMaterials(file,archive,name,mesh.materialNames,materials,textures,_status)) return false;
	motions.resize(0x200+clips.size());
	for (uint c=0;c<clips.size();++c) motions[0x200+c]=clips[c];
	_knifeMesh=mesh; _knifeMaterials=materials; _knifeTextures=textures;
	_knifeMotions=clips;_knifeSignals=signals;_knifeMotionChannels=channels; _activeWeaponBank=2;
	debug("HD knife: original model %u vertices/%u triangles; %u motions in bank 0x200",mesh.vertices.size(),mesh.triangles.size(),clips.size());
	return true;
}
bool ProbeEngine::updatePlayerKnife(uint32 elapsed) {
	if (!elapsed || _paused) return false;
	if ((_progress.equippedWeapon!=1 && _progress.equippedWeapon!=2) || !_progress.inventory.count(_progress.equippedWeapon)) {
		_knife=KnifeState(); _knifeInput=KnifeInput(); _knifePose.clear();
		_motionIndex=0; _motionFrame=0; if(!updatePose())return false;publishNativePlayerClass(1,0);return true;
	}
	KnifeInput input=_knifeInput;
	input.walk=int(_keys[0])-int(_keys[1]);
	KnifeState next=_knife; KnifeStep step;
	if (!advanceKnife(next,_motions,elapsed,input,step)) return false;
	Math::Vector3d position=_playerPosition;
	const float turn=float(_keys[3] || _keys[5])-float(_keys[2] || _keys[4]);
	const float yaw=_playerYaw-turn*MIN<uint32>(elapsed,100)*0.002f;
	const float s=sinf(yaw), c=cosf(yaw);
	moveInRoom(_collisionMesh,position,Math::Vector3d(step.translation.x()*c+step.translation.z()*s,step.translation.y(),step.translation.z()*c-step.translation.x()*s));
	Common::Array<Math::Vector3d> pose, knife; Common::Array<Math::Matrix4> bones;
	if (!posePlayer(_playerMesh,_bones,&_motions[next.motion],next.frame,pose,_status,false,&bones) ||
	    (next.phase!=KnifeState::kLowered && !attachKnife(_knifeMesh,_bones,bones,knife))) return false;
	Math::Vector3d contactPosition=_playerPosition; Common::Array<Math::Matrix4> contactBones;
	if (step.hitCheck) {
		Common::Array<Math::Vector3d> contactPose;
		if (!posePlayer(_playerMesh,_bones,&_motions[step.hitMotion],8,contactPose,_status,false,&contactBones)) return false;
		moveInRoom(_collisionMesh,contactPosition,Math::Vector3d(step.hitTranslation.x()*c+step.hitTranslation.z()*s,step.hitTranslation.y(),step.hitTranslation.z()*c-step.hitTranslation.x()*s));
	}
	_knife=next; _playerPosition=position; _playerYaw=fmodf(yaw+step.yaw,float(2*M_PI));
	_motionIndex=next.motion; _motionFrame=next.frame; _pose=pose; _playerBonePose=bones; _knifePose=knife; _animate=true;
 if(!publishNativePlayerNormalWorld())return false;
 // The actual native swing carries its source notice-entry latch separately
 // from model time. Keep that entry5 distinct from initialized swing6.
 switch(next.phase){
 case KnifeState::kLowered:publishNativePlayerClass(1,0);break;
 case KnifeState::kDraw:publishNativePlayerClass(1,6,0);break;
 case KnifeState::kReady:publishNativePlayerClass(1,6,1);break;
 case KnifeState::kSwing:publishNativePlayerClass(1,6,2,next.actionEntry?0:1);break;
 case KnifeState::kStow:publishNativePlayerClass(1,6,next.motion==0x27?5:3);break;
 }
	if (step.hitCheck) {
		applyKnifeContact(next.height,&contactPosition,yaw+step.hitYaw,&contactBones);
		// uWep01's source6b7470 releases bank cue0 after eight units.
		_sound->knifeSwingCue();
	}
	if (_customRoom) {
		const uint cut=selectCustomCamera(_customData,_playerPosition,_cameraIndex);
		if (cut!=_cameraIndex) loadBackground(cut);
	} else if (_automaticCamera) {
		const int cut=selectCamera(_cameraRegions,_playerPosition,_cameraIndex);
		if (cut!=int(_cameraIndex)) loadBackground(cut);
	}
	return true;
}
void ProbeEngine::drawKnife(Graphics::Surface &screen, const RoomProjection &projection, Common::Array<float> &depth, const ActorFlash &flash) {
	if (_knife.phase==KnifeState::kLowered || _knifePose.empty() || _playerDamage.reaction>=0 || !_progress.health || (_progress.equippedWeapon!=1 && _progress.equippedWeapon!=2)) return;
	drawPlayer(screen,_knifeMesh,projection,_playerPosition,_playerYaw,depth,
		_showTextures ? &_knifeMaterials : nullptr,_showTextures ? &_knifeTextures : nullptr,&_knifePose,&flash);
}
bool ProbeEngine::verifyKnife() {
	const ProgressState progress=_progress; const KnifeState knife=_knife; const KnifeInput input=_knifeInput;
	const Math::Vector3d position=_playerPosition; const float yaw=_playerYaw, frame=_motionFrame;
	const uint motion=_motionIndex, cut=_cameraIndex;
	const bool paused=_paused, automatic=_automaticCamera, animate=_animate;
	bool keys[6]; memcpy(keys,_keys,sizeof(keys));
	_progress.startChris(); _progress.equipWeapon(2); _paused=false; _automaticCamera=false; memset(_keys,0,sizeof(_keys));
	if (!loadBackground(selectCamera(_cameraRegions,_playerPosition,_cameraIndex))) return false;
	const auto capture=[&](const char *name)->bool {
		Graphics::Surface screen; screen.copyFrom(_background); Common::Array<float> depth=_roomDepth; ActorFlash flash;
		const RoomProjection camera(_cameras[_cameraIndex], kSceneWidth, kSceneHeight);
		drawPlayer(screen,_playerMesh,camera,_playerPosition,_playerYaw,depth,&_playerMaterials,&_playerTextures,&_pose,&flash);
		const Common::Array<float> bodyDepth=depth;
		drawKnife(screen,camera,depth,flash);
		uint visible=0; for (uint p=0;p<depth.size();++p) if (depth[p]!=bodyDepth[p]) ++visible;
		bool ok=true;
		if (ConfMan.hasKey("hd_transition_capture")) {
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
			ok=out && Image::writePNG(*out,screen);
		}
		screen.free(); if (!ok || !visible) { _status="Original knife is not visible in its hand-bound scene pose"; return false; } return true;
	};
	for (uint height=0;height<3;++height) {
		_knife=KnifeState(); _knifeInput=KnifeInput(); _knifeInput.ready=true; _knifeInput.height=height;
		for (uint i=0;i<8;++i) if (!updatePlayer(100)) { _status="Original knife draw/aim could not advance"; return false; }
		if (_knife.phase!=KnifeState::kReady || _motionIndex!=0x221+height || _knifePose.size()!=_knifeMesh.vertices.size()) {
			_status="Original knife did not select the requested aiming height"; return false;
		}
		const KnifeState stopped=_knife; const Math::Vector3d feet=_playerPosition;
		_inventoryOpen=true; const bool menu=updatePlayer(100); _inventoryOpen=false;
		_focusPaused=true; const bool focus=updatePlayer(100); _focusPaused=false;
		if (menu || focus || _knife.frame!=stopped.frame || _knife.clock!=stopped.clock || (_playerPosition-feet).length()>0.00001f) {
			_status="Menu/focus pause advanced the knife controller"; return false;
		}
		const uint swings=_sound->knifeSwingsPlayed();
		_knifeInput.attack=true;
		for (uint i=0;i<4;++i) if (!updatePlayer(100)) { _status="Original knife swing could not advance"; return false; }
		if (_knife.phase!=KnifeState::kSwing || _motionIndex!=0x22a+height || !_knife.hitChecked) { _status="Original knife swing lost its frame-8 query"; return false; }
		if(_sound->knifeSwingsPlayed()!=swings+1){_status="Knife swing lost or repeated its original sound";return false;}
		const Common::String name=Common::String::format("r106-knife-swing-%u.png",height);
		if (!capture(name.c_str())) return false;
		_knifeInput.attack=false; _knifeInput.ready=false;
		for (uint i=0;i<30 && _knife.phase!=KnifeState::kLowered;++i) if (!updatePlayer(100)) { _status="Original knife recovery/stow could not advance"; return false; }
		if (_knife.phase!=KnifeState::kLowered) { _status="Released knife did not return to ordinary locomotion"; return false; }
	}
	// Exercise all six original ready strides through multiple loop boundaries.
	for (uint height=0;height<3;++height) for (int direction=-1;direction<=1;direction+=2) {
		KnifeState state; KnifeInput controls; controls.ready=true; controls.height=height; controls.walk=direction; KnifeStep step;
		for (uint i=0;i<50;++i) if (!advanceKnife(state,_motions,100,controls,step)) { _status="Original rotating knife-ready stride could not cross its loop"; return false; }
		if (state.motion!=(direction>0 ? 0x224U : 0x227U)+height) { _status="Knife-ready movement chose the wrong original clip"; return false; }
	}
	_knife=KnifeState(); _knifeInput.ready=true;
	if (!updatePlayer(100)) return false;
	_progress.equippedWeapon=0;
	if (!updatePlayer(100) || _knife.phase!=KnifeState::kLowered || !_knifePose.empty() || _motionIndex!=0) { _status="Unequipping left an active knife pose"; return false; }
	_progress=progress; _knife=knife; _knifeInput=input; _playerPosition=position; _playerYaw=yaw;
	_motionIndex=motion; _motionFrame=frame; _paused=paused; _automaticCamera=automatic; _animate=animate; memcpy(_keys,keys,sizeof(keys));
	if (!loadBackground(cut) || !updatePose()) return false;
	if (_knife.phase!=KnifeState::kLowered && !attachKnife(_knifeMesh,_bones,_playerBonePose,_knifePose)) return false;
	debug("HD knife: PASS: all three source aim/swing/stow paths, visible hand-bound weapon, frame-8 queries, six looping strides, modal pause and unequip reset; enemy damage pending");
	return true;
}
} // namespace HD
} // namespace Reevengi
