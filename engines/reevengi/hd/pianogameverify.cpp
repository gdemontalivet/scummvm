/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyPianoGameplay() {
	const ProgressState previous=_progress;const CampaignRandom random=_campaignRandom;
	const uint stage=_stage,room=_room,cut=_cameraIndex;const Math::Vector3d feet=_playerPosition;const float yaw=_playerYaw;const bool info=_showInfo;_showInfo=false;
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, screenHeight(_wide),&format);
	const auto fail=[&](const char *message)->bool{warning("HD piano gameplay detail: %s at r%u%02x %.3f %.3f %.3f cut%u",_status.c_str(),_stage,_room,_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),_cameraIndex);_status=message;return false;};
	const auto capture=[&](const char *name)->bool{if(!ConfMan.hasKey("hd_transition_capture"))return true;draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();
		Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());const bool ok=out && Image::writePNG(*out,image);image.free();return ok;};
 // Use real room entry and mixer requests, not just a flags-to-variant mock.
 // The multi-cue profile0 must stay dormant on a first/unstarted visit.
 const Math::Vector3d musicSpawn(47.470001f,0,345.582214f);
 const char *musicSave="hd-piano-stage-music";
 if(!_sound->enterCustomRoom(false,_status))return false;
 for(uint state=0;state<7;++state){
  if(state==6)_progress.startJill();else _progress.startChris();
  if(state==1)_progress.inventory.add(71);
  if(state>=2 && state<=5)_progress.campaign.set(0,70);
  if(state>=3 && state<=5)_progress.campaign.set(0,74);
  if(state>=4 && state<=5){_progress.campaign.set(0,71);_progress.campaign.set(1,75);_progress.campaign.set(3,134);}
  if(state==5){_progress.campaign.set(0,2);_progress.campaign.set(0,75);}
  const uint variant=state<2 || state==6 ? 0:state==2 ? 1:2;
  if(!loadRoom(1,15,&musicSpawn,1,0) || !_sound->verifyPianoRoomMusic(variant,_status))return fail("Piano entry music does not follow original lesson/practice/readiness state");
  if(state!=3){
   if(!saveProgress(musicSave) || !loadProgress(musicSave) || !_sound->verifyPianoRoomMusic(variant,_status))return fail("Piano music stage changed after disk reload");
  }
  if(!_sound->enterRoom(1,3,_status) || !_sound->enterRoom(1,15,_status) || !_sound->verifyPianoRoomMusic(0,_status))return fail("Generic piano entry restarted scripted profile0");
 }
 for(uint copy=0;copy<2;++copy)_system->getSavefileManager()->removeSavefile(Common::String(musicSave)+(copy ? "-b.sav":"-a.sav"));
 _progress=previous;if(!loadRoom(stage,room,&feet,cut,yaw,&previous))return false;_campaignRandom=random;
 debug("HD piano music stages: PASS seven real entries: Chris/Jill first visits and unused score stay quiet; practicing sg11, ready/completed sg2b finite original stream; six disk restores, corridor retirement/reentry and no profile0 cue-table start");
 if(ConfMan.hasKey("hd_verify_piano_music_only") && ConfMan.getBool("hd_verify_piano_music_only")){_showInfo=info;return true;}

	uint walked=0;
	const auto approach=[&](const Math::Vector3d &target,int event)->bool{
		const float grid=16;const Math::Vector3d origin=_playerPosition;
		const int x0=int(floorf((_collisionMesh.minimum.x()-origin.x())/grid)),z0=int(floorf((_collisionMesh.minimum.z()-origin.z())/grid));
		const int width=int(ceilf((_collisionMesh.maximum.x()-origin.x())/grid))-x0+1,height=int(ceilf((_collisionMesh.maximum.z()-origin.z())/grid))-z0+1;
		if(width<=0 || height<=0 || uint64(width)*height>65536)return false;
		struct Cell{int parent=-2;Math::Vector3d feet;};Common::Array<Cell> cells;cells.resize(width*height);Common::Array<uint> queue;
		const uint start=(-z0)*width-x0;cells[start].parent=-1;cells[start].feet=origin;queue.push_back(start);int goal=-1;
		const int dx[]={1,-1,0,0,1,1,-1,-1},dz[]={0,0,1,-1,1,-1,1,-1};
		for(uint at=0;at<queue.size();++at){const uint id=queue[at];const Math::Vector3d position=cells[id].feet;Math::Vector3d relative=target-position;relative.y()=0;
			if((event<0 ? relative.length()<12 : relative.length()<100 && canReachEvent(_events[event],position,atan2f(target.x()-position.x(),target.z()-position.z())))){goal=id;break;}
			for(uint d=0;d<8;++d){const int x=int(id%width)+dx[d],z=int(id/width)+dz[d];if(x<0 || x>=width || z<0 || z>=height)continue;const uint next=z*width+x;if(cells[next].parent!=-2)continue;
				const Math::Vector3d delta(dx[d]*grid,0,dz[d]*grid);Math::Vector3d point=position;if(!moveInRoom(_collisionMesh,point,delta) || fabsf(point.x()-position.x()-delta.x())>.5f || fabsf(point.z()-position.z()-delta.z())>.5f)continue;
				cells[next].parent=id;cells[next].feet=point;queue.push_back(next);}
		}
		if(goal<0)return false;Common::Array<uint> path;for(int id=goal;cells[id].parent>=0;id=cells[id].parent)path.push_back(id);
		for(int p=int(path.size())-1;p>=0;--p){const Math::Vector3d point=cells[path[p]].feet;uint steps=0;while((point-_playerPosition).length()>3 && steps++<50){const Math::Vector3d delta=point-_playerPosition;_playerYaw=atan2f(delta.x(),delta.z());_keys[0]=true;updatePlayer(16);_keys[0]=false;++walked;}if((point-_playerPosition).length()>3)return false;}
		_playerYaw=atan2f(target.x()-_playerPosition.x(),target.z()-_playerPosition.z());return true;
	};
	const auto enter=[&](uint targetRoom)->bool{
		for(uint i=0;i<_doors.size();++i){if(!_doors[i].enabled || _doors[i].stage!=1 || _doors[i].room!=targetRoom)continue;const RoomDoor door=_doors[i];
			float lowX=1e9f,highX=-1e9f,lowZ=1e9f,highZ=-1e9f;for(const Math::Vector2d &p:door.polygon){lowX=MIN(lowX,p.getX());highX=MAX(highX,p.getX());lowZ=MIN(lowZ,p.getY());highZ=MAX(highZ,p.getY());}
			const int first=door.height ? door.floor : int(floorf(_collisionMesh.minimum.y()/50)),end=door.height ? door.floor+door.height : int(ceilf(_collisionMesh.maximum.y()/50))+1;
			for(int band=first;band<end;++band)for(float x=lowX-30;x<highX+30;x+=10)for(float z=lowZ-30;z<highZ+30;z+=10){float y;if(!floorHeight(_collisionMesh,x,z,band*50+2,40,40,y))continue;
				Math::Vector3d point(x,y,z);moveInRoom(_collisionMesh,point,Math::Vector3d());for(uint angle=0;angle<16;++angle){const float heading=angle*float(M_PI/8);if(facingDoor(_doors,point,heading)!=int(i))continue;
					_playerPosition=point;_playerYaw=heading;useDoor();for(uint page=0;page<64 && !_dialogPages.empty();++page)closeDialog(false);if(_room!=targetRoom)useDoor();return _stage==1 && _room==targetRoom;}
			}
		}return false;
	};
	const Common::Path game=ConfMan.getPath("path");
	for(uint answer=0;answer<2;++answer){
		// Explicit owned-score/Armor fixture. World music acquisition and the
		// earning route for the Armor Key have their separate gameplay replays.
		_progress.startChris();_progress.inventory.add(71);_progress.inventory.addKey(46,7);_progress.campaign.set(0,98,answer!=0);
		const Math::Vector3d spawn(47.470001f,0,345.582214f);
		if(!loadRoom(1,15,&spawn,1,0) || !_piano.loaded || !_storyActors.empty() || !approach(Math::Vector3d(-100,0,100),3))return fail("Cannot collision-walk from the original door to the score-use area");
		_inventoryOpen=true;_inventorySelection=0;while(_inventorySelection<_progress.inventory.capacity && _progress.inventory.slots[_inventorySelection].item!=71)++_inventorySelection;
		const ProgressState before=_progress;
		_focusPaused=true;if(usePianoScore(71,true,true))return fail("Focus loss permitted a score use");_focusPaused=false;
		const float heading=_playerYaw;_playerYaw+=float(M_PI);if(usePianoScore(71,true,true))return fail("Wrong-facing piano use consumed the score");_playerYaw=heading;
		ConfMan.setPath("path",game.join("missing-piano-assets"));const bool failed=usePianoScore(71,true,true);ConfMan.setPath("path",game);
		if(failed || !_progress.inventory.count(71) || _progress.campaign.get(0,70))return fail("Missing lesson assets consumed the complete score or story state");
		if(!usePianoScore(71,true,answer==0,answer!=0) || !_progress.campaign.get(0,70) || _progress.inventory.count(71) || _progress.campaign.get(0,74) ||
		   _storyActors.size()!=1 || _storyActors[0].motion!=2 || _piano.declined!=bool(answer==0) || _progress.health!=before.health)return fail("Original lesson choice did not consume the score and hand off to practicing Rebecca");
		if(!_sound->verifyPianoRoomMusic(1,_status))return fail("Lesson handoff did not select the practicing piano stream");
		if(!capture(answer ? "piano-lesson-accepted.png" : "piano-lesson-declined.png"))return false;
		const float frame=_storyActors[0].frame;_inventoryOpen=true;updateRichard(100);_inventoryOpen=false;_focusPaused=true;updateRichard(100);_focusPaused=false;updateRichard(0);
		if(_storyActors[0].frame!=frame)return fail("Practicing NPC advanced during focus/modal/zero-time pause");
		for(uint i=0;i<100;++i)updateRichard(100);
		if(!loadBackground(6) || !capture(answer ? "piano-practicing-rebecca.png" : "piano-practicing-rebecca-declined.png"))return false;
		if(_progress.campaign.get(0,74) || _progress.campaign.get(0,71))return fail("A guessed timer completed piano practice inside the room");
		if(!approach(Math::Vector3d(47,0,333),-1))return fail("Cannot walk from the piano handoff to its original exit");_playerYaw=0;useDoor();
		if(_stage!=1 || _room!=3 || !enter(5))return fail("Original piano/dining exit route failed");
		int fireplace=-1;Math::Vector3d emblemTarget;
		for(uint i=0;i<_events.size();++i)if(_events[i].type==9 && _events[i].number==2){fireplace=i;for(const Math::Vector2d &p:_events[i].polygon)emblemTarget+=Math::Vector3d(p.getX(),0,p.getY());emblemTarget/=_events[i].polygon.size();break;}
		if(fireplace<0 || !approach(emblemTarget,fireplace))return fail("Cannot collision-walk to the original dining-room Wood Emblem");
		interact();for(uint page=0;page<64 && !_dialogPages.empty();++page)closeDialog(true);
		if(!_progress.inventory.count(69) || !enter(6) || _progress.campaign.get(0,74))return fail("Actual Wood Emblem pickup/hall arrival failed or completed practice early");
		updateRichard(33);if(!_progress.campaign.get(0,74) || _progress.campaign.get(0,71))return fail("Original entrance-hall visit gate did not ready practice completion");
		const char *prefix="hd-piano-gameplay-verify";
		if(!saveProgress(prefix) || !loadProgress(prefix) || !_progress.campaign.get(0,70) || !_progress.campaign.get(0,74) || _progress.inventory.count(71))return fail("Lesson/visit/consumed-score state did not survive disk reload");
		for(uint i=0;i<2;++i)_system->getSavefileManager()->removeSavefile(Common::String(prefix)+(i ? "-b.sav" : "-a.sav"));
		if(!enter(5) || !enter(3) || !enter(15) || !pianoBusy() || _storyActors.size()!=1 || _storyActors[0].motion!=3)return fail("Actual return door did not prepare original automatic completion and Rebecca3");
		if(updatePlayer(100) || saveProgress(prefix))return fail("Completion APP15 ownership permitted movement or saving");
		_focusPaused=true;if(beginPianoCompletion(true,true))return fail("Focus loss permitted completion");_focusPaused=false;
		ConfMan.setPath("path",game.join("missing-piano-completion"));const bool complete=beginPianoCompletion(true,true);ConfMan.setPath("path",game);
		if(complete || _progress.campaign.get(0,71) || _progress.campaign.get(1,75) || !pianoBusy())return fail("Failed completion assets published passage/story flags");
		if(!beginPianoCompletion(true,answer==0) || pianoBusy() || !_piano.passageOpen || !_progress.campaign.get(0,71) || !_progress.campaign.get(1,75) || _storyActors[0].motion!=3)return fail("Original completion scene did not open the secret passage");
		if(!capture(answer ? "piano-completion.png" : "piano-completion-skipped.png") || !approach(Math::Vector3d(-290,0,-510),-1))return fail("The completed passage is not collision-walkable");
		if(!saveProgress(prefix) || !loadProgress(prefix) || !_piano.passageOpen || pianoBusy() || _progress.inventory.count(71))return fail("Open passage did not survive actual disk reload");
		if(!approach(Math::Vector3d(-292.899994f,0,-580),0))return fail("Cannot collision-walk within the original Emblem interaction reach");
		const Math::Vector3d contact=_playerPosition;const float headingAtEmblem=_playerYaw;
		interact();if(_pendingPianoEmblem!=70)return fail("Original Gold Emblem pickup prompt is absent");closeDialog(false);
		if(_progress.inventory.count(70) || _progress.campaign.get(3,135) || pianoBusy())return fail("Cancelled Gold Emblem pickup changed state");
		const Inventory bag=_progress.inventory;while(_progress.inventory.add(44)){}interact();closeDialog(true);_progress.inventory=bag;
		if(_progress.inventory.count(70) || _progress.campaign.get(3,135) || pianoBusy())return fail("Full bag consumed the Gold Emblem");
		interact();_playerPosition=spawn;closeDialog(true);_playerPosition=contact;_playerYaw=headingAtEmblem;
		if(_progress.inventory.count(70) || _progress.campaign.get(3,135))return fail("Stale remote confirmation took the Gold Emblem");
		interact();closeDialog(true);
		if(!_progress.inventory.count(70) || !_progress.campaign.get(0,73) || !_progress.campaign.get(3,135) || _piano.gateMotion.direction!=-1)return fail("Actual Gold Emblem take did not start the original closing gate");
		const float gateHeight=_piano.gatePosition.y();_focusPaused=true;updatePianoGate(100);_focusPaused=false;_inventoryOpen=true;updatePianoGate(100);_inventoryOpen=false;updatePianoGate(0);
		if(_piano.gatePosition.y()!=gateHeight || saveProgress(prefix) || updatePlayer(100))return fail("Moving gate did not freeze for pause or retain input/save ownership");
		for(uint i=0;i<100 && pianoBusy();++i)updatePianoGate(100);
		if(pianoBusy() || !_piano.gateClosed || _piano.gatePosition.y()!=0 || !capture("piano-gold-taken-gate-closed.png"))return fail("Original gate did not lower and restore auxiliary5");
		if(approach(Math::Vector3d(-310,0,-68),-1))return fail("Closed original gate allows escaping without an Emblem replacement");
		if(!saveProgress(prefix) || !loadProgress(prefix) || !_piano.gateClosed || _piano.gatePosition.y()!=0 || !_progress.inventory.count(70))return fail("Closed gate/held Gold Emblem did not survive actual disk reload");
		_inventoryOpen=true;_inventorySelection=0;while(_inventorySelection<_progress.inventory.capacity && _progress.inventory.slots[_inventorySelection].item!=69)++_inventorySelection;
		useInventoryItem();if(_inventoryOpen || _progress.inventory.count(69) || pianoEmblem(_progress)!=69 || _piano.gateMotion.direction!=1)return fail("Actual inventory Wood Emblem use did not begin original replacement/raise");
		for(uint i=0;i<14;++i)updatePianoGate(100);
		if(_piano.gatePosition.y()!=0 || !_piano.gateClosed)return fail("The gate moved before its original forty-unit insertion wait");
		for(uint i=0;i<100 && pianoBusy();++i)updatePianoGate(100);
		if(pianoBusy() || _piano.gateClosed || _piano.gatePosition.y()!=239.5f || !_progress.inventory.count(70) || pianoEmblem(_progress)!=69 || !capture("piano-wood-replacement-gate-open.png"))return fail("Wood replacement did not raise the original gate while retaining Gold");
		if(!saveProgress(prefix) || !loadProgress(prefix) || _piano.gateClosed || pianoEmblem(_progress)!=69 || !_progress.inventory.count(70) || !approach(Math::Vector3d(-310,0,-68),-1) || !approach(Math::Vector3d(47,0,333),-1))return fail("Wood placement/open gate conservation or collision-walked escape failed");
		_playerYaw=0;useDoor();if(_room!=3 || !_progress.campaign.get(0,75) || !enter(5) || !enter(6))return fail("Leaving with the acquired Gold Emblem did not set the original departure flag");
		updateRichard(33);if(!_progress.campaign.get(0,2) || !_progress.inventory.count(70))return fail("Original hall story gate did not retain Gold and finish Rebecca's piano visit");

		for(uint i=0;i<2;++i)_system->getSavefileManager()->removeSavefile(Common::String(prefix)+(i ? "-b.sav" : "-a.sav"));
	}
	_progress=previous;if(!loadRoom(stage,room,&feet,cut,yaw,&previous))return false;_campaignRandom=random;_showInfo=info;
	debug("HD piano gameplay: PASS: %u real collision steps, complete-score use, both original lesson variants/choices and skip fallback, original practicing NPC/score display, no timer completion, real door route/hall gate, consumed-score disk reload, original completion scene/skip, paired screen/depth remap, passage collision walk, pause/asset-failure conservation and open-state save reload; original Wood acquisition, Gold take/cancel/full/stale, lowering/aux5 collision and saved confinement, actual Wood replacement, source40-unit wait/raise, collision escape with Gold and source departure gate",walked);return true;
}
} }
