/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/cabinlegsolver.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
bool fail(Common::String&e,const char*s){e=s;return false;}
CabinLegPoint point(const CabinLegMatrix&m,uint row){return CabinLegPoint(m.words[row*4],m.words[row*4+1],m.words[row*4+2],m.words[row*4+3]);}
CabinLegPoint difference(const CabinLegPoint&a,const CabinLegPoint&b){return CabinLegPoint(a.x-b.x,a.y-b.y,a.z-b.z,0);}
float crossLength2(const CabinLegPoint&a,const CabinLegPoint&b){const float x=a.y*b.z-a.z*b.y,y=b.x*a.z-a.x*b.z,z=a.x*b.y-b.x*a.y;return(y*y+x*x)+z*z;}
}
bool initializeCabinLegSolver(const CabinLegDefinition&d,CabinLegSolver&out,Common::String&e){
 if(!d.bound||!d.profile.definitionBound||d.profile.jointCount!=3||!d.profile.useScale||d.profile.direction!=4)return fail(e,"IK solver lacks the actual admitted original resource");
 CabinLegSolver s;s.initialized=true;s.profile=d.profile;s.ground=d.ground;
 //8F12A6..8F12DD constructor state is retained by9004A0 resource loading.
 s.ground.rememberedNormal=CabinLegPoint(0,1,0,0);s.ground.distance=200;
 for(uint k=0;k<3;++k){s.gathered[k].selector=d.joints[k].selector;s.gathered[k].lengthOffset=d.joints[k].offset;s.gathered[k].lengthScale=d.joints[k].scale;}
 out=s;e.clear();return true;
}
bool applyCabinLegSolverJoint(CabinLegSolver&s,CabinLegPhysicalModel&m,uint node,uint64 epoch,bool&applied,Common::String&e){
 if(!s.initialized)return fail(e,"Registered IK node has no initialized definition");
 if(s.profile.solverEnabled&&s.profile.nodeEnabled&&s.profile.weight>1.1920928955078125e-7f&&s.solveEpoch!=epoch)return fail(e,"Registered IK joint precedes its current outer solve");
 if(!applyCabinLegRegistered8F3E50(m,s.gathered,s.records,s.profile,node,epoch,applied))return fail(e,"Registered IK joint/weight/profile binding refused");e.clear();return true;
}
bool evaluateCabinLegSolver8F17D0(const CabinLegDefinition&d,CabinLegSolver&state,CabinLegPhysicalModel&model,uint64 epoch,CabinLegGroundOwner*ground,CabinLegPackedXYOwner*trig,bool&applied,Common::String&e){
 if(!state.initialized||!d.bound)return fail(e,"Outer IK solver has no actual definition");
 for(uint k=0;k<3;++k)if(state.gathered[k].selector!=d.joints[k].selector)return fail(e,"Outer IK definition differs from its actual registered chain");
 if(!state.profile.solverEnabled||state.profile.weight<=1.1920928955078125e-7f){applied=false;e.clear();return true;}
 if(state.profile.weight>1)return fail(e,"Reached IK weight exceeds the admitted player blend range");
 if(d.collision&&!ground)return fail(e,"Outer IK solver requires actual typed ground collision");
 auto s=state;auto m=model;s.profile.solverFlagsC4=0;
 if(!gatherCabinLegScale900A10(m,s.gathered,epoch))return fail(e,"IK gather lacks same-epoch partial physical WORLD/locals");
 const auto root=point(s.gathered[0].frame,3),end=point(s.gathered[2].frame,3),up=point(s.gathered[0].frame,2),delta=difference(end,root);
 const float cross2=crossLength2(up,delta);if(!(cross2>=1.1920928955078125e-7f)||!std::isfinite(cross2))return fail(e,"IK target frame has a degenerate source stack basis");
 CabinLegMatrix frame;cabinLegUpFrame7C3D10(frame,delta,up,root);s.targetD20=end;s.targetD20.w=0;
 const float k=100.f/std::sqrt(cross2),x=up.y*delta.z-delta.y*up.z,y=delta.x*up.z-up.x*delta.z,z=up.x*delta.y-delta.x*up.y;
 s.upTargetD30=CabinLegPoint((s.targetD20.x+root.x)*.5f+k*x,(s.targetD20.y+root.y)*.5f+k*y,(s.targetD20.z+root.z)*.5f+k*z,0);
 s.orientation70=m.bones[s.gathered[2].physical].world;
 CabinLegMatrix solved[3]={s.gathered[0].frame,s.gathered[1].frame,s.gathered[2].frame};
 s.ground.scale=s.gathered[0].directionScale;
 if(d.collision){int result;if(!runCabinLegGround67FBA0(s.ground,s.targetD20,s.hitE0,ground,result))return fail(e,"Actual IK typed ground/material owner refused");if(result==1)s.profile.solverFlagsC4|=5;else if(result==2)s.profile.solverFlagsC4|=4;}
 const auto target=difference(s.targetD20,root);CabinLegMatrix aim;aim.words[0]=aim.words[5]=aim.words[10]=aim.words[15]=1;cabinLegUpFrame7C3D10(aim,target,point(frame,2),root);
 CabinLegThreeJoint math;math.firstLength=s.gathered[0].length;math.secondLength=s.gathered[1].length;math.firstMinimum=d.joints[0].minimum;math.firstMaximum=d.joints[0].maximum;math.secondMinimum=d.joints[1].minimum;math.secondMaximum=d.joints[1].maximum;math.reverseSecond=d.joints[1].reverse;math.limitsEnabled=d.jointLimits;math.flags=s.profile.solverFlagsC4;math.firstOriginal=s.gathered[0].frame;
 if(!cabinLegThreeJoint8F9820(math,target,aim,trig))return fail(e,"Original analytic IK joint-limit owner refused");
 s.profile.solverFlagsC4=math.flags;solved[0]=math.firstWorld;solved[1]=math.secondWorld;
 if(!commitCabinLegScale8FC500(m,s.gathered,solved,s.records,epoch))return fail(e,"IK normalized record commit refused");
 s.profile.groundNormalB60=s.ground.rememberedNormal;s.profile.rootScale340=s.ground.scale;s.profile.heelHeightB44=s.ground.height;s.profile.groundDistanceB70=s.ground.distance;s.solveEpoch=epoch;
 if(!applyCabinLegSolverJoint(s,m,0,epoch,applied,e))return false;state=s;model=m;e.clear();return true;
}
} }
