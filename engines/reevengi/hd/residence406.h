/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_RESIDENCE406_H
#define REEVENGI_HD_RESIDENCE406_H
#include "common/scummsys.h"
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
typedef void *Residence406Actor;
enum Residence406Operation {
 kBookDispatch,kBookPause,kBookFlagRead,kBookFlagSet,kBookCreate,kBookActorCreate,
 kBookEuler,kBookQueryOr,kBookQueryAnd,kBookBind,kBookFinalize,kBookLock,
 kBookDoorOwner,kBookDoorEnabled,kBookAevEnabled,kBookCollisionBridge,kBookRegisterBridge,
 kBookRegister,kBookIdentity,kBookCollisionBind,kBookQueue,kBookPickup,kBookBoundItem,
 kBookContactUpdate,kBookMapUpdate,kBookWordRead,kBookWordWrite,kBookGlobalBit,
 kBookPresentation,kBookMessage,kBookMessageSettled,kBookChoice,kBookScenario,kBookRemove
};
struct Residence406Call {
 Residence406Operation operation;Residence406Actor actor=nullptr;
 uint32 event=0,a=0,b=0,c=0,d=0,e=0;Math::Vector3d p;float w=0;
 explicit Residence406Call(Residence406Operation op):operation(op){}
};
struct Residence406Reply {Residence406Actor actor=nullptr;uint32 a=0,b=0;};
class Residence406Host {public:virtual ~Residence406Host(){};virtual bool call(const Residence406Call &,Residence406Reply &)=0;};
// Original4C0F00 and events101/104/105/106. These are source service boundaries,
// not a native moving-body/collision/point-AEV implementation. Actor allocation,
// bound-item lookup and the ADR owner may legitimately return null. A refused
// service stops the controller; it must never be replaced by a fake completion.
// DoorOwner is4D3040(CEDCC8), DoorEnabled targets that owner's ADR array+1B0.
// RegisterBridge is4A11A0; Register is48DA70. They are distinct registries.
// ContactUpdate is480030(slot1 actor+40); MapUpdate is4F54E0, NOT a camera remap.
// CollisionBridge is4A52D0 ->48DEB0(slot1,mask20), NOT an enemy selector.
// CollisionBind is48DEB0(slot2,group2). Pickup is481CB0(D3,C2B90C,1,484,9,0).
struct Residence406Room {bool initialized=false,refused=false;};
struct Residence406Task {
 uint32 event=0,phase=0;bool messageWait=false,initialized=false,removed=false,refused=false;
};
bool initializeResidence406Room(Residence406Room &,Residence406Host *);
bool initializeResidence406Task(uint32,Residence406Task &,Residence406Host *);
bool advanceResidence406Task(Residence406Task &,Residence406Host *);
} }
#endif
