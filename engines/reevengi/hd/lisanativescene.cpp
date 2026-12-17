/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "lisanativelegs.h"
#include "engine.h"
#include "lisanative.h"
#include "lisanativechild.h"
#include "cabinnativepost.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::createLisaModel(uint slot,const Math::Vector3d&position,float yaw,uint motion,uint flags){
 if(slot>=2||_lisaNative[slot]||!_roomMode||_customRoom||_stage!=3||_room!=0x14||!_roomCollision)return false;
 if(!_lisaResources){
  Common::SharedPtr<LisaNativeResources> resources(new LisaNativeResources());
  Common::SharedPtr<LisaNativeLegResources> legs(new LisaNativeLegResources());
  const auto game=ConfMan.getPath("path");Common::File file;ArcIndex archive;
  if(!file.open(Common::FSNode(game.join("nativePC/arc/room/st03/r314.arc")))||!archive.load(file,_status)||!loadCabinAssets(file,archive,game,resources->assets,_status)||!loadCabinMirrorAssets(game,resources->mirrors,_status)||!loadCabinSourceBounds(game,resources->bounds,_status)||!loadLisaNativeLegResources(game,*legs,_status))return false;
  resources->legs=legs;
  _lisaResources=resources;
 }
 Common::SharedPtr<LisaNativeActor> actor(new LisaNativeActor(*this,slot,_lisaResources));_lisaNative[slot]=actor;
 if(!actor->createModel(position,yaw,motion,flags)){_lisaNative[slot].reset();return false;}
 return true;
}
bool ProbeEngine::createLisaSourceActor(uint slot,uint pattern,uint local){
 if(_stage!=3 || _room!=0x14 || _customRoom || pattern<1 || pattern>2 || pattern>=_enemySpawns.patterns.size())return false;
 const auto &group=_enemySpawns.patterns[pattern];if(local>=group.count || group.first+local>=_enemySpawns.spawns.size())return false;
 const auto &spawn=_enemySpawns.spawns[group.first+local];
 // Source4BD390 binds the one-entry persistent identity table at410.
 if(spawn.index>=group.resourceCount || group.resources[spawn.index]!=19 || spawn.number!=0 || spawn.setting>2)return false;
 const auto priorRandom=_campaignRandom;
 if(!createLisaModel(slot,spawn.position,spawn.angles.y(),0,0))return false;
 if(!_lisaNative[slot]->initializeSource(_progress.supplyDifficulty,spawn.setting,spawn.type,410)){
  _lisaNative[slot]->retire();_lisaNative[slot].reset();_campaignRandom=priorRandom;return false;
 }
 return true;
}
bool ProbeEngine::lisaModelsPresent()const{for(const auto&a:_lisaNative)if(a&&a->bound())return true;return false;}
void ProbeEngine::clearLisaModels(){if(_cabinEncounter){_cabinEncounter.reset();_showPlayer=true;if(_sound)_sound->transitionMusic(false);}for(auto&actor:_lisaNative){if(actor)actor->retire();actor.reset();}}
bool ProbeEngine::updateLisaModels(uint32 elapsed){
 bool changed=false;Common::Array<LisaNativeActor*> advanced;for(auto&actor:_lisaNative)if(actor){
  const auto anchor=actor->position();
  bool failed=false;const bool moved=actor->advance(elapsed,&failed);if(failed){if(_cabinEncounter){_cabinEncounter->failed=true;warning("HD Cabin encounter model failed: %s",_status.c_str());}return false;}
  // The bounded Cabin steering adapter supplies walk displacement through the
  // room capsule. Do not also apply the raw model root's walk displacement.
  if(moved && _cabinEncounter && !_cabinEncounter->active && _cabinEncounter->actorClip==2)
   if(!actor->place(anchor,actor->_euler)){if(_cabinEncounter){_cabinEncounter->failed=true;warning("HD Cabin encounter placement failed: %s",_status.c_str());}return false;}
  if(moved&&actor->child(0)&&!actor->advanceChildren(elapsed)){if(_cabinEncounter){_cabinEncounter->failed=true;warning("HD Cabin encounter child failed: %s",_status.c_str());}return false;}
  if(moved)advanced.push_back(actor.get());changed|=moved;
 }
 // Current partial model path delegates its post to the one actual5E2D70
 // component, shared with LisaActorHost. Player fields prepare once per batch.
 // A complete20/24/28 dispatcher must replace this phase, not run it twice.
 for(auto*actor:advanced)for(auto&child:actor->_children)if(child&&!_nativeControl.suppressesActorPost()&&!child->publishCaptureLink())return false;
 if(!advanced.empty()&&!_nativeControl.suppressesActorPost())prepareLisaPlayerMessageFields();
 for(auto*actor:advanced)if(!postNativeLisaBody5E2D70(*actor))return false;

 return changed;
}
void ProbeEngine::drawLisaModels(Graphics::Surface&screen,const RoomProjection&projection,Common::Array<float>&depth,const ActorFlash&flash){for(auto&actor:_lisaNative)if(actor)actor->draw(screen,projection,depth,flash);}
} }
