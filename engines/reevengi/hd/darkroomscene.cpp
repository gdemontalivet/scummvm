/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/debug.h"
#include "common/system.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::updateDarkRoomAlcove(uint32 elapsed) {
	// Source event102 waits for the player view, not an invented proximity
	// radius. Shelf/cupboard reload profiles are owned by the initializer.
	if (!elapsed || _customRoom || _stage!=2 || _room!=15 || !_darkRoom.loaded || _paused || _focusPaused ||
	    !_progress.health || _capture.active() || darkRoomBusy() || !_darkRoom.alcovePending || (_cameraIndex!=2 && _cameraIndex!=5)) return false;
	for (const EnemyActor &actor:_enemies.actors) if (actor.persistentId==135) return false;
	EnemyScene next; CampaignRandom random=_campaignRandom;
	if (!prepareEnemies(2,15,_enemySpawns,_progress,next,random,16) || next.actors.size()!=1 ||
	    next.models.size()!=1 || next.actors[0].persistentId!=135 || _enemies.actors.size()>=8) return false;
	// Append transactionally: event102 must not evict another scene actor or
	// consume the campaign random stream if asset preparation fails.
	next.actors[0].model=_enemies.models.size();
	_enemies.models.push_back(next.models[0]); _enemies.actors.push_back(next.actors[0]); _campaignRandom=random;
	_darkRoom.alcovePending=false;
	debug("HD dark-room enemy: event102 cut%u, source12 em12/global135, idle0 and original walk6/106; no cupboard flag granted",_cameraIndex);
	return true;
}

bool ProbeEngine::rebuildDarkRoomCollision() {
	if(_customRoom || _stage!=2 || _room!=15 || !_darkRoom.loaded || _darkRoom.baseCollision.vertices.empty())return false;
	return buildDarkRoomCollision(_darkRoom,_collisionMesh);
}
void ProbeEngine::cancelShelfPush() {
	if(!_armory.pushing.active() && !_corridor.pushing.active() && !_artRoom.pushing.active() && !_darkRoom.pushing.active() && !_piano.pushing.active() && !_diningStatue.pushing.active())return;
	_armory.pushing=ShelfPushState();_armory.selected=-1;_corridor.pushing=ShelfPushState();_corridor.selected=-1;_artRoom.pushing=ShelfPushState();_diningStatue.pushing=ShelfPushState();_darkRoom.pushing=ShelfPushState();_piano.pushing=ShelfPushState();_motionIndex=0;_motionFrame=0;_animate=true;
	if(_sound)_sound->stopShelfCue();
}
bool ProbeEngine::updatePlayerShelf(uint32 elapsed,bool &changed) {
 if(!_customRoom && _stage==2 && _room==5)return updatePlayerArmoryKnight(elapsed,changed);
 if(!_customRoom && _stage==1 && _room==8)return updatePlayerCorridorCabinet(elapsed,changed);
 if(!_customRoom && _stage==1 && _room==7)return updatePlayerArtLadder(elapsed,changed);
 if(!_customRoom && _stage==2 && _room==2)return updatePlayerDiningStatue(elapsed,changed);
	if(!_customRoom && _stage==1 && _room==15)return updatePlayerPianoShelf(elapsed,changed);
	if(_customRoom || _stage!=2 || _room!=15 || !_darkRoom.loaded || _darkRoom.shelfLocked)return false;
	ShelfPushState &state=_darkRoom.pushing;
	if(_paused)return state.active();
	if(_knifeInput.ready || _knife.phase!=KnifeState::kLowered || _handgun.phase!=HandgunState::kLowered){cancelShelfPush();state.dwell=0;return false;}
	const bool wasActive=state.active();
	const bool held=_keys[0] && !_keys[1];
	float remaining=MIN<uint32>(elapsed,100)*0.03f;bool handled=wasActive;
	while(remaining>0.00001f){
		const float units=MIN(remaining,1.0f);remaining-=units;
		const uint contact=darkShelfContact(_darkRoom.shelfPosition,_playerPosition,_playerYaw);
		ShelfPushState next=state;Math::Vector3d delta;
		const bool eligible=held && !_keys[2] && !_keys[3] && !_keys[4] && !_keys[5];
		if(!advanceShelfPush(next,units,eligible,contact,false,delta))break;
		if(!state.active() && !next.active()){state=next;continue;}
		handled=true;
		// Source collision probes have different actor/query masks from the
		// static SBC. This adapter keeps the authored shelf axis and the two
		// recovered endpoint profiles, and uses native capsule queries for Chris.
		Math::Vector3d shelf=_darkRoom.shelfPosition+delta;
		if(shelf.z()>19.838001251220703125f){shelf.z()=19.838001251220703125f;delta=shelf-_darkRoom.shelfPosition;}
		const ShelfBody body;const Math::Vector3d center=shelf+body.center;
		bool blocked=false;
		for(const EnemyActor &actor:_enemies.actors)if(actor.health && int(actor.position.y()*0.02f+0.125f)==int(shelf.y()*0.02f+0.125f) &&
		   fabsf(actor.position.x()-center.x())<body.halfX+30 && fabsf(actor.position.z()-center.z())<body.halfZ+30)blocked=true;
		Math::Vector3d target=_playerPosition;
		if(next.active()){
			// Original6a3cb0 uses the r20f X-centre correction(-4), a30-unit
			// planar margin and a one-unit lateral correction outside its band.
			const float x=center.x()-4;
			if(fabsf(target.x()-x)>1.100000023841858f){
				if((x-body.halfX)+30<=target.x()){if(x+body.halfX-30<target.x())target.x()-=units;}
				else target.x()+=units;
			}
			target.z()=center.z()+(next.direction==2 ? body.halfZ+30 : -body.halfZ-30);
		}
		Math::Vector3d feet=_playerPosition;moveInRoom(_darkRoom.baseCollision,feet,target-_playerPosition);
		if((feet-target).length()>2)blocked=true;
		if(blocked){cancelShelfPush();state.dwell=0;changed=true;break;}
		const bool cue=next.phase==3 && (state.phase==2 || next.frame<state.frame);
		const bool stop=state.active() && (!next.active() || (next.phase==5 && state.phase!=5));
		_darkRoom.shelfPosition=shelf;_playerPosition=feet;state=next;
		if(!rebuildDarkRoomCollision())return handled;
		if(_darkRoom.shelfPosition.z()<=-60){
			_darkRoom.shelfLocked=true;_progress.campaign.set(1,33);cancelShelfPush();
			debug("HD dark-room: shelf reached source Z<=-60, bank1/33 set; original reload Z=-63");
		}else if(state.active()){
			const float heading=state.direction==2 ? float(M_PI) : 0;
			float angle=fmodf(heading-_playerYaw+float(3*M_PI),float(2*M_PI))-float(M_PI);
			_playerYaw+=CLIP(angle,-0.104719758f*units,0.104719758f*units);
			_motionIndex=state.motion;_motionFrame=state.frame;_animate=true;
		}else{_motionIndex=0;_motionFrame=0;}
		if(_sound && stop)_sound->stopShelfCue();if(_sound && cue && !_darkRoom.shelfLocked)_sound->shelfCue();
		changed=true;
		if(_darkRoom.shelfLocked || (wasActive && !state.active()))break;
	}
	if(handled){updatePose();if(_automaticCamera){const uint cut=selectCamera(_cameraRegions,_playerPosition,_cameraIndex);if(cut!=_cameraIndex)loadBackground(cut);}}
	return handled;
}
void ProbeEngine::usePersonalItem() {
	if(!_inventoryOpen || _examineOpen || _filesOpen || !_dialogPages.empty() || _focusPaused || _paused ||
	   !_progress.health || _playerDamage.reaction>=0 || graveyardOpening() || armorBusy() || darkRoomBusy())return;
	_combineSource=-1;
	_inventoryNotice="This personal item cannot be used here.";
	if(useFireplaceLighter(_progress.personalItem))return;
	if(useResidenceRoomsItem(_progress.personalItem))return;
	useDarkRoomLighter(_progress.personalItem);
}
bool ProbeEngine::useDarkRoomLighter(uint item) {
	if(_customRoom || _stage!=2 || _room!=15 || !_darkRoom.loaded || item!=77)return false;
	if(_darkRoom.lighting.lit || _events.empty() || !canReachEvent(_events[0],_playerPosition,_playerYaw))return true;
	if(_knife.phase!=KnifeState::kLowered || _handgun.phase!=HandgunState::kLowered)return true;
	// Decode both sets before starting: failed preflight must not light the
	// room, spend ownership or leave exploration pointing at another view.
	const DarkRoomLighting previous=_darkRoom.lighting;const uint cut=_cameraIndex;
	Common::Array<RoomEvent> events=_events;
	if(!configureDarkRoomEvents(events,true,_status)){_inventoryNotice=_status;return true;}
	_darkRoom.lighting.lit=true;bool ready=true;
	for(uint view=0;view<6 && ready;++view)ready=loadBackground(view);
	const Common::String failure=_status;_darkRoom.lighting=previous;
	if(!loadBackground(cut) || !ready){_inventoryNotice=ready ? _status : failure;return true;}
	if(!beginDarkRoomLighting(_darkRoom.lighting))return true;
	if(_sound)_sound->lighterCue();
	_inventoryOpen=false;_inventoryNotice.clear();memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();_handgunReload=false;_running=false;
	debug("HD dark-room: personal lighter accepted at original AEV0; source15/10-unit lighting sequence started");
	return true;
}
bool ProbeEngine::updateDarkRoom(uint32 elapsed) {
	if(_customRoom || _stage!=2 || _room!=15 || !_darkRoom.loaded || _focusPaused || _paused || !_roomMode || _inventoryOpen || _boxOpen || _examineOpen || _filesOpen ||
	   !_dialogPages.empty() || _saveMenuMode!=kSaveMenuNone || _doorTransition.active())return false;
	if(!darkRoomBusy())return updateDarkRoomCupboard(elapsed);
	DarkRoomLighting next=_darkRoom.lighting;bool switchViews=false;
	if(!advanceDarkRoomLighting(next,MIN<uint32>(elapsed,100)*0.03f,switchViews))return false;
	if(switchViews){
		Common::Array<RoomEvent> events=_events;
		if(!configureDarkRoomEvents(events,true,_status))return false;
		const DarkRoomLighting before=_darkRoom.lighting;_darkRoom.lighting=next;
		if(!loadBackground(_cameraIndex)){_darkRoom.lighting=before;return false;}
		_events=events;_progress.campaign.set(1,32);
		debug("HD dark-room: original background/depth pairs restored, AEV0/9 disabled, AEV1/4 enabled, RoomMes5/7 switched; bank1/32 saved");
	}
	_darkRoom.lighting=next;
	if(!next.busy() && next.lit && !_progress.campaign.get(1,39) && !_progress.campaign.get(2,134))_darkRoom.cupboardPending=true;
	return elapsed!=0;
}
bool ProbeEngine::updateDarkRoomCupboard(uint32 elapsed) {
	if(!elapsed || !_progress.health || _capture.active())return false;
	DarkRoomScene &scene=_darkRoom;
	if(scene.cupboardPending){
		if(_playerDamage.reaction>=0 || _darkRoom.pushing.active() || _enemies.actors.size()>=8 || _doors.empty())return false;
		for(const EnemyActor &a:_enemies.actors)if(a.persistentId==134)return false;
		EnemyScene added;CampaignRandom random=_campaignRandom;
		if(!prepareEnemies(2,15,_enemySpawns,_progress,added,random,18) || added.actors.size()!=1 || added.models.size()!=1 ||
		   added.actors[0].persistentId!=134 || added.actors[0].source!=14)return false;
		CupboardState control;control.flags=added.actors[0].activationFlags;Math::Vector3d delta;
		if(!advanceCupboardActor(control,added.actors[0],added.models[0],elapsed,delta) ||
		   !poseEnemy(added.models[0],added.actors[0],_status) || (_sound && !_sound->prepareRoomCue(33,_status)))return false;
		DarkRoomScene next=scene;next.cupboardCollision=false;SceneMesh collision;
		if(!buildDarkRoomCollision(next,collision))return false;
		added.actors[0].model=_enemies.models.size();_enemies.models.push_back(added.models[0]);_enemies.actors.push_back(added.actors[0]);
		_campaignRandom=random;_collisionMesh=collision;scene.cupboardCollision=false;scene.cupboardPending=false;scene.cupboardEmerging=true;
		scene.cupboardPhase=1;scene.cupboardControl=control;_doors[0].enabled=false;_progress.campaign.set(1,39);
		debug("HD dark-room cupboard: event103/104, original pattern18/source14/global134 appended, ADR0 disabled and auxiliarySBC3 removed; bank1/39 committed after preflight");
		return true;
	}
	if(scene.cupboardPhase==1){
		scene.cupboardControl.flags|=0x100;scene.cupboardPhase=2;scene.cupboardFrame=0;
		if(_sound)_sound->roomCue(33);
		debug("HD dark-room cupboard: original release100, ido105 clip0/%u frames and room-bank1 cue33",scene.cupboardMotions[0].frames);
		return true;
	}
	if(scene.cupboardPhase==2){
		const float frame=MIN(float(scene.cupboardMotions[0].frames-1),scene.cupboardFrame+MIN<uint32>(elapsed,100)*.03f);
		Common::Array<Math::Vector3d> pose;
		if(!posePlayerWithNormals(scene.cupboard.mesh,scene.cupboard.bones,&scene.cupboardMotions[0],frame,pose,scene.cupboardNormals,_status))return false;
		if(frame>=scene.cupboardMotions[0].frames-1){
			DarkRoomScene next=scene;next.cupboardCollision=true;SceneMesh collision;
			if(!buildDarkRoomCollision(next,collision))return false;
			_collisionMesh=collision;scene.cupboardCollision=true;scene.cupboardPhase=0;_doors[0].enabled=true;
			debug("HD dark-room cupboard: object motion complete, auxiliarySBC3 and ADR0 restored");
		}
		scene.cupboardFrame=frame;scene.cupboardPose=pose;return true;
	}
	return false;
}
void ProbeEngine::drawDarkRoom(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash) {
	if(_customRoom || _stage!=2 || _room!=15 || !_darkRoom.loaded)return;
	const DarkRoomScene &scene=_darkRoom;
	drawPlayer(screen,scene.shelf.mesh,projection,scene.shelfPosition,0,depth,&scene.shelf.materials,&scene.shelf.textures,&scene.shelfPose,&flash);
	drawPlayer(screen,scene.cupboard.mesh,projection,scene.cupboardPosition,0,depth,&scene.cupboard.materials,&scene.cupboard.textures,&scene.cupboardPose,&flash,scene.cupboardNormals.empty() ? nullptr : &scene.cupboardNormals);
}
} }
