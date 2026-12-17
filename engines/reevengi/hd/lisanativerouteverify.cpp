/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "cabinnative.h"
#include "lisanative.h"
#include "lisanativechain.h"
#include "cabinitems.h"
#include "common/debug.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyLisaRouting(){
 const auto fail=[&](const char*s){warning("HD Lisa routing detail: %s; %s",s,_status.c_str());_status=s;return false;};
 const auto same=[](const CrowRouteState&a,const CrowRouteState&b){return a.flags==b.flags&&a.current==b.current&&a.destination==b.destination&&a.start==b.start&&a.cached==b.cached&&a.enabled==b.enabled;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=_focusPaused=_gameMenuOpen=false;
 for(uint character=0;character<2;++character){
  if(character)_progress.startJill();else _progress.startChris();const Math::Vector3d feet(-25,0,-609.5f);
  if(!loadRoom(3,0x14,&feet,14,1.39626348f)||!_cabinNative||_cabinNative->worldActorCount()!=4||_nativeActorLives.categoryCount(6)!=3||_nativeActorLives.categoryCount(9)!=1||_nativeActorLives.freeCount()!=59)return fail("Actual Cabin world/player source registrations differ");
  auto world=_cabinNative;CabinNativeHandle identities[4];
  for(uint i=0;i<4;++i){const auto&life=world->worldLife(i);identities[i]=life.handle;
   if(!life.present||life.category()!=(i==1?9U:6U)||(life.handle.high&0xffff)||life.stateLow3()!=2||!_nativeActorLives.resolve4EC610(life.handle).owner)return fail("World constructor category/level/lifetime differs");
   if(i&&((identities[i].low&0xfffffc00U)-(identities[i-1].low&0xfffffc00U))!=1024)return fail("World owners lost original File/box/Crank/map constructor order");
  }
  RouteActorRegistry registry;if(!world->routeActors(registry)||registry.entries.size()!=3)return fail("Actual route registry omitted world pickups or included category9 box");
  for(const auto&e:registry.entries)if(!e.body||e.body->shapeFlags||e.body->extentX!=10||e.body->extentY!=10||e.body->extentZ!=10||e.stateLow3!=2||!(e.queryFlags&1))return fail("Route world body was inferred from render bounds instead of original nonbox fields");
  if(_nativeRouteManager.limited||_nativeRouteManager.range!=1000||_roomRoutes.points.empty())return fail("Actual route manager constructor or authored Cabin graph differs");
  const uint graphPoints=_roomRoutes.points.size();
  if(!createLisaModel(0,Math::Vector3d(14.3f,0,-561),-1.6231563f,2,0x11))return fail("Actual Lisa route owner failed");
  auto actor=_lisaNative[0];LisaActorState state;LisaActorReply reply;LisaActorCall player(kLisaPlayer);
  LisaActorCall chain(kLisaChainInitialize);chain.sourceAddress=0x694390;chain.a=22;
  if(!actor->call(chain,state,reply)||!actor->chain()||!world->routeActors(registry)||registry.entries.size()!=4)return fail("Registered chain did not publish its actual category6 route body");
  const RouteActorRegistryEntry*chainEntry=nullptr;
  if(!lookupRouteActor(registry,actor->chain()->life().handle.low,chainEntry)||chainEntry->body!=actor->chain()->routeBody()||!chainEntry->body||chainEntry->body->shapeFlags||chainEntry->body->extentX!=10||chainEntry->body->extentY!=10||chainEntry->body->extentZ!=10||chainEntry->body->position!=Math::Vector3d()||chainEntry->body->offset!=Math::Vector3d())return fail("Chain route body was omitted or inferred from world chain/render bounds");
  if(!actor->call(player,state,reply)||!reply.target.actor)return fail("Route did not acquire the actual current player reference");
  LisaActorCall route(kLisaRouteTarget);route.sourceAddress=0x4f0110;route.actor=reply.target.actor;
  const auto rng=_campaignRandom;const auto bag=_progress.inventory;const auto flags=_progress.campaign;uint queries=0,blocked=0,direct=0,limited=0;
  // Controlled on-floor source-graph stances exercise actual room rays and
  // owned registry bodies. This is not a naturally driven full AI pursuit.
  for(const auto&a:_roomRoutes.points)for(const auto&b:_roomRoutes.points){
   float ay,by;if(!floorHeight(_collisionMesh,a.position.x(),a.position.z(),a.position.y(),200,200,ay)||!floorHeight(_collisionMesh,b.position.x(),b.position.z(),b.position.y(),200,200,by))continue;
   const Math::Vector3d origin(a.position.x(),ay,a.position.z());_playerPosition=Math::Vector3d(b.position.x(),by,b.position.z());
   if(!actor->place(origin,Math::Vector3d(0,-1.6231563f,0)))return fail("Actual source graph stance could not place Lisa");state.position=actor->position();
   if(!actor->call(route,state,reply)||state.actorFlags1578!=actor->route().flags)return fail("Actual room/registry4F0110 route service refused");
   ++queries;if(actor->route().cached){++blocked;_nativeRouteManager.limited=true;_nativeRouteManager.range=0;
    if(!actor->call(route,state,reply))return fail("Actual distance-limited routing refused");limited+=!actor->route().cached;
    _nativeRouteManager.limited=false;_nativeRouteManager.range=1000;
   }else{++direct;if(reply.p!=_playerPosition)return fail("Clear actual room route did not return the live player position");}
  }
  if(!queries||!blocked||!direct||!limited)return fail("Source-graph route fixtures lacked actual obstruction/direct/distance-gate witnesses");
  CabinR314Call lock(kCabinGlobalBit);lock.a=0x2c;lock.b=17;lock.c=1;CabinR314Reply ignored;
  if(!world->call(lock,ignored)||!actor->call(route,state,reply)||_nativeRouteManager.limited||_nativeRouteManager.range!=1000)return fail("Campaign pause2C was confused with actual route-manager2C/30");
  lock.c=0;if(!world->call(lock,ignored))return fail("Private source pause checkpoint did not release");
  // A registered reached category5 actor with an unbound body is a refusal,
  // never an invented empty registry. Real source handles/slots are used.
  CabinNativeLife unknown;cabinNativeConstructIdentity5F66C0(_nativeActorSerial,unknown);cabinNativeIdentityBits(unknown,0xfffffc1fU,5U<<5);unknown.present=true;unknown.flags0C=2;unknown.query=1;bool registered=false;
  if(!_nativeActorLives.register4EC3A0(unknown,&unknown,unknown.handle.low,0,registered,_status)||!registered)return fail("Unknown reached-body refusal checkpoint failed");
  unknown.query=0;
  if(!actor->call(route,state,reply))return fail("Unreached unknown body blocked routing despite its real query flag being clear");
  unknown.query=1;
  const auto before=actor->route();const uint prior=state.actorFlags1578;reply.p=Math::Vector3d(123,456,789);
  const bool accepted=actor->call(route,state,reply);const bool conserved=same(before,actor->route())&&prior==state.actorFlags1578&&reply.p==Math::Vector3d(123,456,789);
  if(!_nativeActorLives.unregister4EC260(unknown,_status)||accepted||!conserved)return fail("Missing reached route body was ignored or changed route/output");
  if(memcmp(rng.words,_campaignRandom.words,sizeof(rng.words))||memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots))||memcmp(flags.words,_progress.campaign.words,sizeof(flags.words)))return fail("Routing changed HP-independent RNG/inventory/story state");
  const auto prefix=Common::String::format("lisa-routing-world-private-%u",character);
  ProgressState refused;if(writeProgress(_progress,"lisa-routing-active-must-refuse",refused))return fail("Transient Lisa model was saved before source retirement");
  clearLisaModels(); // End this private routing checkpoint; no encounter flag.
  if(actor->chain()->routeBody())return fail("Retired chain retained a route-body binding");
  if(!saveProgress(prefix.c_str()))return fail("Native world lifetime disk checkpoint failed");
  uint file=~0U;for(uint i=0;i<_pickups.size();++i)if(_pickups[i].item==229)file=i;
  if(file==~0U)return fail("Actual file world owner is absent");const auto&area=_events[_pickups[file].event];Math::Vector3d center;for(const auto&p:area.polygon)center+=Math::Vector3d(p.getX()*.25f,area.floor*12.5f,p.getY()*.25f);
  bool reachable=false;
  for(int x=-100;x<=100&&!reachable;x+=10)for(int z=-100;z<=100&&!reachable;z+=10){float y;const Math::Vector3d p=center+Math::Vector3d(x,0,z);
   if(floorHeight(_collisionMesh,p.x(),p.z(),center.y(),30,30,y)){_playerPosition=Math::Vector3d(p.x(),y,p.z());for(uint d=0;d<16&&!reachable;++d){_playerYaw=d*float(M_PI)/8;reachable=canReachWorldPickup(3,0x14,area,_playerPosition,_playerYaw);}}
  }
  if(!reachable||!interactCabinWorldItem(file)||!_progress.campaign.get(3,502)||!world->routeActors(registry)||registry.entries.size()!=2||_nativeActorLives.resolve4EC610(identities[0]).life)return fail("Normal File29 pickup did not retire its actual route world owner");
  for(uint i=0;i<40&&!_dialogPages.empty();++i)closeDialog(true);
  // Actual disk load restores an older uncollected state while outgoing
  // flags say collected. Constructors must use INCOMING progress.
  if(!loadProgress(prefix.c_str())||_progress.campaign.get(3,502)||!_cabinNative||_cabinNative->worldActorCount()!=4||!_cabinNative->routeActors(registry)||registry.entries.size()!=3)return fail("Normal older disk load lost an incoming uncollected world owner");
  const RoomDoor outside=_doors[0];if(!loadRoom(outside.stage,outside.room,&outside.destination,outside.cut,outside.yaw)||_nativeActorLives.categoryCount(6)||_nativeActorLives.categoryCount(9)||_nativeActorLives.freeCount()!=63)return fail("Room departure retained registered Cabin world owners");
  for(const auto&h:identities)if(_nativeActorLives.resolve4EC610(h).life)return fail("Departed world source handle stayed live");
  // External shared owners must not postpone source deregistration.
  if(world->worldActorCount()||actor->life().present)return fail("External shared ownership kept source room lifetimes alive");
  debug("HD Lisa routing: character%u graph%u, actual queries%u blocked%u direct%u limited%u, shared source world actors, normal File29 removal, older disk restore and room retirement PASS",character,graphPoints,queries,blocked,direct,limited);
 }
 _status.clear();debug("HD Lisa routing: PASS actual route/registry/world lifetimes for C/J; private stance/service checkpoints, full ordinary AI/leg/chain/encounter still incomplete");return true;
}
} }
