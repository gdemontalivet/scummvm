/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/beebody.h"
#include <cmath>
namespace Reevengi { namespace HD {
namespace {
bool finite(const Math::Vector3d &p){return std::isfinite(p.x()) && std::isfinite(p.y()) && std::isfinite(p.z());}
bool valid(const BeeBodyState &s){return finite(s.actorPosition) && finite(s.previousActorPosition) && finite(s.storedCenter) && std::isfinite(s.radius) && std::isfinite(s.lower) && std::isfinite(s.height) && s.radius>=0;}
}
bool sourceBeeRootBodyCenter(const BeeBodyState &s,bool mapped,const Math::Vector3d &bone,Math::Vector3d &center){
 if(!valid(s) || (mapped && s.bone && !finite(bone)))return false;
 Math::Vector3d p=s.actorPosition;
 if(mapped && s.bone){p=bone;if(!(s.flags&0x10))p.y()=s.actorPosition.y()+s.radius;}
 else p.y()=s.actorPosition.y()+s.radius;
 center=p;return true;
}
bool queryBeeBodyActors(BeeBodyState &state,BeeBodyOwner &owner,uint32 &returned){
 if(!valid(state))return false;auto next=state;next.pairContact=next.pairActor=0;uint32 result=0;
 if(next.actorPresent && (next.queryFlags&8)){
  Common::Array<BeeBodyActor> actors;if(!owner.actors(3,6,next.actor,actors))return false;
  for(const auto &other:actors){
   result=0;
   if(!(other.queryFlags&1) || other.identity==next.actor || !(next.queryFlags&8) || !(other.queryFlags&8))continue;
   //472F20 returns before geometry when either1114 is zero. NaN also
   //takes that guard; refuse malformed native profiles instead.
   if(!std::isfinite(other.lower))return false;
   if(next.lower==0 || other.lower==0 || ((next.flags&2) && !(other.mode&2)))continue;
   if(!owner.actorPair(next,other,result))return false;
  }
 }
 state=next;returned=result;return true;
}
bool sweepBeeBody(const BeeBodyState &s,BeeBodyOwner &owner,const Math::Vector3d &from,Math::Vector3d &to){
 if(!valid(s) || !finite(from) || !finite(to))return false;auto target=to;
 const auto line=[&](){
  bool hit=false;Math::Vector3d point,normal;
  if(!owner.segment(s.profile,from,target,hit,point,normal))return false;
  if(hit){if(!finite(point) || !finite(normal))return false;target=Math::Vector3d(normal.x()*s.radius+point.x(),normal.y()*s.radius+point.y(),normal.z()*s.radius+point.z());}
  return true;
 };
 if((s.flags&1) && !line())return false;
 auto profile=s.profile;profile.filter.triangleMask|=0x6000;profile.filter.bucketMask=1;profile.c8=true;
 Math::Vector3d resolved;if(!owner.sphere(profile,from,target,s.radius,resolved) || !finite(resolved))return false;target=resolved;
 if((s.flags&1) && !line())return false;to=target;return true;
}
bool resolveBeeBodyScene(BeeBodyState &state,BeeBodyOwner &owner){
 if(!valid(state))return false;if(!state.actorPresent || !(state.queryFlags&4))return true;
 auto next=state;const Math::Vector3d original=next.actorPosition;
 Math::Vector3d oldCenter=next.storedCenter,newCenter;if(!owner.center(next,newCenter) || !finite(newCenter))return false;
 const Math::Vector3d centerBefore=newCenter;next.movementDirection=Math::Vector3d();
 if(!sweepBeeBody(next,owner,oldCenter,newCenter) || !finite(newCenter))return false;
 Math::Vector3d requested((newCenter.x()-centerBefore.x())+next.actorPosition.x(),next.actorPosition.y(),(newCenter.z()-centerBefore.z())+next.actorPosition.z());
 float referenceY=next.previousActorPosition.y();referenceY=referenceY<=next.actorPosition.y() ? referenceY-next.radius:referenceY+next.radius;
 next.contactNormal=Math::Vector3d();bool hit=false;float height=-10000;
 if(!owner.height(next,referenceY,requested,hit,height,next.contactNormal) || !finite(next.contactNormal) || !std::isfinite(height))return false;
 Math::Vector3d target=requested;if(hit)target.y()=height;
 bool attached=false;uint32 other=0;if(!owner.attached(next,attached,other))return false;
 next.attachedActorPresent=attached;next.attachedActor=other;
 if(attached && other!=next.actor && !owner.separateOther(next,other,next.actorPosition-original))return false;
 if(!owner.move(next,target-original) || !finite(next.actorPosition))return false;
 next.resolvedDelta=Math::Vector3d(target.x()-original.x(),0,target.z()-original.z());
 const float squared=next.resolvedDelta.x()*next.resolvedDelta.x()+next.resolvedDelta.z()*next.resolvedDelta.z();
 if(squared>1.1920928955078125e-7f){
  Math::Vector3d direction=next.resolvedDelta;const float length=sqrtf(squared);
  if(length>=1.1920928955078125e-7f){const float reciprocal=1.f/length;direction.x()*=reciprocal;direction.z()*=reciprocal;}
  next.movementDirection=direction;
 }
 state=next;return true;
}
} }
