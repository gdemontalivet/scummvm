/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "lisanative.h"
#include "lisanativechild.h"
#include "cabinnative.h"
#include "common/debug.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyLisaMovies(){
 const auto fail=[&](const char*s){warning("HD Lisa movies detail: %s; %s",s,_status.c_str());_status=s;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=_focusPaused=_gameMenuOpen=false;_automaticCamera=false;
 for(uint character=0;character<2;++character){
  if(character)_progress.startJill();else _progress.startChris();const Math::Vector3d feet(-25,0,-609.5f),position(14.3f,0,-561);
  if(!loadRoom(3,0x14,&feet,14,0)||!createLisaModel(0,position,-1.6231563f,0,0x11))return fail("Actual room/player/parent movie lifetime failed");
  auto actor=_lisaNative[0];LisaActorState state;state.setting=1;state.variant=1;state.commonFlags=1;LisaActorReply reply;
  for(uint i=0;i<5;++i){LisaActorCall create(kLisaChildrenInitialize);create.sourceAddress=0x5b59d0;create.a=i;if(!actor->call(create,state,reply))return fail("Actual child movie resource/parent ownership failed");}
  const auto before=_progress;const auto serial=_nativeActorSerial.counter;const auto random=_campaignRandom;const auto identity=actor->life().handle;
  LisaActorCall query(kLisaCommonScriptMotion);query.sourceAddress=0x4fb250;const auto pose=actor->motion().published;const auto previous=actor->motion().previous;const auto cache=actor->motion().currentWorldCache;const auto snapshot=actor->motion().snapshotEpoch;const auto clocks=actor->motion().clockSteps;
  if(actor->movie1540()||!actor->call(query,state,reply)||actor->motion().clockSteps!=clocks||actor->motion().published!=pose)return fail("Original1540 zero branch sampled or clocked a model");
  LisaActorCall blend(kLisaMotionBlend);blend.a=0;blend.b=2;blend.d=0x11;blend.e=3;blend.f=128;
  if(!actor->call(blend,state,reply)||actor->motion().model.slots[1].id==0xffff)return fail("Actual secondary channel fixture did not bind");
  if(!actor->scriptMotion571E20(state,0,0,0x10,0)||actor->movie1540()!=1||state.main!=4||state.action||state.phase||state.subphase||!(actor->life().query&0x40)||actor->motion().model.slots[1].id!=0xffff||actor->motion().clockSteps!=clocks||actor->motion().published!=pose||actor->motion().previous!=previous||actor->motion().currentWorldCache!=cache||actor->motion().snapshotEpoch!=snapshot)return fail("571E20 did not disable actual secondary/bind movie without a model pass");
  for(uint i=0;i<5;++i){auto*child=const_cast<LisaNativeChild*>(actor->child(i));const auto childClock=child->motion().clockSteps;const auto childPose=child->motion().published;const auto childCache=child->motion().currentWorldCache;const auto childPrevious=child->motion().previous;
   if(!child->scriptMotion571E20(0,0,0x10,0)||child->control().primary!=4||child->control().action||child->control().phase||child->control().parameter||child->control().scripted1540!=1||!(child->life().query&0x40)||child->motion().clockSteps!=childClock||child->motion().published!=childPose||child->motion().currentWorldCache!=childCache||child->motion().previous!=childPrevious)return fail("Child571E20 did not bind its real per-child movie without a clock");
  }
  const auto assigned=actor->motion().controller;const auto assignedQuery=actor->life().query;
  if(actor->scriptMotion571E20(state,0xff,0,0x10,0)||actor->motion().controller.motion!=assigned.motion||actor->motion().controller.frame!=assigned.frame||actor->life().query!=assignedQuery||actor->movie1540()!=1)return fail("Unbound movie clip was accepted or partially changed actual movie state");
  _status.clear();
  for(uint repeat=0;repeat<20;++repeat){const auto frame=actor->motion().model.slots[0].frame;
   if(!actor->call(query,state,reply)||reply.value||actor->motion().clockSteps!=clocks||actor->motion().model.slots[0].frame!=frame||actor->motion().published!=pose||actor->motion().previous!=previous||actor->motion().currentWorldCache!=cache||actor->motion().snapshotEpoch!=snapshot)return fail("Repeated4FB250 getter invented completion or another clock");
  }
  if(memcmp(random.words,_campaignRandom.words,sizeof(random.words)))return fail("Movie assignment/query consumed random numbers");
  uint steps=0;bool complete=false;
  for(;steps<1800&&!complete;++steps){
   const auto clock=actor->motion().clockSteps;const auto frame=actor->motion().model.slots[0].frame;
   if(!actor->call(query,state,reply)||actor->motion().clockSteps!=clock||actor->motion().model.slots[0].frame!=frame)return fail("Main movie getter advanced a model frame");
   if(!actor->advance(33)||!actor->advanceChildren(33)||actor->motion().clockSteps!=clock+1)return fail("Actual movie model/child step failed or advanced twice");
   if(!actor->call(query,state,reply))return false;complete=reply.value;
   for(uint i=0;i<5;++i){const auto*c=actor->child(i);if(c->motion().clockSteps!=steps+1)return fail("Child movie model step was missing or duplicated");complete&=c->control().motion.result!=0;}
  }
  if(!complete||steps<2)return fail("Actual main/child movies failed to reach source wrapper completion");
  const auto afterStepsRandom=_campaignRandom;const auto completePose=actor->motion().published;const auto completeClock=actor->motion().clockSteps;
  _focusPaused=true;updateLisaModels(100);_focusPaused=false;_inventoryOpen=true;updateLisaModels(100);_inventoryOpen=false;
  if(actor->motion().clockSteps!=completeClock||actor->motion().published!=completePose)return fail("Paused movie advanced the model owner");
  if(!actor->endMovie571EA0(state)||actor->movie1540()||(actor->life().query&0x40)||state.main!=4||actor->motion().clockSteps!=completeClock||actor->motion().published!=completePose)return fail("571EA0 changed clocks/primary or failed to clear movie/query");
  for(uint i=0;i<5;++i){auto*c=const_cast<LisaNativeChild*>(actor->child(i));const auto clock=c->motion().clockSteps;const auto oldPose=c->motion().published;
   if(!c->endMovie571EA0()||c->control().scripted1540||c->control().parameter1500||(c->life().query&0x40)||c->control().primary!=4||c->motion().clockSteps!=clock||c->motion().published!=oldPose)return fail("Child571EA0 invented a primary handback/clock or retained movie/query");
  }
  if(!actor->call(query,state,reply)||actor->motion().clockSteps!=completeClock||_nativeActorSerial.counter!=serial||actor->life().handle.low!=identity.low||_progress.health!=before.health||_progress.equippedWeapon!=before.equippedWeapon||memcmp(before.inventory.slots,_progress.inventory.slots,sizeof(before.inventory.slots))||memcmp(before.campaign.words,_progress.campaign.words,sizeof(before.campaign.words))||_cabinNative->encounterReady())return fail("Movie bridge fabricated an actor, full encounter, clock or gameplay changes");
  if(memcmp(afterStepsRandom.words,_campaignRandom.words,sizeof(afterStepsRandom.words)))return fail("Movie exit/no-op query consumed random numbers");
  if(!actor->retire()||actor->scriptMotion571E20(state,0,0,0x10,0)||actor->call(query,state,reply))return fail("Retired movie retained native model ownership");
  for(uint i=0;i<5;++i){auto*c=const_cast<LisaNativeChild*>(actor->child(i));if(c->scriptMotion571E20(0,0,0x10,0)||c->endMovie571EA0())return fail("Retired child movie retained native ownership");}
  debug("HD Lisa movies: profile%u real main/five child movies complete after%u model steps, no-clock entry/query/exit and lifetime/conservation PASS",character,steps);
 }
 debug("HD Lisa movies: PASS actual571E20/571EA0 main and five child LMT owners,4FB250/5027A0 completion without clocks, real model advancement, pause and conservation; full outer AI/post/room encounter remains incomplete");return true;
}
} }
