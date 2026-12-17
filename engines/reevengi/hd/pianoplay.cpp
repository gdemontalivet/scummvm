/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cinematic.h"
#include "engines/reevengi/hd/subtitle.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/system.h"
namespace Reevengi { namespace HD {
static bool pianoScenes(const Common::Path &game,const Common::Array<uint> &scenes,Common::String &error) {
	for(uint id:scenes){
		CinematicDefinition definition;CinematicState state;
		if(!loadCinematicDefinition(game,Common::String::format("e10f_%02u",id),0,0,definition,error) || !beginCinematic(definition,state,error))return false;
		for(const EventMessageCue &cue:definition.cues){const GameMessage *message=findMessageById(definition.messages,cue.message);SubtitleProgram program;
			if(!message || !compileSubtitle(message->text,program,error,id<2))return false;
		}
	}
	return true;
}
bool ProbeEngine::preparePianoActors(const ProgressState &progress,Common::Array<StoryActor> &actors) {
	Common::Array<StoryActor> prepared;
	if(progress.campaign.get(0,70) && !_sound->preparePianoMusic(progress.campaign.get(0,74) ? 2 : 1,_status))return false;
	if(progress.campaign.get(0,70) || pianoEmblem(progress)){
		// Asset-only descriptors for the placed score/Emblem. These cache
		// original models without creating a pickup or granting an item.
		RoomPickup score;score.item=progress.campaign.get(0,70) ? 71 : pianoEmblem(progress);score.hasModel=true;Common::Array<RoomPickup> props;props.push_back(score);
		if(progress.campaign.get(0,70) && pianoEmblem(progress)){score.item=pianoEmblem(progress);props.push_back(score);}
		if(!loadPickupModels(props))return false;
	}
	const int motion=pianoEntry(progress).rebeccaMotion;
	if(motion<0){actors=prepared;return true;}
	Common::File file;ArcIndex archive;
	if(!file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/pl/pl03.arc"))) || !archive.load(file,_status))return false;
	Common::Array<uint> groups;for(uint part=0;part<512;++part)if(!(part>=11 && part<=24) && !(part>=31 && part<=38))groups.push_back(part);
	StoryActor actor;actor.npc=3;actor.motion=motion;
	if(!loadSceneActorModel(file,archive,"model\\pl\\pl03\\pl03",actor.model,_status,&groups))return false;
	for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path=="motion\\npc\\pl03\\pl03_000" && archive.entries()[i].type==0x76820d81){
		Common::Array<byte> bytes;if(!archive.readEntry(file,i,bytes,_status) || !decodeMotions(bytes,actor.motions,_status))return false;
	}
	if(actor.motion>=actor.motions.size() || !actor.motions[actor.motion].frames || !bindSceneActorRoot(actor.motions[actor.motion],0,actor.root) ||
	   !poseSceneActor(actor.model,actor.motions[actor.motion],0,actor.root,actor.transform,actor.pose,_status))return false;
	prepared.push_back(actor);actors=prepared;return true;
}
bool ProbeEngine::preparePianoOutcome(const ProgressState &progress,PianoScene &scene,Common::Array<StoryActor> &actors,SceneMesh &collision,uint cut) {
	if(!preparePianoActors(progress,actors) || !loadPianoScene(_file,_archive,progress,scene,_status))return false;
	scene.baseCollision=_piano.baseCollision;scene.bookcasePosition=_piano.bookcasePosition;scene.declined=_piano.declined;scene.talkedGold=_piano.talkedGold;
	if(!buildPianoCollision(scene,collision))return false;
	// Preflight the corresponding original SCR/depth without publishing flags,
	// inventory consumption or the new room scene. Preserve the current pan.
	const PianoScene previous=_piano;const uint camera=_cameraIndex;const WidescreenPan pan=_cameraPan;
	_piano=scene;const bool ready=loadBackground(cut);const Common::String failure=_status;_piano=previous;
	const bool restored=loadBackground(camera);_cameraPan=pan;if(!ready)_status=failure;return ready && restored;
}
bool ProbeEngine::usePianoScore(uint item,bool verification,bool verifySkip,bool verifyAccept) {
	if(item!=71 || _customRoom || _stage!=1 || _room!=15 || !_piano.loaded || !_inventoryOpen || _inventorySelection>=_progress.inventory.capacity ||
	   _progress.inventory.slots[_inventorySelection].item!=71 || _events.size()!=16 || _events[3].type!=11 || _events[3].number!=71 ||
	   !canReachEvent(_events[3],_playerPosition,_playerYaw) || _paused || _focusPaused || pianoBusy() || !_dialogPages.empty() || !_progress.health)return false;
	ProgressState candidate=_progress;if(!finishPianoLesson(candidate,_inventorySelection))return false;
	const uint variant=_progress.campaign.get(0,98) ? 0 : 1;Common::Array<uint> scenes;scenes.push_back(variant);scenes.push_back(2);scenes.push_back(3);
	const GameMessage *fallback=findMessageById(_roomMessages,8);SubtitleProgram question;
	if(!fallback || !compileSubtitle(fallback->text,question,_status,true) || !question.choice || !pianoScenes(ConfMan.getPath("path"),scenes,_status))return false;
	PianoScene next;Common::Array<StoryActor> actors;SceneMesh collision;
	if(!preparePianoOutcome(candidate,next,actors,collision,1))return false;
	const Math::Vector3d handoff(-142.40000915527344f,0,183);float ground;
	if(!floorHeight(collision,handoff.x(),handoff.z(),handoff.y(),40,40,ground))return false;
	CinematicChoice choice;choice.frame=variant ? 1748 : 1645;choice.fallback=fallback->text;choice.verifyAccept=verifyAccept;
	_richardPlayed=true;
	if(!playCinematicScene(Common::String::format("e10f_%02u",variant),verification,verifySkip,&choice) || !choice.answered || shouldQuit() ||
	   !playCinematicScene(choice.accepted ? "e10f_02" : "e10f_03",verification,verifySkip))return false;
	_progress=candidate;_piano=next;_piano.declined=!choice.accepted;_storyActors=actors;_collisionMesh=collision;
	_inventoryOpen=false;_inventoryMenu=-1;_playerPosition=handoff;_playerPosition.y()=ground;_playerYaw=2.549999952316284f;
	_motionIndex=0;_motionFrame=0;_motionBlend=LocomotionBlend();updatePose();
	if(!loadBackground(1))return false;
	if(!_sound->pianoMusic(1,_audioStatus))warning("HD piano music: %s",_audioStatus.c_str());
	debug("HD piano lesson: source scene%u, answer%s, score consumed, flag0/70, original pl03 motion2/player handoff; practice visit pending",variant,choice.accepted ? "yes" : "no");return true;
}
bool ProbeEngine::beginPianoCompletion(bool verification,bool verifySkip) {
	if(!pianoBusy() || _paused || _focusPaused || _inventoryOpen || _boxOpen || _examineOpen || _filesOpen || !_dialogPages.empty() || _saveMenuMode!=kSaveMenuNone)return false;
	ProgressState candidate=_progress;if(!finishPianoCompletion(candidate))return false;
	Common::Array<uint> scenes;scenes.push_back(5);if(!pianoScenes(ConfMan.getPath("path"),scenes,_status))return false;
	PianoScene next;Common::Array<StoryActor> actors;SceneMesh collision;
	if(!preparePianoOutcome(candidate,next,actors,collision,6))return false;
	const Math::Vector3d handoff(-310,0,-67.9000015258789f);float ground;
	if(!floorHeight(collision,handoff.x(),handoff.z(),handoff.y(),40,40,ground))return false;
	_richardPlayed=true;if(!playCinematicScene("e10f_05",verification,verifySkip) || shouldQuit())return false;
	_progress=candidate;_piano=next;_storyActors=actors;_collisionMesh=collision;
	_playerPosition=handoff;_playerPosition.y()=ground;_playerYaw=2.859999895095825f;_motionIndex=0;_motionFrame=0;updatePose();
	if(!loadBackground(6))return false;
	if(!_sound->pianoMusic(2,_audioStatus))warning("HD piano music: %s",_audioStatus.c_str());
	debug("HD piano completion: original e10f_05, flags0/71 and1/75, paired SCR remap, auxiliary4 removed, original player/pl03 motion3 handoff");return true;
}
bool ProbeEngine::interactPiano() {
	if(_customRoom || _stage!=1 || _room!=15 || !_piano.loaded || pianoBusy() || _events.size()!=16 || !pianoEntry(_progress).talk ||
	   _storyActors.empty() || !canReachEvent(_events[9],_playerPosition,_playerYaw))return false;
	uint scene=~0U;ProgressState candidate=_progress;
	if(!_progress.campaign.get(0,71)){const GameMessage *text=findMessageById(_roomMessages,6);return text && showMessage(text->text);}
	if(!_progress.campaign.get(0,73) && !_progress.campaign.get(0,72)){scene=7;candidate.campaign.set(0,72);}
	else if(_progress.campaign.get(3,135) && !_piano.talkedGold)scene=6;
	if(scene==~0U){const GameMessage *text=findMessageById(_roomMessages,5);return text && showMessage(text->text);}
	Common::Array<uint> scenes;scenes.push_back(scene);
	if(!pianoScenes(ConfMan.getPath("path"),scenes,_status))return true;
	_richardPlayed=true;if(!playCinematicScene(Common::String::format("e10f_%02u",scene),ConfMan.getBool("hd_probe_headless")))return true;
	_progress=candidate;if(scene==6)_piano.talkedGold=true;
	_playerPosition=Math::Vector3d(-172.10000610351562f,0,.6000000238418579f);_playerYaw=.33000001311302185f;_motionIndex=0;_motionFrame=0;updatePose();loadBackground(6);return true;
}
bool ProbeEngine::pianoExit() {
	if(_customRoom || _stage!=1 || _room!=15 || !_piano.declined || _progress.inventory.count(70))return true;
	_richardPlayed=true;return playCinematicScene("e10f_04",ConfMan.getBool("hd_probe_headless"));
}
} }
