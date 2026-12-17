/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "lisanative.h"
#include "lisanativechild.h"
#include "lisanativechain.h"
#include "cabinnative.h"
#include "common/debug.h"
#include "common/endian.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyLisaConstructor(){
 const auto fail=[&](const char *message){warning("HD Lisa constructor detail: %s",_status.c_str());_status=message;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_roomMode=true;_automaticCamera=false;
 uint profiles=0;
 for(uint character=0;character<2;++character)for(uint difficulty=0;difficulty<4;++difficulty)for(uint pattern:{1U,2U}){
  if(character)_progress.startJill(difficulty);else _progress.startChris(difficulty);
  const Math::Vector3d entry(-25,0,-609.5f);if(!loadRoom(3,0x14,&entry,14,1.39626348f))return false;
  const auto before=_progress;const auto random=_campaignRandom;const auto &group=_enemySpawns.patterns[pattern];const auto spawn=_enemySpawns.spawns[group.first];
  if(!createLisaSourceActor(0,pattern,0) || !_lisaNative[0])return fail("Actual EMS Lisa constructor refused");
  auto actor=_lisaNative[0];const auto &state=actor->sourceControl();
  RoomReverbSetting reverb;
  if(!_sound||!_sound->verifyRoomReverb(_status)||!_sound->roomReverb(reverb)||!reverb.present||reverb.sourceIndex!=78||reverb.preset!=1)return fail("Actual cabin reverb resource/room state failed binding");
  //Directed source sound geometry uses the actual room scene and camera
  //positions, independently of the still unbound mixer wet/spatial backend.
  const auto soundClock=actor->motion().clockSteps;const auto soundRoot=actor->position();uint soundQueries=0,soundAttenuated=0;
  for(const auto&camera:_cameras){const Math::Vector3d listener(camera.position[0],camera.position[1],camera.position[2]);float scale=-1;
   if(!actor->queryRoomSoundScale(listener,soundRoot,scale)||(scale!=1.f&&scale!=.8f&&scale!=.5f))return fail("Actual4E33E0 directed sound geometry refused or returned an invented scale");++soundQueries;soundAttenuated+=scale<1;
  }
  if(!soundQueries||actor->motion().clockSteps!=soundClock||actor->position()!=soundRoot)return fail("Sound occlusion changed a model clock/root");
  debug("HD Lisa sound room: %u actual camera/scene query paths, %u attenuated; no model/root mutation",soundQueries,soundAttenuated);
  if(!state.initialized || state.refused || state.configuration!=difficulty || state.setting!=spawn.setting || state.variant!=spawn.type || state.persistentId!=410 || state.position!=spawn.position || state.health!=lisaSourceHealth(difficulty) || state.main!=1 || state.action!=(spawn.setting==1 ? 10U:11U))return fail("Authored Lisa fields were not published from the real constructor");
  if(actor->_constructingSource || actor->_effectProvider15B0!=actor->_resources || actor->_effectProvider15B0->assets.sourceLisaEffect.empty() || !actor->chain() || !actor->chain()->bound())return fail("Constructor lost its real provider, chain or entry ownership");
  if(actor->life().flags0C!=0x14ff9 || actor->life().executionGroup()!=127)return fail("Source base/model constructor flags were replaced by diagnostic model flags");
  const auto &motion=actor->motion();if(state.motionA!=(spawn.setting==1 ? 12U:2U) || state.motionA!=motion.controller.motion || state.motionFrame!=motion.controller.frame || !(state.commonFlags&1) || !(state.bodyFlags&0x80000000U) || (state.query&0xc))return fail("Source scripted Lisa state/motion/query profile differs");
  for(uint child=0;child<5;++child)if(!state.children[child] || !actor->child(child) || !actor->child(child)->life().present || _nativeActorLives.resolve4EC610(actor->child(child)->life().handle).owner!=actor->child(child))return fail("Actual five-child constructor ownership is incomplete");
  for(const auto &effect:actor->_removal.effects1610)if(!effect.invalid())return fail("Resource provider was incorrectly treated as a live effect instance");
  auto expected=random;const float a=float((byte(expected.next())*15>>8)+30),b=float((byte(expected.next())*120>>8)+240),c=float((byte(expected.next())*120>>8)+240),d=float((byte(expected.next())*120>>8)+240),e=float((byte(expected.next())*15>>8)+30);
  if(state.clock16AC!=a || state.clock16B0!=b || state.clock16B4!=c || state.clock16B8!=d || state.clock16BC!=e || memcmp(expected.words,_campaignRandom.words,sizeof(expected.words)))return fail("Source constructor clock/RNG order differs");
  const auto gates=_nativeControl;for(uint which=0;which<2;++which){auto &word=which ? _nativeControl.word34:_nativeControl.word30;word|=2;
   const auto prefix=actor->_frame20;const auto pose=motion.published;const auto steps=motion.clockSteps;bool failed=true;
   if(actor->advance(33,&failed) || failed || motion.published!=pose || motion.clockSteps!=steps || actor->_frame20.anchor1670!=prefix.anchor1670)return fail("Suppressed source constructor entered the missing scheduler or pose prefix");_nativeControl=gates;
  }
  const auto clock=motion.clockSteps;const auto rng=_campaignRandom;bool rejected=false;
  if(actor->advance(33,&rejected) || !rejected || actor->motion().clockSteps!=clock)return fail("Source constructor silently used the partial model scheduler");_status.clear();
  if(actor->initializeSource(difficulty,spawn.setting,spawn.type,410) || createLisaSourceActor(0,pattern,0) || createLisaSourceActor(1,0,0) || actor->motion().clockSteps!=clock || memcmp(rng.words,_campaignRandom.words,sizeof(rng.words)))return fail("Duplicate or unsupported constructor changed active ownership");
  // Invoke the real5B40A0 logic API on the genuinely constructed state.
  // This is deliberately not an outer20/24/28 tick: no model/post is smuggled in.
  if(!actor->advanceSourceLogic(1) || actor->motion().clockSteps!=clock || actor->sourceControl().refused || !actor->sourceControl().target)return fail("Constructed Lisa first source logic pass has a missing owner or added a model clock");
  if(actor->motion().controller.speed!=state.motionSpeed || actor->body().root.offset.y()!=state.bodyHeight1104 || actor->body().root.offset.z()!=state.bodySpeed1108 || actor->body().root.height!=state.bodyFall1118)return fail("Source logic writes did not reach the current model/body fields");
  if(actor->body().flags1684!=state.flags || actor->body().root.flags!=state.bodyFlags111E)return fail("Source AI and collision flags have separate live copies");
  // Stage the actual model owner separately: direct AI speed must reach
  // the channel at487C40, never by advancing a clock inside virtual90.
  const float frame=motion.controller.frame;
  if(pattern==1 && (state.motionSpeed!=0 || motion.model.slots[0].speed!=1 || motion.controller.publishedSpeed!=1))return fail("AI pause propagated into a channel before source model maintenance");
  if(!actor->advanceSourceMotion572BC0() || motion.clockSteps!=clock+1 || motion.model.slots[0].speed!=state.motionSpeed || (pattern==1 && motion.controller.frame!=frame))return fail("Actual572BC0 tail ignored source AI speed or added clocks");
  const float publishedFrame=motion.controller.frame;
  if(!actor->advanceSourceLogic(1) || state.motionFrame!=publishedFrame || motion.clockSteps!=clock+1)return fail("Next source logic did not read the model-published frame");
  if(pattern==1){
   // Explicit room-signal fixture; this is not a played event100 proof.
   actor->_childParentControl.commonFlags|=2;
   if(!actor->advanceSourceLogic(1) || state.phase!=1 || motion.controller.speed!=1 || motion.model.slots[0].speed!=0 || motion.clockSteps!=clock+1)return fail("Script signal lost its direct speed write or synchronized the channel early");
   if(!actor->advanceSourceMotion572BC0() || motion.clockSteps!=clock+2 || motion.controller.frame!=frame+1 || motion.model.slots[0].speed!=1)return fail("Actual model did not resume on the source script signal");
  }
  // Reached recovery-phase fixture on the real36/37 model channels. Its
  // direct byte write precedes487290 in the same AI call; importing an
  // unsynchronized wrapper here used to discard the calculated weight.
  auto &control=actor->_childParentControl;LisaActorCall blend(kLisaMotionBlend);blend.sourceAddress=0x680f60;blend.a=0x24;blend.b=0x25;blend.d=0x11;LisaActorReply reply;
  if(!actor->call(blend,control,reply))return fail("Original recovery blend model resources are missing");
  control.main=2;control.action=4;control.phase=3;control.elapsed=150;control.duration=300;control.clock16C4=10;
  const auto recoveryClock=motion.clockSteps;
  if(!actor->advanceSourceLogic(1) || state.blendWeight!=127 || motion.controller.weight!=127 || motion.model.slots[1].weight!=127*.003921568859368563f || state.elapsed!=151 || motion.clockSteps!=recoveryClock)return fail("Recovery blend weight was lost across the actual completion primitive");
  Math::Matrix4 oldRoot,newRoot;if(!actor->worldJoint(0,false,oldRoot))return false;
  // Reached landing-phase fixture:5B40A0 writes actorY=300 before
  //476160/680FB0. The assignment must not move any cached model nodes.
  control.main=1;control.action=6;control.phase=3;
  if(!actor->advanceSourceLogic(1) || state.phase!=4 || state.position.y()!=300 || actor->position().y()!=300 || actor->body().position.y()!=300 || !actor->worldJoint(0,false,newRoot) || newRoot!=oldRoot || motion.clockSteps!=recoveryClock)return fail("Landing root write was lost at a primitive boundary or prematurely reposed cached bones");
  // Real native movement and the body skip producer also write the same
  // source fields. A later primitive must not restore their old copies.
  const auto shifted=actor->position()+Math::Vector3d(17,0,-9);
  if(!actor->place(shifted,Math::Vector3d(0,state.yaw,0)) || state.position!=shifted)return fail("Native placement did not update the canonical source root");
  control.flags|=0x100;
  LisaActorCall current(kLisaBoneCurrent);current.a=0;
  if(!actor->call(current,control,reply) || !actor->resolveBody() || (state.flags&0x100) || (actor->body().flags1684&0x100) || !actor->call(current,control,reply) || (actor->body().flags1684&0x100) || actor->position()!=shifted || motion.clockSteps!=recoveryClock)return fail("Body skip/placement fields were restored from a stale source copy");
  actor->_body.flags1684|=0x2000; //Actual shared field, imported at virtual90 entry.
  if(!actor->advanceSourceLogic(1) || !(state.query&0x40) || !(actor->life().query&0x40) || !(actor->body().queryFlags&0x40) || motion.clockSteps!=recoveryClock)return fail("Source per-frame query publication did not reach the actual actor/body owners");
  // Actual registered-player contact, with a controlled overlapping stance.
  // Other registered children/pickups keep their REAL query-disabled gates.
  CabinNativeLifeBinding own;own.life=&actor->_life;own.owner=actor.get();
  const auto playerBinding=_nativeActorLives.resolve4EC610(_nativePlayer.life.handle);
  LisaPairActor ownBody,playerBody;bool mapped=false;Math::Vector3d ownBone,playerBone,ownCenter,playerCenter;
  if(!actor->place(entry,Math::Vector3d()) || !actor->pairBody(own,ownBody) || !actor->pairBody(playerBinding,playerBody) ||
     !actor->bone(ownBody.body.actor,1,mapped,ownBone) || !sourceLisaCircleCenter(ownBody.body,ownBody.body.root,mapped,ownBone,ownCenter,_status) ||
     !actor->bone(playerBody.body.actor,1,mapped,playerBone) || !sourceLisaCircleCenter(playerBody.body,playerBody.body.root,mapped,playerBone,playerCenter,_status))return fail("Registered actual player/Lisa circle owners refused");
  auto overlap=actor->position()+Math::Vector3d(playerCenter.x()-ownCenter.x(),0,playerCenter.z()-ownCenter.z());
  if(!actor->place(overlap,Math::Vector3d()))return false;
  Math::Matrix4 physicalBefore,physicalAfter,previousBefore,previousAfter;
  if(!actor->worldJoint(1,false,physicalBefore) || !actor->worldJoint(1,true,previousBefore))return false;
  const auto beforePair=actor->position(),playerPosition=_playerPosition;const auto rendered=motion.published;uint32 pairResult=99;
  if(!actor->queryBodyActors(pairResult) || actor->position()==beforePair || _playerPosition!=playerPosition || motion.clockSteps!=recoveryClock || motion.published!=rendered ||
     !actor->worldJoint(1,false,physicalAfter) || !actor->worldJoint(1,true,previousAfter) || previousAfter!=previousBefore ||
     (physicalAfter.getPosition()-physicalBefore.getPosition()-actor->position()+beforePair).length()>.001f)return fail("Live actor-pair correction moved the player, old pose or model clock instead of current Lisa physical caches");
  if(!actor->pairBody(own,ownBody) || !actor->bone(ownBody.body.actor,1,mapped,ownBone) || !sourceLisaCircleCenter(ownBody.body,ownBody.body.root,mapped,ownBone,ownCenter,_status) ||
     (Math::Vector3d(ownCenter.x(),0,ownCenter.z())-Math::Vector3d(playerCenter.x(),0,playerCenter.z())).length()<54.99f || pairResult!=0)return fail("Source pair separation or last-candidate result differs");
  // Full98 order: interpolate every time; clear9C contact even when query8
  // is off; preserve skip100 when8C is false, consume it on forced10 once.
  LisaActorCall query(kLisaSetQuery);query.a=0xc;query.b=0;if(!actor->call(query,control,reply))return false;
  actor->_previous10B0=actor->position();actor->_flags1440&=~0x10U;actor->_body.flags1684|=0x100;
  actor->_body.pairContact11B0=9;actor->_body.pairLow11B4=8;actor->_body.pairHigh11B8=7;
  const auto centerBefore=actor->body().root.storedCenter;const int updates=actor->_dimensions.updates;
  if(!actor->advanceSourceBody() || actor->_dimensions.updates!=updates-1 || actor->body().pairContact11B0 || actor->body().pairLow11B4!=0xffffffffU || actor->body().pairHigh11B8!=0xffff0000U || !(actor->body().flags1684&0x100))return fail("Virtual98 changed dimensions/contact/unchanged-root order");
  actor->_flags1440|=0x10;
  if(!actor->advanceSourceBody() || (actor->_flags1440&0x10) || (actor->body().flags1684&0x100) || actor->body().root.storedCenter!=centerBefore || motion.clockSteps!=recoveryClock)return fail("Virtual98 force/skip path repeated ground work or recached a source center");
  // Real floor branch with query8 off, not a fabricated contact/miss.
  if(!actor->place(entry,Math::Vector3d()) || !actor->refreshCenters4741B0(_status))return false;
  query.a=4;query.b=1;if(!actor->call(query,control,reply))return false;actor->_flags1440|=0x10;
  if(!actor->advanceSourceBody() || !actor->body().floorClass || motion.clockSteps!=recoveryClock)return fail("Virtual98 did not enter the actual room-floor owner");
  // Unknown live bodies must refuse; a stale attachment is valid absence.
  CabinNativeLife unknown;cabinNativeConstructIdentity5F66C0(_nativeActorSerial,unknown);cabinNativeIdentityBits(unknown,0xfffffc1fU,5U<<5);
  unknown.present=true;unknown.flags0C=1;unknown.query=9;bool registered=false;
  if(!_nativeActorLives.register4EC3A0(unknown,&unknown,unknown.handle.low,0,registered,_status)||!registered)return false;
  LisaBodyAttached attachment;if(actor->attached(unknown.handle.low,unknown.handle.high,attachment))return fail("Unknown reached attachment acquired a fabricated body");_status.clear();
  query.a=8;query.b=1;if(!actor->call(query,control,reply))return false;
  if(actor->queryBodyActors(pairResult))return fail("Unknown registered body was silently omitted from source enumeration");_status.clear();
  const auto stale=unknown.handle;if(!_nativeActorLives.unregister4EC260(unknown,_status))return false;
  if(!actor->attached(stale.low,stale.high,attachment) || attachment.present || motion.clockSteps!=recoveryClock)return fail("Stale attachment was retained or clocked");
  // Two actual source actors exercise the source equal-priority address
  // tie and6811C0, rather than faking another body or applying it immediately.
  if(!createLisaSourceActor(1,pattern==1?2:1,0))return fail("Second source actor for the body-pair handoff refused");
  auto twin=_lisaNative[1];auto*mover=reinterpret_cast<uintptr_t>(actor.get())<reinterpret_cast<uintptr_t>(twin.get())?actor.get():twin.get();auto*receiver=mover==actor.get()?twin.get():actor.get();
  const auto &secondGroup=_enemySpawns.patterns[2];const auto away=_enemySpawns.spawns[secondGroup.first].position;
  if(!mover->place(away,Math::Vector3d())||!receiver->place(away,Math::Vector3d()))return false;
  LisaActorCall enable(kLisaSetQuery);enable.a=8;enable.b=1;
  if(!mover->call(enable,mover->_childParentControl,reply)||!receiver->call(enable,receiver->_childParentControl,reply))return false;
  CabinNativeLifeBinding mb,rb;mb.life=&mover->_life;mb.owner=mover;rb.life=&receiver->_life;rb.owner=receiver;
  LisaPairActor mp,rp;Math::Vector3d mn,rn,mc,rc;
  if(!mover->pairBody(mb,mp)||!receiver->pairBody(rb,rp)||!mover->bone(mp.body.actor,1,mapped,mn)||!sourceLisaCircleCenter(mp.body,mp.body.root,mapped,mn,mc,_status)||!receiver->bone(rp.body.actor,1,mapped,rn)||!sourceLisaCircleCenter(rp.body,rp.body.root,mapped,rn,rc,_status))return false;
  if(!receiver->place(receiver->position()+Math::Vector3d(mc.x()-rc.x(),0,mc.z()-rc.z()),Math::Vector3d()))return false;
  mover->_body.root.flags|=8;receiver->_body.root.flags&=~uint16(8);
  const auto receiverRoot=receiver->position(),moverRoot=mover->position();const auto receiverClock=receiver->motion().clockSteps,moverClock=mover->motion().clockSteps;
  const auto receiverPose=receiver->motion().published;
  if(!mover->queryBodyActors(pairResult)||receiver->pendingDisplacement10D0()==Math::Vector3d()||receiver->position()!=receiverRoot||mover->position()!=moverRoot||receiver->motion().published!=receiverPose||receiver->motion().clockSteps!=receiverClock||mover->motion().clockSteps!=moverClock)return fail("Body pair failed to queue correction in the real second actor's10D0");
  const auto queued=receiver->pendingDisplacement10D0();
  if(!receiver->prepareBodyRootFrame()||receiver->pendingDisplacement10D0()!=Math::Vector3d()||receiver->previousRoot10B0()!=receiverRoot||(receiver->position()-receiverRoot-queued).length()>.001f||receiver->motion().clockSteps!=receiverClock)return fail("Next real root preparation lost or repeated the queued pair correction");
  const auto twinIdentity=twin->life().handle;
  if(!actor->attached(twinIdentity.low,twinIdentity.high,attachment)||!attachment.present||!twin->retire()||!actor->attached(twinIdentity.low,twinIdentity.high,attachment)||attachment.present)return fail("Actual live/retired source attachment resolution differs");
  // Real572BC0 motion tail, deliberately separate from the still missing
  //84 sound backend/preamble and24 resource jobs. Pin a real mapped bone;
  //the cached Y/W are irrelevant. Movement shifts current physical nodes
  //after ONE skeletal clock, preserving the just-published previous points.
  if(!actor->assign(12,0,0x11,0) || !actor->modelPass(0))return fail("Anchor fixture could not bind the actual original model clip");
  Math::Matrix4 anchorBefore,anchorAfter,historyAfter;
  if(!actor->worldJoint(1,false,anchorBefore))return false;
  const auto anchorRoot=actor->position();const auto anchorClock=motion.clockSteps;const float anchorFrame=motion.controller.frame;
  actor->_common.base.boneIds[0]=0x12340001;
  const auto aim=anchorBefore.getPosition()+Math::Vector3d(8,9999,-3);
  actor->_common.base.points[0]=Math::Vector4d(aim.x(),aim.y(),aim.z(),7);
  const auto cachedAnchor=actor->_common.base.points[0];
  actor->_parameter1500=0x103;actor->_flags1440=0x200;actor->_units1C=.5f;
  if(!actor->advanceSourceMotion572BC0() || motion.clockSteps!=anchorClock+1 || motion.controller.frame!=anchorFrame+.5f || actor->_parameter1500 || (actor->_flags1440&0x250)!=0x250 || actor->position().y()!=anchorRoot.y() || state.position!=actor->position() ||
     !actor->worldJoint(1,false,anchorAfter) || !actor->worldJoint(1,true,historyAfter) || actor->_common.base.points[0]!=cachedAnchor ||
     fabsf(anchorAfter.getPosition().x()-aim.x())>.001f || fabsf(anchorAfter.getPosition().z()-aim.z())>.001f || (historyAfter.getPosition()-anchorBefore.getPosition()).length()>.001f)return fail("Actual572BC0 did not anchor current physical nodes after one retained1C clock while preserving94 history");
  // Its bit10 must reach the following98 even if10B0 equals the corrected
  //root. Use the real skip100 branch to isolate admission from floor motion.
  actor->_previous10B0=actor->position();actor->_body.flags1684|=0x100;actor->_life.query&=~0xcU;
  if(!actor->advanceSourceBody() || (actor->_flags1440&0x10) || (actor->body().flags1684&0x100) || motion.clockSteps!=anchorClock+1)return fail("Motion anchor failed to admit the following98 once without another skeletal clock");
  actor->_common.base.boneIds[1]=0xffffffffU;actor->_parameter1500=0x113;
  if(!actor->advanceSourceMotion572BC0() || actor->_parameter1500 || motion.clockSteps!=anchorClock+2)return fail("Disabled selected anchor skipped skeletal maintenance or retained its one-shot parameter");
  //681BA0 refreshes home10C0/bit40 after sampled-root changes. Otherwise
  //the next681410 root preparation can translate already-published physical
  //bones again using an obsolete home. Use a stale-home fixture to catch it.
  actor->_home=actor->position()+Math::Vector3d(17,0,-9);actor->_flags1440=0x200;actor->_parameter1500=0;
  const auto rootClock=motion.clockSteps;
  if(!actor->advanceSourceMotion572BC0()||actor->_home!=actor->position()||actor->_flags1440!=0x240||motion.clockSteps!=rootClock+1)return fail("Actual48 failed to publish sampled root home/bit40");
  const auto rootCacheRevision=motion.cacheRevision;const auto rootPoint=actor->position();
  if(!actor->prepareBodyRootFrame()||motion.cacheRevision!=rootCacheRevision||actor->position()!=rootPoint||actor->_previous10B0!=rootPoint||actor->_flags1440!=0x200||motion.clockSteps!=rootClock+1)return fail("Next root preparation translated the model a second time or repeated its clock");
  if(_progress.health!=before.health || _progress.equippedWeapon!=before.equippedWeapon || memcmp(&_progress.inventory,&before.inventory,sizeof(before.inventory)) || memcmp(_progress.campaign.words,before.campaign.words,sizeof(before.campaign.words)) || !_cabinNative || _cabinNative->encounterReady())return fail("Partial runtime constructor changed gameplay state or enabled the unready encounter");
  // Real room retirement releases the source provider and all seven actor
  // registrations. Keep references to prove they become stale, not dangling.
  const auto identity=actor->life().handle;
  if(!loadRoom(1,6) || actor->bound() || actor->_effectProvider15B0 || _nativeActorLives.resolve4EC610(identity).owner)return fail("Constructed Lisa survived actual room retirement");
  ++profiles;debug("HD Lisa constructor profile: character%u difficulty%u pattern%u setting%u variant%u HP%d, five source RNG draws, real main/five children/chain/provider PASS",character,difficulty,pattern,spawn.setting,spawn.type,state.health);
 }
 debug("HD Lisa constructor: PASS %u original EMS profiles, constructor clocks/RNG and real source flags; live logic/model/body fields, registered player separation,98 dimensions/9C/8C/A0 and room floor, two-actor6811C0 handoff,572BC0 retained1C skeletal/anchor/next98 order, retirement/conservation. Reached fixtures are not an ordinary encounter/complete scheduler proof",profiles);return true;
}
} }
