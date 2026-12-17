/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/fs.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::prepareCrows(uint stage,uint room,const EnemySpawns &spawns,const ProgressState &progress,CrowScene &scene,CampaignRandom &random){
 CrowScene next;CrowPlacementProfile profile;if(!crowPlacementProfile(stage,room,progress,profile)){scene=next;return true;}
 if(profile.pattern>=spawns.patterns.size() || spawns.patterns[profile.pattern].resources[0]!=10 || profile.first+profile.count>spawns.spawns.size()){_status="Original stair-hall crow EMS profile differs";return false;}
 const auto &pattern=spawns.patterns[profile.pattern];
 if(profile.first<pattern.first || profile.first+profile.count>pattern.first+pattern.count){_status="Original crow pattern slice differs";return false;}
 Common::File file;ArcIndex archive;SceneActorModel model;Common::Array<uint> groups;groups.push_back(0);groups.push_back(1);groups.push_back(2);
 if(!file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/em/em01.arc"))) || !archive.load(file,_status) ||
    !loadSceneActorModel(file,archive,"model\\em\\em01\\em01",model,_status,&groups))return false;
 next.model.name="em01";next.model.mesh=model.mesh;next.model.bones=model.bones;next.model.materials=model.materials;next.model.textures=model.textures;
 for(uint i=0;i<archive.entries().size();++i){const ArcEntry &entry=archive.entries()[i];Common::Array<byte> bytes;
  if(entry.path=="motion\\em\\em01\\em01_000" && entry.type==0x76820d81){if(!archive.readEntry(file,i,bytes,_status) || !decodeMotions(bytes,next.model.motions,_status))return false;}
  else if(entry.path=="motseq\\em\\em01\\em01_000" && entry.type==0x54dc440a){if(!archive.readEntry(file,i,bytes,_status) || !decodeEnemySignals(bytes,next.model.signals,_status))return false;}
 }
 if(next.model.motions.size()!=17 || next.model.signals.size()!=256){_status="Original crow animation/sequence table differs";return false;}
 CampaignRandom rng=random;
 for(uint i=0;i<profile.count;++i){const auto &spawn=spawns.spawns[profile.first+i];if(spawn.index || spawn.type>1 || spawn.setting>2 || spawn.number<0 || spawn.number>8){_status="Original perched crow record differs";return false;}
  if(progress.campaign.get(2,profile.identityBase+spawn.number))continue;
  CrowBird bird;bird.actor.source=profile.first+i;bird.actor.persistentId=profile.identityBase+spawn.number;bird.actor.position=crowPerchPosition(profile,i,spawn);
  bird.actor.yaw=spawn.angles.y();bird.actor.scale=.6992999911308289f;
  if(!initializeCrowIdle(i+1,rng,bird.idle,&bird.flight))return false;
  bird.actor.motion=bird.idle.motion;bird.actor.frame=bird.idle.frame;
  if(!poseEnemy(next.model,bird.actor,_status))return false;next.birds.push_back(bird);
 }
 if(!_sound->prepareCrowAudio(_status))return false;
 next.loaded=true;scene=next;random=rng;return true;
}
bool ProbeEngine::updateCrows(uint32 elapsed){
 if(crestTombsBusy() || !elapsed || _customRoom || !_crows.loaded || !_roomMode || _paused || _focusPaused || _gameMenuOpen || _gameOver.active || _inventoryOpen || _boxOpen || _examineOpen || _filesOpen || !_dialogPages.empty() || _saveMenuMode!=kSaveMenuNone || _doorTransition.active())return false;
 const float units=MIN<uint32>(elapsed,100)*.03f;_crows.callCooldown=MAX(0.f,_crows.callCooldown-units);bool changed=false;
 for(auto &bird:_crows.birds){CrowIdle next=bird.idle;CrowFlight flight=bird.flight;CampaignRandom rng=_campaignRandom;bool call=false;
  if(!advanceCrowTimers(flight,units))continue;
  if(!advanceCrowIdle(next,_crows.model.motions,_crows.model.signals,units,rng,call))continue;
  EnemyActor actor=bird.actor;actor.motion=next.motion;actor.frame=next.frame;if(!poseEnemy(_crows.model,actor,_status))continue;
  bird.idle=next;bird.flight=flight;bird.actor=actor;_campaignRandom=rng;changed=true;
  if(call && !_crows.callCooldown){
   // Source47a6a0 selects1d..20 and gates the shared voice for30..59
   // source units. Attenuation uses the existing native SFX adapter.
   const uint cue=0x1d+(_ambientRandom.nextByte()&3);
   if(_sound->crowCue(cue,(actor.position-_playerPosition).length()))_crows.callCooldown=30+_ambientRandom.nextByte()%30;
  }
 }return changed;
}
void ProbeEngine::drawCrows(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash){
 if(_customRoom || !_crows.loaded)return;
 for(const auto &bird:_crows.birds){
  const uint64 hidden=~crowVisibleParts(bird.part);
  drawPlayer(screen,_crows.model.mesh,projection,bird.actor.position,bird.actor.yaw,depth,&_crows.model.materials,&_crows.model.textures,&bird.actor.pose,&flash,&bird.actor.normalPose,nullptr,hidden);
 }
}
} }
