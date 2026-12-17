/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "cinematic.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/system.h"
#include <cmath>
namespace Reevengi { namespace HD {
namespace {
bool preflightRescue(const Common::Path&game,Common::String&error){
 for(const char*name:{"e20e_01","e20e_02","e20e_03","e20e_04"}){
  CinematicDefinition definition;CinematicState state;
  if(!loadCinematicDefinition(game,name,0,0,definition,error)||!beginCinematic(definition,state,error))return false;
 }
 return true;
}
}
bool ProbeEngine::beginYawnRescue(){
 if(_customRoom||_stage!=2||_room!=0x0e||_progress.character||!_progress.health||!(_progress.poisonFlags&4)||_progress.campaign.get(1,41)||!_progress.campaign.get(0,98)||_progress.campaign.get(0,99)||_progress.rescuePlayer.active)return false;
 const auto previous=_progress;const auto random=_campaignRandom;const auto position=_playerPosition;const float yaw=_playerYaw;const uint cut=_cameraIndex;
 if(_doors.empty()||_doors[0].stage!=2||_doors[0].room!=13){_status="Original rescue ADR0 handoff is absent";return false;}
 const RoomDoor handoff=_doors[0];
 if(!preflightRescue(ConfMan.getPath("path"),_status))return false;
 ProgressState candidate=previous;candidate.campaign.set(1,41);
 if(!beginRebeccaRescuePlayer(candidate))return false;
 // Preflight the actual new player, room, weapon and Serum-route context.
 // A missing asset cannot publish a story transition or spend a treatment.
 // scenario_start(0) is consumed by47d6e0/47dff0 as ADR0, not a
 // cinematic actor transform. It creates Rebecca in r20d at the authored ADR.
 if(!loadRoom(handoff.stage,handoff.room,&handoff.destination,handoff.cut,handoff.yaw,&candidate))return false;
 _richardPlayed=true;
 const auto rollback=[&](){const auto error=_status;loadRoom(2,0x0e,&position,cut,yaw,&previous);_progress=previous;_campaignRandom=random;_status=error;return false;};
 if(!playCinematicScene("e20e_01",ConfMan.getBool("hd_probe_headless"))||shouldQuit())return rollback();
 _progress=candidate;_motionIndex=0x200;_motionFrame=0;_motionBlend=LocomotionBlend();
 if(!updatePose())return rollback();
 debug("HD Yawn rescue start: actual e20e_01, Rebecca model%u/HP%u, source7200 deadline, protected Chris HP%u; no ordinary treatment",_playerCharacter,_progress.health,_progress.rescuePlayer.health);
 return true;
}
bool ProbeEngine::finishYawnRescue(){
 if(_customRoom||_stage!=2||_room!=0x0e||_progress.character||_progress.rescuePlayer.active||!_progress.campaign.get(1,41)||!_progress.campaign.get(0,36)||_progress.campaign.get(1,42)||!_progress.campaign.get(3,129))return false;
 const auto previous=_progress;const auto random=_campaignRandom;const auto position=_playerPosition;const float yaw=_playerYaw;const uint cut=_cameraIndex;
 const bool survived=_progress.rescueClock>0;ProgressState candidate=previous;candidate.campaign.set(1,42);
 if(!preflightRescue(ConfMan.getPath("path"),_status))return false;
 _richardPlayed=true;
 const auto rollback=[&](){const auto error=_status;loadRoom(2,0x0e,&position,cut,yaw,&previous);_progress=previous;_campaignRandom=random;_status=error;return false;};
 if(!playCinematicScene(survived?"e20e_02":"e20e_04",ConfMan.getBool("hd_probe_headless"))||shouldQuit())return rollback();
 const Math::Vector3d resume=survived?Math::Vector3d(-7,0,247.5f):Math::Vector3d(-77,0,211.5f);const float resumeYaw=survived?-1.9198622703552246f:-1.972222089767456f;
 if(survived){candidate.poisonFlags&=~4U;candidate.poisonClock=0;}
 else candidate.health=0;
 if(!loadRoom(2,0x0e,&resume,cut,resumeYaw,&candidate))return rollback();
 _progress=candidate;_playerPosition=resume;_playerYaw=resumeYaw;
 if(!survived){_motionIndex=36;_motionFrame=0;_animate=true;if(!updatePose())return rollback();}
 else if(!candidate.campaign.get(0,42)){
  if(!playCinematicScene("e20e_03",ConfMan.getBool("hd_probe_headless"))||shouldQuit())return rollback();
  _progress.campaign.set(0,42);
 }
 debug("HD Yawn rescue return: %s, original Chris HP%u poison%u, deadline%.3f; ordinary treatment69=%u",survived?"cured":"timeout",_progress.health,_progress.poisonFlags,_progress.rescueClock,_progress.campaign.get(0,69));return true;
}
bool ProbeEngine::updateYawnRescue(uint32 elapsed){
 if(!elapsed||_customRoom||!_roomMode||_paused||_focusPaused||_gameMenuOpen||_doorTransition.active()||_inventoryOpen||_boxOpen||_examineOpen||_filesOpen||_saveMenuMode!=kSaveMenuNone||!_dialogPages.empty()||!_progress.health)return false;
 // The retail room initializer chooses event102/104 on arrival, before a
 // later gameplay tick can consume the final positive fraction of the clock.
 const bool arrived=_stage==2&&_room==14&&!_progress.rescuePlayer.active&&_progress.campaign.get(1,41)&&_progress.campaign.get(0,36)&&!_progress.campaign.get(1,42)&&_progress.campaign.get(3,129);
 const bool ticked=!arrived&&advanceYawnRescueClock(_progress,MIN<uint32>(elapsed,100)*.03f,false);
 if(_stage!=2||_room!=0x0e||_progress.character||_system->getMillis()<_richardRetryAfter)return ticked;
 const bool entry=!_progress.campaign.get(1,41)&&(_progress.poisonFlags&4)&&_progress.campaign.get(0,98)&&!_progress.campaign.get(0,99);
 const bool returned=_progress.campaign.get(1,41)&&_progress.campaign.get(0,36)&&!_progress.campaign.get(1,42)&&_progress.campaign.get(3,129)&&!_progress.rescuePlayer.active;
 if(!entry&&!returned)return ticked;
 if(!(entry?beginYawnRescue():finishYawnRescue())){warning("HD Yawn rescue live: %s",_status.c_str());_richardRetryAfter=_system->getMillis()+5000;}
 return true;
}
} }
