/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "lisanative.h"
#include "lisanativechain.h"
#include "cabinnative.h"
#include "render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "engines/util.h"
#include "image/png.h"
#include <cmath>
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyLisaChain(){
 const auto fail=[&](const char*s){warning("HD Lisa chain detail: %s; %s",s,_status.c_str());_status=s;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=_focusPaused=_gameMenuOpen=false;_automaticCamera=false;
 for(uint character=0;character<2;++character){
  if(character)_progress.startJill();else _progress.startChris();
  const Math::Vector3d feet(-25,0,-609.5f),position(14.3f,0,-561);
  if(!loadRoom(3,0x14,&feet,14,1.39626348f)||!createLisaModel(0,position,-1.6231563f,2,0x11))return fail("Real Lisa model/room lifetime did not bind");
  auto actor=_lisaNative[0];LisaActorState state;LisaActorCall create(kLisaChainInitialize);create.sourceAddress=0x694390;create.a=22;LisaActorReply reply;
  const auto before=_progress;const auto random=_campaignRandom;
  // Exercise5E2670 against an actual second model, not a scripted fake host.
  if(!createLisaModel(1,position,-1.6231563f,0,0x11))return fail("Base initialization model fixture refused");
  auto base=_lisaNative[1];const auto baseIdentity=base->life().handle;const uint64 baseClock=base->motion().clockSteps;
  LisaActorCall initialize(kLisaBaseInitialize);initialize.sourceAddress=0x5e2670;
  if(!base->call(initialize,state,reply)||base->motion().model.slots[0].id!=0||base->motion().clockSteps!=baseClock||base->life().handle.low!=baseIdentity.low||base->life().handle.high!=baseIdentity.high)return fail("Source base initialization duplicated an actor or substituted a model clock");
  if(!base->retire())return false;_lisaNative[1].reset();base.reset();
  if(!actor->call(create,state,reply)||!actor->chain()||reply.target.actor!=actor->chain())return fail("Actual chain factory refused its parent/resource binding");
  const auto*chain=actor->chain();const auto identity=chain->life().handle;const auto binding=_nativeActorLives.resolve4EC610(identity);
  if(!binding.life||binding.owner!=chain||(identity.low&0x3e0)!=0xc0||uint16(identity.high)!=0||chain->points().size()!=8||chain->joints().size()!=9||chain->vertices().empty())return fail("Separate chain actor has no real source identity or posed mesh");
  LisaActorCall resolve(kLisaResolveTarget);resolve.actor=reply.target.actor;LisaActorReply target;
  if(!actor->call(resolve,state,target)||target.target.actor!=chain||target.target.query!=chain->life().query)return fail("Live chain target/query reference did not resolve through its actual owner");
  LisaActorCall common(kLisaBaseFrame);common.sourceAddress=0x5e2a40;state.units=1;
  const auto clockBefore=actor->motion().clockSteps;if(!actor->call(common,state,target)||actor->motion().clockSteps!=clockBefore)return fail("Source common frame advanced a model clock or refused its player/bone owners");
  uint moved=0;
  for(uint clip:{0U,2U,6U,10U,12U}){
   if(!actor->place(position,Math::Vector3d(0,-1.6231563f,0))||!actor->assign(clip,0,0x11,3))return fail("Original Lisa animation assignment refused");
   for(uint frame=0;frame<90;++frame){const auto previous=chain->points();if(!actor->advance(33))return fail("Current room chain/model clock or scene query refused");
    if(chain->parentEpoch()!=actor->motion().worldEpoch)return fail("Chain used a stale parent joint epoch");
    for(uint n=0;n<8;++n){const auto&p=chain->points()[n];for(uint k=0;k<3;++k)if(!std::isfinite(p.position.getData()[k]))return fail("Chain simulation produced nonfinite world points");moved+=(p.position-previous[n].position).length()>.001f;}
   }
  }
  if(chain->steps()<400||moved<300)return fail("Chain retained a static bind pose");
  const uint steps=chain->steps();const auto points=chain->points();_focusPaused=true;updateLisaModels(100);_focusPaused=false;_inventoryOpen=true;updateLisaModels(100);_inventoryOpen=false;
  if(chain->steps()!=steps)return fail("Paused native chain advanced its physics clock");
  for(uint n=0;n<8;++n)if((points[n].position-chain->points()[n].position).length()>.0001f)return fail("Paused native chain changed its pose");
  // Draw the actual skinned chain in the existing native room projection.
  bool visible=false;
  for(uint cut=14;cut<=20;++cut){if(!loadBackground(cut))return false;Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=cut;
   actor->chain()->draw(image,RoomProjection(_cameras[cut], kSceneWidth, kSceneHeight),depth,flash);uint pixels=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)pixels+=READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));
   if(pixels>20){visible=true;if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("lisa-chain-%u-%u.png",character,cut))).createWriteStream());if(!out||!Image::writePNG(*out,image)){image.free();return false;}}}
   image.free();
  }
  if(!visible)return fail("Live chain mesh was not visible in any encounter view");
  // The real unit virtual54 makes its priority precede group node0.
  // Put a real nonpinned point safely inside its edge, then move the parent:
  // first zero-time frame clamps against the OLD root, then node0 updates
  //the pinned root. Only the NEXT model frame clamps against that new root.
  auto*mutableChain=actor->_chain.get();const auto&resource=actor->_resources->assets;
  if(resource.chain.nodes[1].flags[1]||mutableChain->_callbacks.heads[resource.chainNodes.nodes[0]]!=8||mutableChain->_callbacks.nodes[0].priority50!=resource.chain.callbackPriority50+1)return fail("Actual unit54 priority propagation is missing");
  const auto root=chain->points()[0].position;auto direction=root-chain->points()[1].position;if(direction.length()<.01f)return false;direction/=direction.length();
  mutableChain->_points[1].position=root-direction*(chain->points()[0].length*.5f);const auto second=chain->points()[1].position;const auto shift=direction*(chain->points()[0].length*2);
  if(!actor->place(actor->position()+shift,Math::Vector3d(0,-1.6231563f,0))||!mutableChain->advance(0)||chain->steps()!=steps||(chain->points()[1].position-second).length()>.001f)return fail("Unit callback did not precede pinned-root group update on a zero-step frame");
  if(!mutableChain->advance(0)||chain->steps()!=steps||(chain->points()[1].position-second).length()<.01f)return fail("Next zero-step frame skipped the unit edge callback or invented a physics step");
  if(_progress.health!=before.health||memcmp(before.inventory.slots,_progress.inventory.slots,sizeof(before.inventory.slots))||memcmp(before.campaign.words,_progress.campaign.words,sizeof(before.campaign.words))||memcmp(random.words,_campaignRandom.words,sizeof(random.words))||_cabinNative->encounterReady())return fail("Chain mutated gameplay or fabricated complete encounter readiness");
  if(!actor->retire()||_nativeActorLives.resolve4EC610(identity).life||actor->chain()->advance(.033f))return fail("Retired chain retained a live actor/model owner");
  debug("HD Lisa chain profile%u: steps%u moving-nodes%u contacts%u; real parent/child namespaces, skinned frames, lifetime and pause PASS",character,steps,moved,chain->contacts());
 }
 debug("HD Lisa chain: PASS native em0af actor attached to current em0a joint22; actual CTC physics, parent CCL and room contacts, original motions, rendering, pause/lifetime and inventory/HP/RNG conservation. Full main AI/room encounter remains incomplete");return true;
}
} }
