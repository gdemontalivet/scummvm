/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "common/debug.h"
#include "common/system.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::prepareRichardActors(uint stage,uint room,const ProgressState &progress,Common::Array<StoryActor> &actors) {
	Common::Array<StoryActor> prepared;
	if(stage==1 && room==3)return prepareKennethActors(actors);
	if(stage==1 && room==15)return preparePianoActors(progress,actors);
	const bool landing=stage==2&&room==14&&progress.health&&progress.campaign.get(1,41)&&progress.campaign.get(1,42)&&progress.campaign.get(0,36)&&!progress.campaign.get(0,35);
	const bool medical=stage==1 && room==0 && medicalRichardPresent(progress);
	const MedicalEvent event=medicalEvent(progress,true);
	if (medical && (event==kMedicalAftermath || event==kMedicalIntroduction)) { actors=prepared; return true; }
	if (!landing && !medical && (stage!=2 || room!=13 || !progress.campaign.get(1,116) || progress.campaign.get(0,98))) { actors=prepared; return true; }
	const bool dead=progress.campaign.get(0,99) || !progress.richardClock;
	if (!landing && !medical && !dead && progress.inventory.count(78)) { actors=prepared; return true; }
	for (uint npc=0;npc<(landing || (!medical && dead) ? 1U : 2U);++npc) {
		const char *id=landing ? "03" : npc==0 ? "07" : "03";
		StoryActor actor; actor.npc=landing ? 3 : npc==0 ? 7 : 3;
		actor.motion=landing ? 8 : medical ? (npc==0 ? 0 : (progress.campaign.get(0,77) ? 1 : 0)) : npc==0 ? (dead ? 2 : 1) : 7;
		Common::File file; ArcIndex archive;
		if (!file.open(Common::FSNode(ConfMan.getPath("path").join(Common::String::format("nativePC/arc/pl/pl%s.arc",id)))) || !archive.load(file,_status)) return false;
		// Initializers 570f70/5709a0, body selector570f20 and hand selector5712c0.
		Common::Array<uint> groups;
		for (uint part=0;part<512;++part) if (!(actor.npc==7 && part==(medical ? 1U : 2U)) && !(part>=11 && part<=24) && !(part>=31 && part<=38)) groups.push_back(part);
		if (!loadSceneActorModel(file,archive,Common::String::format("model\\pl\\pl%s\\pl%s",id,id),actor.model,_status,&groups)) return false;
		const Common::String motion=Common::String::format("motion\\npc\\pl%s\\pl%s_000",id,id);
		for (uint i=0;i<archive.entries().size();++i) if (archive.entries()[i].path==motion && archive.entries()[i].type==0x76820d81) {
			Common::Array<byte> data;
			if (!archive.readEntry(file,i,data,_status) || !decodeMotions(data,actor.motions,_status)) return false;
		}
		if (actor.motion>=actor.motions.size() || !actor.motions[actor.motion].frames ||
		    !bindSceneActorRoot(actor.motions[actor.motion],0,actor.root) || !poseSceneActor(actor.model,actor.motions[actor.motion],0,actor.root,actor.transform,actor.pose,_status)) return false;
		debug("HD Richard NPC: pl%s original motion%u, %u frames/loop%d, %u body triangles",id,actor.motion,actor.motions[actor.motion].frames,actor.motions[actor.motion].loopFrame,actor.model.mesh.triangles.size());
		prepared.push_back(actor);
	}
	actors=prepared; return true;
}
void ProbeEngine::drawStoryActors(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash) {
	if (_customRoom) return;
	for (const StoryActor &actor:_storyActors) {
  RoomDiffuseLighting lighting;const RoomDiffuseLighting *room=nullptr;
  if(actor.npc==5){if(!prepareRoomDiffuseLighting(_roomGeometry,_cameraIndex,0x13,lighting,_status))continue;room=&lighting;}
  drawPlayer(screen,actor.model.mesh,projection,Math::Vector3d(),0,depth,&actor.model.materials,&actor.model.textures,&actor.pose,&flash,actor.normals.empty() ? nullptr : &actor.normals,nullptr,0,room);
 }
}
bool ProbeEngine::beginRichardEvent(RichardEvent event,bool verification,bool verifySkip) {
	if (_customRoom || _stage!=2 || _room!=13 || _events.size()<=5 || _doors.size()!=3) return false;
	const bool automatic=event==kRichardEncounter || event==kRichardRescue;
	if (richardEvent(_progress,automatic)!=event || (automatic ? !insideAutomaticEvent(_events[4],_playerPosition) : !canReachEvent(_events[5],_playerPosition,_playerYaw))) return false;
	ProgressState candidate=_progress;
	if (!finishRichardEvent(candidate,event)) return false;
	const uint oldCut=_cameraIndex; const Math::Vector3d position=_playerPosition; const float yaw=_playerYaw;
	const ProgressState previous=_progress; const CampaignRandom random=_campaignRandom;
	const RoomDoor handoff=_doors[event==kRichardRescue ? 2 : 0];
	const bool transfer=event==kRichardEncounter || event==kRichardRescue;
	if (transfer) candidate.poisonClock=0; // The destination creates a fresh player actor.
	const char *scene=event==kRichardEncounter ? "e20d_00" : event==kRichardReminder ? "e20d_01" : event==kRichardRescue ? "e20d_02" : "e20d_03";
	// Preflight the incoming room/NPC/item assets before presenting the scene.
	// The original scripts publish flags earlier; native defers publication so
	// missing assets cannot consume Serum or strand an unresolved quest.
	if (!loadRoom(transfer ? handoff.stage : 2,transfer ? handoff.room : 13,transfer ? &handoff.destination : &position,
	              transfer ? handoff.cut : oldCut,transfer ? handoff.yaw : yaw,&candidate)) return false;
	_richardPlayed=true;
	if (!playCinematicScene(scene,verification,verifySkip) || shouldQuit()) {
		const Common::String failure=_status;
		loadRoom(2,13,&position,oldCut,yaw,&previous); _progress=previous; _campaignRandom=random; _status=failure;
		return false;
	}
	_progress=candidate;
	_notice=event==kRichardEncounter ? "Find the serum in the medical room." : event==kRichardRescue ? "Richard received the serum." : "Richard";
	_noticeUntil=_system->getMillis()+6000;
	debug("HD Richard quest: %s -> r%u%02x cut%u, timer%.3f, Serum%u, rescued%u/dead%u",scene,_stage,_room,_cameraIndex,_progress.richardClock,_progress.inventory.count(78),_progress.campaign.get(0,98),_progress.campaign.get(0,99));
	return true;
}
bool ProbeEngine::atRichardBarrier() const {
	if (_customRoom || _stage!=2 || _room!=13 || _events.size()<=3 || _events[3].areaType!=18) return false;
	RoomEvent area=_events[3];area.areaType=17;
	// Native manual interaction uses the same bounded rectangle/floor query;
	// the original area18 request/facing cadence still needs comparison.
	return canReachEvent(area,_playerPosition,_playerYaw);
}
bool ProbeEngine::interactRichard() {
	if (atRichardBarrier()) { const GameMessage *message=findMessageById(_roomMessages,0); if(message) showMessage(message->text);return true; }
	if (_customRoom || _stage!=2 || _room!=13 || _events.size()<=5 || !_progress.campaign.get(1,116) || _progress.campaign.get(0,98) || !canReachEvent(_events[5],_playerPosition,_playerYaw)) return false;
	const RichardEvent event=richardEvent(_progress,false);
	if (event!=kRichardNone) {
		if (!beginRichardEvent(event,ConfMan.getBool("hd_probe_headless"))) { _notice=_status; _noticeUntil=_system->getMillis()+5000; }
		return true;
	}
	const GameMessage *message=findMessageById(_roomMessages,_progress.campaign.get(0,99) ? 3 : 1);
	if (message) showMessage(message->text);
	return true;
}
bool ProbeEngine::beginMedicalAftermath(bool verification,bool verifySkip) {
	if (_customRoom || _stage!=1 || _room!=0 || !_medicalAftermathPending || _doors.empty() || !_progress.health) return false;
	const ProgressState previous=_progress; ProgressState candidate=previous; candidate.campaign.set(0,64); candidate.poisonClock=0;
	const RoomDoor handoff=_doors[0]; const Math::Vector3d position=_playerPosition; const float yaw=_playerYaw; const uint cut=_cameraIndex;
	const CampaignRandom random=_campaignRandom;
	if (!loadRoom(handoff.stage,handoff.room,&handoff.destination,handoff.cut,handoff.yaw,&candidate)) return false;
	_richardPlayed=true;
	// Original medical event101/5f76a0 sets0/64, plays e100_00 and
	// requests ADR0. Its scene player itself does not change campaign state.
	if (!playCinematicScene("e100_00",verification,verifySkip) || shouldQuit()) {
		const Common::String failure=_status; loadRoom(1,0,&position,cut,yaw,&previous); _progress=previous; _campaignRandom=random; _status=failure; return false;
	}
	_progress=candidate; _notice="Richard is in Rebecca's care."; _noticeUntil=_system->getMillis()+6000;
	debug("HD Richard medical aftermath: e100_00, flag0/64, original ADR0 -> r%u%02x",_stage,_room);
	return true;
}
bool ProbeEngine::updateRichard(uint32 elapsed) {
	if (!elapsed || _customRoom || _focusPaused || _paused || !_roomMode || _doorTransition.active() || graveyardOpening() || armorBusy() ||
	    _boxOpen || _inventoryOpen || _examineOpen || _filesOpen || _saveMenuMode!=kSaveMenuNone || !_dialogPages.empty() || !_progress.health) return false;
	pianoPracticeVisit(_progress,_stage,_room);
	if(_stage==1 && _room==15 && _piano.completionPending){if(_system->getMillis()>=_richardRetryAfter && !beginPianoCompletion(ConfMan.getBool("hd_probe_headless"))){_notice=_status;_noticeUntil=_richardRetryAfter=_system->getMillis()+5000;}return true;}
	advanceRichardClock(_progress,_stage,_room,MIN<uint32>(elapsed,100)*0.03f,false);
	if (_medicalConversationPending && _system->getMillis()>=_richardRetryAfter) {
		if (!beginMedicalConversation(ConfMan.getBool("hd_probe_headless"))) { _notice=_status; _noticeUntil=_richardRetryAfter=_system->getMillis()+5000; }
		return true;
	}
	if (_medicalAftermathPending && _system->getMillis()>=_richardRetryAfter) {
		if (!beginMedicalAftermath(ConfMan.getBool("hd_probe_headless"))) { _notice=_status; _noticeUntil=_richardRetryAfter=_system->getMillis()+5000; }
		return true;
	}
	if (_stage==2 && _room==13 && _events.size()>4 && insideAutomaticEvent(_events[4],_playerPosition)) {
		const RichardEvent event=richardEvent(_progress,true);
		if (event!=kRichardNone && _system->getMillis()>=_richardRetryAfter) {
			if (!beginRichardEvent(event,ConfMan.getBool("hd_probe_headless"))) { _notice=_status; _noticeUntil=_richardRetryAfter=_system->getMillis()+5000; }
			return true;
		}
	}
	bool changed=false;
	for (StoryActor &actor:_storyActors) {
		if(actor.npc==5)continue; // Original stationary corpse; no live NPC controller.
		const MotionClip &clip=actor.motions[actor.motion];
		const float frame=playbackFrame(clip,actor.frame+MIN<uint32>(elapsed,100)*0.03f);
		if (frame==actor.frame) continue;
		SceneActorRoot root=actor.root; SceneActorTransform transform=actor.transform; Common::Array<Math::Vector3d> pose;
		if ((frame>=actor.frame || bindSceneActorRoot(clip,frame,root)) && poseSceneActor(actor.model,clip,frame,root,transform,pose,_status)) {
			actor.frame=frame; actor.root=root; actor.transform=transform; actor.pose=pose; changed=true;
		}
	}
	return changed;
}
} }
