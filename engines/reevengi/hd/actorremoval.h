/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_ACTORREMOVAL_H
#define REEVENGI_HD_ACTORREMOVAL_H
#include "cabinnativelife.h"
namespace Reevengi { namespace HD {
//Effects use CC0400/CC0404, NOT the actor identity invalid high word.
struct SourceEffectHandle {uint32 low=0xffffffffU,high=0xffffffffU;bool invalid()const{return low==0xffffffffU&&high==0xffffffffU;}};
struct ActorRemovalFields {
 SourceEffectHandle effects1610[10];CabinNativeHandle actors1558[2];
 const void*linkedFB4=nullptr;const void*controller1574=nullptr;
};
class ActorRemovalHost {
public:
 virtual ~ActorRemovalHost(){}
 virtual bool effectManager(bool&,Common::String&)=0;
 //4D6AF0 -> optional resolved object's virtual3C, including valid absence.
 virtual bool removeEffect(SourceEffectHandle,Common::String&)=0;
 virtual bool remove1570(Common::String&)=0;
 virtual bool remove1574(Common::String&)=0;
 virtual bool actorManager(bool&,Common::String&)=0;
 //4EC610 -> optional actual virtual3C. found controls chain1738 clearing.
 virtual bool removeActor(CabinNativeHandle,bool&found,Common::String&)=0;
 virtual bool removeBase681400(Common::String&)=0;
};
class LisaMainRemovalHost:public ActorRemovalHost {
public:
 //Actual owned17C8 pointer: if present call virtual3C, THEN clear pointer;
 //retain the source object for its pending post/actual later destruction.
 virtual bool removePointer17C8(uint,Common::String&)=0;
};
bool removeActorCommon5E26B0(ActorRemovalFields&,ActorRemovalHost&,Common::String&);
bool removeLisaMain5B4020(ActorRemovalFields&,CabinNativeHandle&chain1738,LisaMainRemovalHost&,Common::String&);
} }
#endif
