/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinchildcontrol.h"
#include "engines/reevengi/hd/motionframeevent.h"
#include <cmath>
namespace Reevengi { namespace HD {
namespace {
float add(float a,float b){volatile float r=a+b;return r;}
float sub(float a,float b){volatile float r=a-b;return r;}
float mul(float a,float b){volatile float r=a*b;return r;}
float div(float a,float b){volatile float r=a/b;return r;}
bool finite(float v){return std::isfinite(v) && fabsf(v)<1e12f;}
uint32 trunc64Low(float f){return uint32(int64(f));}
uint32 trunc32(float f){return f>=-2147483648.f && f<2147483648.f ? uint32(int32(f)):0x80000000U;}
void select(CabinChildControl &s,uint primary,uint action,uint phase=0,uint parameter=0){s.primary=primary;s.action=action;s.phase=phase;s.parameter=parameter;}
bool modelReady(const CabinChildControl &s){return s.modelBound && s.modelChannelCount==kCabinChildModelChannels;}
bool completion(CabinChildControl &s,uint &result){return modelReady(s) && queryMotionCompletion(s.motion,&s.model,result);}
bool assign(CabinChildControl &s,uint clip,uint32 flags,float duration,CabinChildControlHost &host){
 return modelReady(s) && s.signalsBound && s.motion.signalsBound && assignControllerMotion(s.motion,&s.model,clip,0,flags,duration,Math::Vector3d(),&host);
}
bool blend(CabinChildControl &s,uint first,uint second,uint32 start,float duration,byte weight,CabinChildControlHost &host){
 return modelReady(s) && s.signalsBound && s.motion.signalsBound && assignControllerBlend(s.motion,&s.model,first,second,start,0x8001,duration,weight,Math::Vector3d(),&host);
}
bool numeric40(CabinChildControl &s,bool &crossed){
 return modelReady(s) && crossedControllerMotionFrame(s.motion,&s.model,40,crossed);
}
bool local(CabinChildControl &s,CabinChildControlHost &host){s.presentation.motionOwnerMode=s.motion.motion;return publishCabinChildLocal(s.presentation,host);}
bool targetRejected(const CabinChildActorView &target,bool &rejected){
 if(target.busy13D8){rejected=true;return true;}if(!finite(target.rejectTimer13E0))return false;
 //681350 convertsC00520's low32 back to an UNSIGNED float before >0.
 rejected=float(trunc64Low(target.rejectTimer13E0))>0;return true;
}
bool idle(CabinChildControl &s,CampaignRandom &random,CabinChildControlHost &host){
 CabinChildActorView parent;if(!host.parent5E24F0(s.parentIdentity,parent))return false;
 if(!parent.present || (parent.flags1444&3)==1)return true;
 if(s.phase==0){
  const uint start=byte(random.next())%75;const uint32 rawWeight=random.next();const byte weight=byte(rawWeight);
  const uint first=(uint(byte(random.next()))*4)>>8,second=(uint(byte(random.next()))*4)>>8;
  s.blendRate16AC=float(byte(random.next())%3+1);s.blendWeight16B0=float(weight);
  if(!blend(s,first,second,start,20,byte(rawWeight),host))return false;s.phase=1;return true;
 }
 if(s.phase==1){
  s.blendWeight16B0=add(mul(s.blendRate16AC,s.model.units),s.blendWeight16B0);
  if(s.blendWeight16B0>255){s.blendWeight16B0=255;s.phase=2;}
  s.motion.weight=byte(trunc32(s.blendWeight16B0));uint ignored;return completion(s,ignored);
 }
 if(s.phase==2){
  if(!finite(s.motion.frame))return false;const uint32 start=trunc64Low(s.motion.frame);const uint first=s.motion.secondary;
  const uint second=(uint(byte(random.next()))*4)>>8;s.blendRate16AC=float(byte(random.next())%3+1);s.blendWeight16B0=0;
  if(!blend(s,first,second,start,0,0,host))return false;s.phase=1;
 }
 return true;
}
bool attack(CabinChildControl &s,CampaignRandom &random,CabinChildControlHost &host){
 if(!s.phase){s.scaleFlags&=~byte(1);s.scaleFrom=s.presentation.scaleY;s.scaleTarget=1;s.scaleElapsed=0;s.scaleDuration=20;
  if(!assign(s,4,0x8000,5,host))return false;s.phase=1;
 }else{uint done;if(!completion(s,done))return false;if(done)select(s,1,0);}
 //487770(0x28) is NUMERIC frame40 crossing, never a seq_free bitmask.
 bool crossed;if(!numeric40(s,crossed))return false;if(crossed && !retargetCabinChildScale(s,random))return false;
 CabinChildActorView player;if(!host.player5E2590(player))return false;bool ignored;
 if(!hitCabinChildTarget(s,player,host,ignored))return false;
 CabinChildActorView parent;if(!host.parent5E24F0(s.parentIdentity,parent))return false;
 if(parent.present){CabinChildActorView target;if(!host.parentTarget5B39B0(parent,target))return false;if(target.present && !hitCabinChildTarget(s,target,host,ignored))return false;}
 return true;
}
bool action(CabinChildControl &s,CampaignRandom &random,CabinChildControlHost &host){
 if(s.primary==1){
  if(s.action==0)return idle(s,random,host);if(s.action==1)return attack(s,random,host);
  if(s.action==2){CabinChildActorView p;if(!host.parent5E24F0(s.parentIdentity,p))return false;if(p.present && (p.flags1444&2))select(s,1,0);}
  return true;
 }
 if(s.primary==4)return s.scripted1540==1 ? host.scriptedModel5027A0(s):true;
 //ConcreteC42714 virtualC0/C4 BOTH point to462C70: literalRET.
 //Their successful no-op is source-proven, with no delegated callback.
 if(s.primary==2 || s.primary==3)return true;
 //Source table>=5 aliases primary0 initializer without changing1430 first.
 return initializeCabinChild(s,random,host);
}
bool delayed(CabinChildControl &s,uint i,CabinChildControlHost &host){
 if(!s.pendingSound[i])return true;
 if(s.soundDelay[i]!=0){s.soundDelay[i]=sub(s.soundDelay[i],s.model.units);if(s.soundDelay[i]<=0)s.soundDelay[i]=0;return true;}
 if(!host.actorSound4E0E20(s,s.pendingSound[i],15))return false;s.pendingSound[i]=0;return true;
}
}
bool cabinChildScaleCurve(float x,float &result){
 if(!finite(x))return false;
 //Original572430 rounds pow(.5,1.5) to float BEFORE computing reciprocal.
 volatile float denominator=float(pow(.5,1.5));const double inverse=1./double(denominator);
 double value;if(x<.5f){volatile double term=pow(double(x),1.5)*.5;value=term*inverse;}
 else{const float oneMinus=sub(1,x);volatile double term=pow(double(oneMinus),1.5)*.5;volatile double scaled=term*inverse;value=1.-scaled;}
 float f=float(value);
 //MINSS selects its second operand1 for NaN after source COMISS. Negative
 //pow inputs can therefore legitimately reach the final1, not a fake zero.
 if(f<0)f=0;else if(!(f<1))f=1;result=f;return true;
}
bool retargetCabinChildScale(CabinChildControl &s,CampaignRandom &random){
 s.scaleFlags|=1;s.scaleElapsed=0;const uint32 word=random.next();s.scaleFrom=s.presentation.scaleY;s.scaleDuration=float(byte(word)%15+15);
 s.scaleTarget=s.flags1448&1 ? add(mul(float(int(byte(random.next()))-128),.0007812500116415322f),.5f):.009999999776482582f;return true;
}
bool hitCabinChildTarget(CabinChildControl &s,const CabinChildActorView &target,CabinChildControlHost &host,bool &sourceResult){
 sourceResult=false;if(!target.present)return true;bool reject;if(!targetRejected(target,reject))return false;if(reject)return true;
 if(!finite(s.motion.frame))return false;if(s.motion.frame<25 || s.motion.frame>50)return true;
 if(!modelReady(s))return false;
 CabinChildActorView parent;if(!host.parent5E24F0(s.parentIdentity,parent))return false;if(!parent.present)return true;
 for(uint id=15;id>10;--id){
  bool hit;if(!host.boneContact5E0FB0(s,target,id,10,hit))return false;if(!hit)continue;
  Math::Vector3d joint;if(!host.childJoint50(s,id,joint))return false;Math::Vector3d point=parent.position;point.y()=joint.y();
  CabinChildActorView player;if(!host.player5E2590(player))return false;
  if(player.present && target.identity==player.identity){if(!host.playerHit5AF660(parent,target,point,1))return false;}
  else if(!host.otherHit5AF8F0(parent,target,point))return false;
  s.pendingSound[0]=45;s.soundDelay[0]=0;s.pendingSound[1]=46;s.soundDelay[1]=3;sourceResult=true;return true;
 }
 //OriginalEAX1 even when all five valid sweeps miss. Preserve this quirk.
 sourceResult=true;return true;
}
bool initializeCabinChild(CabinChildControl &s,CampaignRandom &,CabinChildControlHost &host){
 CabinChildActorView parent;if(!host.parent5E24F0(s.parentIdentity,parent))return false;
 if(!parent.present){if(!host.destroyVirtual3C(s))return false;s.destroyed=true;return true;}
 const uint profile=s.presentation.index<5 ? s.presentation.index:0;
 if(!host.bindResources5B60A0(s,profile) || !modelReady(s) || !s.signalsBound || !s.motion.signalsBound || !host.initializeCommon5E2670(s))return false;
 s.health13BC=s.maxHealth13C0=0;s.query&=~uint32(0x1c);
 if(!host.parentJoint50(parent,0,s.parentAnchor1670))return false;
 s.flags1448=parent.flags1448;s.setting144C=parent.setting144C;s.flags1444=parent.flags1444|0x40000000U;s.initialized=true;
 if(!host.attach47F4E0(s,parent,cabinChildAttachmentProfile(profile).animationId) || !local(s,host))return false;
 s.scaleFlags|=1;s.presentation.scaleY=s.scaleFrom=s.scaleTarget=.009999999776482582f;
 if(!assign(s,0,0x8001,0,host))return false;select(s,1,s.setting144C==1 || s.setting144C==2 ? 2:0);return true;
}
bool updateCabinChildFrame(CabinChildControl &state,CampaignRandom &random,float units,CabinChildControlHost &host){
 if(!finite(units))return false;auto s=state;auto rng=random;s.model.units=units;
 if(!host.prepareCommonFrame5E2A40(s))return false;
 CabinChildActorView parent;if(!host.parent5E24F0(s.parentIdentity,parent))return false;
 if(parent.present){
  if(!host.parentJoint50(parent,0,s.parentAnchor1670))return false;
  s.query=(s.query&~uint32(0x80000002U))|(parent.query&0x80000002U);
  if(parent.query&0x20){
   if(!modelReady(s) || !s.signalsBound || !s.motion.signalsBound || !finite(s.scaleElapsed) || !finite(s.scaleDuration) || !finite(s.scaleFrom) || !finite(s.scaleTarget))return false;
   s.flags1444&=~uint32(0x8000);float curve;
   if(!cabinChildScaleCurve(sub(1,div(s.scaleElapsed,add(s.scaleDuration,1))),curve))return false;
   s.presentation.scaleY=add(mul(sub(1,curve),s.scaleTarget),mul(curve,s.scaleFrom));
   if(s.scaleDuration<=s.scaleElapsed){if(s.scaleFlags&1 && !retargetCabinChildScale(s,rng))return false;}
   else{s.scaleElapsed=add(s.scaleElapsed,s.model.units);if(s.scaleDuration<=s.scaleElapsed)s.scaleElapsed=s.scaleDuration;}
   if(!local(s,host) || !action(s,rng,host) || !delayed(s,0,host) || !delayed(s,1,host))return false;
  }
 }
 state=s;random=rng;return true;
}
bool dispatchCabinChildMarkerSounds(CabinChildControl &state,CabinChildControlHost &host){
 if(!modelReady(state) || !state.signalsBound || !state.motion.signalsBound)return false;auto s=state;
 if(!host.beforeSoundsVirtualDC(s))return false;
 for(uint i=0;i<3;++i){const uint raw=s.motion.markers[i]>>8;if(!raw)continue;
  if(!host.actorSound4E0E20(s,raw-1,s.family1460==16 ? 5:0))return false;s.motion.markers[i]&=255;
 }
 if(!host.finishSounds572BC0(s))return false;state=s;return true;
}
} }
