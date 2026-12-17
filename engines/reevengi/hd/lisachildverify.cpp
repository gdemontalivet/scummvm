/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "lisanative.h"
#include "lisanativechild.h"
#include "cabinnative.h"
#include "common/debug.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyLisaChildren(){
 const auto fail=[&](const char*message){warning("HD Lisa children detail: %s",_status.c_str());_status=message;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=false;_focusPaused=false;_gameMenuOpen=false;
 for(uint character=0;character<2;++character){
  const uint serialBefore=_nativeActorSerial.counter;
  if(character)_progress.startJill();else _progress.startChris();const Math::Vector3d spawn(-25,0,-609.5f),lisa(14.3f,0,-561);
  if(!loadRoom(3,0x14,&spawn,14,1.39626348f)||!createLisaModel(0,lisa,-1.6231563f,2,0x11))return fail("Actual Lisa parent model failed");
  auto actor=_lisaNative[0];const CabinNativeHandle parentIdentity=actor->life().handle;
  if(_nativeActorSerial.counter!=serialBefore+6||actor->life().category()!=4||(parentIdentity.high&0xffff)!=2||_nativeActorLives.resolve4EC610(parentIdentity).owner!=actor.get())return fail("Actual Lisa parent did not bind its source constructor identity and level2 after the player and four world owners");
  CabinNativeHandle uncached=parentIdentity;uncached.high=0xffff0002U;uncached.low^=31;
  if(_nativeActorLives.resolve4EC610(uncached).owner!=actor.get())return fail("Actual Engine source serial fallback failed without the cached slot");
  const auto flags=_progress.campaign;const auto bag=_progress.inventory;const auto hp=_progress.health;
  LisaActorState initializing;initializing.setting=1;initializing.variant=1;initializing.commonFlags=1;
  for(uint i=0;i<5;++i){LisaActorCall create(kLisaChildrenInitialize);create.sourceAddress=0x5b59d0;create.a=i;LisaActorReply reply;
   if(!actor->call(create,initializing,reply)||!reply.value)return fail("Original Lisa initializer child callback failed to create its actual Engine actor");
  }
  for(uint i=0;i<5;++i){const auto*c=actor->child(i);if(!c||!c->control().initialized||c->control().family1460!=9||c->control().modelChannelCount!=2||c->motion().child!=int(i)||c->motion().previousParts.size()!=16||c->control().action!=2)return fail("Child source constructor/profile does not match five independent owned LMTs");}
  CabinNativeHandle childIdentities[5];
  if(_nativeActorSerial.counter!=serialBefore+11||_nativeActorLives.freeCount()!=53||_nativeActorLives.categoryCount(4)!=6)return fail("Five native child constructions did not share the actual parent/world/global registry owner");
  for(uint i=0;i<5;++i){
   const auto*c=actor->child(i);childIdentities[i]=c->life().handle;
   LisaActorCall request(kLisaActorLifetime);request.sourceAddress=0x5b40a0;request.a=i;LisaActorState state;LisaActorReply reply;
   if(c->control().parentIdentity!=actor->life().token()||c->life().category()!=4||(childIdentities[i].high&0xffff)!=2||c->life().executionGroup()!=16||_nativeActorLives.resolve4EC610(childIdentities[i]).owner!=c||!actor->call(request,state,reply)||(reply.a&7)!=1)return fail("Native child parent/lifetime query still uses a host pointer, local alias or wrong source registration");
   for(uint j=0;j<i;++j)if(childIdentities[i].low==childIdentities[j].low)return fail("Independent native children share a source serial");
  }
  const auto rngBefore=_campaignRandom;
  for(uint frame=0;frame<30;++frame)updateGameplayStep(33);
  for(uint i=0;i<5;++i)if(actor->child(i)->motion().clockSteps!=30||actor->child(i)->control().action!=2)return fail("Source dormant child did not run exactly one model clock per actual gameplay step");
  const auto rngPaused=_campaignRandom;const auto framePaused=actor->child(0)->motion().published;
  _focusPaused=true;updateLisaModels(100);_focusPaused=false;_inventoryOpen=true;updateLisaModels(100);_inventoryOpen=false;updateLisaModels(0);
  if(actor->child(0)->motion().clockSteps!=30||actor->child(0)->motion().published!=framePaused||memcmp(rngPaused.words,_campaignRandom.words,sizeof(rngPaused.words)))return fail("Paused child controller consumed a model or shared RNG update");
  actor->setChildParentFlags(3);
  for(uint frame=0;frame<120;++frame)updateGameplayStep(33);
  if(!memcmp(rngBefore.words,_campaignRandom.words,sizeof(rngBefore.words)))return fail("Source child scale/idle decisions did not use the actual shared RNG owner");
  for(uint i=0;i<5;++i){const auto&c=*actor->child(i);const auto&m=c.motion();const auto&s=c.control();if(m.clockSteps!=150||!m.published||m.published->worldJoints.size()!=16||s.action!=0||(s.phase!=1&&s.phase!=2)||m.intervals.channels[1].motion!=0xffff||s.model.slots[2].id!=0xffff)return fail("Source idle child failed its real two-channel decision/model pipeline");}
  // Exact source secondary-family lookup under the prepared actual bank.
  const uint requests=_sound->lisaChildRequests(),misses=_sound->lisaChildMisses();bool miss=false;
  if(_sound->lisaChildCue(64,actor->position(),miss)||_sound->lisaChildRequests()!=requests)return fail("Unsupported child cue changed the current bank request owner");
  if(!_sound->lisaChildCue(45,actor->position(),miss)||!miss||_sound->lisaChildRequests()!=requests+1||_sound->lisaChildMisses()!=misses+1)return fail("Child cue45 did not retain its real +40 lookup miss");
  const uint64 clocks=actor->child(0)->motion().clockSteps;const auto previous=actor->child(0)->motion().previous;const auto before=actor->child(0)->motion().published->worldJoints[0].getPosition();
  const auto parentPosition=actor->position();const Math::Vector3d delta(23,0,-11);
  if(!actor->place(parentPosition+delta,Math::Vector3d(0,-1.6231563f,0))||actor->child(0)->motion().clockSteps!=clocks||actor->child(0)->motion().previous!=previous||(actor->child(0)->motion().published->worldJoints[0].getPosition()-before-delta).length()>.02f)return fail("Child no-clock parent placement changed its history or failed its actual world attachment");
  if(!actor->place(lisa,Math::Vector3d(0,-1.6231563f,0))||!loadBackground(14))return fail("Child live room capture placement failed");draw();
  if(ConfMan.hasKey("hd_transition_capture")){const auto name=Common::String::format("lisa-children-%u.png",character);Common::ScopedPtr<Common::WriteStream> file(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());if(!file||!Image::writePNG(*file,_scene))return fail("Child actual room render could not save");}
  if(_progress.health!=hp||memcmp(flags.words,_progress.campaign.words,sizeof(flags.words))||memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots))||_cabinNative->encounterReady())return fail("Child source control fabricated HP/inventory/story or whole encounter readiness");
  Math::Matrix4 retiredBone;
  if(!actor->retire()||_lisaNative[0].get()!=actor.get()||actor->worldJoint(0,false,retiredBone)||actor->createModel(lisa,0,2,0x11)||_nativeActorLives.resolve4EC610(parentIdentity).life||_nativeActorLives.freeCount()!=59)return fail("Deferred native removal left a resolvable actor or allowed its source identity to revive");
  const auto exit=_doors[0];if(!loadRoom(exit.stage,exit.room,&exit.destination,exit.cut,exit.yaw)||lisaModelsPresent()||_nativeActorLives.freeCount()!=63||_nativeActorLives.resolve4EC610(parentIdentity).life||actor->life().present||actor->life().stateLow3()!=3)return fail("Room retirement retained a registered Lisa even while an external shared owner is alive");
  for(uint i=0;i<5;++i)if(_nativeActorLives.resolve4EC610(childIdentities[i]).life||actor->child(i)->life().present||actor->child(i)->life().stateLow3()!=3)return fail("A retained child still resolved after source removal");
  if(character==0){
   if(!loadRoom(3,0x14,&spawn,14,1.39626348f))return fail("Source registry reuse proof could not re-enter the actual Cabin");
   bool reused=false;
   for(uint trial=0;trial<64&&!reused;++trial){
    if(!createLisaModel(0,lisa,-1.6231563f,2,0x11))return fail("Actual native actor could not use a recycled source registry slot");
    const auto current=_lisaNative[0]->life().handle;reused=(current.high>>16)==(parentIdentity.high>>16);
    if(current.low==parentIdentity.low||_nativeActorLives.resolve4EC610(parentIdentity).life||_nativeActorLives.resolve4EC610(current).owner!=_lisaNative[0].get())return fail("A recycled actual native slot resolved the removed parent serial");
    clearLisaModels();
   }
   if(!reused||_nativeActorLives.freeCount()!=59||_nativeActorSerial.counter<=serialBefore+11)return fail("Actual native actor retirement never exercised source slot reuse or reset the global constructor serial");
  }
  debug("HD Lisa children: character%u five real LMT/model/source controllers,150 actual Engine steps, shared RNG scaling/idle, parent-world placement, sparse source audio routing, pause and room retirement PASS",character);
 }
 debug("HD Lisa children: PASS two current Engine profiles; five dormant/idle child control/model owners. Actual source initializer child callbacks, Engine FC0/FC4 parent/child lookup, source lifetime and recycled-slot rejection verified; autonomous child attack and full retail Lisa AI remain unbound; separate native Cabin gameplay is not assessed by this component proof");_status.clear();return true;
}
} }
