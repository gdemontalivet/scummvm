/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "lisanativelegs.h"
#include "engine.h"
#include "lisanative.h"
#include "actorbodypost.h"
#include "cabinnativepost.h"
namespace Reevengi { namespace HD {
class NativeActorPostHost final:public ActorBodyPostHost,public CabinNativeDeferredRemovalHost {
 ProbeEngine&_engine;LisaNativeActor&_actor;
 bool result(bool ok,Common::String&e){if(!ok)e=_engine._status;return ok;}
public:
 NativeActorPostHost(ProbeEngine&e,LisaNativeActor&a):_engine(e),_actor(a){}
 bool removeVirtual3C(Common::String&e)override{return result(_engine.removeNativeLisaMain3C(_actor),e);}
 bool deferred5F68F0(Common::String&e)override{return runCabinNativeDeferredRemoval5F68F0(_actor._life,*this,e);}
 bool deltas46FF10(Common::String&e)override{return result(_engine.publishNativeDeltaList(_actor._otherActorDeltas),e);}
 bool messages475D50(Common::String&e)override{return result(_engine.dispatchLisaPlayerMessages(_actor),e);}
 bool capture4E52E0(Common::String&e)override{return result(_engine.publishRetainedNativeCapture(_actor._captureFields),e);}
 bool controller1574(Common::String&e)override{if(!_actor._removal.controller1574)return true;e="Reached retained1574 virtual28 requires its actual controller owner";return false;}
 bool controller1570(Common::String&e)override{if(!_actor._legs||_actor._legs->postVirtual28())return true;e="Actual1570 retained post state is not admitted";return false;}
};
bool ProbeEngine::postNativeLisaBody5E2D70(LisaNativeActor&actor){
 // Callers are the already-entered native model phase, or a live actor's
 // actual5E2D70 operation. Retained same-post capture authority stays local.
 if(!actor.valid()||!actor._created||!actor._life.present)return false;
 NativeActorPostHost host(*this,actor);Common::String error;
 if(!postActorBody5E2D70(_nativeControl,host,error)){if(!error.empty())_status=error;return false;}
 return true;
}
} }
