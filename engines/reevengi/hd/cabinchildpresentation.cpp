/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinchildpresentation.h"
namespace Reevengi { namespace HD {
CabinChildAttachmentProfile cabinChildAttachmentProfile(uint index){
 // LiteralCCF720 five48-byte records: joint+00,Euler+10,position+20.
 static const uint ids[]={2,3,3,4,24};
 static const float e[][3]={{-3.839724540710449f,-.6108652353286743f,1.4835299253463745f},{-.471238911151886f,1.2217304706573486f,1.7976891994476318f},{2.0245819091796875f,.645771861076355f,4.398229598999023f},{-.767944872379303f,.4363323152065277f,.13962633907794952f},{1.2217304706573486f,-.6283185482025146f,-2.670353889465332f}};
 static const float p[][3]={{-1,34,9},{0,6,-12},{6,5,-5},{-2,-2,-1},{-2,-7,-3}};
 if(index>=5)index=0;CabinChildAttachmentProfile out;out.animationId=ids[index];out.euler=Math::Vector3d(e[index][0],e[index][1],e[index][2]);out.offset=Math::Vector3d(p[index][0],p[index][1],p[index][2]);return out;
}
bool publishCabinChildLocal(CabinChildPresentation &state,CabinChildEulerHost &host){
 const auto profile=cabinChildAttachmentProfile(state.index);auto next=state;
 next.local.position[0]=profile.offset.x();next.local.position[1]=profile.offset.y();next.local.position[2]=profile.offset.z();next.local.position[3]=0;
 if(!host.setEuler78D510(next.local,profile.euler))return false;
 // Source copies X/Z back to themselves. Preserve them, even negative scale.
 next.local.scale[1]=next.scaleY;next.local.scale[3]=0;
 if(next.motionOwnerMode==4 && !host.setEuler78D510(next.local,Math::Vector3d(0,0,0)))return false;
 state=next;return true;
}
bool selectCabinParentWorldMatrix(const CabinParentPoseFrame &frame,uint64 expectedEpoch,int32 selector,CabinSourceWorldMatrix &matrix,bool &rootFallback,Common::String &error){
 error="Cabin parent requires the current completed source model-clock/hierarchy frame";
 if(!frame.modelClockAndHierarchyComplete || frame.epoch!=expectedEpoch)return false;
 bool root=selector<0;uint index=255;
 if(!root){index=frame.animationMap[byte(selector)];root=index==255;}
 if(!root && index>=frame.physicalJoints.size()){error="Cabin parent animation-ID map points beyond its physical joint owner";return false;}
 matrix=root ? frame.root:frame.physicalJoints[index];rootFallback=root;error.clear();return true;
}
bool cabinAttachmentParentPrerequisites(const CabinParentPoseFrame &frame,uint64 expectedEpoch,CabinSourceWorldMatrix (&children)[5],CabinSourceWorldMatrix &chain,Common::String &error){
 CabinSourceWorldMatrix next[5],nextChain;bool root;
 for(uint i=0;i<5;++i)if(!selectCabinParentWorldMatrix(frame,expectedEpoch,cabinChildAttachmentProfile(i).animationId,next[i],root,error))return false;
 if(!selectCabinParentWorldMatrix(frame,expectedEpoch,22,nextChain,root,error))return false;
 for(uint i=0;i<5;++i)children[i]=next[i];chain=nextChain;error.clear();return true;
}
} }
