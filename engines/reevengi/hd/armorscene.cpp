/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "common/debug.h"
#include "common/system.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::prepareArmorRoom(uint stage,uint room,const ProgressState &progress,ArmorRoomScene &scene) {
	if (stage!=2 || room!=0x17) { scene=ArmorRoomScene(); return true; }
	ArmorRoomScene next;
	for (uint i=0;i<_archive.entries().size();++i) {
		const ArcEntry &entry=_archive.entries()[i];
		if (entry.path!="room\\sbc\\st02\\r217\\r2173_no" && entry.path!="room\\sbc\\st02\\r217\\r21712_ob") continue;
		Common::Array<byte> data; SceneMesh mesh;
		if (!_archive.readEntry(_file,i,data,_status) || !decodeCollisionMesh(data,mesh,_status) || mesh.triangles.size()!=8) return false;
		if (entry.path=="room\\sbc\\st02\\r217\\r2173_no") next.pedestalBarrier=mesh; else next.exitBarrier=mesh;
	}
	if (next.pedestalBarrier.vertices.size()!=8 || next.exitBarrier.vertices.size()!=8) { _status="Original Armor trap collision regions are absent"; return false; }
	const auto model=[&](Common::SeekableReadStream &file,const ArcIndex &archive,const Common::String &name,ArmorObject &out)->bool {
		for (uint i=0;i<archive.entries().size();++i) {
			const ArcEntry &entry=archive.entries()[i];
			if (entry.path!=name || entry.type!=0x58a15856) continue;
			Common::Array<byte> data;
			if (!archive.readEntry(file,i,data,_status) || !decodePlayerMesh(data,out.mesh,_status) ||
			    !decodeSkeleton(data,out.bones,_status)) return false;
			return loadModelMaterials(file,archive,name,out.mesh.materialNames,out.materials,out.textures,_status);
		}
		_status="Original Armor Key room object is absent: "+name; return false;
	};
	for (uint i=0;i<6;++i) {
		ArmorObjectProfile profile;
		if (!armorObjectProfile(i,profile)) return false;
		ArmorObject asset;
		const Common::String name=Common::String::format("model\\ido\\ido%u\\ido%u",profile.model,profile.model);
		if (!model(_file,_archive,name,asset)) return false;
		if (profile.model==144) {
			for (uint entry=0;entry<_archive.entries().size();++entry) if (_archive.entries()[entry].path=="motion\\ido\\ido144") {
				Common::Array<byte> data;
				if (!_archive.readEntry(_file,entry,data,_status) || !decodeMotions(data,asset.motions,_status)) return false;
			}
			if (asset.motions.size()!=4 || asset.motions[0].frames!=15 || asset.motions[1].frames!=60 ||
			    asset.motions[2].frames!=40 || asset.motions[3].frames!=15) { _status="Armor Knight motion profile differs from source"; return false; }
		}
		if (!posePlayerWithNormals(asset.mesh,asset.bones,asset.motions.empty() ? nullptr : &asset.motions[0],0,asset.pose,asset.normals,_status)) return false;
		next.objects.push_back(asset); next.profiles.push_back(profile);
	}
	// Original initializer binds item46 to pedestal bone1, or item29 to
	// bone2 after bank1/163. This presentation does not grant ownership.
	next.keyItem=!progress.campaign.get(3,341) ? 46 : progress.campaign.get(1,163) && !progress.campaign.get(3,357) ? 29 : 0;
	if (next.keyItem) {
		Common::File file; ArcIndex archive;
		const Common::String name=Common::String::format("model\\item\\i%03u\\i%03up",next.keyItem,next.keyItem);
		if (!file.open(Common::FSNode(ConfMan.getPath("path").join(Common::String::format("nativePC/arc/model/item/i%03up.arc",next.keyItem)))) ||
		    !archive.load(file,_status)) return false;
		ArmorObject asset;
		if (!model(file,archive,name,asset)) return false;
		next.key=asset;
		const ArmorObject &pedestal=next.objects[4];
		Common::Array<Math::Vector3d> vertices; Common::Array<Math::Matrix4> bones;
		if (!posePlayer(pedestal.mesh,pedestal.bones,nullptr,0,vertices,_status,false,&bones)) return false;
		const uint attachment=next.keyItem==46 ? 1 : 2;
		bool found=false;
		for (uint b=0;b<pedestal.bones.size();++b) if (pedestal.bones[b].animationId==attachment) {
			Math::Vector3d offset; bones[b].transform(&offset,true);
			next.keyOffset=offset; next.keyPosition=next.profiles[4].position+offset; found=true; break;
		}
		if (!found) { _status="Original Armor Key pedestal attachment is absent"; return false; }
	}
	if (progress.campaign.get(3,341) && !progress.campaign.get(1,163)) {
		// Native saves refuse transient trap state. A legacy/injected incoming
		// unresolved key still activates the trap rather than opening an exit.
		next.trap.phase=ArmorTrap::kLower; next.trap.motion=1;
		next.trap.firstLook=!progress.campaign.get(1,185);
	}
	next.loaded=true; scene=next; return true;
}
static void appendArmorMesh(SceneMesh &scene,const SceneMesh &mesh) {
	const uint first=scene.vertices.size();
	for (const Math::Vector3d &p:mesh.vertices) scene.vertices.push_back(p);
	for (SceneTriangle triangle:mesh.triangles) { for (uint v=0;v<3;++v) triangle.vertex[v]+=first; scene.triangles.push_back(triangle); }
}
static void appendArmorBody(SceneMesh &mesh,const ArmorObjectProfile &profile) {
	// Original constructors' 46fc30 boxes: center XYZ, planar X/Z radii,
	// vertical half-height. Shared native player wall sliding remains an
	// approximation to retail dynamic body filtering and response.
	float x=0,y=0,z=0,rx=0,rz=0,ry=0;
	if (profile.model==144) { y=92.0210037f; z=-5.15299988f; rx=59.6812515f; rz=50.5218811f; ry=130.462494f; }
	else if (profile.model==145) { x=-36.6312485f; y=152.78125f; rx=40.5999985f; rz=120.400002f; ry=152.699997f; }
	else if (profile.model==155) { y=130.462494f; z=9.14375019f; rx=70.4875031f; rz=45.0562515f; ry=130.462494f; }
	else return;
	const float s=sinf(profile.yaw),c=cosf(profile.yaw); const uint first=mesh.vertices.size();
	for (uint high=0;high<2;++high) for (uint corner=0;corner<4;++corner) {
		const float xx=x+(corner==0 || corner==3 ? -rx : rx),zz=z+(corner<2 ? -rz : rz);
		mesh.vertices.push_back(profile.position+Math::Vector3d(xx*c+zz*s,y+(high ? ry : -ry),zz*c-xx*s));
	}
	for (uint edge=0;edge<4;++edge) {
		const uint a=edge,b=(edge+1)%4;
		const Math::Vector3d delta=mesh.vertices[first+b]-mesh.vertices[first+a];
		Math::Vector3d normal(delta.z(),0,-delta.x()); normal.normalize();
		for (uint half=0;half<2;++half) {
			SceneTriangle triangle; triangle.vertex[0]=first+a; triangle.vertex[1]=first+(half ? b+4 : b); triangle.vertex[2]=first+(half ? a+4 : b+4);
			triangle.surfaceNormal=normal; triangle.collisionFlags=0x40008000;
			mesh.triangles.push_back(triangle);
		}
	}
}
bool ProbeEngine::rebuildArmorCollision() {
	if (!_armorRoom.loaded || _stage!=2 || _room!=0x17) return false;
	const ArmorTrap::Phase phase=_armorRoom.trap.phase;
	SceneMesh next=_armorRoom.baseCollision;
	if (next.vertices.empty()) return false;
	if (phase==ArmorTrap::kIdle || phase==ArmorTrap::kRaise || phase==ArmorTrap::kOpen || phase==ArmorTrap::kReturn)
		appendArmorMesh(next,_armorRoom.pedestalBarrier);
	if (phase>=ArmorTrap::kLook) appendArmorMesh(next,_armorRoom.exitBarrier);
	for (const ArmorObjectProfile &profile:_armorRoom.profiles) appendArmorBody(next,profile);
	_collisionMesh=next; return true;
}
int ProbeEngine::currentArmorPedestal() const {
	if (_customRoom || _stage!=2 || _room!=0x17 || !_armorRoom.loaded || armorBusy() || _armorRoom.trap.cutoff || _armorRoom.trap.phase==ArmorTrap::kReturn || _events.empty()) return -1;
	return canReachEvent(_events[0],_playerPosition,_playerYaw) ? 0 : -1;
}
bool ProbeEngine::examineArmorPedestal() {
	if (currentArmorPedestal()<0) return false;
	const uint message=_progress.campaign.get(1,163) ? 6 : _progress.campaign.get(3,341) ? 1 : 0;
	const GameMessage *description=findMessageById(_roomMessages,message);
	const GameMessage *name=itemMessage(46);
	if (!description || !name) return false;
	const uint previous=_cameraIndex;
	if (!loadBackground(8)) return false;
	const Common::String text=description->text+(message==0 ? "<PAGE>Take the "+name->text+"?" : Common::String());
	if (!showMessage(text)) { loadBackground(previous); return false; }
	_armorInspectCut=previous; _pendingArmorTake=message==0; return true;
}
bool ProbeEngine::confirmArmorTake() {
	if (currentArmorPedestal()<0 || _playerDamage.reaction>=0 || !loadInventoryIcon(46)) return false;
	ProgressState progress=_progress; ArmorTrap trap=_armorRoom.trap;
	if (!takeArmorKey(progress,trap)) { _status="There is no room in your inventory."; return false; }
	// Verify every cinematic camera before publishing the ownership change.
	const uint previous=_cameraIndex;
	for (uint cut:{8U,4U,2U,3U}) if (!loadBackground(cut)) { const Common::String failure=_status; loadBackground(previous); _status=failure; return false; }
	if (!loadBackground(8)) return false;
	_progress=progress; _armorRoom.trap=trap; _armorRoom.keyItem=0;
	_armorInspectCut=-1; _inventoryOpen=false; _paused=false; _knifeInput=KnifeInput();
	_notice="The pedestal begins to sink."; _noticeUntil=_system->getMillis()+4000;
	if (_sound) _sound->pickup();
	debug("HD Armor: actual key46 acquired with seven uses; original collected341, trap lowering started"); return true;
}
bool ProbeEngine::useArmorItem(uint item) {
	if (_customRoom || _stage!=2 || _room!=0x17 || !_armorRoom.loaded || (item!=29 && item!=46)) return false;
	const ArmorTrap &trap=_armorRoom.trap;
	if (trap.phase!=ArmorTrap::kHunt || trap.cutoff) return false;
	const uint index=item==29 ? 2 : 4;
	if (index>=_events.size() || !canReachEvent(_events[index],_playerPosition,_playerYaw)) return false;
	const GameMessage *name=itemMessage(item);
	if (name && showMessage("Place the "+name->text+"?")) { _pendingUseItem=item; _inventoryOpen=false; }
	return true;
}
bool ProbeEngine::confirmArmorReturn(uint item) {
	if (_customRoom || _stage!=2 || _room!=0x17 || !_armorRoom.loaded || (item!=29 && item!=46)) return false;
	const uint index=item==29 ? 2 : 4;
	if (index>=_events.size() || !canReachEvent(_events[index],_playerPosition,_playerYaw) ||
	    _inventorySelection>=_progress.inventory.capacity || _progress.inventory.slots[_inventorySelection].item!=item) return false;
	ProgressState progress=_progress; ArmorTrap trap=_armorRoom.trap;
	if (!returnArmorKey(progress,trap,_inventorySelection)) return false;
	ArmorRoomScene prepared;
	if (!prepareArmorRoom(2,0x17,progress,prepared) || !prepared.keyItem) return false;
	// Keep the current moving objects and their context bits. Only publish
	// the fully prepared replacement item and the inventory transaction.
	_armorRoom.key=prepared.key; _armorRoom.keyItem=prepared.keyItem; _armorRoom.keyOffset=prepared.keyOffset;
	_progress=progress; _armorRoom.trap=trap; _inventoryOpen=false; _paused=false;
	_notice="The key is in place."; _noticeUntil=_system->getMillis()+4000;
	if (_sound) _sound->roomCue(26);
	debug("HD Armor: item%u placed through original use region; trap withdrawing",item); return true;
}
bool ProbeEngine::updateArmor(uint32 elapsed) {
	if (_customRoom || _stage!=2 || _room!=0x17 || !_armorRoom.loaded || !_armorRoom.trap.unsafe() ||
	    !elapsed || _paused || _focusPaused || !_roomMode || _inventoryOpen || _boxOpen || _examineOpen || _filesOpen ||
	    _saveMenuMode!=kSaveMenuNone || !_dialogPages.empty() || _doorTransition.active()) return false;
	ArmorTrap next=_armorRoom.trap;
	if (next.phase==ArmorTrap::kDead) return false;
	const float units=MIN<uint32>(elapsed,100)*0.03f;
	const ArmorTrap::Phase before=next.phase; bool done=false; uint signals=0;
	const Common::Array<MotionClip> &motions=_armorRoom.objects[0].motions;
	if (next.motion>=motions.size()) return false;
	if (next.motion==1 || next.motion==2) {
		next.frame=MIN<float>(motions[next.motion].frames-1,next.frame+units);
		if (next.motion==1 && next.frame>=motions[1].frames-1) { next.motion=0; next.frame=0; }
	} else next.frame=playbackFrame(motions[next.motion],next.frame+units);
	switch(next.phase) {
	case ArmorTrap::kLower:
		if (!advanceArmorPedestal(next.barriers,false,units,done)) return false;
		if (done) { next.phase=ArmorTrap::kClose; if (!loadBackground(4)) return false; }
		break;
	case ArmorTrap::kClose:
		if (!advanceArmorBarriers(next.barriers,false,units,signals)) return false;
		next.signals|=signals;
		if ((next.signals&0x980)==0x980) {
			next.phase=next.firstLook ? ArmorTrap::kLook : ArmorTrap::kHunt; next.wait=90;
			if (next.firstLook && !loadBackground(2)) return false;
			_progress.campaign.set(1,185); if (_sound) _sound->roomCue(24);
		}
		break;
	case ArmorTrap::kLook:
		next.wait-=units;
		if (next.wait<=0) { next.phase=ArmorTrap::kHunt; if (!loadBackground(4)) return false; }
		break;
	case ArmorTrap::kWithdraw:
		if (next.frame>=motions[2].frames-1) {
			next.phase=ArmorTrap::kRaise; next.motion=3; next.frame=0;
			if (!loadBackground(8)) return false;
			if (_events.size()>3 && insidePolygon(_events[3].polygon,_playerPosition.x(),_playerPosition.z())) {
				_playerPosition=Math::Vector3d(307.899994f,400,-53.5f); _playerYaw=-3.01941967f; updatePose();
			}
		}
		break;
	case ArmorTrap::kRaise:
		if (!advanceArmorPedestal(next.barriers,true,units,done)) return false;
		if (done) { next.phase=ArmorTrap::kOpen; if (!loadBackground(4)) return false; }
		break;
	case ArmorTrap::kOpen:
		if (!advanceArmorBarriers(next.barriers,true,units,signals)) return false;
		next.signals|=signals;
		if ((next.signals&0x980)==0x980) { next.phase=ArmorTrap::kReturn; if (_sound) _sound->roomCue(24); }
		break;
	case ArmorTrap::kHunt: case ArmorTrap::kReturn: {
		const bool returning=next.phase==ArmorTrap::kReturn;
		const bool atPedestal=_events.size()>8 && insidePolygon(_events[8].polygon,next.path.position.x(),next.path.position.z());
		const Math::Vector3d previous=next.path.position;
		if (!advanceArmorPath(next.path,returning,atPedestal,units,done)) return false;
		if (!returning && !next.cutoff) {
			const float a=previous.z(),b=next.path.position.z();
			if ((b>-251.541f && b<-247.541f) || (a<-247.541f && b>=-247.541f)) next.cutoff=true;
		}
		if (done) {
			if (returning) { next.phase=ArmorTrap::kIdle; next.motion=0; next.frame=0; next.cutoff=false; next.contactPush=0; _notice="The mechanism has stopped."; _noticeUntil=_system->getMillis()+4000; if (_automaticCamera) loadBackground(selectCamera(_cameraRegions,_playerPosition,_cameraIndex)); }
			else { next.phase=ArmorTrap::kCrush; next.wait=2; if (!loadBackground(3)) return false; }
		}
		break;
	}
	case ArmorTrap::kCrush:
		next.wait-=units;
		if (next.wait<=0) { _progress.health=0; _playerDamage=PlayerDamageState(); next.phase=ArmorTrap::kDead; }
		break;
	default: return false;
	}
	// Source106 queues a recoil without HP loss; vtable+B4 is the player's
	// randomized hurt voice, not a lethal damage request. Source109 owns HP0.
	if ((next.phase==ArmorTrap::kHunt || next.phase==ArmorTrap::kReturn) && _progress.health) {
		const Math::Vector3d delta=next.path.position-_playerPosition;
		if (delta.x()*delta.x()+delta.z()*delta.z()<10000 && _playerDamage.reaction<0) {
			_playerDamage.reaction=sinf(_playerYaw)*delta.x()+cosf(_playerYaw)*delta.z()>=0 ? 0 : 1;
			_playerDamage.frame=0; _playerDamage.invulnerability=10; next.contactPush=20;
			_campaignRandom.next(); // Original5051e0 chooses one of three voices.
			_knifeInput=KnifeInput(); _knife=KnifeState(); _handgun=HandgunState();
		}
		if (next.contactPush>0 && _playerDamage.reaction>=0) {
			moveInRoom(_collisionMesh,_playerPosition,Math::Vector3d(0,0,units*4)); next.contactPush=MAX(0.0f,next.contactPush-units);
		}
	}
	_armorRoom.trap=next;
	_armorRoom.profiles[0].position=next.path.position; _armorRoom.profiles[0].yaw=next.path.yaw;
	_armorRoom.profiles[1].position.z()=next.barriers.gate;
	_armorRoom.profiles[2].position.x()=next.barriers.left; _armorRoom.profiles[3].position.x()=next.barriers.right;
	_armorRoom.profiles[4].position.y()=next.barriers.pedestal;
	_armorRoom.keyPosition=_armorRoom.profiles[4].position+_armorRoom.keyOffset;
	ArmorObject &knight=_armorRoom.objects[0];
	if (!posePlayerWithNormals(knight.mesh,knight.bones,&motions[next.motion],next.frame,knight.pose,knight.normals,_status) || !rebuildArmorCollision()) return false;
	if (before!=next.phase) {
		memset(_keys,0,sizeof(_keys)); _knifeInput=KnifeInput();
		if (_sound && (next.phase==ArmorTrap::kLower || next.phase==ArmorTrap::kRaise)) _sound->roomCue(21);
		debug("HD Armor: trap phase %u -> %u, Knight(%.3f %.3f) turns%u",uint(before),uint(next.phase),next.path.position.x(),next.path.position.z(),next.path.turns);
	}
	return true;
}
void ProbeEngine::drawArmorRoom(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash) {
	if (_customRoom || _stage!=2 || _room!=0x17 || !_armorRoom.loaded) return;
	for (uint i=0;i<_armorRoom.objects.size();++i) {
		const ArmorObject &asset=_armorRoom.objects[i]; const ArmorObjectProfile &profile=_armorRoom.profiles[i];
		drawPlayer(screen,asset.mesh,projection,profile.position,profile.yaw,depth,&asset.materials,&asset.textures,&asset.pose,&flash,&asset.normals);
	}
	if (_armorRoom.keyItem) drawPlayer(screen,_armorRoom.key.mesh,projection,_armorRoom.keyPosition,0,depth,
		&_armorRoom.key.materials,&_armorRoom.key.textures,nullptr,&flash);
}
} // namespace HD
} // namespace Reevengi
