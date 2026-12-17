/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/movablepushpostsource.h"
namespace Reevengi { namespace HD {
static float mul32(float a,float b){volatile float v=a*b;return v;}
static float add32(float a,float b){volatile float v=a+b;return v;}
static float sub32(float a,float b){volatile float v=a-b;return v;}
static float div32(float a,float b){volatile float v=a/b;return v;}
Math::Vector3d originalMovablePlayerProbePoint(const float (&m)[16],int side,bool forward){
 float w;
 if(side>0){w=mul32(add32(m[7],m[3]),30);if(forward)w=add32(w,mul32(m[11],100));w=add32(w,m[15]);}
 else if(side<0){w=sub32(mul32(m[7],30),mul32(m[3],30));w=add32(w,forward ? add32(mul32(m[11],100),m[15]):m[15]);}
 else{w=mul32(m[7],30);if(forward)w=add32(w,mul32(m[11],100));w=add32(w,m[15]);}
 const float reciprocal=w!=0 ? div32(1,w):0;Math::Vector3d out;
 for(uint c=0;c<3;++c){float component;
  if(side>0){component=mul32(add32(m[c+4],m[c]),30);if(forward)component=add32(component,mul32(m[c+8],100));component=add32(component,m[c+12]);}
  else if(side<0){component=sub32(mul32(m[c+4],30),mul32(m[c],30));component=add32(component,forward ? add32(mul32(m[c+8],100),m[c+12]):m[c+12]);}
  else{component=mul32(m[c+4],30);if(forward)component=add32(component,mul32(m[c+8],100));component=add32(component,m[c+12]);}
  out.getData()[c]=mul32(component,reciprocal);
 }return out;
}
static float squaredSourceDistance(const Math::Vector3d &start,const Math::Vector3d &out){
 const float x=sub32(start.x(),out.x()),y=sub32(start.y(),out.y()),z=sub32(start.z(),out.z());
 return add32(add32(mul32(y,y),mul32(x,x)),mul32(z,z));
}
bool originalMovablePushFrame(MovablePushActor &a,const MovablePushFrame &f,MovablePushPostHost &h){
 if(!f.player.present)return true;
 if(a.flags&0x100){h.releasePlayer6a4960();a.dwell=0;a.controller=1;return true;}
 if(f.player.action!=7 || f.phase>=5){a.direction=0;a.controller=1;return true;}
 if(f.phase<2)return true;
 if(f.secondPlayerPresent && a.direction>=1 && a.direction<=4){
  PushMotionSample motion=f.motion;motion.playerPresent=true;motion.externallyMoved=false;motion.playerPhase=f.phase;motion.direction=a.direction;motion.units=a.units;
  Math::Vector3d delta;if(!shelfMotionDelta(motion,delta))return false;
  // Source changesonly selected component; do not perturb other signedzeros.
  if(a.direction==1 || a.direction==3)a.position.x()=add32(a.position.x(),delta.x());
  else a.position.z()=add32(a.position.z(),delta.z());
 }
 float nearest=0;static const int sides[]={1,-1,0};
 for(uint i=0;i<3;++i){float targetMatrix[16],startMatrix[16];
  h.playerMatrix(targetMatrix);const Math::Vector3d target=originalMovablePlayerProbePoint(targetMatrix,sides[i],true);
  h.playerMatrix(startMatrix);const Math::Vector3d start=originalMovablePlayerProbePoint(startMatrix,sides[i],false);
  Math::Vector3d out;h.probeActorSegment4719d0(start,target,1,out);
  const float distance=squaredSourceDistance(start,out);nearest=!i || distance<nearest ? distance:nearest;
 }
 if(nearest<=2500 && !h.query471c20(a) && !h.query471b10(a) && h.actorContacts68ccc0(a.direction))return true;
 h.releasePlayer6a4960();a.direction=0;a.controller=1;return true;
}
bool originalMovableProbeActorSegment(const Math::Vector3d &start,const Math::Vector3d &end,uint32 argument,Math::Vector3d &out,MovableProbeActorHost &h){
 out=end;float stored=10000;bool hit=false;void *actor=nullptr;h.beginCategories5And6();
 while(h.currentProbeActor(actor)){
  if(h.probeActorQueryFlags(actor)&1){Math::Vector3d point;
   if(h.intersect470230(actor,start,end,argument,point)){
    const float distance=squaredSourceDistance(start,point);
    if(mul32(stored,stored)>distance){stored=distance;out=point;hit=true;}
   }
  }
  h.nextProbeActor();
 }return hit;
}
bool originalMovableActorContacts(const MovablePushActor &a,const MovablePushBox &b,uint32 direction,MovableActorContactHost &h){
 h.beginFilter();const uint32 quadrant=originalMovableYawQuadrant(h.actorYaw());float sy,cy;h.originalSinCos(h.actorYaw(),sy,cy);
 MovablePushSegments segments;const bool valid=originalMovableContactSegments(a,b,sy,cy,quadrant,direction,segments);
 h.beginCategory4();MovableContactCandidate candidate;bool clear=true;
 while(h.currentCandidate(candidate)){
  if((h.candidateQueryFlags(candidate.actor)&1) && candidate.health>0){
   const uint32 otherFloor=h.floor499740(candidate.position),actorFloor=h.floor499740(a.position);
   if(otherFloor==actorFloor && (h.candidateQueryFlags(candidate.actor)&4)){
    if(!valid){clear=false;break;}
    const bool overlap=direction==1 || direction==3 ?
     fabsf(candidate.position.z()-segments.center.z())<=segments.halfZ+candidate.halfZ:
     fabsf(candidate.position.x()-segments.center.x())<=segments.halfX+candidate.halfZ;
    if(overlap && h.bodySegment4712e0(segments.bodyFrom,segments.bodyTo,3)){
     if(h.sceneSegment4d4e60(segments.sceneFrom[0],segments.sceneTo[0]) || h.sceneSegment4d4e60(segments.sceneFrom[1],segments.sceneTo[1])){clear=false;break;}
    }
   }
  }
  h.nextCategory4();
 }
 h.endFilter46a520();return clear;
}
} }
