/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/motionrootsample.h"
#include <cmath>
namespace Reevengi { namespace HD {
static float product(float a,float b){volatile float v=a*b;return v;}
static bool finite(float v){return v>=-1e12f && v<=1e12f;}
static bool valid(const Math::Vector3d &v){return finite(v.x()) && finite(v.y()) && finite(v.z());}
static bool valid(const Math::Vector4d &v){return finite(v.x()) && finite(v.y()) && finite(v.z()) && finite(v.w());}
static float norm(const Math::Vector4d &q){return (product(q.w(),q.w())+product(q.z(),q.z()))+(product(q.x(),q.x())+product(q.y(),q.y()));}
static Math::Vector4d multiply(const Math::Vector4d &a,const Math::Vector4d &b){
 return Math::Vector4d(((product(a.x(),b.w())+product(a.w(),b.x()))+product(a.y(),b.z()))-product(a.z(),b.y()),
  ((product(a.w(),b.y())+product(a.y(),b.w()))+product(a.z(),b.x()))-product(a.x(),b.z()),
  ((product(a.w(),b.z())+product(a.z(),b.w()))+product(a.x(),b.y()))-product(a.y(),b.x()),
  ((product(a.w(),b.w())-product(a.x(),b.x()))-product(a.y(),b.y()))-product(a.z(),b.z()));
}
static Math::Vector4d inverse(const Math::Vector4d &q){
 const float squared=norm(q);if(!(squared>0))return Math::Vector4d(0,0,0,1);
 const float reciprocal=1/squared;return Math::Vector4d(-product(q.x(),reciprocal),-product(q.y(),reciprocal),-product(q.z(),reciprocal),product(q.w(),reciprocal));
}
static bool normalize(Math::Vector4d &q){
 const float squared=norm(q);if(!(squared>0) || !finite(squared))return false;
 const float reciprocal=1/sqrtf(squared);for(uint axis=0;axis<4;++axis)q.getData()[axis]=product(q.getData()[axis],reciprocal);return valid(q);
}
static Math::Vector3d rotate(const Math::Vector4d &q,const Math::Vector3d &v,bool transpose=false){
 const float x=q.x()+q.x(),y=q.y()+q.y(),z=q.z()+q.z();
 const float m[3][3]={
  {1-(product(z,q.z())+product(y,q.y())),product(y,q.x())-product(z,q.w()),product(z,q.x())+product(y,q.w())},
  {product(y,q.x())+product(z,q.w()),1-(product(z,q.z())+product(x,q.x())),product(z,q.y())-product(x,q.w())},
  {product(z,q.x())-product(y,q.w()),product(z,q.y())+product(x,q.w()),1-(product(y,q.y())+product(x,q.x()))}};
 Math::Vector3d out;for(uint axis=0;axis<3;++axis)out.getData()[axis]=
  (product(transpose ? m[1][axis]:m[axis][1],v.y())+product(transpose ? m[0][axis]:m[axis][0],v.x()))+product(transpose ? m[2][axis]:m[axis][2],v.z());
 return out;
}
static bool mirroredSample(MotionRootSampleHost &host,uint channel,float frame,uint32 options,Math::Vector3d &p,Math::Vector4d &q){
 if(!host.sampleRoot(channel,frame,p,q) || !valid(p) || !valid(q))return false;
 if(options&0x8100){p.x()=-p.x();q.y()=-q.y();q.z()=-q.z();}return true;
}
bool motionRootSampleFrames(const MotionChannelSlot &slot,float units,float &current,float &next){
 if(!finite(slot.frame) || !finite(slot.speed) || !finite(slot.end) || slot.end<0 || !finite(units))return false;
 const float candidate=slot.frame+product(slot.speed,units);if(!finite(candidate))return false;
 float low=MIN(slot.end,slot.frame),high=MIN(slot.end,candidate);low=MAX(low,0.f);high=MAX(high,0.f);
 if(slot.options&0x800)low=floorf(low);current=low;next=high;return true;
}
bool bindMotionRootState(const MotionChannelSlot &slot,uint channel,float units,MotionRootSampleHost &host,MotionRootState &state){
 if(channel>=16 || !finite(units) || !finite(slot.frame) || !finite(slot.speed) || !finite(slot.interFrame) || !valid(state.stepPosition) || !valid(state.stepRotation))return false;
 auto next=state;next.currentPosition=next.previousPosition=Math::Vector3d();next.currentRotation=next.previousRotation=Math::Vector4d(0,0,0,1);
 if(slot.id!=0xffff){
  if(slot.options&0x400){
   const float previous=slot.frame-product(slot.speed,units);if(!finite(previous))return false;
   if(previous>0 && !mirroredSample(host,channel,previous,slot.options,next.previousPosition,next.previousRotation))return false;
  }else if(!(slot.options&2)){
   if(slot.options&0x10000){
    Math::Vector3d position;Math::Vector4d rotation;
    if(!mirroredSample(host,channel,slot.interFrame,slot.options,position,rotation))return false;
    next.previousRotation=multiply(rotation,inverse(state.stepRotation));next.previousPosition=position-rotate(next.previousRotation,state.stepPosition);
   }else if(!mirroredSample(host,channel,slot.frame,slot.options,next.previousPosition,next.previousRotation))return false;
  }
 }
 if(!valid(next.previousPosition) || !valid(next.previousRotation))return false;state=next;return true;
}
bool sampleMotionRoots(const MotionChannelSlot *slots,MotionRootState *roots,uint count,float units,
 MotionRootSampleHost &host,SceneActorTransform &actor,MotionRootResult &result){
 if(count>16 || (count && (!slots || !roots)) || !finite(units) || !valid(actor.position) || !valid(actor.rotation) || !valid(actor.scale) || !valid(actor.motionScale))return false;
 Common::Array<MotionRootState> staged;for(uint channel=0;channel<count;++channel)staged.push_back(roots[channel]);
 SceneActorTransform nextActor=actor;MotionRootResult out;Math::Vector3d combinedPosition;Math::Vector4d combinedRotation(0,0,0,1);bool first=true;
 for(uint channel=0;channel<count;++channel){
  const auto &slot=slots[channel];auto &root=staged[channel];if(slot.id==0xffff)continue;
  if(!valid(root.previousPosition) || !valid(root.previousRotation) || !valid(root.stepPosition) || !valid(root.stepRotation) || !finite(root.positionWeight) || !finite(root.rotationWeight) || !finite(slot.weight) || !finite(slot.previous))return false;
  float current=0,predicted=0;if(!motionRootSampleFrames(slot,units,current,predicted))return false;
  if(!mirroredSample(host,channel,current,slot.options,root.currentPosition,root.currentRotation))return false;
  if(!(slot.options&1)){
   Math::Vector3d candidatePosition=root.currentPosition;Math::Vector4d candidateRotation=root.currentRotation;
   if(!(slot.options&0x2020)){
    const auto previousInverse=inverse(root.previousRotation);
    candidatePosition=rotate(multiply(actor.rotation,previousInverse),root.currentPosition-root.previousPosition);
    candidateRotation=multiply(previousInverse,root.currentRotation);
   }
   if(first){combinedPosition=candidatePosition;combinedRotation=candidateRotation;first=false;}
   else{
    const float pweight=product(slot.weight,root.positionWeight),qweight=product(slot.weight,root.rotationWeight);
    if(slot.options&0x40000){
     for(uint axis=0;axis<3;++axis)combinedPosition.getData()[axis]+=product(candidatePosition.getData()[axis],pweight);
     if(candidateRotation.w()<0)for(uint axis=0;axis<4;++axis)candidateRotation.getData()[axis]=-candidateRotation.getData()[axis];
     const Math::Vector4d identity(0,0,0,1);for(uint axis=0;axis<4;++axis)candidateRotation.getData()[axis]=product(candidateRotation.getData()[axis]-identity.getData()[axis],qweight)+identity.getData()[axis];
     if(!normalize(candidateRotation))return false;combinedRotation=multiply(candidateRotation,combinedRotation);
    }else{
     for(uint axis=0;axis<3;++axis)combinedPosition.getData()[axis]=product(candidatePosition.getData()[axis]-combinedPosition.getData()[axis],pweight)+combinedPosition.getData()[axis];
     const float dot=((product(combinedRotation.x(),candidateRotation.x())+product(combinedRotation.y(),candidateRotation.y()))+product(combinedRotation.z(),candidateRotation.z()))+product(combinedRotation.w(),candidateRotation.w());
     if(dot<0)for(uint axis=0;axis<4;++axis)candidateRotation.getData()[axis]=-candidateRotation.getData()[axis];
     for(uint axis=0;axis<4;++axis)combinedRotation.getData()[axis]=product(candidateRotation.getData()[axis]-combinedRotation.getData()[axis],qweight)+combinedRotation.getData()[axis];
     if(!normalize(combinedRotation))return false;
    }
   }
   if(!valid(combinedPosition) || !valid(combinedRotation))return false;
  }
  // Original predicted per-channel local root step. Reached4 with a prior
  // predictive1 retains its already-computed last interval instead of zeroing.
  if(!(slot.status&4) || (slot.status&1) || !(slot.previousStatus&1)){
   Math::Vector3d from=root.currentPosition,to;Math::Vector4d fromQ=root.currentRotation,toQ;
   const float destination=slot.status&5 ? slot.end:predicted;
   if(!mirroredSample(host,channel,destination,slot.options,to,toQ))return false;
   if((slot.status&4) && !(slot.status&1))if(!mirroredSample(host,channel,slot.previous,slot.options,from,fromQ))return false;
   const auto fromInverse=inverse(fromQ);root.stepPosition=rotate(fromInverse,to-from);root.stepRotation=multiply(fromInverse,toQ);
  }
  root.previousPosition=root.currentPosition;root.previousRotation=root.currentRotation;
  if(!valid(root.stepPosition) || !valid(root.stepRotation))return false;
 }
 if(!first){
  if(!(slots[0].options&0x2020)){
   auto delta=rotate(actor.rotation,combinedPosition,true);for(uint axis=0;axis<3;++axis)delta.getData()[axis]=product(product(actor.motionScale.getData()[axis],actor.scale.getData()[axis]),delta.getData()[axis]);
   out.displacement=rotate(actor.rotation,delta);nextActor.position+=out.displacement;
  }else{
   nextActor.position=combinedPosition;if(slots[0].options&0x2000)for(uint axis=0;axis<3;++axis)nextActor.position.getData()[axis]=product(nextActor.position.getData()[axis],actor.scale.getData()[axis]);
  }
  if(slots[0].options&0x80)nextActor.rotation=combinedRotation;
  else{out.rotation=combinedRotation;nextActor.rotation=multiply(actor.rotation,combinedRotation);if(!normalize(nextActor.rotation))return false;}
 }
 if(!valid(nextActor.position) || !valid(nextActor.rotation) || !valid(out.displacement) || !valid(out.rotation))return false;
 for(uint channel=0;channel<count;++channel)roots[channel]=staged[channel];actor=nextActor;result=out;return true;
}
} }
