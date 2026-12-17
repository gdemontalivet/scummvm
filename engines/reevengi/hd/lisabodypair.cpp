/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "lisabodypair.h"
#include "movableboxactors.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
float mul(float a,float b){volatile float v=a*b;return v;}
float add(float a,float b){volatile float v=a+b;return v;}
bool fail(Common::String&e,const char*m){e=m;return false;}
bool handle(const LisaGroundState&s){return s.attachedLow!=0xffffffffU||(s.attachedHigh>>16)!=0xffffU;}
bool center(const LisaPairActor&a,LisaPairHost&h,Math::Vector3d&p,Common::String&e){bool mapped=false;Math::Vector3d bone;if(a.body.root.bone&&!h.bone(a.body.actor,a.body.root.bone,mapped,bone))return fail(e,"Lisa pair has no actual posed bone owner");return sourceLisaCircleCenter(a.body,a.body.root,mapped,bone,p,e);}
bool apply(LisaPairActor&s,uint32 actor,const Math::Vector3d&d,LisaPairHost&h,Common::String&e){if(!actor)return fail(e,"Lisa pair movement resolved a null actor");if(actor==s.body.actor){if(!h.moveOwn(s.body,d))return fail(e,"Lisa immediate681070 owner refused");}else if(!h.defer(actor,d))return fail(e,"Lisa deferred6811C0 owner refused");return true;}
bool attached(LisaPairActor&s,const LisaGroundState&owner,const Math::Vector3d&d,LisaPairHost&h,Common::String&e){if(!handle(owner))return true;LisaBodyAttached a;if(!h.attached(owner.attachedLow,owner.attachedHigh,a)||!a.present)return fail(e,"Lisa pair populated attachment lookup is unbound");return apply(s,a.identity,d,h,e);}
MovableBoxActorGeometry geometry(const LisaGroundState&s){
 MovableBoxActorGeometry out;out.position=s.position;out.angles=s.angles;out.trig=s.trig;
 out.box.center=s.root.offset;out.box.halfX=s.root.radius;out.box.halfZ=s.root.lower;out.box.halfY=s.root.height;return out;
}
bool boxPair(LisaPairActor&state,const LisaPairActor&other,LisaPairHost&h,uint32&returned,Common::String&e){
 if(state.body.root.flags&2){
  if(!(other.body.root.flags&2)){returned=0;e.clear();return true;}
  bool hit=false;if(!intersectOriginalMovableBoxes(geometry(state.body),geometry(other.body),hit))return fail(e,"Box pair overlap owner refused");
  if(!hit){returned=0;e.clear();return true;}
  if(!state.previousRootBound)return fail(e,"Box separation requires actual10B0 previous root");
  auto own=geometry(state.body),target=geometry(other.body);float ownYaw=0,otherYaw=0;
  if(!h.boxYaw(state.body.actor,ownYaw)||!h.boxEuler(state.body.actor,own.angles)||!h.boxYaw(other.body.actor,otherYaw)||!h.boxEuler(other.body.actor,target.angles))return fail(e,"Box separation has no live independent Euler owner");
  MovableBoxSeparation separation;
  if(!separateOriginalMovableBoxes(own,ownYaw,state.previousRoot,state.body.root.flags&8,target,otherYaw,separation))return fail(e,"Box separation geometry refused");
  auto next=state;
  if(!apply(next,separation.other?other.body.actor:state.body.actor,separation.delta,h,e))return false;
  state=next;returned=separation.returned;e.clear();return true;
 }
 const auto&self=state.body;
 bool mapped=false;Math::Vector3d bone,point;
 if(self.root.bone&&!h.bone(self.actor,self.root.bone,mapped,bone))return fail(e,"Player/box pair has no current physical bone owner");
 if(!sourceLisaGroundCenter(self,self.root,mapped,bone,point,e))return false;
 point.y()=self.position.y();
 // The original reads yaw a second time only after contour admission. The
 // pure geometry owner consumes a supplied second value; query it lazily on
 // a confirmed contact, then repeat the side calculation without a clock.
 PlayerBoxContact contact;
 if(!queryOriginalPlayerBoxContact(self.root.storedCenter,point,self.root.radius,geometry(other.body),other.body.angles.y(),contact))return fail(e,"Player/box contact geometry refused");
 if(!contact.direction){returned=0;e.clear();return true;}
 float yaw=0;if(!h.boxYaw(other.body.actor,yaw))return fail(e,"Player/box contact has no live second yaw owner");
 if(!queryOriginalPlayerBoxContact(self.root.storedCenter,point,self.root.radius,geometry(other.body),yaw,contact))return fail(e,"Player/box side calculation refused");
 if(!other.identityBound)return fail(e,"Player/box contact has no actual FC0/FC4 registration");
 auto next=state;
 if(!apply(next,self.actor,contact.delta,h,e))return false;
 LisaBodyAttached linked;
 if(!h.attached(self.attachedLow,self.attachedHigh,linked))return fail(e,"Player/box attachment registry is unbound");
 if(linked.present&&linked.identity!=self.actor&&!apply(next,linked.identity,contact.delta,h,e))return false;
 next.body.pairContact11B0=contact.direction;next.body.pairLow11B4=other.identityLow;next.body.pairHigh11B8=other.identityHigh;
 state=next;returned=1;e.clear();return true;
}
} //namespace
bool resolveOriginalBodyPair(LisaPairActor&state,const LisaPairActor&other,LisaPairHost&h,uint32&returned,Common::String&e){
 const auto&self=state.body;const auto&b=other.body;
 if(!self.bound||!b.bound)return fail(e,"Lisa pair actors are not bound");
 if(!self.actorPresent||!b.actorPresent||!(b.queryFlags&1)||self.actor==b.actor||!(self.queryFlags&8)||!(b.queryFlags&8)||self.root.lower==0||b.root.lower==0){returned=0;e.clear();return true;}
 if(!std::isfinite(self.root.lower)||!std::isfinite(b.root.lower)||!std::isfinite(self.root.height)||!std::isfinite(b.root.height))return fail(e,"Lisa pair dimensions are not finite");
 if((self.root.flags|b.root.flags)&2)return boxPair(state,other,h,returned,e);
 if(!state.addressOrder||!other.addressOrder)return fail(e,"Lisa pair has no real allocation-order keys");
 Math::Vector3d aPoint,bPoint;if(!center(state,h,aPoint,e)||!center(other,h,bPoint,e))return false;
 if(!(bPoint.y()-self.root.height<=aPoint.y()&&aPoint.y()<=add(bPoint.y(),b.root.height))){returned=0;e.clear();return true;}
 float dx=bPoint.x()-aPoint.x(),dz=bPoint.z()-aPoint.z();const float limit=add(self.root.lower,b.root.lower),distance=sqrtf(add(mul(dx,dx),mul(dz,dz)));
 if(!(distance<limit)){returned=0;e.clear();return true;}
 if(dx<.1f)dx=add(dx,.1f);const float length=sqrtf(add(mul(dx,dx),mul(dz,dz)));if(length>=1.1920928955078125e-7f){const float inv=1.f/length;dx=mul(dx,inv);dz=mul(dz,inv);}const float overlap=limit-distance;dx=mul(overlap,dx);dz=mul(overlap,dz);
 auto next=state;float factor;
 if(!(self.root.flags&8)){const Math::Vector3d negative(-dx,-0.f,-dz);if(!apply(next,self.actor,negative,h,e)||!attached(next,self,negative,h,e))return false;factor=.3f;}
 else factor=(b.root.flags&8)?.5f:1.f;
 const uint32 ownPriority=(state.packedCategory>>3)&127,otherPriority=(other.packedCategory>>3)&127;
 const bool otherBefore=otherPriority<ownPriority||(otherPriority==ownPriority&&other.addressOrder<state.addressOrder);
 if(!(b.root.flags&8)&&!otherBefore){const Math::Vector3d positive(mul(factor,dx),mul(factor,0.f),mul(dz,factor));if(!apply(next,b.actor,positive,h,e)||!attached(next,b,positive,h,e))return false;}
 state=next;returned=1;e.clear();return true;
}
bool resolveLisaCirclePair(LisaPairActor&s,const LisaPairActor&other,LisaPairHost&h,uint32&returned,Common::String&e){return resolveOriginalBodyPair(s,other,h,returned,e);}
} }
