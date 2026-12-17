/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "lisanative.h"
#include "lisanativechild.h"
#include "playerscript.h"
#include "lisamath.h"
#include "motionframeevent.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::cabinEncounterBusy()const{return _cabinEncounter&&_cabinEncounter->active;}
bool ProbeEngine::createCabinEncounterActor(bool intro){
 if(lisaModelsPresent() || !_cabinEncounter)return false;
 const uint pattern=intro?1:0;
 if(pattern>=_enemySpawns.patterns.size())return false;const auto &group=_enemySpawns.patterns[pattern];
 if(!group.count || group.first>=_enemySpawns.spawns.size())return false;
 const auto &spawn=_enemySpawns.spawns[group.first];
 if(spawn.index>=group.resourceCount || group.resources[spawn.index]!=19)return false;
 if(!createLisaModel(0,intro?spawn.position:Math::Vector3d(14.3f,0,-561),intro?spawn.angles.y():-1.6231563f,intro?12:2,intro?0:0x11))return false;
 auto actor=_lisaNative[0];
 const auto fail=[&](){clearLisaModels();return false;};
 if(!actor->createChildModels(1,spawn.type,1))return fail();
 for(uint i=0;i<5;++i){auto *child=const_cast<LisaNativeChild*>(actor->child(i));if(!child || !child->scriptMotion571E20(0,0,0x11,0))return fail();}
 LisaActorState control;LisaActorReply reply;LisaActorCall chain(kLisaChainInitialize);chain.sourceAddress=0x694390;chain.a=22;
 if(!actor->call(chain,control,reply))return fail();
 // Native room collision/AI below owns movement. Do not enter the still
 // incomplete source physical-pair/AI dispatcher during scripted player poses.
 actor->_life.query=actor->_body.queryFlags=0x1f;actor->_visible=true;
 actor->_childParentControl.configuration=_progress.supplyDifficulty;
 actor->_childParentControl.attackDamage=200;
 actor->_motion.controller.speed=intro?0:1;
 _cabinEncounter->actorClip=intro?12:2;
 _cabinEncounter->endurance=lisaSourceHealth(_progress.supplyDifficulty);
 return true;
}
bool ProbeEngine::cabinEncounterCall(const CabinR314Call &r,CabinR314Reply &o){
 if(!_cabinEncounter || !_cabinEncounter->active || _stage!=3 || _room!=0x14)return false;
 auto &s=*_cabinEncounter;auto actor=_lisaNative[0];const bool player=r.actor==this;
 const bool enemy=actor && r.actor==actor.get();
 switch(r.operation){
 case kCabinPauseWords:o.a=_nativeControl.word30;o.b=_nativeControl.word34;return true;
 case kCabinPlayer:o.actor=this;return true;
 case kCabinCharacter:o.a=_playerCharacter;return true;
 case kCabinEnemy:o.actor=r.a==0?actor.get():nullptr;return r.a<2;
 case kCabinEnemySpawn:if(r.a!=1 || r.b || !actor)return false;o.actor=actor.get();return true;
 case kCabinBindEnemy:return r.a==0&&enemy;
 case kCabinGlobalBit:{uint32 *word=r.a==0x2c?&_nativeControl.word2C:r.a==0x30?&_nativeControl.word30:nullptr;if(!word||r.b>=32||r.c>1)return false;if(r.c)*word|=1U<<r.b;else *word&=~(1U<<r.b);return true;}
 case kCabinContextWrite:if(r.a>=32)return false;s.context|=1U<<r.a;return true;
 case kCabinCameraRegionEnabled:if(r.a>=_cameraRegions.size())return false;_cameraRegions[r.a].enabled=r.b;return true;
 case kCabinAevNumber:if(r.a>=_events.size())return false;_events[r.a].number=r.b;return true;
 case kCabinAevType:if(r.a>=_events.size())return false;_events[r.a].type=r.b;return true;
 case kCabinSelectCamera:if(r.a>=_cameras.size() || !loadBackground(r.a))return false;s.selectedCut=r.a;return true;
 case kCabinCameraNotification:s.cameraNotify=r.a;return true;
 case kCabinCameraSettled:o.a=s.cameraNotify&&_cameraIndex==s.selectedCut&&_background.getPixels();return true;
 case kCabinActorQuery:
  if(player){if(r.b)_nativePlayer.life.query|=r.a;else _nativePlayer.life.query&=~r.a;return true;}
  return false;
 case kCabinActorBits:
  if(!enemy || r.a!=0x1444 || r.b!=2)return false;
  // Original setting1's held intro starts on the common bit2 handoff.
  if(r.c){actor->_motion.controller.speed=1;
   if(s.intro.phase>=14 && s.actorClip==0){if(!actor->assign(2,0,0x11,0))return false;s.actorClip=2;}
  }return true;
 case kCabinPlayerBegin:
  if(!player)return false;s.playerBegun=true;_knife=KnifeState();_handgun=HandgunState();_knifePose.clear();_handgunPose.clear();memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();_running=false;return true;
 case kCabinPlayerWeaponMode:
  if(!player||r.a>1)return false;s.weaponHidden=r.a!=0;return !_playerScript||showPlayerScriptEquipment(!s.weaponHidden);
 case kCabinActorMotion:
  if(!player || !s.playerBegun || !assignPlayerScript(r.a,r.b,r.c,r.d))return false;
  return showPlayerScriptEquipment(!s.weaponHidden);
 case kCabinPlayerStance:o.a=playerScriptOwned();return true;
 case kCabinActorPose:
  if(player){s.playerAnchor=r.p;s.playerEuler=r.q;return placePlayerScript(r.p,r.q);}
  if(enemy)return actor->place(r.p,r.q);
  return false;
 case kCabinPlayerAlign:if(!player)return false;s.playerAnchor=r.p;s.playerEuler=Math::Vector3d(0,r.x,0);return placePlayerScript(r.p,s.playerEuler);
 case kCabinPlayerControllerReset:
  // Reset the CURRENT native scripted controller, preserving HP, equipment
  // ownership and position. This is not the unbound full retail6A4C40 bridge.
  if(!player || !_playerScript)return false;
  return assignPlayerScript(0,0,0x11,0);
 case kCabinRoomPresentation:
  if(r.a==1){_showPlayer=r.b;return true;}
  if(r.a==0&&actor){actor->_visible=r.b;return true;}return false;
 case kCabinFade:s.fadeStart=(r.a>>24)?0:1;s.fadeTarget=(r.b>>24)?0:1;s.fade=s.fadeStart;s.fadeDuration=s.fadeRemaining=r.x;return r.x>0;
 case kCabinBoundSound:return (player||enemy)&&_sound->cabinEncounterSound(r.a,r.b,_status);
 case kCabinRoomSound:return _sound->cabinEncounterSound(r.a,r.b,_status);
 case kCabinPlayerVoice:
  // Native impact feedback uses the current player's real pain bank. The
  // retail feedback device/priority request remains outside this adapter.
  return r.a==0x2c&&_sound->playerCombatCue(1);
 case kCabinStreamPause:if(r.c!=3000)return false;s.musicPauseMs=r.c;_sound->transitionMusic(true);return true;
 case kCabinMusicRequest:s.musicPauseMs=0;_sound->transitionMusic(false);return _sound->cabinEncounterMusic(1,_status);
 case kCabinMusicSelect:if(r.a!=3||r.b!=0x14||r.c>1)return false;_sound->transitionMusic(false);return _sound->cabinEncounterMusic(r.c,_status);
 case kCabinPlayerResume:
  if(!player||r.a!=0)return false;
  // The native normal controller uses floor feet, whereas the scripted root
  // loop can retain a cinematic offset. Hand back at event100's last authored
  // floor anchor, never outside the room's collision shell.
  if(!placePlayerScript(Math::Vector3d(-25,0,-609.5f),Math::Vector3d(0,1.39626348f,0)) || !releasePlayerScript())return false;
  _nativePlayer.life.query|=4;publishNativePlayerClass(1,0);s.playerBegun=false;return true;
 case kCabinCampaignWrite:
  // This is reached only by the actual event100 phase25, after all original
  // cameras, waits and player poses have run successfully.
  return r.a==1&&r.b==45&&r.c==1&&s.intro.phase==25&&_progress.campaign.set(1,45);
 case kCabinRemoveEvent:return s.intro.phase==25&&_progress.campaign.get(1,45);
 default:_status=Common::String::format("Native Cabin intro operation%u is unsupported",uint(r.operation));return false;
 }
}
bool ProbeEngine::updateCabinEncounter(uint32 elapsed){
 if(_customRoom||!_roomMode||_stage!=3||_room!=0x14||_paused||_focusPaused||_gameMenuOpen||_inventoryOpen||_boxOpen||_examineOpen||_filesOpen||_mapOpen||!_dialogPages.empty()||_saveMenuMode!=kSaveMenuNone||_doorTransition.active()||cabinLedgeBusy()||!_progress.health)return false;
 if(!_cabinEncounter){
  if(lisaModelsPresent()||!_progress.campaign.get(3,96))return false;
  const bool completed=_progress.campaign.get(1,45);
  if(!completed){if(_events.size()!=13)return false;auto area=_events[5];area.enabled=true;if(!insideAutomaticEvent(area,_playerPosition))return false;}
  Common::SharedPtr<CabinEncounter> next(new CabinEncounter());next->completed=completed;_cabinEncounter=next;
  if(!createCabinEncounterActor(!completed)||!_sound->prepareCabinEncounterAudio(_status)){
   const auto error=_status;clearLisaModels();_cabinEncounter.reset();_notice="Cabin encounter could not start: "+error;_noticeUntil=_system->getMillis()+5000;return false;
  }
  next->live=true;next->active=!completed;
  if(!completed && !initializeCabinR314Task(100,next->intro))return false;
  debug("HD Cabin encounter: admitted actual owned Crank, original AEV5; prior introduction%u",completed);
 }
 auto &s=*_cabinEncounter;auto actor=_lisaNative[0];if(!actor||!actor->bound()||s.failed||!elapsed)return false;
 const float units=MIN<uint32>(elapsed,100)*.03f;actor->_units1C=units;
 if(s.musicPauseMs>0){s.musicPauseMs=MAX(0.f,s.musicPauseMs-MIN<uint32>(elapsed,100));if(!s.musicPauseMs)_sound->transitionMusic(false);}
 if(s.fadeRemaining>0){s.fadeRemaining=MAX(0.f,s.fadeRemaining-units);s.fade=s.fadeTarget+(s.fadeStart-s.fadeTarget)*s.fadeRemaining/s.fadeDuration;}
 if(s.active){
  class Host final:public CabinR314Host {ProbeEngine&e;public:explicit Host(ProbeEngine&x):e(x){}bool call(const CabinR314Call&r,CabinR314Reply&o)override{return e.cabinEncounterCall(r,o);}}host(*this);
  const uint phase=s.intro.phase;
  if(!advanceCabinR314Task(s.intro,units,&host)){s.failed=true;warning("HD Cabin encounter intro phase%u: %s",phase,_status.c_str());return false;}
  if(phase!=s.intro.phase)debug("HD Cabin encounter intro: phase%u ->%u cut%u",phase,s.intro.phase,_cameraIndex);
  // Original setting1 plays held clip12 when the room releases bit2, then
  // enters the source recovery/standing motion. Keep the same model clock.
  uint result=0;if(!queryCabinMotionCompletion(actor->_motion,result,_status))return false;
  if(result && s.actorClip==12){if(!actor->assign(0,0,0x11,3))return false;s.actorClip=0;}
  if(s.intro.removed){
   s.active=false;s.completed=true;s.fade=1;_showPlayer=true;actor->_visible=true;
   actor->_motion.controller.speed=1;if(!actor->assign(2,0,0x11,3))return false;s.actorClip=2;
   s.attackWait=30;_automaticCamera=true;memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();
   debug("HD Cabin encounter: source event100 phase25 completed1/45; normal player control restored");
  }
  return true;
 }
 // Bounded native pursuit/combat uses the original model, root-motion bank,
 // attack candidate windows and animated-joint contact services. It does not
 // claim the still-incomplete retail AI/scheduler as ready.
 s.attackWait=MAX(0.f,s.attackWait-units);
 if(s.stun>0){s.stun=MAX(0.f,s.stun-units);if(!s.stun){if(s.actorPhase==2){if(!actor->assign(9,0,0x10,3))return false;s.actorClip=9;s.actorPhase=3;}else{if(!actor->assign(2,0,0x11,3))return false;s.actorClip=2;s.actorPhase=0;}}return true;}
 uint complete=0;if(!queryCabinMotionCompletion(actor->_motion,complete,_status))return false;
 if(s.actorPhase==3){if(!complete)return true;s.actorPhase=0;if(!actor->assign(2,0,0x11,3))return false;s.actorClip=2;s.endurance=lisaSourceHealth(_progress.supplyDifficulty);}
 if(s.actorPhase==1){
  if(!s.attackHit && _playerDamage.reaction<0 && _playerDamage.invulnerability==0 && motionSignalFlags(actor->_motion.signals,4)){
   LisaActorState control;LisaActorReply reply;LisaActorCall player(kLisaPlayer);if(!actor->call(player,control,reply))return false;const auto target=reply.target.actor;
   LisaActorCall capsule(kLisaTargetCapsule);capsule.sourceAddress=0x5b3cc0;capsule.actor=target;if(!actor->call(capsule,control,reply))return false;
   const auto center=reply.p;bool hit=false;Math::Vector3d point;
   for(uint bone:{8U,13U,26U}){Math::Matrix4 now,previous;if(!actor->worldJoint(bone,false,now)||!actor->worldJoint(bone,true,previous))return false;
    LisaActorCall sweep(kLisaCapsuleSweep);sweep.sourceAddress=0x46d7d0;sweep.p=Math::Vector3d(center.x(),_playerPosition.y(),center.z());sweep.q=sweep.p+Math::Vector3d(0,160,0);sweep.x=40;sweep.y=15;sweep.r=now.getPosition();sweep.s=previous.getPosition();
    if(!actor->call(sweep,control,reply))return false;if(reply.value){hit=true;point=previous.getPosition();break;}}
   if(hit){actor->_childParentControl.attackDamage=s.damage;if(!actor->releaseHitAdmission()||!actor->queuePlayerHit(point,0))return false;s.attackHit=true;++s.playerHits;_sound->lisaCue(0x29,255,2);}
  }
  if(!complete)return true;s.actorPhase=0;s.attackWait=35;s.attackHit=false;if(!actor->assign(2,0,0x11,3))return false;s.actorClip=2;return true;
 }
 const auto toward=_playerPosition-actor->position();const float range=toward.x()*toward.x()+toward.z()*toward.z();
 const float angle=atan2f(toward.x(),toward.z());float difference=atan2f(sinf(angle-actor->_euler.y()),cosf(angle-actor->_euler.y()));
 const float yaw=actor->_euler.y()+CLIP(difference,-units*.025f,units*.025f);
 if(!s.attackWait && fabsf(toward.y())<55 && _playerDamage.reaction<0){
  LisaAttackCandidates candidates;if(!lisaCabinAttackCandidates(difference,range,false,candidates))return false;
  if(candidates.count || (range<=22500.f && fabsf(difference)<=.7853982f)){uint motion,damage;if(!lisaSelectCabinAttack(candidates,(_campaignRandom.next()&255),motion,damage)||!actor->assign(motion,0,0x10,3)){warning("HD Cabin encounter attack assignment failed: %s",_status.c_str());return false;}
   s.actorPhase=1;s.actorClip=motion;s.damage=damage;s.attackHit=false;_sound->lisaCue(0x20,220,1);return true;}
 }
 if(fabsf(toward.y())<55){
  Math::Vector3d target=_playerPosition;RouteState route;
  if(!routeWaypoint(_roomRoutes,_collisionMesh,actor->position(),_playerPosition,route,target))target=actor->position();
  const auto path=target-actor->position();Math::Vector3d movement(path.x(),0,path.z());const float length=movement.length();
  // Native steering retains source walk root distance, including its frame
  // wrap. Keep the player/body clearance and actual room walls authoritative.
  Math::Vector3d local;float next=0;
  const auto &clip=_lisaResources->assets.lisaMotions.clips[2];const float from=actor->_motion.controller.frame;
  if(length>70 && loopedRootTranslation(clip,from,units,local,next)){
   const float distance=MIN(length-65,sqrtf(local.x()*local.x()+local.z()*local.z()));
   if(distance>0)movement=movement*(distance/length);else movement=Math::Vector3d();
   auto position=actor->position();moveInRoom(_collisionMesh,position,movement,35);return actor->place(position,Math::Vector3d(0,yaw,0));
  }
 }
 return actor->place(actor->position(),Math::Vector3d(0,yaw,0));
}
bool ProbeEngine::cabinEncounterTarget(KnifeTarget &out)const{
 if(!_cabinEncounter||!_cabinEncounter->live||_cabinEncounter->active||_cabinEncounter->failed||_cabinEncounter->stun>0||!_lisaNative[0]||!_lisaNative[0]->bound())return false;
 auto actor=_lisaNative[0];KnifeTarget target;target.actor=_enemies.actors.size()+2;target.position=actor->position();
 Math::Matrix4 root;if(!actor->worldJoint(1,false,root))return false;
 KnifeCapsule body;body.bottom=Math::Vector3d(root.getPosition().x(),actor->position().y()+25,root.getPosition().z());body.height=125;body.radius=40;target.capsules.push_back(body);
 out=target;return true;
}
bool ProbeEngine::hitCabinEncounter(uint kind,const Math::Vector3d &feet){
 KnifeTarget target;if(!cabinEncounterTarget(target))return false;auto &s=*_cabinEncounter;auto actor=_lisaNative[0];uint damage;bool close;
 if(!lisaSourceIncomingDamage(kind,_progress.character==1,(feet-actor->position()).getSquareMagnitude(),false,damage,close))return false;
 _campaignRandom.next();s.endurance-=int32(damage);++s.weaponHits;_sound->lisaCue(0x32,255,3);
 if(s.endurance<=0 || close || kind==3){s.stun=300;s.actorPhase=2;s.attackHit=false;s.attackWait=35;if(!actor->assign(0x15,0,0x10,3))return false;s.actorClip=0x15;}
 else if(damage>=180){s.stun=20;s.actorPhase=3;if(!actor->assign(0x12,0,0x10,3))return false;s.actorClip=0x12;}
 // Lisa is not killed in the cabin. No persistent enemy-death/reward flags.
 return true;
}
} }
