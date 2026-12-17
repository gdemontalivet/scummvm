/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::prepareGraveyard(uint stage, uint room, const ProgressState &progress, SceneMesh &collision, GraveyardScene &scene,RoomCollisionScene *registry) {
	if (stage!=1 || room!=0x0b) { scene=GraveyardScene(); return true; }
	GraveyardScene parsed;
	const auto object=[&](Common::SeekableReadStream &file,const ArcIndex &archive,const Common::String &name,GraveyardObject &out,const Common::Array<uint> *groups=nullptr)->bool {
		for (uint i=0;i<archive.entries().size();++i) {
			const ArcEntry &entry=archive.entries()[i];
			if (entry.path!=name || entry.type!=0x58a15856) continue;
			Common::Array<byte> data;
			if (!archive.readEntry(file,i,data,_status) || !decodePlayerMesh(data,out.mesh,_status,groups)) return false;
			out.resource=name;
			return loadModelMaterials(file,archive,name,out.mesh.materialNames,out.materials,out.textures,_status,name.hasPrefix("model\\bo\\r10b\\"));
		}
		_status="Graveyard object is absent: "+name; return false;
	};
	// Source object factory ID 0x89 is uIDO140 (0x675150), not a bo
	// resource inferred from the numeric factory ID.
	if (!object(_file,_archive,"model\\ido\\ido140\\ido140",parsed.monument)) return false;
	if (!object(_file,_archive,"model\\bo\\r10b\\r10b_s00",parsed.crypt)) return false;
	// The stairwell surfaces are a separate authored model. Group 6 is an
	// alternate part, so retain the shared decoder's default group 0 here.
	if (!object(_file,_archive,"model\\bo\\r10b\\r10b_s05",parsed.stairs)) return false;
	// The book's stone support is authored separately from the room shell.
	// Load that part only; the other s01 groups include gated coffin pieces.
	Common::Array<uint> bookGroup; bookGroup.push_back(1);
	if (!object(_file,_archive,"model\\bo\\r10b\\r10b_s01",parsed.bookStand,&bookGroup)) return false;
	// Preserve each scenery model's authored light mask. The crypt shell and
	// stairs deliberately use different groups (0x80 and 0x02 respectively).
	SceneTimeline timeline;bool schedule=false;
	for(uint i=0;i<_archive.entries().size();++i)if(_archive.entries()[i].path=="scheduler\\bo\\r10b" && _archive.entries()[i].type==0x4c0db839){
		Common::Array<byte> data;if(!_archive.readEntry(_file,i,data,_status) || !decodeSceneTimeline(data,timeline,_status))return false;schedule=true;break;
	}
	if(!schedule){_status="Original crypt object schedule is absent";return false;}
	Common::Array<SceneActorBinding> bindings;if(!sceneActorBindings(timeline,bindings,_status))return false;
	for(GraveyardObject *scenery:{&parsed.crypt,&parsed.stairs,&parsed.bookStand}){
		bool found=false;
		for(const auto &binding:bindings){
			if(binding.model==~0U || timeline.tracks[binding.model].keys.size()!=1 || timeline.tracks[binding.model].keys[0].resource!=scenery->resource)continue;
			for(const auto &track:timeline.tracks)if(track.parentOrSlot==binding.unit && track.name=="mLightGroup"){
				if(found || track.keys.size()!=1 || track.keys[0].frame || track.keys[0].mode || !sceneTimelineUInt(track,0,scenery->lightGroup)){_status="Unsupported crypt scenery light-group schedule";return false;}found=true;
			}
		}
		if(!found){_status="Original crypt scenery light group is absent";return false;}
	}
	// Original4a7e01 creates factory0x88/uIDO139, bound slot11. The
	// suspended coffin is a separate actor, never part of the s01 altar mesh.
	SceneActorModel coffin;Common::Array<MotionClip> coffinMotions;
	if(!loadSceneActorModel(_file,_archive,"model\\ido\\ido139\\ido139",coffin,_status))return false;
	for(uint i=0;i<_archive.entries().size();++i)if(_archive.entries()[i].path=="motion\\ido\\ido139" && _archive.entries()[i].type==0x76820d81){Common::Array<byte> data;if(!_archive.readEntry(_file,i,data,_status) || !decodeMotions(data,coffinMotions,_status))return false;break;}
	if(coffinMotions.size()!=4 || coffinMotions[0].frames!=60 || coffinMotions[1].frames!=210 || coffinMotions[2].frames!=50 || coffinMotions[3].frames!=230){_status="Original suspended coffin motion profile differs";return false;}
 parsed.coffin.mesh=coffin.mesh;parsed.coffin.materials=coffin.materials;parsed.coffin.textures=coffin.textures;parsed.coffin.resource=coffin.resource;parsed.coffin.lightGroup=0x13;
 parsed.coffinBones=coffin.bones;parsed.coffinMotions=coffinMotions;
 //574dc0 loads this original repeated link model for each chain node.
 if(!object(_file,_archive,"model\\ido\\ido148\\ido148",parsed.chainLink))return false;
 parsed.chainLink.lightGroup=0x13;
 const uint maskCount=cryptMaskCount(progress);
 // The chain bind runs against the initial suspended coffin before the
 // room's background callback restores a previously lowered stage. Keep
 // its original rest length across disk loads and later mask placements.
 if(!poseCryptCoffin(parsed,0,0,_status))return false;
 if(maskCount && (!poseCryptCoffin(parsed,maskCount,coffinMotions[maskCount-1].frames-1,_status) || !updateCryptChains(parsed,0,_status)))return false;
 for(uint i=0;i<4;++i){
  const auto *mask=cryptMaskProfile(i==3 ? 125:126+i);Common::File file;ArcIndex archive;
  const auto id=Common::String::format("i%03u",mask->item);
  if(!file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/model/item/"+id+"p.arc"))) || !archive.load(file,_status) || !object(file,archive,"model\\item\\"+id+"\\"+id+"p",parsed.masks[i]))return false;
  //4a7190 and all four placement callbacks use a uniform scale of2.
  for(auto &v:parsed.masks[i].mesh.vertices)v*=2;
 }
	Common::File arrowFile; ArcIndex arrowArchive;
	if (!arrowFile.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/model/item/i028p.arc"))) ||
	    !arrowArchive.load(arrowFile,_status) || !object(arrowFile,arrowArchive,"model\\item\\i028\\i028p",parsed.arrow) ||
	    !loadInventoryIcon(28)) return false;
	// Source item instance angles are (0,-pi,pi/6). Keep the roll in
	// local geometry and apply yaw through the shared world renderer.
	const float s=sinf(float(M_PI/6)), c=cosf(float(M_PI/6));
	for (Math::Vector3d &v:parsed.arrow.mesh.vertices) v=Math::Vector3d(v.x()*c-v.y()*s,v.x()*s+v.y()*c,v.z());
	for (SceneTriangle &t:parsed.arrow.mesh.triangles) {
		const Math::Vector3d n=t.surfaceNormal; t.surfaceNormal=Math::Vector3d(n.x()*c-n.y()*s,n.x()*s+n.y()*c,n.z());
	}
	// Source 0x4a7880 selects group 0/no while closed, 0/pl while open.
	// The shapes match, but the opened attribute adds 0x200. Keep this
	// player-pass interpretation scoped to this recovered tomb switch;
	// general actor/query collision masks are not implemented here.
	parsed.tomb.opened=progress.campaign.get(1,0x31);
	const Common::String barrier=parsed.tomb.opened ? "room\\sbc\\st01\\r10b\\r10b0_pl" : "room\\sbc\\st01\\r10b\\r10b0_no";
	bool found=false; SceneMesh boundary;
	for (uint i=0;i<_archive.entries().size();++i) if (_archive.entries()[i].path==barrier) {
		Common::Array<byte> data; if (!_archive.readEntry(_file,i,data,_status) || !decodeCollisionMesh(data,boundary,_status)) return false;
		found=true; break;
	}
	if (!found || boundary.triangles.size()!=8 || boundary.vertices.size()!=8) { _status="Original tomb collision boundary is absent"; return false; }
	for (const SceneTriangle &t:boundary.triangles) if (t.collisionFlags!=(parsed.tomb.opened ? 0x40008200U : 0x40008000U)) {
		_status="Original tomb collision attributes are unsupported"; return false;
	}
	parsed.barrierVertexStart=collision.vertices.size(); parsed.barrierTriangleStart=collision.triangles.size();
	if (!parsed.tomb.opened) {
		const uint first=collision.vertices.size();
		for (const Math::Vector3d &v:boundary.vertices) collision.vertices.push_back(v);
		for (SceneTriangle t:boundary.triangles) { for (uint i=0;i<3;++i) t.vertex[i]+=first; collision.triangles.push_back(t); }
	}
 //604db0 phase19 registers AEV18/no;605940 removes it only after
 // accepting the coffin switch. Defeating enemy166 alone keeps it shut.
 if(!registry){_status="Crypt collision registry is absent";return false;}
 parsed.gateCollision.reset(new SbcCollision());bool gateFound=false;
 for(uint i=0;i<_archive.entries().size();++i)if(_archive.entries()[i].path=="room\\sbc\\st01\\r10b\\r10b18_no"){
  Common::Array<byte> data;if(gateFound || !_archive.readEntry(_file,i,data,_status) || !decodeSbcCollision(data,*parsed.gateCollision,_status))return false;gateFound=true;
 }
 if(!gateFound || parsed.gateCollision->mesh.triangles.size()!=8 || parsed.gateCollision->mesh.vertices.size()!=8){_status="Original crypt stair gate boundary is absent";return false;}
 CollisionStaticProxy proxy;proxy.identity=proxy.objectIdentity=0x10b12;proxy.enabled=true;proxy.objectEnabled=false;proxy.groupMask=3;proxy.resource=parsed.gateCollision.get();
 if(!addCollisionProxy(registry->registry,proxy,0,parsed.gateProxy)){_status="Original crypt stair gate registration failed";return false;}
 SceneActorModel gate;Common::Array<MotionClip> gateMotions;
 if(!loadSceneActorModel(_file,_archive,"model\\ido\\ido106\\ido106",gate,_status))return false;
 for(uint i=0;i<_archive.entries().size();++i)if(_archive.entries()[i].path=="motion\\ido\\ido106" && _archive.entries()[i].type==0x76820d81){Common::Array<byte> data;if(!_archive.readEntry(_file,i,data,_status) || !decodeMotions(data,gateMotions,_status))return false;break;}
 if(gateMotions.size()<2 || !gateMotions[0].frames || !gateMotions[1].frames){_status="Original crypt gate motions are absent";return false;}
 parsed.gate.mesh=gate.mesh;parsed.gate.materials=gate.materials;parsed.gate.textures=gate.textures;parsed.gate.resource=gate.resource;parsed.gate.lightGroup=0x13;
 if(!posePlayerWithNormals(gate.mesh,gate.bones,&gateMotions[0],gateMotions[0].frames-1,parsed.gatePose,parsed.gateNormals,_status))return false;
 if(maskCount==4 && progress.campaign.get(2,166) && !progress.campaign.get(4,85) && !setCryptGate(parsed,collision,*registry,true,_status))return false;
	parsed.loaded=true; scene=parsed; return true;
}
int ProbeEngine::currentGraveyardExamination() const {
	if (_customRoom || _stage!=1 || _room!=0x0b || !_graveyard.loaded || _graveyard.tomb.opened || graveyardOpening()) return -1;
	for (uint i=0;i<_events.size();++i) if (_events[i].type==0 && _events[i].number==6 && canReachEvent(_events[i],_playerPosition,_playerYaw)) return i;
	return -1;
}
bool ProbeEngine::useGraveyardItem(uint item) {
	if (_customRoom || _stage!=1 || _room!=0x0b || !_graveyard.loaded || _graveyard.tomb.opened || (item!=21 && item!=28)) return false;
	for (const RoomEvent &event:_events) {
		if (event.type!=11 || event.number!=item || !canReachEvent(event,_playerPosition,_playerYaw)) continue;
		if (item==21) {
			const GameMessage *message=findMessageById(_roomMessages,11);
			if (message && showMessage(message->text)) _inventoryOpen=false;
			return true;
		}
		TombOpening candidate=_graveyard.tomb;
		if (!beginTombOpening(candidate,_progress,_inventorySelection)) return true;
		const GameMessage *name=itemMessage(28);
		if (name && showMessage("Place the "+name->text+"?")) {
			_inventoryOpen=false; _pendingUseItem=28; _pendingPickup=false; _pendingWorldPickup=-1;
		}
		return true;
	}
	return false;
}
bool ProbeEngine::beginGraveyardOpening() {
	if (_customRoom || _stage!=1 || _room!=0x0b || !_graveyard.loaded || _playerDamage.reaction>=0 || _knife.phase!=KnifeState::kLowered) return false;
	bool reachable=false;
	for (const RoomEvent &event:_events) if (event.type==11 && event.number==28 && canReachEvent(event,_playerPosition,_playerYaw)) reachable=true;
	TombOpening next=_graveyard.tomb;
	if (!reachable || !beginTombOpening(next,_progress,_inventorySelection)) { _status="Arrowhead interaction changed before confirmation"; return false; }
	const uint cut=_cameraIndex;
	if (!loadBackground(8) || !loadBackground(14)) { const Common::String error=_status; loadBackground(cut); _status=error; return false; }
	_graveyard.tomb=next; memset(_keys,0,sizeof(_keys)); _knifeInput=KnifeInput(); _running=false;
	debug("HD graveyard: Arrowhead accepted at original item-use region; source cut 14, insertion wait"); return true;
}
bool ProbeEngine::updateGraveyard(uint32 elapsed) {
 const auto chains=[&](bool changed){
  if(!_graveyard.loaded || !_graveyard.tomb.opened || !elapsed || _paused || _focusPaused || _gameMenuOpen || _inventoryOpen || _boxOpen || _examineOpen || _filesOpen || !_dialogPages.empty() || _saveMenuMode!=kSaveMenuNone || _doorTransition.active())return changed;
  if(!updateCryptChains(_graveyard,MIN<uint32>(elapsed,100)*.03f,_status))return changed;
  return true;
 };
 if(_graveyard.loaded && _graveyard.tomb.opened && !_graveyard.mask.active() && !_graveyard.tomb.active())return chains(updateCryptBoss(elapsed));
	if (_graveyard.mask.active()) return chains(updateCryptMask(elapsed));
	if (!graveyardOpening() || _paused || _gameMenuOpen || _focusPaused || !_dialogPages.empty() || _inventoryOpen || _boxOpen || _saveMenuMode!=kSaveMenuNone) return false;
	TombOpening next=_graveyard.tomb; TombStep step;
	if (!advanceTombOpening(next,elapsed,step)) return false;
	ProgressState candidate=_progress;
	if (step.finished && !commitTombOpening(next,candidate)) { _status="Arrowhead ownership changed during the tomb sequence"; return false; }
	if (step.sliding && !loadBackground(8)) return false;
	if (step.collision) {
		if (_collisionMesh.triangles.size()!=_graveyard.barrierTriangleStart+8 ||
		    _collisionMesh.vertices.size()!=_graveyard.barrierVertexStart+8) { _status="Tomb collision boundary changed during opening"; return false; }
		_collisionMesh.triangles.resize(_graveyard.barrierTriangleStart);
		_collisionMesh.vertices.resize(_graveyard.barrierVertexStart);
	}
	_graveyard.tomb=next; _progress=candidate;
	if (_sound && step.inserted) _sound->roomCue(0x15);
	if (_sound && step.sliding) _sound->roomCue(0x16);
	if (step.finished) {
		if (_automaticCamera) loadBackground(selectCamera(_cameraRegions,_playerPosition,_cameraIndex));
		debug("HD graveyard: original tomb removed, Arrowhead consumed, bank 1 bit 49 committed");
	}
	return true;
}
bool ProbeEngine::renderGraveyardBackdrop(uint camera) {
	if (!_graveyard.loaded || camera>=_cameras.size()) return false;
	if (!_background.getPixels() || _background.w!=int(kSceneWidth) || _background.h!=int(kSceneHeight)) {
		_background.free(); _background.create(kSceneWidth,kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());
	}
	_background.fillRect(_background.getRect(),_background.format.RGBToColor(0,0,0));
	_roomDepth.resize(kScenePixels); for(float &value:_roomDepth)value=1;
	RoomProjection projection(_cameras[camera],kSceneWidth,kSceneHeight); projection.setLinearSampling(true);
	for(const GraveyardObject *object:{&_graveyard.crypt,&_graveyard.stairs,&_graveyard.bookStand}){
		// Walking views 9..12 use these validated scenery parts. Later
		// cinematic views still need their additional BO-controlled models.
		if(camera<9 || camera>12){drawPlayer(_background,object->mesh,projection,Math::Vector3d(),0,_roomDepth,&object->materials,&object->textures);continue;}
		RoomDiffuseLighting lighting;
		if(!prepareRoomDiffuseLighting(_roomGeometry,camera,object->lightGroup,lighting,_status))return false;
		drawPlayer(_background,object->mesh,projection,Math::Vector3d(),0,_roomDepth,&object->materials,&object->textures,nullptr,nullptr,nullptr,nullptr,0,&lighting);
	}
	return true;
}
void ProbeEngine::drawGraveyard(Graphics::Surface &screen, const RoomProjection &projection, Common::Array<float> &depth, const ActorFlash &flash) {
	if (_customRoom || _stage!=1 || _room!=0x0b || !_graveyard.loaded) return;
	if(_graveyard.tomb.opened){
  RoomDiffuseLighting lighting;if(prepareRoomDiffuseLighting(_roomGeometry,_cameraIndex,0x13,lighting,_status)){
   if(_graveyard.gateClosed)_staticRaster.draw(screen,_graveyard.gate.mesh,projection,Math::Vector3d(-660.1810302734375f,0,-3856.93017578125f),-float(M_PI),depth,&_graveyard.gate.materials,&_graveyard.gate.textures,&_graveyard.gatePose,&flash,&_graveyard.gateNormals,nullptr,0,&lighting);
   const bool cache=_staticRaster.enabled;_staticRaster.enabled=cache && !_graveyard.mask.active();
   _staticRaster.draw(screen,_graveyard.coffin.mesh,projection,_graveyard.coffinPosition,0,depth,&_graveyard.coffin.materials,&_graveyard.coffin.textures,&_graveyard.coffinPose,&flash,&_graveyard.coffinNormals,nullptr,0,&lighting);
   // Each original chain owns nine ido148 model instances. Their world
   // poses follow the actual coffin bones and independently released end.
   for(uint c=0;c<4;++c)for(uint n=0;n<9;++n){const auto &segment=_graveyard.suspension.segments[c][n];
    drawPlayer(screen,_graveyard.chainLink.mesh,projection,Math::Vector3d(),0,depth,&_graveyard.chainLink.materials,&_graveyard.chainLink.textures,&segment.pose,&flash,&segment.normals,nullptr,0,&lighting);
   }
   _staticRaster.enabled=cache;
   for(uint i=0;i<4;++i){const auto *mask=cryptMaskProfile(i==3 ? 125:126+i);
    if(!_progress.campaign.get(1,mask->bit) || (_graveyard.mask.item==mask->item && _graveyard.mask.phase==1))continue;
    const auto &model=_graveyard.masks[i];
    _staticRaster.draw(screen,model.mesh,projection,mask->position,mask->yaw,depth,&model.materials,&model.textures,nullptr,&flash,nullptr,nullptr,0,&lighting);
   }
  }
	}
	if (!_graveyard.tomb.opened) drawPlayer(screen,_graveyard.monument.mesh,projection,Math::Vector3d(-657.0919799804688f,1000,_graveyard.tomb.z),0,depth,
		&_graveyard.monument.materials,&_graveyard.monument.textures,nullptr,&flash);
	if (_graveyard.tomb.arrowVisible()) drawPlayer(screen,_graveyard.arrow.mesh,projection,Math::Vector3d(-617,1282,-2626),-float(M_PI),depth,
		&_graveyard.arrow.materials,&_graveyard.arrow.textures,nullptr,&flash);
}
} // namespace HD
} // namespace Reevengi
