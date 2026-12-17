/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_ACTORFRAME20_H
#define REEVENGI_HD_ACTORFRAME20_H
#include "actorremoval.h"
#include "gamecontrol.h"
#include "crowroute.h"
namespace Reevengi { namespace HD {
struct ActorFrame20Fields {
 byte overlay1660=0,direction1661=0,active1662=0;
 float fade1664=0,normalized1668=0;
 Math::Vector3d anchor1670;float anchorW167C=0;
};
class ActorFrame20PrepareHost {
public:
 virtual ~ActorFrame20PrepareHost(){}
 virtual bool effectManager(bool&present,Common::String&)=0;
 virtual bool effectExists(SourceEffectHandle,bool&exists,Common::String&)=0;
 virtual bool joint50Zero(Math::Vector3d&,Common::String&)=0;
};
class ActorFrame20Host:public ActorFrame20PrepareHost {
public:
 virtual bool logic681410(Common::String&)=0;
 // Actual optional CF2E84 ->4EC600 ->4EC610 and current actor13BC.
 virtual bool primaryActor(bool&present,int32&health,Common::String&)=0;
 virtual void overlayInputs(uint32&target1050,uint32&primary1430)const=0;
 virtual uint32 family1460()const=0;
 virtual float units1C()const=0;
};
//5E2780 through joint50(0) capture, before5726E0. Actual invalid1610
//sentinels make both manager branches equivalent; only reached live handles
//require the real manager. Missing lookups clear handles in source order.
bool prepareActorFrame20(const GameControlWords&,ActorRemovalFields&,uint32&query,
 ActorFrame20Fields&,ActorFrame20PrepareHost&,bool&entered,Common::String&);
//Actual5726E0 prefix.1578 is one BYTE,157C is the route cache byte.
void resetActorRoute5726E0(CrowRouteState&);
bool actorOverlayFamily5E1C30(uint32 family);
//Whole5E2780 ->5726E0 orchestration, with actual681410 delegated to its
//concrete owner. Global28 is reread AFTER logic. This does not implement the
//logic/model/AI or shader owners by replacing them with empty callbacks.
bool advanceActorFrame20(const GameControlWords&,ActorRemovalFields&,uint32&query,
 ActorFrame20Fields&,CrowRouteState&,ActorFrame20Host&,Common::String&);
} }
#endif
