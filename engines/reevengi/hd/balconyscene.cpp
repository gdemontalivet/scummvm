/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "common/debug.h"
#include "common/system.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::prepareBalconyDogs(const EnemySpawns &spawns,const ProgressState &progress,EnemyScene &scene,CampaignRandom &random,bool released) {
	EnemyScene parsed; CampaignRandom rng=random;
	for (uint pattern:{9U,12U}) {
		EnemyScene part;
		if (!prepareEnemies(2,3,spawns,progress,part,rng,pattern)) return false;
		const uint offset=parsed.models.size();
		for (const EnemyModel &model:part.models) parsed.models.push_back(model);
		for (EnemyActor actor:part.actors) { actor.model+=offset; actor.dog.released=released || actor.persistentId==398; parsed.actors.push_back(actor); }
	}
	scene=parsed; random=rng; return true;
}
bool ProbeEngine::restoreCollarDrop(const ProgressState &progress,Common::Array<RoomEvent> &events,Common::Array<RoomPickup> &pickups) {
	if (events.empty() || pickups.size()!=1 || pickups[0].item!=24) { _status="Missing original balcony Collar binding"; return false; }
	if (!progress.campaign.get(1,112) || progress.campaign.get(3,215)) return true;
	if (!progress.collarDrop.present || progress.collarDrop.stage!=2 || progress.collarDrop.room!=3) {
		_status="The released Collar has no saved room position"; return false;
	}
	RoomEvent &area=events[0]; const Math::Vector3d &position=progress.collarDrop.position;
	area.enabled=true; area.areaType=1; area.height=0; area.polygon.clear();
	for (const Math::Vector2d &offset:{Math::Vector2d(-100,-100),Math::Vector2d(-100,100),Math::Vector2d(100,100),Math::Vector2d(100,-100)})
		area.polygon.push_back(Math::Vector2d(position.x()+offset.getX(),position.z()+offset.getY()));
	pickups[0].position=position; pickups[0].yaw=progress.collarDrop.yaw;
	return true;
}
bool ProbeEngine::useDogWhistle() {
	if (_stage!=2 || _room!=3 || !_inventoryOpen || !_progress.health || _playerDamage.reaction>=0 || !_progress.inventory.count(96)) return false;
	bool inside=false;
	for (const RoomEvent &event:_events) if (event.type==11 && event.number==96 && insideAutomaticEvent(event,_playerPosition)) inside=true;
	if (!inside || _progress.campaign.get(1,337) || _progress.campaign.get(1,112) || _progress.campaign.get(3,69) || _progress.campaign.get(3,341)) return false;
	if (!_progress.campaign.get(1,111)) {
		const GameMessage *message=findMessageById(_roomMessages,2);
		if (message && showMessage(message->text)) _inventoryOpen=false;
		return true;
	}
	EnemyScene dogs; CampaignRandom rng=_campaignRandom; ProgressState next=_progress;
	next.campaign.set(1,337);
	if (!prepareBalconyDogs(_enemySpawns,next,dogs,rng,false)) { _inventoryNotice=_status; return true; }
	Common::Array<RoomEvent> events=_events;
	if (events.size()<20) { _inventoryNotice="The whistle's original room regions are missing."; return true; }
	// Original 4f2020 transfers only area metadata; operation/callback IDs
	// remain those of destinations18/19. Registration does not run callbacks.
	for (uint i=0;i<2;++i) {
		RoomEvent &destination=events[18+i]; const RoomEvent source=events[i];
		destination.enabled=true; destination.areaType=18; destination.height=source.height; destination.floor=source.floor; destination.polygon=source.polygon;
		events[i].enabled=false;
	}
	events[8].enabled=false;
	_enemies=dogs; _events=events; _campaignRandom=rng; _progress=next; _whistleClock=0;
	_inventoryOpen=false; _examineOpen=false; memset(_keys,0,sizeof(_keys)); _knifeInput=KnifeInput(); _running=false;
	if (_sound) _sound->roomCue(26); // Source initial room-bank1/cue26.
	_notice="You blew the Dog Whistle."; _noticeUntil=_system->getMillis()+3000;
	debug("HD balcony whistle: source EMS9/12, %u dogs, identities395/398, retained whistle, bank1/337; source area transfers0->18 and1->19",_enemies.actors.size());
	return true;
}
bool ProbeEngine::updateBalcony(uint32 elapsed) {
	if (_stage!=2 || _room!=3 || !elapsed || _paused || !_progress.health) return false;
	bool changed=false;
	if (_whistleClock>=0) {
		_whistleClock+=MIN<uint32>(elapsed,100)*0.03f;
		if (_whistleClock>=45) { for (EnemyActor &actor:_enemies.actors) if (actor.dog.active) actor.dog.released=true; _whistleClock=-1; }
		changed=true;
	}
	if (_progress.campaign.get(1,112) || !_progress.campaign.get(1,337)) return changed;
	const EnemyActor *collar=nullptr;
	for (const EnemyActor &actor:_enemies.actors) if (actor.dog.active && actor.persistentId==395) collar=&actor;
	if (collar ? collar->health!=0 : !_progress.campaign.get(2,395)) return changed;
	ProgressState next=_progress; CollarDrop drop; drop.present=true; drop.stage=2; drop.room=3; drop.position=collar ? collar->position : _playerPosition; drop.yaw=collar ? collar->yaw : 0;
	const Math::Vector3d origin=drop.position;
	// Native SBC projection stands in for the original radius30 scene query.
	// Source AEV129..136 edge corrections keep the item on the balcony.
	moveInRoom(_collisionMesh,drop.position,Math::Vector3d());
	for (const RoomEvent &event:_events) if (event.enabled && event.type==1 && event.number>=129 && event.number<=136 &&
	    insidePolygon(event.polygon,origin.x(),origin.z())) {
		switch(event.number) {
		case 129: drop.position.z()=-742; break; case 130: drop.position.z()=-422.3f; break; case 131: drop.position.z()=-93; break;
		case 132: drop.position.x()=-1914.8f; break; case 133: drop.position.x()=-1533.2f; break; case 134: drop.position.z()=484.8f; break;
		case 135: drop.position.x()=-1175; break; case 136: drop.position.x()=-180.9f; break;
		}
		break;
	}
	float floor;
	if (!floorHeight(_collisionMesh,drop.position.x(),drop.position.z(),drop.position.y(),40,200,floor)) return changed;
	drop.position.y()=floor+5;
	next.collarDrop=drop; next.campaign.set(1,114); next.campaign.set(1,112);
	Common::Array<RoomEvent> events=_events; Common::Array<RoomPickup> pickups=_pickups;
	if (!restoreCollarDrop(next,events,pickups)) return changed;
	_progress=next; _events=events; _pickups=pickups;
	debug("HD balcony Collar: original enemy395 death handoff, stored room pose (%.3f,%.3f,%.3f), AEV0 square, bank1/112+114; item24 still uncollected",drop.position.x(),drop.position.y(),drop.position.z());
	return true;
}

bool ProbeEngine::checkDogGraze(EnemyActor &actor,CampaignRandom &random) {
	if (!dogAttackAllowed(_dogGraze,_playerDamage) || _capture.active() || !_progress.health || _playerDamage.reaction>=0 || _playerDamage.invulnerability!=0 || actor.model>=_enemies.models.size()) return false;
	uint reaction;
	if (!dogGrazeContact(_enemies.models[actor.model],actor,_playerPosition,_playerYaw,reaction) ||
	    !roomSegmentClear(_collisionMesh,actor.position+Math::Vector3d(0,50,0),_playerPosition+Math::Vector3d(0,90,0))) return false;
	const uint motion=damageMotion(reaction);
	if (motion>=_motions.size() || !_motions[motion].frames || !queueDogGraze(_dogGraze,_progress,_playerDamage,reaction,random)) return false;
	actor.dog.contactDone=true; actor.dog.substate=4;actor.dog.entered=false;
	debug("HD dog graze: source actor%u state7 frame%.3f, queued80 and reaction%u; health unchanged%u",actor.persistentId,actor.frame,reaction,_progress.health);
	return true;
}
bool ProbeEngine::updateDogGraze() {
	if (!_dogGraze.pending) return false;
	ProgressState progress=_progress; PlayerDamageState damage=_playerDamage; DogGraze queue=_dogGraze; CampaignRandom random=_campaignRandom;
	if (!applyDogGraze(queue,progress,damage,random)) return false;
	const uint motion=damageMotion(damage.reaction);
	if (motion>=_motions.size() || !_motions[motion].frames) return false;
	Common::Array<Math::Vector3d> pose; Common::Array<Math::Matrix4> bones;
	if (!posePlayer(_playerMesh,_bones,&_motions[motion],0,pose,_status,false,&bones)) return false;
	const uint pain=playerPainCue(random);
	_progress=progress; _playerDamage=damage; _dogGraze=queue; _campaignRandom=random;
	_sound->playerCombatCue(pain);
	// Cancel the interrupted animation, retaining the actual held aim/attack
 // inputs. Keyboard/controller releases still clear them through input events.
 _knife=KnifeState(); _knifePose.clear(); _handgun=HandgunState(); _handgunPose.clear(); _handgunReload=false;
	_motionIndex=motion; _motionFrame=0; _pose=pose; _playerBonePose=bones; _animate=true;
	return true;
}
} // namespace HD
} // namespace Reevengi
