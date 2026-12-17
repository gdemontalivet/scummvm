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
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyMedicalGameplay() {
	const ProgressState original=_progress;const CampaignRandom random=_campaignRandom;
	const uint stage=_stage,room=_room,cut=_cameraIndex;const Math::Vector3d position=_playerPosition;const float yaw=_playerYaw;const bool info=_showInfo;
	_showInfo=false;
	const auto fail=[&](const char *message)->bool {warning("HD medical detail: %s",_status.c_str());_status=message;warning("HD medical: %s",message);return false;};
	const auto enter=[&](uint destination)->bool {
		for (uint d=0;d<_doors.size();++d) {
			const RoomDoor door=_doors[d];if(door.stage!=1 || door.room!=destination)continue;
			float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;
			for(const Math::Vector2d &p:door.polygon){left=MIN(left,p.getX());right=MAX(right,p.getX());top=MIN(top,p.getY());bottom=MAX(bottom,p.getY());}
			for(int band=0;band<8;++band)for(float x=left-40;x<=right+40;x+=10)for(float z=top-40;z<=bottom+40;z+=10){
				float ground;if(!floorHeight(_collisionMesh,x,z,band*50,40,40,ground))continue;Math::Vector3d feet(x,ground,z);moveInRoom(_collisionMesh,feet,Math::Vector3d());
				for(uint h=0;h<8;++h)if(facingDoor(_doors,feet,h*float(M_PI/4))==int(d)){_playerPosition=feet;_playerYaw=h*float(M_PI/4);useDoor();return _stage==1 && _room==destination;}
			}
		}
		return false;
	};
	const auto reach=[&]()->bool {
		for(float x=_collisionMesh.minimum.x();x<=_collisionMesh.maximum.x();x+=20)for(float z=_collisionMesh.minimum.z();z<=_collisionMesh.maximum.z();z+=20){
			float ground;if(!floorHeight(_collisionMesh,x,z,0,40,40,ground))continue;Math::Vector3d feet(x,ground,z);moveInRoom(_collisionMesh,feet,Math::Vector3d());
			for(uint h=0;h<8;++h){_playerPosition=feet;_playerYaw=h*float(M_PI/4);if(medicalActorContact()>=0)return true;}
		}
		return false;
	};
	const auto capture=[&](const char *name)->bool {
		updateCameraPan(100);draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();bool ok=true;
		if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());ok=out && Image::writePNG(*out,image);}
		image.free();return ok;
	};
	if (_stage!=1 || _room!=1 || medicalEvent(_progress,true)!=kMedicalIntroduction || !enter(0) || !_medicalConversationPending || updatePlayer(100) || !_storyActors.empty()) return fail("Real return door did not queue Rebecca's first medical offer");
	// Controlled wound/exposure fixture tests treatment, rather than granting
	// those exposures through an enemy that has no venom contact implemented.
	_progress.health=411;_progress.poisonFlags=5;_progress.poisonClock=9.25f;
	const ProgressState before=_progress;
	const Common::Path game=ConfMan.getPath("path");ConfMan.setPath("path",game.join("__missing_medical_scene__"));
	const bool missing=beginMedicalConversation(true,true,true);ConfMan.setPath("path",game);
	if(missing || _progress.health!=411 || _progress.poisonFlags!=5 || _progress.campaign.get(0,65) || _progress.campaign.get(0,77)) return fail("Missing medical assets granted treatment or a story flag");
	_focusPaused=true;const bool paused=beginMedicalConversation(true,true,true);_focusPaused=false;if(paused)return fail("Focus pause entered the medical conversation");
	// Full voiced introduction reaches its authored frame225; answer NO through
	// the actual cinematic event queue. Its original refusal scene completes.
	if(!beginMedicalConversation(true,false,false) || !_progress.campaign.get(0,65) || !_progress.campaign.get(0,77) || _progress.campaign.get(0,67) || _progress.health!=411 || _progress.poisonFlags!=5 || _progress.poisonClock!=9.25f || _storyActors.size()!=2 || !capture("medical-first-declined.png")) return fail("Declining Rebecca's introduction changed health, poison or treatment ownership");
	for(const StoryActor &actor:_storyActors)if((actor.npc==7 && actor.motion!=0) || (actor.npc==3 && actor.motion!=1))return fail("Medical NPCs did not use the original resting-body/Rebecca1 profiles");
	{
		const ProgressState declined=_progress;const Math::Vector3d feet=_playerPosition;const float angle=_playerYaw;const uint view=_cameraIndex;
		if(!loadRoom(1,0,&feet,view,angle,&before))return false;_progress=before;
		if(!beginMedicalConversation(true,true,true) || _progress.health!=1400 || _progress.poisonFlags || !_progress.campaign.get(0,65) || !_progress.campaign.get(0,67) || !_progress.campaign.get(0,77) || _progress.poisonClock!=9.25f) return fail("Accepted skipped introduction did not take the first-treatment branch with the same actor clock");
		if(!loadRoom(1,0,&feet,view,angle,&declined))return false;_progress=declined;
	}
	const char *prefix="hd-medical-verify";
	if(!saveProgress(prefix) || !loadProgress(prefix) || !_progress.campaign.get(0,77) || _medicalConversationPending || _storyActors.size()!=2) return fail("Disk reload repeated the introduction or lost its per-visit gate");
	// Save v12 does not serialize the transient player poison counter.
	if(_progress.poisonClock)return fail("Disk load retained a previous actor's poison counter");
	if(!enter(1) || _progress.campaign.get(0,77) || !enter(0) || _medicalConversationPending || !reach()) return fail("Leaving did not clear the original per-visit flag and expose Rebecca's next contact");
	for(const StoryActor &actor:_storyActors)if(actor.motion!=0)return fail("Next-visit treatment NPCs did not reset to original motion0");
	if(!beginMedicalConversation(true,true,false) || _progress.health!=411 || _progress.poisonFlags!=5 || _progress.campaign.get(0,67)) return fail("Skipping the repeat offer silently accepted its fallback healing question");
	if(!enter(1) || !enter(0) || !reach() || !beginMedicalConversation(true,false,true) || _progress.health!=1400 || _progress.poisonFlags || !_progress.campaign.get(0,67) || _progress.campaign.get(0,68)) return fail("First accepted treatment did not heal/cure exactly once with its original response scenes");
	for(uint treatment:{68U,69U}) {
		_progress.health=411;_progress.poisonFlags=5;
		if(!enter(1) || !enter(0) || !reach() || !beginMedicalConversation(true,true,true) || _progress.health!=1400 || _progress.poisonFlags || !_progress.campaign.get(0,treatment)) return fail("A later original medical treatment was unavailable or failed to cure");
	}
	_progress.health=411;_progress.poisonFlags=1;
	if(!enter(1) || !enter(0) || medicalEvent(_progress,false)!=kMedicalSleeping || !reach() || !beginMedicalConversation(true,true,true) || _progress.health!=411 || _progress.poisonFlags!=1 || !capture("medical-supplies-exhausted.png") || !saveProgress(prefix) || !loadProgress(prefix) || !_progress.campaign.get(0,69) || _progress.health!=411) return fail("Exhausted medical supplies granted a fourth treatment or lost their saved limit");
	for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
	_progress=original;if(!loadRoom(stage,room,&position,cut,yaw,&original))return false;_campaignRandom=random;_showInfo=info;
	debug("HD medical gameplay: PASS: original return ADR, automatic voiced offer/frame225, explicit no, skipped offer/fallback no, accepted response scenes, original NPC body/motions, three saved treatment flags, health/poison recovery, no fourth treatment, per-visit exit/reset and same-room disk gate, missing assets/focus refusal; source campaign restored");
	return true;
}
} }
