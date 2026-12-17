/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "lisanative.h"
#include "lisanativechild.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::resolveNativeCapture(const BeeCaptureIdentity&id,ActorCaptureLinkView&out){
 out=ActorCaptureLinkView();CabinNativeHandle handle;handle.low=id.low;handle.high=id.high;const auto found=_nativeActorLives.resolve4EC610(handle);
 if(!found.life)return true; //Confirmed absence, including retired generations.
 if(found.life==&_nativePlayer.life&&found.owner==this&&found.life->present){out=actorCaptureView(_nativePlayer.captureFields);return true;}
 for(const auto&actor:_lisaNative)if(actor&&actor->bound()){
  if(found.life==&actor->_life&&found.owner==actor.get()){out=actorCaptureView(actor->_captureFields);return true;}
  for(const auto&child:actor->_children)if(child&&child->_alive&&found.life==&child->_life&&found.owner==child.get()){out=actorCaptureView(child->_captureFields);return true;}
 }
 _status="Resolved actor has no current native1490 component";return false;
}
bool ProbeEngine::publishNativeCapture(ActorCaptureFields&fields,const CabinNativeLife&life){
 const auto current=_nativeActorLives.resolve4EC610(life.handle);if(current.life!=&life||!life.present)return false;
 BeeCaptureIdentity identity;identity.low=life.handle.low;identity.high=life.handle.high;ActorCaptureLinkView source;if(!resolveNativeCapture(identity,source)||source.link!=&fields.link)return false;
 return publishRetainedNativeCapture(fields);
}
bool ProbeEngine::publishRetainedNativeCapture(ActorCaptureFields&fields){
 class Host final:public ActorCaptureLinkHost{ProbeEngine&_e;public:explicit Host(ProbeEngine&e):_e(e){}bool resolveCapture(const BeeCaptureIdentity&id,ActorCaptureLinkView&v)override{return _e.resolveNativeCapture(id,v);}}host(*this);
 Common::String error;if(!publishActorCaptureLink(actorCaptureView(fields),host,error)){_status=error;return false;}return true;
}
} }
