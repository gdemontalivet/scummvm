/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cinematic.h"
#include "engines/reevengi/hd/subtitle.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyPianoAssets() {
	const ProgressState original=_progress;const CampaignRandom random=_campaignRandom;
	const uint stage=_stage,room=_room,cut=_cameraIndex;const Math::Vector3d feet=_playerPosition;const float yaw=_playerYaw;
	const auto fail=[&](const char *message)->bool{warning("HD piano detail: %s at %.3f %.3f %.3f cut%u",_status.c_str(),_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),_cameraIndex);_status=message;warning("HD piano: %s",message);return false;};
	const auto finish=[&](bool accept){for(uint i=0;i<64 && !_dialogPages.empty();++i)closeDialog(accept);};
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, screenHeight(_wide),&format);
 if(ConfMan.hasKey("hd_verify_piano_lighting_only") && ConfMan.getBool("hd_verify_piano_lighting_only")){
  uint rendered=0;
  for(const char *name:{"e10f_00","e10f_01","e10f_05","e20d_00"}){
   CinematicDefinition scene;CinematicState state;if(!loadCinematicDefinition(ConfMan.getPath("path"),name,0,0,scene,_status) || !beginCinematic(scene,state,_status))return false;
   for(uint sample=0;sample<8;++sample){const uint frame=uint((scene.timeline.frames-1)*sample/7.f);SceneTimelineEvaluation e;e.frame=frame;e.previous=-1;e.apply=true;
    if(!applyCinematicProperties(scene,e,state,_status) || !updateCinematicModels(scene,state,_status))return false;
    if(!sample)for(uint i=0;i<scene.lights.size();++i){const auto &binding=scene.lights[i];debug("HD cinematic light asset: %s %s kind%08x",name,scene.timeline.tracks[binding.unit].name.c_str(),scene.timeline.tracks[binding.unit].hashOrIndex);
     for(uint j=0;j<binding.properties.size();++j){const auto &p=state.lights[i].properties[j];debug("HD light value: %s assigned%d bool%d uint%08x scalar%.6f vec(%.5f %.5f %.5f)",scene.timeline.tracks[binding.properties[j]].name.c_str(),p.assigned,p.boolean,p.integer,p.scalar,p.vector.x(),p.vector.y(),p.vector.z());}
     for(uint index:binding.unsupported)debug("HD light unsupported: %s",scene.timeline.tracks[index].name.c_str());
    }
    uint mapped=0;for(const auto &actor:scene.actors)for(const auto &material:actor.model.materials)mapped+=material.normalMap>=0;
    if(!mapped){_status="Piano close-up did not bind its original normal textures";return false;}
    Graphics::Surface image;image.create(kSceneWidth, kSceneHeight,format);if(!renderCinematic(scene,state,image,false,nullptr,_status)){image.free();return false;}
    if(sample==2){
     CinematicDefinition smooth=scene;for(auto &actor:smooth.actors)for(auto &material:actor.model.materials)material.normalMap=-1;
     Graphics::Surface reference;reference.create(kSceneWidth, kSceneHeight,format);Common::Array<float> actualDepth,referenceDepth;
     if(!renderCinematic(scene,state,image,false,&actualDepth,_status) || !renderCinematic(smooth,state,reference,false,&referenceDepth,_status)){reference.free();image.free();return false;}
     uint difference=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)difference+=READ_UINT32(reference.getBasePtr(x,y))!=READ_UINT32(image.getBasePtr(x,y));
     reference.free();if(difference<100 || actualDepth!=referenceDepth){image.free();_status="Original cinematic normal textures lack visible detail or changed depth";return false;}
     debug("HD cinematic normal maps: %s %u mapped materials, %u changed color pixels, unchanged depth",name,mapped,difference);
    }
    if(ConfMan.hasKey("hd_scene_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_scene_capture").join(Common::String::format("%s-%04u.png",name,frame))).createWriteStream());if(!out || !Image::writePNG(*out,image)){image.free();return false;}}
    image.free();++rendered;
   }
  }
  debug("HD piano lighting: PASS %u matching source camera/actor/light samples",rendered);return true;
 }
	uint samples=0,renders=0,questions=0;
	for(uint n=0;n<9;++n){
		const Common::String name=Common::String::format("e10f_%02u",n);CinematicDefinition scene;CinematicState state;
		if(!loadCinematicDefinition(ConfMan.getPath("path"),name,n==8 ? 1 : 0,0,scene,_status) || !beginCinematic(scene,state,_status)){_status=name+": "+_status;return false;}
		for(const EventMessageCue &cue:scene.cues){const GameMessage *text=findMessageById(scene.messages,cue.message);SubtitleProgram program;if(!text || !compileSubtitle(text->text,program,_status,true))return false;questions+=program.choice;}
		Common::Array<bool> boundaries;boundaries.resize(scene.timeline.frames);for(uint f=0;f<boundaries.size();++f)boundaries[f]=false;
		boundaries[0]=boundaries[scene.timeline.frames/2]=boundaries[scene.timeline.frames-1]=true;
		for(const SceneTimelineTrack &track:scene.timeline.tracks)for(const SceneTimelineKey &key:track.keys)if(key.frame<boundaries.size())boundaries[key.frame]=true;
		Graphics::Surface image;image.create(kSceneWidth, kSceneHeight,format);float previous=-1;
		for(uint f=0;f<boundaries.size();++f){
			if(!boundaries[f])continue;
			SceneTimelineEvaluation evaluation;evaluation.frame=f;evaluation.previous=previous;evaluation.apply=true;evaluation.quantized=(scene.timeline.frameMode&1)!=0;
			if(!applyCinematicProperties(scene,evaluation,state,_status) || !updateCinematicModels(scene,state,_status)){image.free();_status=Common::String::format("%s at%u: %s",name.c_str(),f,_status.c_str());return false;}previous=f;++samples;
			if(f && f!=scene.timeline.frames/2 && f!=scene.timeline.frames-1)continue;
			if(!renderCinematic(scene,state,image,false,nullptr,_status)){image.free();return false;}
			if(ConfMan.hasKey("hd_scene_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_scene_capture").join(Common::String::format("%s-%04u.png",name.c_str(),f))).createWriteStream());if(!out || !Image::writePNG(*out,image)){image.free();return false;}}++renders;
		}
		image.free();debug("HD piano scene: %s, %u frames, %u actors, %u messages",name.c_str(),scene.timeline.frames,scene.actors.size(),scene.cues.size());
	}
	ProgressState fixture;fixture.startChris();fixture.inventory.add(46);_progress=fixture;
	// Owned-Armor fixture. The actual earning route is verified elsewhere;
	// this test traverses the original r103 Armor lock and ADR destination.
	const Math::Vector3d corridor(714.5492553710938f,400.24041748046875f,171.82470703125f);
	if(!loadRoom(1,3,&corridor,9,.261799f) || _doors.size()<=6 || _doors[6].stage!=1 || _doors[6].room!=15 || _doors[6].key!=132)return fail("Original Armor-door binding to the piano room differs");
	const RoomDoor door=_doors[6];bool contact=false;
	for(const Math::Vector2d &p:door.polygon){
		float y;if(!floorHeight(_collisionMesh,p.getX(),p.getY(),400,40,40,y))continue;
		Math::Vector3d position(p.getX(),y,p.getY());moveInRoom(_collisionMesh,position,Math::Vector3d());
		for(uint angle=0;angle<16;++angle)if(facingDoor(_doors,position,angle*float(M_PI/8))==6){_playerPosition=position;_playerYaw=angle*float(M_PI/8);contact=true;break;}
		if(contact)break;
	}
	if(!contact)return fail("No original piano-door contact stance");
	useDoor();finish(false);if(!_progress.campaign.get(4,door.page))return fail("Armor did not unlock the original piano door");useDoor();
	if(_stage!=1 || _room!=15 || _pickups.size()!=(_progress.supplyDifficulty==0 || _progress.supplyDifficulty==3 ? 2U:1U) || _pickups[0].item!=32 || _pickups[0].event!=1 || _pickups[0].collectedBit!=133)return fail("Actual Armor door did not enter the original music binding");
	uint gatePixels=0,gateViews=0;
	for(const CameraRegion &region:_cameraRegions){
		if(!region.enabled)continue;
		if(!loadBackground(region.cut))return false;
		Graphics::Surface raised,lowered;raised.copyFrom(_background);lowered.copyFrom(_background);
		Common::Array<float> depth=_roomDepth;const RoomProjection projection(_cameras[region.cut], kSceneWidth, kSceneHeight);
		drawPiano(raised,projection,depth,ActorFlash());const float height=_piano.gatePosition.y();
		_piano.gatePosition.y()=0;depth=_roomDepth;drawPiano(lowered,projection,depth,ActorFlash());_piano.gatePosition.y()=height;
		uint changed=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)if(READ_UINT32(raised.getBasePtr(x,y))!=READ_UINT32(lowered.getBasePtr(x,y)))++changed;
		raised.free();lowered.free();
		if(region.cut==5){gatePixels+=changed;++gateViews;}else if(changed)return fail("Gate geometry leaks outside original event103 cut5");
	}
	if(!gateViews || gatePixels<8 || !loadBackground(0))return fail("Original cut5 gate is not visible when lowered");
	debug("HD piano gate: %u changed cut5 pixels, unchanged in other original gameplay views; diagnostic pose only",gatePixels);
	uint pixels=0,best=3;
	const auto scoreVisibility=[&]()->bool{
		pixels=0;
		for(const CameraRegion &region:_cameraRegions){
			if(!region.enabled)continue;
			if(!loadBackground(region.cut))return false;
			Graphics::Surface image,before;image.copyFrom(_background);Common::Array<float> depth=_roomDepth;
			const RoomProjection projection(_cameras[region.cut], kSceneWidth, kSceneHeight);
			drawPiano(image,projection,depth,ActorFlash());before.copyFrom(image);
			drawPickups(image,projection,depth,ActorFlash());uint changed=0;
			for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)if(READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(before.getBasePtr(x,y)))++changed;
			if(changed>pixels){pixels=changed;best=region.cut;}image.free();before.free();
		}
		return loadBackground(0);
	};
	if(!scoreVisibility())return false;const uint closedPixels=pixels;
	const auto worldCapture=[&](const char *name)->bool{const uint previous=_cameraIndex;if(!loadBackground(best))return false;draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();bool ok=true;
		if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());ok=out && Image::writePNG(*out,image);}image.free();return loadBackground(previous) && ok;};
	if(!worldCapture("piano-missing-music-world.png"))return false;
	uint walk=0;
	// A private collision grid finds a route around piano furniture. Every
	// selected segment is then executed by updatePlayer; no world warp or
	// enlarged interaction reach substitutes for movement or shelf pushing.
	const auto approach=[&](const Math::Vector3d &target,bool pickup)->bool{
		const float grid=20;const Math::Vector3d origin=_playerPosition;
		const int x0=int(floorf((_collisionMesh.minimum.x()-origin.x())/grid)),z0=int(floorf((_collisionMesh.minimum.z()-origin.z())/grid));
		const int width=int(ceilf((_collisionMesh.maximum.x()-origin.x())/grid))-x0+1,height=int(ceilf((_collisionMesh.maximum.z()-origin.z())/grid))-z0+1;
		if(width<=0 || height<=0 || uint64(width)*height>65536)return false;
		struct Cell{int parent=-2;Math::Vector3d feet;};Common::Array<Cell> cells;cells.resize(width*height);Common::Array<uint> queue;
		const uint start=(-z0)*width-x0;cells[start].parent=-1;cells[start].feet=origin;queue.push_back(start);int goal=-1;
		const int dx[]={1,-1,0,0,1,1,-1,-1},dz[]={0,0,1,-1,1,-1,1,-1};
		for(uint at=0;at<queue.size();++at){const uint id=queue[at];const Math::Vector3d feet=cells[id].feet;Math::Vector3d relative=target-feet;relative.y()=0;
			const float heading=atan2f(_pickups[0].position.x()-feet.x(),_pickups[0].position.z()-feet.z());bool reached=relative.length()<25;
			if(pickup){reached=true;for(const Math::Vector3d &d:{Math::Vector3d(5,0,0),Math::Vector3d(-5,0,0),Math::Vector3d(0,0,5),Math::Vector3d(0,0,-5)})reached &= canReachEvent(_events[1],feet+d,heading,34);}
			if(reached){goal=id;break;}
			for(uint d=0;d<8;++d){const int x=int(id%width)+dx[d],z=int(id/width)+dz[d];if(x<0 || x>=width || z<0 || z>=height)continue;const uint next=z*width+x;if(cells[next].parent!=-2)continue;
				const Math::Vector3d delta(dx[d]*grid,0,dz[d]*grid);Math::Vector3d position=feet;if(!moveInRoom(_collisionMesh,position,delta) || fabsf(position.x()-feet.x()-delta.x())>.5f || fabsf(position.z()-feet.z()-delta.z())>.5f)continue;
				cells[next].parent=id;cells[next].feet=position;queue.push_back(next);}
		}
		if(goal<0){float distance=1e9f;Math::Vector3d nearest;for(uint id:queue){Math::Vector3d d=target-cells[id].feet;d.y()=0;if(d.length()<distance){distance=d.length();nearest=cells[id].feet;}}debug("HD piano route: no path, %u cells, nearest %.3f %.3f %.3f (%.3f from target %.3f %.3f), bookcase %.3f %.3f",queue.size(),nearest.x(),nearest.y(),nearest.z(),distance,target.x(),target.z(),_piano.bookcasePosition.x(),_piano.bookcasePosition.z());return false;}
		Common::Array<uint> path;for(int id=goal;cells[id].parent>=0;id=cells[id].parent)path.push_back(id);
		for(int p=int(path.size())-1;p>=0;--p){const Math::Vector3d point=cells[path[p]].feet;uint steps=0;while((point-_playerPosition).length()>4 && steps++<40){const Math::Vector3d delta=point-_playerPosition;_playerYaw=atan2f(delta.x(),delta.z());_keys[0]=true;updatePlayer(16);_keys[0]=false;++walk;}if((point-_playerPosition).length()>4)return false;}
		if(!pickup)for(uint i=0;i<80;++i){Math::Vector3d delta=target-_playerPosition;delta.y()=0;if(delta.length()<2)break;_playerYaw=atan2f(delta.x(),delta.z());_keys[0]=true;updatePlayer(16);_keys[0]=false;++walk;}
		_playerYaw=atan2f(_pickups[0].position.x()-_playerPosition.x(),_pickups[0].position.z()-_playerPosition.z());return !pickup || currentInteraction()==1;
	};
	const ShelfBody body=pianoBookcaseBody();const Math::Vector3d center=_piano.bookcasePosition+body.center;
	if(!approach(Math::Vector3d(center.x()-body.halfX-30,_playerPosition.y(),center.z()),false))return fail("Cannot collision-walk to the original bookcase's west push face");
	_playerYaw=float(M_PI/2);_keys[0]=true;
	for(uint i=0;i<900 && _piano.bookcasePosition.x()<433;++i)updatePlayer(33);_keys[0]=false;
	for(uint i=0;i<80 && _piano.pushing.active();++i)updatePlayer(33);
	debug("HD piano push result: bookcase %.3f %.3f, phase%u frame%.3f dwell%.3f, player %.3f %.3f",_piano.bookcasePosition.x(),_piano.bookcasePosition.z(),_piano.pushing.phase,_piano.pushing.frame,_piano.pushing.dwell,_playerPosition.x(),_playerPosition.z());
	if(_piano.bookcasePosition.x()<433 || !pianoUnsafe())return fail("Physical pushing did not move the original bookcase aside");
	if(!scoreVisibility() || pixels<8 || !worldCapture("piano-bookcase-pushed.png"))return fail("Moved bookcase still hides the original music model in every gameplay view");
	debug("HD piano visibility: %u closed/%u pushed pixels after original bookcase composition",closedPixels,pixels);
	if(!approach(_pickups[0].position,true))return fail("Actual collision walk did not reach score AEV1 after moving the bookcase");
	const Math::Vector3d contactPosition=_playerPosition;const float contactYaw=_playerYaw;
	interact();if(!_pendingPickup)return fail("Music pickup prompt is absent");finish(false);
	if(_progress.inventory.count(32) || _progress.campaign.get(3,133))return fail("Cancelled music pickup changed campaign state");
	const Inventory bag=_progress.inventory;while(_progress.inventory.add(69)){}interact();finish(true);
	if(_progress.inventory.count(32) || _progress.campaign.get(3,133))return fail("Full bag consumed music pages");_progress.inventory=bag;
	interact();_playerPosition=door.destination;finish(true);_playerPosition=contactPosition;_playerYaw=contactYaw;
	if(_progress.inventory.count(32) || _progress.campaign.get(3,133))return fail("Remote confirmation took music pages");
	const CampaignFlags flags=_progress.campaign;interact();finish(true);CampaignFlags expected=flags;expected.set(3,133);
	if(_progress.inventory.count(32)!=1 || memcmp(expected.words,_progress.campaign.words,sizeof(expected.words)))return fail("Actual music take did not set exactly its own collection flag");
	interact();finish(true);if(_progress.inventory.count(32)!=1)return fail("Music pickup duplicated");
	const char *prefix="hd-piano-music-verify";
	if(saveProgress(prefix))return fail("A partly moved piano bookcase was saved");
	if(!approach(Math::Vector3d(47,_playerPosition.y(),333),false))return fail("Cannot walk back to the original piano-room exit");_playerYaw=0;
	if(facingDoor(_doors,_playerPosition,_playerYaw)!=0)return fail("Walked exit stance is outside ADR0");useDoor();
	if(_stage!=1 || _room!=3 || !saveProgress(prefix) || !loadProgress(prefix) || _progress.inventory.count(32)!=1 || !_progress.campaign.get(3,133))return fail("Acquired music pages did not survive the actual exit and disk reload");
	// The middle pages are an explicit owned-item fixture here; the dark-room
	// replay independently earns them through actual shelf/candle interaction.
	if(!_progress.inventory.add(129))return false;
	uint a=~0U,b=~0U;for(uint i=0;i<_progress.inventory.capacity;++i){if(_progress.inventory.slots[i].item==32)a=i;if(_progress.inventory.slots[i].item==129)b=i;}
	_inventoryOpen=true;_combineSource=-1;_inventorySelection=a;combineInventoryItems();_inventorySelection=b;combineInventoryItems();_inventoryOpen=false;
	if(_progress.inventory.count(32) || _progress.inventory.count(129) || _progress.inventory.count(71)!=1)return fail("Earned cover pages did not combine through the actual inventory callback");
	for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
	if(!loadRoom(stage,room,&feet,cut,yaw,&original))return false;_progress=original;_campaignRandom=random;
	debug("HD piano assets: PASS: owned-Armor fixture through actual r103 ADR to r10f, original bookcase model/body and physical push, item32/AEV1/collection133 and absolute source placement, %u visible pixels, %u actual collision walk updates, cancel/full/stale/take/duplicate/disk reload, acquired32 plus owned129 actual inventory combination to71, nine original scenes/%u key boundaries/%u compositions/%u choice messages; live piano/practice/Emblem events remain separate",pixels,walk,samples,renders,questions);
	return true;
}
} }
