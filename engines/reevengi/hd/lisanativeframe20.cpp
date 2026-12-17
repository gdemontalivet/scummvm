/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "lisanative.h"
namespace Reevengi { namespace HD {
bool LisaNativeActor::prepareFrame20(bool&entered){
 class Host final:public ActorFrame20PrepareHost {
  LisaNativeActor&_actor;
 public:explicit Host(LisaNativeActor&a):_actor(a){}
  bool effectManager(bool&,Common::String&e)override{e="Reached1610 validation requires the actual4D6AF0 effect manager";return false;}
  bool effectExists(SourceEffectHandle,bool&,Common::String&e)override{e="Reached source effect lookup has no actual current owner";return false;}
  bool joint50Zero(Math::Vector3d&position,Common::String&e)override{Math::Matrix4 joint;if(!_actor.worldJoint(0,false,joint)){e="Actual current virtual50(0) pose owner is unavailable";return false;}position=joint.getPosition();return true;}
 }host(*this);
 Common::String error;const bool ok=prepareActorFrame20(_engine._nativeControl,_removal,_life.query,_frame20,host,entered,error);
 _body.queryFlags=_childParentControl.query=_life.query;
 if(!ok&&!error.empty())_engine._status=error;return ok;
}
} }
