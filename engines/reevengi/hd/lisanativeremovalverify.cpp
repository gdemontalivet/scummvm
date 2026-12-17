/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "lisanativelegs.h"
#include "engine.h"
#include "lisanative.h"
#include "lisanativechild.h"
#include "lisanativechain.h"
#include "cabinnative.h"
#include "common/debug.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyLisaRemoval(){
 const auto fail=[&](const char*s){warning("HD Lisa removal: %s; %s",s,_status.c_str());_status=s;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=_focusPaused=_gameMenuOpen=false;_automaticCamera=false;
 for(uint character=0;character<2;++character){
  const auto setup=[&](){if(character)_progress.startJill();else _progress.startChris();const Math::Vector3d feet(-25,0,-609.5f),position(14.3f,0,-561);return loadRoom(3,0x14,&feet,14,0)&&createLisaModel(0,position,0,0,0x11)&&_lisaNative[0]->createChildModels(1,0,1);};
  if(!setup())return fail("Actual main/1570/five children failed");auto actor=_lisaNative[0];const auto before=_progress;const auto random=_campaignRandom;const auto serial=_nativeActorSerial.counter;const auto clock=actor->motion().clockSteps;const auto pose=actor->motion().published;
  CabinNativeHandle ids[6];ids[0]=actor->_life.handle;for(uint i=0;i<5;++i)ids[i+1]=actor->_children[i]->_life.handle;
  const auto freeBefore=_nativeActorLives.freeCount();
  if(!removeNativeLisaMain3C(*actor)||actor->bound()||actor->_life.stateLow3()!=3||!actor->_life.present||actor->_retired||!actor->_created||!actor->_legs||actor->_legs->controllerLife().parent1CD0||actor->_removedChildren.size()!=5)return fail("Source removal destroyed retained model/1570/child objects");
  for(uint i=0;i<6;++i)if(_nativeActorLives.resolve4EC610(ids[i]).life||_nativeActorLives.freeOrder()[freeBefore+i]!=(ids[i].high>>16))return fail("Source registry did not recycle main BEFORE its five children");
  for(uint i=0;i<5;++i)if(actor->_children[i]||actor->_removedChildren[i]->_life.stateLow3()!=3||!actor->_removedChildren[i]->_life.present||actor->_removedChildren[i]->_retired)return fail("17C8 pointer removal did not retain its actual child allocation");
  if(actor->advance(33)||actor->motion().clockSteps!=clock||actor->motion().published!=pose||actor->publishCaptureLink()||!actor->_legs->postVirtual28())return fail("Removed actor resumed model clocks, or retained1570 post was lost");
  if(_progress.health!=before.health||memcmp(before.inventory.slots,_progress.inventory.slots,sizeof(before.inventory.slots))||memcmp(before.campaign.words,_progress.campaign.words,sizeof(before.campaign.words))||memcmp(random.words,_campaignRandom.words,sizeof(random.words))||_nativeActorSerial.counter!=serial||_cabinNative->encounterReady())return fail("Removal changed HP/bag/story/RNG/serial or enabled incomplete encounter");
  if(!actor->retire()||actor->_legs)return fail("Later hard cleanup retained a controller allocation");
  // Whole actual tree: main common removal, registered chain actor/unit,
  // then five pointer children. Every allocation/history survives source3C.
  if(!setup())return fail("Chain removal checkpoint failed");actor=_lisaNative[0];LisaActorState state;LisaActorReply reply;LisaActorCall init(kLisaChainInitialize);init.sourceAddress=0x694390;init.a=22;
  if(!actor->call(init,state,reply)||!actor->_chain)return false;auto*chain=actor->_chain.get();
  const auto points=chain->points();const auto vertices=chain->vertices();const auto pointStorage=chain->_points.data();const auto frameStorage=chain->_frames.data();const auto steps=chain->steps();
  CabinNativeHandle tree[7];tree[0]=actor->_life.handle;tree[1]=chain->_life.handle;for(uint i=0;i<5;++i)tree[i+2]=actor->_children[i]->_life.handle;
  const auto freeTree=_nativeActorLives.freeCount();
  if(!chain->_unitPresent||chain->_unit.parent54!=chain||chain->_unit.groups[0].owner4!=&chain->_unit||!chain->_unit.groups[0].active18||chain->_callbacks.modelOwner!=&chain->_joints||chain->_callbacks.nodes.size()!=9)return fail("Actual chain modifier/unit/model owners were substituted");
  for(uint i=0;i<9;++i)if(chain->_callbacks.nodes[i].physical<0)return fail("Original chain callback did not register");
  chain->_callbacks.model498=0;for(auto&f:chain->_callbacks.flags94)f&=~0x10000U;
  if(!removeNativeLisaMain3C(*actor)||actor->_chain1738.high!=0xffff0000U||actor->_removedChildren.size()!=5||chain->bound()||!chain->_life.present||chain->_life.stateLow3()!=3||chain->_retired||!chain->_unitPresent||chain->_unit.flags0C!=0xf4ffb||chain->_unit.groups[0].active18)return fail("Source chain actor/unit removal did not retain allocation and remove bindings");
  for(uint i=0;i<7;++i)if(_nativeActorLives.resolve4EC610(tree[i]).life||_nativeActorLives.freeOrder()[freeTree+i]!=(tree[i].high>>16))return fail("Actual registry removal order is not main, chain, five children");
  for(const auto&n:chain->_callbacks.nodes)if(n.physical!=-1||n.previous!=-1||n.next!=-1||n.rank4C!=0xffffffffU)return fail("Group or unit root callback retained its registration");
  if(chain->_unit.parent54!=chain||chain->_unit.groups[0].owner4!=&chain->_unit||chain->_points.data()!=pointStorage||chain->_frames.data()!=frameStorage||chain->_callbacks.model498||chain->advance(.033f)||chain->routeBody()||chain->steps()!=steps||!chain->removeVirtual3C())return fail("Source removal cleared owner/storage, marked removed-model hierarchy or resumed physics");
  for(auto f:chain->_callbacks.flags94)if(f&0x10000)return fail("Removed chain model was marked as a living hierarchy");
  for(uint i=0;i<points.size();++i)if(points[i].position!=chain->points()[i].position||points[i].previous!=chain->points()[i].previous)return fail("Source removal changed chain point history");
  for(uint i=0;i<vertices.size();++i)if(vertices[i]!=chain->vertices()[i])return fail("Source removal republished a skin snapshot");
  if(!actor->retire()||chain->_unitPresent)return fail("Later hard cleanup retained a unit binding");
  // Unit protection skips state and unbind; actor removal still precedes
  // it and prevents future frame/draw. These are distinct source lifetimes.
  if(!setup())return false;actor=_lisaNative[0];if(!actor->call(init,state,reply))return false;chain=actor->_chain.get();chain->_unit.flags0C|=0x2000;const auto protectedFlags=chain->_unit.flags0C;
  if(!removeNativeLisaMain3C(*actor)||chain->_unit.flags0C!=protectedFlags||!chain->_unit.groups[0].active18||chain->bound()||chain->advance(.033f))return fail("Unit protection was lost or let removed actor resume");
  for(const auto&n:chain->_callbacks.nodes)if(n.physical<0)return fail("Protected unit callbacks were detached");
  debug("HD Lisa removal: character%u actual main/1570/chain-unit/five children retained, registry order, callback detach/protection, no clocks, hard cleanup PASS",character);
 }
 debug("HD Lisa removal: PASS admitted current native constructor fields; full effect/1574/FB4 owners and ordinary encounter remain incomplete");return true;
}
} }
