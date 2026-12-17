/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_ROUTEACTORREGISTRY_H
#define REEVENGI_HD_ROUTEACTORREGISTRY_H
#include "common/array.h"
#include "common/scummsys.h"
namespace Reevengi { namespace HD {
struct RouteActorBox;
// Explicit snapshot of actual manager registration, actor+c state, and FF4
// query flags. Body remains owned by the actual actor; absence is not invented
// geometry. Rendering visibility and alive/dead state do not replace these.
struct RouteActorRegistryEntry {
 uint32 identity=0,packedCategory=0,queryFlags=0;
 uint16 slot=0;
 byte stateLow3=0;
 const RouteActorBox *body=nullptr;
};
// Entries are in source registration order. Bind only after all reached
// source owner lifetimes have been audited. An empty unbound registry refuses.
// This is an immutable snapshot during a query, not a live linked-list cursor.
struct RouteActorRegistry {
 bool bound=false;
 Common::Array<RouteActorRegistryEntry> entries;
 // Source category occupied-range bookkeeping is observable after removals.
 // Use register/remove rather than directly replacing entries.
 int minimumSlot[10],maximumSlot[10];
 RouteActorRegistry(){for(uint c=0;c<10;++c){minimumSlot[c]=2;maximumSlot[c]=0;}}
};
// Source has64 nodes. Register appends at the tail, removing and registering
// again moves the actor to the tail. Duplicate identity and malformed bindings
// refuse atomically. Update preserves the list position and category/slot;
// category/slot changes require the real unregister/register lifecycle.
bool registerRouteActor(RouteActorRegistry &registry,const RouteActorRegistryEntry &entry);
bool removeRouteActor(RouteActorRegistry &registry,uint32 identity);
bool updateRouteActor(RouteActorRegistry &registry,const RouteActorRegistryEntry &entry);
bool lookupRouteActor(const RouteActorRegistry &registry,uint32 identity,const RouteActorRegistryEntry *&entry);
//4ec870 constructor -> current actor, then4ebde0 advances with state1/2 gate.
// Category range clamps first>=0,last<=9; category/slot traversal ascends even
// when forward=false (only each slot's registration order reverses). Source
// slot masks are ffffffff,2,4, so slot0 participates in every nonzero mask.
// Constructor's first selected actor bypasses the state gate. Exclusion still
// applies to it. Returned IDs preserve this observable source asymmetry.
// Source4ec260's max-slot refit only retests the old maximum after it empties;
// it may leave maximum0 while another slot remains occupied. Preserve it.
bool enumerateRouteActors(const RouteActorRegistry &registry,int firstCategory,int lastCategory,
 uint32 slotMask,uint32 excludedIdentity,bool forward,Common::Array<uint32> &identities);
} }
#endif
