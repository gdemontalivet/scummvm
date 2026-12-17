/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "lisanative.h"
#include "cabinnative.h"
#include "common/debug.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyLisaReactions(){
 const auto fail=[&](const char*s){warning("HD Lisa reactions detail: %s; %s",s,_status.c_str());_status=s;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=_focusPaused=_gameMenuOpen=false;_automaticCamera=false;
 for(uint character=0;character<2;++character)for(uint action:{0x18U,0x19U})for(uint producer=0;producer<2;++producer){
  if(character)_progress.startJill();else _progress.startChris();const uint maximum=_progress.health;
  const Math::Vector3d feet(-25,0,-609.5f),position(14.3f,0,-561);
  if(!loadRoom(3,0x14,&feet,14,0)||!createLisaModel(0,position,0,2,0x11))return fail("Native player/room/Lisa lifetime failed");
  auto actor=_lisaNative[0];LisaActorState parent;parent.setting=1;parent.variant=1;parent.attackDamage=200;
  LisaActorCall child(kLisaChildrenInitialize);child.sourceAddress=0x5b59d0;child.a=0;LisaActorReply reply;
  if(!actor->call(child,parent,reply))return fail("Actual source attacker setup failed");
  const auto before=_progress;const uint sounds=_sound->playerCombatSoundsPlayed();const auto queuedRandom=_campaignRandom;
  const float sign=action==0x18 ? 1.f:-1.f;
  // A genuine source damage publication selects the side reaction from the
  // current target heading. No fabricated reaction, HP shortcut or pose clock.
  if(!producer){if(!actor->queuePlayerHit(feet+Math::Vector3d(sign*100,0,0),0))return fail("Source child side-hit queue refused");}
  else{
   // Exercise the exact primitives used by the main action7/8 decision
   //kernel, including real player physical joints and shared admission.
   LisaActorCall get(kLisaPlayer);if(!actor->call(get,parent,reply)||!reply.target.actor)return false;const auto target=reply.target.actor;
   LisaActorCall capsule(kLisaTargetCapsule);capsule.sourceAddress=0x5b3cc0;capsule.actor=target;if(!actor->call(capsule,parent,reply))return fail("Real current-player capsule owner refused");const auto center=reply.p;
   LisaActorCall joint(kLisaBoneCurrent);joint.actor=target;joint.a=1;if(!actor->call(joint,parent,reply)||(Math::Vector3d(reply.p.x(),0,reply.p.z())-Math::Vector3d(center.x(),0,center.z())).length()>.001f)return fail("Player capsule lost its actual animation-ID1 X/Z anchor");
   LisaActorCall sweep(kLisaCapsuleSweep);sweep.sourceAddress=0x46d7d0;sweep.p=center;sweep.p.y()=feet.y();sweep.q=sweep.p+Math::Vector3d(0,160,0);sweep.x=40;sweep.y=15;sweep.r=sweep.p+Math::Vector3d(10,80,0);sweep.s=sweep.p+Math::Vector3d(-10,80,0);
   if(!actor->call(sweep,parent,reply)||!reply.value)return fail("Original main bone/player capsule contact missed");sweep.r.x()+=1000;sweep.s.x()+=1000;if(!actor->call(sweep,parent,reply)||reply.value)return fail("Original main capsule sweep invented a distant contact");
   LisaActorCall admit(kLisaHitAdmission);admit.sourceAddress=0x5e2c30;admit.a=admit.b=1;if(!actor->call(admit,parent,reply)||!reply.value)return fail("Main attack did not acquire the real shared admission mask");if(!actor->call(admit,parent,reply)||reply.value)return fail("Main attack acquired an already occupied shared mask");
   LisaActorCall damage(kLisaPlayerHit);damage.sourceAddress=0x474aa0;damage.actor=target;damage.a=200;if(!actor->call(damage,parent,reply)||reply.value)return fail("Main direct-damage request failed or predicted an incorrect death");
   LisaActorCall react(kLisaPlayerReaction);react.sourceAddress=0x475380;react.actor=target;react.a=action;react.x=10;if(!actor->call(react,parent,reply))return fail("Main side-reaction packet producer refused");
  }
  if(!drainLisaPlayerHits())return fail("Source side-hit ingress refused");
  CampaignRandom delivered=queuedRandom;delivered.next();delivered.next();if(memcmp(delivered.words,_campaignRandom.words,sizeof(delivered.words)))return fail("Source direct producer/receiver did not consume their two exact RNG draws");
  const uint expected=action==0x18 ? 17:16;
  if(uint(_playerDamage.reaction)!=action||_motionIndex!=expected||_progress.health!=maximum-200||_nativePlayer.receivedDirect!=1||_nativePlayer.receivedContact!=1)return fail("Side packet did not select original clip or damage exactly once");
  if(_sound->playerCombatSoundsPlayed()!=sounds)return fail("Side pain sound fired before source frame1");
  const auto rng=_campaignRandom;
  if(!updatePlayerDamage(33)||_sound->playerCombatSoundsPlayed()!=sounds||memcmp(rng.words,_campaignRandom.words,sizeof(rng.words)))return fail("Fractional frame below1 emitted sound or consumed RNG");
  CampaignRandom once=rng;once.next();
  if(!updatePlayerDamage(33)||_sound->playerCombatSoundsPlayed()!=sounds+1||memcmp(once.words,_campaignRandom.words,sizeof(once.words))||_nativePlayer.motionSource15EC!=1)return fail("Frame1 did not select the source sound/motion-source state exactly once");
  const float paused=_playerDamage.frame;_focusPaused=true;updatePlayerControl(100);_focusPaused=false;if(_playerDamage.frame!=paused)return fail("Focus pause advanced side-hit recovery");
  memset(_keys,1,sizeof(_keys));
  for(uint i=0;i<300&&_playerDamage.reaction>=0;++i){const float prior=_playerDamage.frame;const uint last=_motions[expected].frames-1;
   if(!updatePlayerDamage(33))return fail("Actual side animation/recovery owner refused");
   if(prior+.99f<float(last)&&_playerDamage.reaction<0)return fail("Movement input shortened the source side motion");
  }
  memset(_keys,0,sizeof(_keys));
  if(_playerDamage.reaction>=0||_playerDamage.invulnerability||_nativePlayer.ingress.latch||_nativePlayer.ingress.invulnerability||_nativePlayer.ingress.primary!=1||_nativePlayer.ingress.parameter!=1||_nativePlayer.motionSource15EC!=2||_nativePlayer.motionSource15F0!=4)return fail("Source5046F0 failed to return normal control/motion-source state");
  if(_sound->playerCombatSoundsPlayed()!=sounds+1||memcmp(once.words,_campaignRandom.words,sizeof(once.words)))return fail("Side recovery repeated source pain or consumed extra RNG");
  if(_progress.health!=maximum-200||_progress.equippedWeapon!=before.equippedWeapon||memcmp(before.inventory.slots,_progress.inventory.slots,sizeof(before.inventory.slots))||memcmp(before.campaign.words,_progress.campaign.words,sizeof(before.campaign.words))||_cabinNative->encounterReady())return fail("Side recovery changed bag/story, repeated damage or enabled incomplete encounter");
  const auto recovered=_playerPosition;_keys[0]=true;for(uint i=0;i<5;++i)updatePlayerControl(33);_keys[0]=false;
  if((_playerPosition-recovered).length()<.1f)return fail("Player could not move after original side recovery");
  debug("HD Lisa reactions: player%u producer%u source action%02x clip%u frame1 sound and exact RNG, single damage, no input shortening, normal recovery and movement PASS",character,producer,action,expected);
 }
 debug("HD Lisa reactions: PASS main attack physical-joint/capsule/admission/direct-hit primitives and original18/19 side-hit packets reach actual Chris/Jill, correct16/17 motions, frame1 source pain/RNG, uninterrupted recovery and controls; bag/story conserved. Full Cabin encounter remains incomplete");return true;
}
} }
