/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/lisaactor.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
static float mul(float a,float b){volatile float v=a*b;return v;}
static float add(float a,float b){volatile float v=a+b;return v;}
static float normalized(float a){float v=add(a,-mul(float(int32(mul(a,.15915493667125702f))),6.2831854820251465f));if(a<0)v=add(v,6.2831854820251465f);if(v>3.1415927410125732f)v=add(v,-6.2831854820251465f);return v;}
static float relative(const Math::Vector3d &from,const Math::Vector3d &to,float yaw,float bound){float v=normalized(float(atan2l(to.x()-from.x(),to.z()-from.z())-static_cast<long double>(yaw)));if(v>0)return v<bound?v:bound;float amount=-bound<v?-v:bound;return v<0?-amount:amount;}
static float planar(const Math::Vector3d &a,const Math::Vector3d &b){const float x=a.x()-b.x(),z=a.z()-b.z();return add(mul(z,z),mul(x,x));}
static void select(LisaActorState &s,uint main,uint action,uint phase=0,uint sub=0){s.main=main;s.action=action;s.phase=phase;s.subphase=sub;}
struct Driver {
 LisaActorState &s;LisaActorHost &host;Driver(LisaActorState &state,LisaActorHost &h):s(state),host(h){}
 bool send(LisaActorCall call,LisaActorReply &out){if(host.call(call,s,out))return true;s.refused=true;return false;}
 bool send(LisaActorCall call){LisaActorReply out;return send(call,out);}
 bool op(LisaActorOperation op,uint address,uint32 a=0,uint32 b=0,uint32 c=0,uint32 d=0){LisaActorCall r(op);r.sourceAddress=address;r.a=a;r.b=b;r.c=c;r.d=d;return send(r);}
 bool read(LisaActorOperation op,uint address,uint32 &a,uint32 p=0,uint32 q=0){LisaActorCall r(op);r.sourceAddress=address;r.a=p;r.b=q;LisaActorReply out;if(!send(r,out))return false;a=out.a;return true;}
 bool boolean(LisaActorOperation op,uint address,bool &v,uint32 a=0,uint32 b=0){LisaActorCall r(op);r.sourceAddress=address;r.a=a;r.b=b;LisaActorReply out;if(!send(r,out))return false;v=out.value;return true;}
 bool rnd(uint32 &v){return read(kLisaRandomWord,0x5e1520,v);}
 bool target(LisaActorHandle h,LisaTargetView &v){LisaActorCall r(kLisaResolveTarget);r.sourceAddress=0x5e24f0;r.actor=h;LisaActorReply out;if(!send(r,out))return false;v=out.target;return true;}
 bool player(LisaTargetView &v){LisaActorCall r(kLisaPlayer);r.sourceAddress=0x5e2590;LisaActorReply out;if(!send(r,out))return false;v=out.target;return true;}
 bool query(uint mask,bool set){if(!op(kLisaSetQuery,set?0x476160:0x476120,mask,set))return false;if(set)s.query|=mask;else s.query&=~mask;return true;}
 bool yaw(float v){LisaActorCall r(kLisaSetYaw);r.sourceAddress=0x78df50;r.x=v;if(!send(r))return false;s.yaw=v;return true;}
 bool motion(uint clip,uint flags,uint blend){return op(kLisaMotionAssign,0x680fb0,clip,0,flags,blend);}
 bool blend(uint a,uint b,uint frame,uint flags,uint duration,uint mode){LisaActorCall r(kLisaMotionBlend);r.sourceAddress=0x680f60;r.a=a;r.b=b;r.c=frame;r.d=flags;r.e=duration;r.f=mode;return send(r);}
 bool advance(bool &finished){return boolean(kLisaMotionAdvance,0x487290,finished);}
 bool tick(uint clip,uint flags,uint blend,bool &finished){LisaActorCall r(kLisaMotionTick);r.sourceAddress=0x5722a0;r.a=clip;r.b=flags;r.c=blend;LisaActorReply out;if(!send(r,out))return false;finished=out.value;return true;}
 bool channel(uint index,uint32 &clip){return read(kLisaChannelMotion,0x5725c0,clip,index);}
 bool window(uint id,bool &v){return boolean(kLisaMotionWindow,0x487980,v,id);}
 bool edge(uint id,bool &v){return boolean(kLisaMotionEdge,0x487770,v,id);}
 bool flags(uint id,bool &v){return boolean(kLisaMotionMarker,0x487950,v,id);}
 bool mirror(uint &v){bool a=false,b=false;const uint flip=s.motionFlags&0x100;if(!window(1,a)||!window(2,b))return false;v=a?1+(flip!=0):0;if(b)v|=2-(flip!=0);return true;}
 bool voice(uint cue){return op(kLisaVoice,0x5e1530,cue,0xffffffffU);}
 bool effect(uint kind){return op(kLisaEffect,0x5e0e60,kind,0,0,0);}
 bool children(uint address,float a=0,float b=0){for(uint i=0;i<5;++i)if(s.children[i]){LisaActorCall r(kLisaChildCommand);r.sourceAddress=address;r.a=i;r.x=a;r.y=b;if(!send(r))return false;}return true;}
 bool bone(uint index,bool previous,Math::Vector3d &p){LisaActorCall r(previous?kLisaBonePrevious:kLisaBoneCurrent);r.sourceAddress=previous?0x5e2550:0;r.a=index;LisaActorReply out;if(!send(r,out))return false;p=out.p;return true;}
 bool area(uint profile,const Math::Vector3d &p,bool &v){LisaActorCall r(kLisaAreaContains);r.sourceAddress=0x46f5b0;r.a=profile;r.p=p;LisaActorReply out;if(!send(r,out))return false;v=out.value;return true;}
 bool curve(uint op,uint index,float x,float &out){LisaActorCall r(op==0?kLisaCurveBegin:op==1?kLisaCurveAppend:kLisaCurveSample);r.sourceAddress=op==0?0x4816d0:op==1?0x4815c0:0x481710;r.a=index;r.b=1;r.x=x;LisaActorReply result;if(!send(r,result))return false;out=result.x;return true;}
};
static bool attackGate(Driver &d,LisaActorHandle target,bool assign,bool cabin,bool &eligible){
 auto &s=d.s;LisaTargetView v;uint32 random=0;if(!d.target(target,v))return false;LisaAttackCandidates c;
 if(cabin&&!v.actor){eligible=false;return true;}
 if(v.actor){Math::Vector3d prediction;
  if(cabin){for(uint i=0;i<3;++i)prediction.getData()[i]=add(mul(v.position.getData()[i]-v.previousPosition.getData()[i],15.f),v.position.getData()[i]);}
  else {if(!d.rnd(random))return false;prediction=lisaAttackPrediction(v.position,v.previousPosition,byte(random));}
  const float angle=relative(s.position,prediction,s.yaw,3.1415927410125732f),distance=planar(s.position,prediction);
  // Source487980 getters are repeated inside every candidate loop.
  for(uint i=0;i<(cabin?2U:5U);++i){uint mirror=0;if(!d.mirror(mirror))return false;LisaAttackCandidates one;
   if(cabin){if(!lisaCabinAttackCandidates(angle,distance,mirror&2,one))return false;}
   else {uint32 channel;if(!d.channel(0,channel)||!lisaAttackCandidates(angle,distance,channel,s.attackMotion,s.variant&1,mirror&2,one))return false;}
   for(uint j=0;j<one.count;++j)if(one.index[j]==i)c.index[c.count++]=i;
  }
 }
 eligible=c.count!=0;if(!assign)return true;
 if(cabin){if(c.count!=2&&!d.rnd(random))return false;return lisaSelectCabinAttack(c,byte(random),s.attackMotion,s.attackDamage);}
 if(!d.rnd(random))return false;return lisaSelectAttack(c,byte(random),s.attackMotion,s.attackDamage);
}
static bool chooseNormalAttack(Driver &d,bool &changed){bool hit=false;changed=false;if((d.s.flags&0x810)==0x800)return true;if(!attackGate(d,d.s.target,false,false,hit))return false;if(hit){select(d.s,1,7);changed=true;}return true;}
static bool chooseCabinAttack(Driver &d,bool &changed){changed=false;if((d.s.flags&0x810)!=0x800)return true;LisaTargetView p;if(!d.player(p))return false;bool hit=false;if(!attackGate(d,p.actor,false,true,hit))return false;if(hit){select(d.s,1,8);changed=true;}return true;}
static bool chooseIdle(Driver &d,bool &changed){changed=false;LisaTargetView p;if(!d.player(p))return false;if(!p.actor)return true;if(p.health<1){select(d.s,1,5);changed=true;return true;}
 if((d.s.flags&0x810)!=0x800&&d.s.clock16B8==0){uint32 word;if(!d.rnd(word))return false;if((byte(word)*2>>8)==0){select(d.s,1,5);changed=true;}else {if(!d.rnd(word))return false;d.s.clock16B8=float(((byte(word)*120>>8)+240U)/2);}}return true;}
static bool postGate(Driver &d,bool &changed);
static bool incoming(Driver &d);
static bool outgoing(Driver &d,LisaActorHandle target,bool &hit);
static bool forwardObstacle(Driver &d,bool &changed);
static bool orientGate(Driver &d,bool &changed);
static bool leapGate(Driver &d,bool &changed);
static bool action(Driver &d);
static bool refresh(Driver &d,int mask){LisaActorCall r(kLisaCollisionRefresh);r.sourceAddress=0x46fec0;r.x=35;r.y=35;r.a=uint32(mask);return d.send(r);}
static bool period(Driver &d,float &clock,uint scale=120,uint base=240,uint divisor=1){uint32 w;if(!d.rnd(w))return false;clock=float(((byte(w)*scale>>8)+base)/divisor);return true;}
static bool orientGate(Driver &d,bool &changed){
 changed=false;LisaTargetView p,t;if(!d.player(p))return false;if(!p.actor)return true;if(!d.target(d.s.target,t))return false;
 if(d.s.clock16B4!=0||p.health<=0||!t.actor)return true;
 const float distance=planar(d.s.position,t.position),angle=relative(d.s.position,t.position,d.s.yaw,3.1415927410125732f);
 if((d.s.actorFlags1578&4)||distance>250000.f||distance<62500.f||fabsf(angle)>.5235987901687622f)return true;
 uint32 word;if(!d.rnd(word))return false;if((byte(word)*2>>8)==0){select(d.s,1,3);changed=true;return true;}return period(d,d.s.clock16B4,120,240,4);
}
static bool leapGate(Driver &d,bool &changed){
 changed=false;auto &s=d.s;LisaTargetView p,t;if(!d.player(p))return false;if(!p.actor)return true;if(!d.target(s.target,t))return false;
 if(!(s.flags&0x2000)||p.health<=0||!t.actor||s.clock16B0!=0||(s.actorFlags1578&4))return true;
 bool inside=false;if(!d.area(0xccf5e0,t.position,inside))return false;if(!inside)return true;
 LisaActorCall r(kLisaHeightBand);r.sourceAddress=0x499740;r.p=s.position;r.q=t.position;LisaActorReply out;if(!d.send(r,out))return false;if(out.a!=out.b)return true;
 uint32 word;if(!d.rnd(word))return false;if((byte(word)*2>>8)==0){select(s,1,6);changed=true;return true;}return period(d,s.clock16B0,120,240,2);
}
static bool forwardObstacle(Driver &d,bool &changed){
 changed=false;auto &s=d.s;LisaTargetView p;if(!d.player(p))return false;if(!p.actor||s.room!=0x314||p.health<=0)return true;
 float sine,cosine;if(!lisaSourceSinCos(s.yaw,sine,cosine))return false;Math::Vector3d forward(sine,0,cosine);
 LisaActorCall r(kLisaTypedLine);r.sourceAddress=0x792220;r.a=0x11c0;r.p=s.position;r.p.y()=add(r.p.y(),50);r.q=r.p+forward*85.f;
 LisaActorReply out;if(!d.send(r,out))return false;
 // Reply.a is the exact resolved source face word +4, not an invented
 // triangle or model category. Reply.q is its world-space normal.
 if(!out.value||!(out.a&((s.flags&0x2000)?0x10000000U:0x18U)))return true;
 Math::Vector3d path=s.path-s.position,normal=out.q;path.y()=0;normal.y()=0;
 const float pathLength=path.getMagnitude(),normalLength=normal.getMagnitude();
 if(pathLength>=1.1920928955078125e-7f)path=path/pathLength;
 if(normalLength>=1.1920928955078125e-7f)normal=normal/normalLength;
 const float forwardLength=sqrtf(mul(add(mul(cosine,cosine),mul(sine,sine)),7225.f));if(forwardLength>=1.1920928955078125e-7f)forward=forward*(85.f/forwardLength);
 const float facing=acosf(forward.dotProduct(normal)),goal=acosf(forward.dotProduct(path));
 if(fabsf(facing)>2.35619455575943&&fabsf(goal)<.7853981852531433f){s.choice1681=byte((out.a>>4)&1)|4;select(s,1,4);changed=true;}return true;
}
static bool postGate(Driver &d,bool &changed){
 if(!orientGate(d,changed)||changed)return !d.s.refused;
 if(!leapGate(d,changed)||changed)return !d.s.refused;
 if(!chooseNormalAttack(d,changed)||changed)return !d.s.refused;
 return chooseIdle(d,changed);
}
static bool walkStraight(Driver &d){
 auto &s=d.s;LisaTargetView t;if(!d.target(s.target,t))return false;bool finished=false;
 uint32 first,second;if(!d.channel(0,first)||!d.channel(1,second))return false;
 if(first==2&&second==3){if(!d.advance(finished))return false;if(finished){uint32 word;if(!d.rnd(word))return false;if((byte(word)*8>>8)==0)select(s,1,1);}}
 else {uint mirror;if(!d.mirror(mirror)||!d.blend(2,3,(mirror&2)?22:0,0x11,5,3))return false;}
 const float turn=relative(s.position,s.path,s.yaw,mul(s.units,.008726646192371845f));if(!d.yaw(add(s.yaw,turn)))return false;
 float weight=0;if(t.actor){const float scaled=float((sqrt(double(planar(s.position,t.position)))-200.)*.006666666666666667);if(scaled>=0)weight=scaled<1?scaled:1;}
 s.blendWeight=byte(int(mul(weight,255.f)));uint mirror;if(!d.mirror(mirror))return false;
 if(mirror){bool changed;if(!forwardObstacle(d,changed))return false;if(changed)return true;if(!leapGate(d,changed))return false;if(changed)return true;
  if(!chooseCabinAttack(d,changed))return false;if(changed)return true;if(!chooseNormalAttack(d,changed))return false;if(changed)return true;if(!chooseIdle(d,changed))return false;if(!changed)select(s,1,2);}
 return true;
}
static bool walkTurn(Driver &d){
 auto &s=d.s;if(!period(d,s.clock16AC,15,30))return false;
 if(!s.subphase){uint mirror;if(!d.mirror(mirror))return false;uint clip=s.choice1681==1?8:s.choice1681==2?6+bool(mirror&2):s.choice1681==3?7-bool(mirror&2):0;
  if(!d.motion(clip,((mirror&2)<<7)|0x10,3))return false;s.subphase=1;}
 else {bool finished;if(!d.advance(finished))return false;if(finished){bool changed;if(!postGate(d,changed))return false;if(changed)return true;select(s,1,2);}}
 bool changed;if(!chooseCabinAttack(d,changed))return false;return true;
}
static bool action1(Driver &d){auto &s=d.s;bool finished=false;
 if(!s.phase){if(!d.motion(s.variant&1,0x10,5))return false;s.phase=1;}else {if(!d.advance(finished))return false;if(finished)select(s,1,2);}
 uint32 word;if(!d.read(kLisaGlobalWords,0xcf2f28,word,0x2c))return false;if(word&0x40){s.flags|=0x8000;select(s,1,2);}
 bool changed;return chooseCabinAttack(d,changed);
}
static bool action2(Driver &d){auto &s=d.s;if(!s.phase){const float angle=relative(s.position,s.path,s.yaw,3.1415927410125732f);
  s.choice1681=0;if(s.clock16AC==0&&!lisaTurnChoice(angle,s.choice1681))return false;s.phase=1;}
 return s.choice1681?walkTurn(d):walkStraight(d);
}
static bool action3(Driver &d){auto &s=d.s;if(!period(d,s.clock16B4)||!period(d,s.clock16B0))return false;s.stun=0;
 if(!s.phase){if(!period(d,s.duration,30,60))return false;s.phase=1;}else if(s.phase!=1)return true;
 if(!d.yaw(add(s.yaw,relative(s.position,s.path,s.yaw,mul(s.units,.01745329238474369f)))))return false;
 bool ignored;if(!d.tick(4,0x11,3,ignored))return false;bool changed;if(!chooseCabinAttack(d,changed))return false;if(changed)return true;if(!chooseNormalAttack(d,changed))return false;if(changed)return true;
 if(s.duration!=0){s.duration=add(s.duration,-s.units);if(s.duration<=0)s.duration=0;}else select(s,1,2);return true;
}
static bool action4(Driver &d){auto &s=d.s;s.flags|=0x400;if(s.health<1)s.health=1;
 if(!s.subphase){uint mirror;if(!d.mirror(mirror)||!d.query(0xc,false)||!d.query(0x40,true))return false;
  if(!d.motion(s.choice1681==4?0x30:s.choice1681==5?0x31:0,((mirror&2)<<7)|0x10,3))return false;s.subphase=1;return true;}
 bool finished;if(!d.advance(finished))return false;if(!finished)return true;if(!d.query(0xc,true)||!d.query(0x40,false)||!refresh(d,-1))return false;
 if(s.health<1){select(s,2,4);return true;}bool changed;if(!chooseNormalAttack(d,changed))return false;if(!changed)select(s,1,2);return true;
}
static bool action5(Driver &d){auto &s=d.s;if(!period(d,s.clock16B8))return false;s.clock16C8=120;s.stun=0;
 if(!s.phase){uint mirror;if(!d.mirror(mirror)||!d.motion(0x23,((mirror&2)<<7)|0x10,5)||!d.effect(7))return false;s.phase=1;}
 else{bool finished;if(!d.advance(finished))return false;if(finished){bool changed;if(!orientGate(d,changed))return false;if(changed)return true;if(!chooseNormalAttack(d,changed))return false;if(changed)return true;select(s,1,2);}}
 bool mark;if(!d.edge(1,mark))return false;if(mark){uint32 word;if(!d.rnd(word)||!d.voice(0x21-bool(byte(word)*2>>8)))return false;}
 if(!d.edge(0x32,mark))return false;if(mark){uint32 word;if(!d.rnd(word)||!d.voice(0x3e - bool(byte(word)*2>>8)))return false;}return true;
}
static bool action6(Driver &d){auto &s=d.s;uint mirror;if(!d.mirror(mirror)||!period(d,s.clock16B0))return false;const uint flags=(mirror&2)<<7;
 LisaTargetView p;if(!d.player(p))return false;if(!p.actor)return true;s.target=p.actor;bool finished=false;float unused=0;
 switch(s.phase){case 0:if(!d.tick(0x1e,flags|0x10,3,finished))return false;if(finished)s.phase=1;return true;
 case 1:{LisaActorCall r(kLisaHiddenPlayerPoint);r.sourceAddress=0x4efec0;r.actor=p.actor;LisaActorReply out;if(!d.send(r,out))return false;s.flags|=0x200;
  s.velocity16D8=float(sqrt(double(planar(s.position,out.p)))*.043478260869565216);s.heading16DC=float(atan2l(out.p.x()-s.position.x(),out.p.z()-s.position.z()));s.duration=0;s.phase=2;
  if(!d.curve(0,2,s.position.y(),unused))return false;
  const float heights[22]={49,101,137,155,164,169,171,173,174,173,171,166,159,150,139,127,113,95,75,54,33,12};
  for(uint i=0;i<22;++i){LisaActorCall q(kLisaCurveValue);q.sourceAddress=0x481630;q.a=2;q.b=0;LisaActorReply v;if(!d.send(q,v)||!d.curve(1,2,add(heights[i],-v.x),unused))return false;}
  // Original phase1 falls directly through into the first real flight tick.
 }
 /* fall through */
 case 2:{if(!d.query(0xc,false))return false;const float step=mul(s.velocity16D8,s.units);float sine,cosine;if(!lisaSourceSinCos(s.heading16DC,sine,cosine))return false;s.position.x()=add(s.position.x(),mul(sine,step));s.position.z()=add(s.position.z(),mul(cosine,step));
  if(!d.curve(2,2,s.units,s.position.y())||!d.tick((s.hitFlags!=0)*2+0x1f,flags,3,finished))return false;s.duration=add(s.duration,s.units);if(s.duration>=23)s.phase=3;return true;}
 case 3:s.position.y()=300;if(!d.query(0xc,true))return false;s.flags&=~0x200U;if(!d.motion((s.hitFlags!=0)*2+0x20,flags|0x10,2))return false;s.phase=4;if(s.health<1)select(s,2,4);if(s.hitFlags)s.hitFlags=0;return true;
 case 4:if(!d.advance(finished))return false;if(finished){bool changed;if(!chooseNormalAttack(d,changed))return false;if(!changed)select(s,1,2);}return true;default:return true;}
}
static bool geometryHit(Driver &d,bool &hit);
static bool action7(Driver &d){auto &s=d.s;LisaTargetView target;if(!d.target(s.target,target))return false;if(!period(d,s.clock16BC,15,30))return false;s.flags&=~0x10U;
 if(!s.phase){s.flags&=~0x18U;uint mirror;if(!d.mirror(mirror))return false;bool eligible;if(!attackGate(d,target.actor,true,false,eligible)||!d.motion(s.attackMotion,((mirror&2)<<7)|0x10,(s.flags&0x1000)?10:5))return false;
  if(s.attackMotion==0xe){if(!d.effect(3)||!d.children(0x5b5b20))return false;s.clock16D4=75;}s.phase=1;}
 else{bool finished;if(!d.advance(finished))return false;if(finished){s.flags&=~0x1000U;bool changed;if(!chooseIdle(d,changed))return false;if(changed)return true;select(s,1,2);}}
 if(!(s.flags&0x1000)&&add(s.motionDuration,-s.motionFrame)<30){bool changed;if(!chooseNormalAttack(d,changed))return false;if(changed){s.flags|=0x1000;select(s,1,7);}}
 bool hit;if(!(s.flags&8)){if(!geometryHit(d,hit))return false;if(hit)s.flags|=8;}
 LisaTargetView secondary;if(!d.target(s.secondary,secondary))return false;
 if(!(s.flags&8)){if(secondary.actor&&!outgoing(d,secondary.actor,hit))return false;if(!(s.flags&8)){LisaTargetView p;if(!d.player(p)||!outgoing(d,p.actor,hit))return false;}}return true;
}
static bool action8(Driver &d){auto &s=d.s;LisaTargetView target;if(!d.target(s.target,target))return false;
 if(!s.phase){s.bodyFlags111E|=8;uint mirror;if(!d.mirror(mirror))return false;LisaTargetView p;if(!d.player(p))return false;bool eligible;if(!attackGate(d,p.actor,true,true,eligible)||!d.motion(s.attackMotion,((mirror&2)<<7)|0x10,3))return false;s.motionSpeed=1.2999999523162842f;s.phase=1;}
 else{bool finished;if(!d.advance(finished))return false;if(finished){s.bodyFlags111E&=~8U;s.flags&=~0x1000U;select(s,1,2);}}
 uint32 ignored;if(!d.channel(0,ignored))return false;s.motionSpeed=s.motionFrame<20?1.5f:s.motionFrame<30?1.2000000476837158f:1.f;
 LisaTargetView p;bool hit;if(!d.player(p)||!outgoing(d,p.actor,hit))return false;if(hit){s.bodyFlags111E&=~8U;s.flags|=0x10;}return true;
}
static bool action10(Driver &d){auto &s=d.s;if(!s.phase){s.motionSpeed=0;if(s.commonFlags&2){s.motionSpeed=1;select(s,1,10,1);}return true;}
 if(s.phase==1){bool finished;if(!d.advance(finished))return false;if(finished||!(s.commonFlags&2)){s.commonFlags&=~2U;select(s,1,11);}}return true;
}
static bool action11(Driver &d){auto &s=d.s;bool ignored;switch(s.phase){case 0:if(!d.motion(0,1,0))return false;++s.phase;/* fall through */
 case 1:if(!d.advance(ignored))return false;if(s.commonFlags&2){if(!d.motion(2,0x11,0))return false;++s.phase;}return true;
 case 2:if(!(s.commonFlags&2))++s.phase;return d.advance(ignored);
 case 3:if(s.commonFlags&2){s.commonFlags&=~1U;if(!d.query(0xc,true))return false;s.bodyFlags&=0x7fffffff;select(s,1,2);}return true;default:return true;}}
static bool sourceTarget(Driver &d){
 // Cabin314 source5B21B0 has no enemy-priority branch: target is the real
 // current player handle. Later315/317 target managers are not admitted here.
 LisaTargetView p;if(!d.player(p))return false;d.s.target=p.actor;return true;
}
static bool reactionBlocked(LisaActorState &s){if(s.flags&0x400){s.hitKind=0;s.hitFlags=0;s.stun=0;return true;}if(s.flags&0x200){s.hitKind=0;s.stun=0;return true;}return false;}
static bool sourceEffect(Driver &d,LisaActorHandle actor,uint bone,const Math::Vector3d &origin,uint effect,uint mode){
 if(effect==255)return true;LisaActorCall q(kLisaBoneCurrent);q.sourceAddress=0x5b4fc0;q.actor=actor;q.a=bone;LisaActorReply out;if(!d.send(q,out))return false;
 Math::Vector3d delta=origin-out.p;const float scale=30.f/delta.getMagnitude();
 LisaActorCall r(kLisaIncomingEffect);r.sourceAddress=0x5e0ec0;r.actor=actor;r.a=effect;r.b=0;r.c=0;r.d=mode;r.p=out.p+delta*scale;return d.send(r);
}
static bool chooseReaction(Driver &d,int reaction){auto &s=d.s;const float angle=relative(s.position,s.hitPoint,s.yaw,3.1415927410125732f);
 switch(reaction){case 0:s.hitFlags=0;break;
 case 1:if(s.main!=2||s.action==0){if(s.health>0&&!d.voice(0x22))return false;s.choice1681=fabsf(angle)>=1.5707963705062866f;s.hitWeapon=byte(s.hitKind);select(s,2,0);}break;
 case 2:if(s.main!=2||s.action<2){if(s.health>0&&!d.voice(0x23))return false;s.choice1681=fabsf(angle)>=1.5707963705062866f;s.hitWeapon=byte(s.hitKind);select(s,2,1);}break;
 case 3:if(s.main!=2||s.action<4){if(s.health>0&&!d.voice(0x24))return false;s.choice1681=2+(angle>=0);s.hitWeapon=byte(s.hitKind);select(s,2,3);}break;default:break;}
 if(s.hitKind==7)s.hitWeapon=7;
 // Terrain-pit reaction substitution is specific to room315, not Cabin314.
 if(s.room==0x315&&reaction!=0&&reaction!=-1)return false;
 if(s.health<1)select(s,2,4);return true;
}
static bool incoming(Driver &d){auto &s=d.s;LisaTargetView p;if(!d.player(p))return false;if(!p.actor||!s.hitKind)return true;if(s.hitKind>=17)return false;
 static const byte reactions[17][8]={
 {0,255,0,0,0,0,0,0},{0,0,18,0,80,0,0,0},{0,0,19,0,80,0,0,0},{2,2,19,0,231,3,0,0},
 {0,1,19,0,100,0,0,0},{0,255,0,0,5,0,0,0},{2,255,0,0,231,3,0,0},{2,255,0,0,231,3,0,0},
 {0,1,19,0,100,0,0,0},{1,2,19,0,200,0,0,0},{1,16,19,0,200,0,1,0},{1,14,19,0,200,0,1,0},
 {2,0,19,0,231,3,0,0},{0,0,19,0,80,0,0,0},{2,2,19,0,231,3,0,0},{0,0,19,0,80,0,0,0},{2,0,19,0,200,0,0,0}};
 const byte *row=reactions[s.hitKind];int reaction=row[0],effect=row[1];uint voice=row[2],stun=row[4]|uint(row[5])<<8,mode=row[6]|uint(row[7])<<8;
 bool jill=false;if(s.hitKind==1){LisaActorCall q(kLisaPlayerEquipment);q.sourceAddress=0x4fb600;q.actor=p.actor;LisaActorReply out;if(!d.send(q,out))return false;jill=out.value;}
 uint32 damage;bool close;if(!lisaSourceIncomingDamage(s.hitKind,jill,s.hitRangeSquared,s.frameFlags&4,damage,close))return false;if(close){reaction=2;stun=999;}
 const bool terrain=s.commonFlags&0x10;if(terrain)s.flags|=0x8000;if(!terrain){s.clock16A8=450;if(s.hitKind==5){s.hitValue=0;if(s.clock16C0==0){uint32 word;if(!d.rnd(word))return false;effect=16;mode=1;s.clock16C0=float(byte(word)%7+60);}}}
 if(!sourceEffect(d,nullptr,s.hitBone111C,s.hitOrigin,effect,mode))return false;if(voice&&!d.voice(voice))return false;
 if(terrain||!(s.flags&0x2000)){uint32 unused;if(!d.rnd(unused))return false;s.health-=int32(damage);}
 if(terrain){if(s.health<1||!reactionBlocked(s)){if(!reaction){s.hitFlags=0;s.motionFrame=add(s.motionFrame,10);if(s.motionDuration<=s.motionFrame)s.motionFrame=add(s.motionFrame,-s.motionDuration);}else select(s,2,5);
   uint32 word;if(!d.rnd(word)||!d.voice((~byte(word)&1)|0x22))return false;if(s.health<1)select(s,1,9,4);s.hitKind=0;}return true;}
 if(s.health<1)s.health=0;if(!(s.hitFlags&2))s.accumulated16E0=add(s.accumulated16E0,float(damage));else s.accumulated16E4=add(s.accumulated16E4,60);
 if(!sourceTarget(d))return false;if(reactionBlocked(s))return true;
 bool bonus=false;switch(s.hitKind){case 1:case 2:case 3:case 4:case 8:case 12:case 13:case 16:bonus=fabsf(relative(s.position,s.hitOrigin,s.yaw,3.1415927410125732f))>2.7925268809000654;break;
 case 6:case 7:case 9:case 10:case 11:case 14:{Math::Vector3d bone;if(!d.bone(0x19,false,bone))return false;bonus=planar(bone,s.hitPoint)<625;break;}default:break;}
 s.stun=add(s.stun,float(stun*(bonus?2:1)));int next=reaction;
 switch(reaction){case 0:if(s.stun>=200)next=1;break;case 1:if(s.stun>=400)next=2;break;case 2:case 3:s.stun=0;break;default:if(s.stun>=200)next=2;break;}
 if(bonus&&next!=0&&next!=-1)next=3;if(next!=reaction)s.stun=0;if(!chooseReaction(d,next))return false;s.hitKind=0;s.hitFlags=0;return true;
}
static bool childPair(Driver &d,uint first,uint second,float x=0,float y=0){for(uint i=0;i<5;++i)if(d.s.children[i]){
 LisaActorCall r(kLisaChildCommand);r.a=i;r.sourceAddress=first;if(first&&!d.send(r))return false;r.sourceAddress=second;r.x=x;r.y=y;if(second&&!d.send(r))return false;}return true;}
static bool afterReaction(Driver &d){bool changed;if(!chooseIdle(d,changed))return false;if(changed)return true;if(!chooseNormalAttack(d,changed))return false;if(!changed)select(d.s,1,2);return true;}
static bool reaction(Driver &d){auto &s=d.s;uint mirror;bool finished=false;
 switch(s.action){case 1:case 3:{if(!s.phase){if(s.action==1){if(!d.effect(bool(s.choice1681)+4)||!d.mirror(mirror)||!d.motion(bool(s.choice1681)+0x10,((mirror&2)<<7)|0x10,3))return false;}
   else if(!d.motion(0x14,s.choice1681==2?0x110:0x10,3)||!d.effect(6))return false;
   if(!childPair(d,0x5b5bc0,0x5b5bd0,(s.variant&1)?.8999999761581421f:.75f,10)||!d.voice(0x32))return false;s.clock16D4=45;s.phase=1;}
  else{if(!d.advance(finished))return false;if(finished&&!d.children(0x5b5b30))return false;if(finished&&!afterReaction(d))return false;}return true;}
 case 2:return true;
 case 4:switch(s.phase){case 0:if(!d.query(8,false)||!d.mirror(mirror)||!d.motion(0x15,((mirror&2)<<7)|0x10,3)||!d.children(0x5b5bd0,.30000001192092896f,45)||!d.voice(0x32))return false;s.flags|=0x80;s.clock16D4=45;s.phase=1;break;
  case 1:if(!d.advance(finished))return false;if(finished)s.phase=2;break;
  case 2:if(!d.mirror(mirror)||!d.blend(0x24,0x25,0,((mirror&2)<<7)|0x11,0,0))return false;s.duration=300;s.elapsed=0;s.clock16C4=0;if(!d.children(0x5b5bd0,.5f,s.duration))return false;s.phase=3;break;
  case 3:s.blendWeight=byte(int(mul(s.elapsed,255)/s.duration));if(!d.advance(finished))return false;
   if(s.clock16C4!=0){s.clock16C4=add(s.clock16C4,-s.units);if(s.clock16C4<=0)s.clock16C4=0;}else{if(!period(d,s.clock16C4,6,15)||!d.effect(8))return false;}
   s.elapsed=add(s.elapsed,s.units);if(s.elapsed>=s.duration){if(!d.children(0x5b5b30))return false;s.phase=4;if(!d.query(8,true)||!refresh(d,-10))return false;s.elapsed=s.duration;}
   if(!d.mirror(mirror))return false;break;
  case 4:if(!(s.variant&1))s.flags&=~0x80U;if(!d.mirror(mirror)||!d.tick(9,((mirror&2)<<7)|0x10,3,finished))return false;if(finished){s.health=lisaSourceHealth(s.configuration);if(!afterReaction(d))return false;}break;default:break;}
  if(s.main==2)s.flags|=0x400;return true;
 case 5:s.commonFlags|=0x10;if(!s.phase){if(!d.motion(0x1b,s.field1683==2?0x100:0,0))return false;s.duration=add(s.duration,-60);s.phase=1;return true;}
  if(!d.advance(finished))return false;if(finished){s.hitFlags=0;select(s,1,9,2);}return true;
 default:if(!s.phase){if(!d.mirror(mirror)||!d.motion(bool(s.choice1681)+0x12,((mirror&2)<<7)|0x10,3)||!childPair(d,0x5b5bc0,0x5b5b30))return false;s.phase=1;}
  else{if(!d.advance(finished))return false;if(finished&&!afterReaction(d))return false;}
  {bool edge;if(!d.edge(0xd,edge))return false;if(edge&&(s.flags&0x810)!=0x800){bool changed;if(!chooseNormalAttack(d,changed))return false;}}return true;
 }
}
static bool outgoing(Driver &d,LisaActorHandle actor,bool &hit){
 hit=false;if(!actor)return true;LisaTargetView t;if(!d.target(actor,t))return false;if(!t.actor||(t.damageFlags&1)||uint32(int32(t.damageValue))>0)return true;
 bool marker;if(!d.flags(4,marker))return false;if(!marker)return true;
 LisaActorCall capsule(kLisaTargetCapsule);capsule.sourceAddress=0x5b3cc0;capsule.actor=actor;LisaActorReply out;if(!d.send(capsule,out))return false;
 Math::Vector3d start=out.p,end=out.p;start.y()=t.position.y();end.y()=add(start.y(),160);
 const uint bones[3]={8,13,26};Math::Vector3d previous[3];bool collided=false;
 for(uint i=0;i<3;++i){Math::Vector3d current;if(!d.bone(bones[i],false,current)||!d.bone(bones[i],true,previous[i]))return false;
  LisaActorCall q(kLisaCapsuleSweep);q.sourceAddress=0x46d7d0;q.p=start;q.q=end;q.x=40;q.y=15;q.a=bones[i];q.actor=actor;q.r=current;q.s=previous[i];
  // Actual current/previous bone points are published by these immediately
  // preceding required services; no axis-aligned stand-in is accepted.
  LisaActorReply v;if(!d.send(q,v))return false;if(v.value){collided=true;break;}}
 if(!collided)return true;
 Math::Vector3d point;for(uint i=0;i<3;++i){if(!d.bone(bones[i],true,previous[i]))return false;point+=previous[i];}point=point*.3333333432674408f;
 LisaTargetView player;if(!d.player(player))return false;
 if(actor==player.actor){bool admitted;if(!d.boolean(kLisaHitAdmission,0x5e2c30,admitted,1,1))return false;if(admitted){
   LisaActorCall q(kLisaPlayerHit);q.sourceAddress=0x474aa0;q.actor=actor;q.a=lisaSourceOutgoingDamage(d.s.configuration,d.s.attackDamage);q.b=0;q.c=0;q.p=point;LisaActorReply v;if(!d.send(q,v))return false;
   byte direction=0;if(!v.value&&!lisaTurnChoice(relative(player.position,point,player.yaw,3.1415927410125732f),direction))return false;
   LisaActorCall r(kLisaPlayerReaction);r.sourceAddress=0x475380;r.actor=actor;r.a=direction==1?1:direction==2?0x19:direction==3?0x18:0;r.b=0;r.x=10;if(!d.send(r)||!sourceEffect(d,actor,0,point,0x24,1))return false;
  }}else{LisaActorCall q(kLisaOtherHit);q.sourceAddress=0x5af8f0;q.actor=actor;q.p=point;if(!d.send(q))return false;}
 if(!d.voice(0x29))return false;hit=true;return true;
}
static bool geometryHit(Driver &d,bool &hit){hit=false;LisaTargetView p,g;if(!d.player(p)||!d.target(d.s.geometry,g))return false;if(!g.actor||!(g.query&1))return true;bool marker;if(!d.flags(4,marker))return false;if(!marker)return true;
 LisaActorCall band(kLisaHeightBand);band.sourceAddress=0x499740;band.p=p.position;band.q=g.position;LisaActorReply h;if(!d.send(band,h))return false;if(h.a!=h.b)return true;
 LisaActorCall root(kLisaBoneCurrent);root.sourceAddress=0x5b1f20;root.actor=g.actor;root.a=0;LisaActorReply out;if(!d.send(root,out))return false;
 Math::Vector3d end=out.p,start=out.p;start.y()=add(start.y(),-150);end.y()=add(start.y(),300);
 const uint bones[3]={8,13,26};for(uint i=0;i<3;++i){Math::Vector3d previous,current;if(!d.bone(bones[i],true,previous)||!d.bone(bones[i],false,current))return false;
 LisaActorCall q(kLisaCapsuleSweep);q.sourceAddress=0x46d7d0;q.actor=g.actor;q.a=bones[i];q.p=start;q.q=end;q.r=previous;q.s=current;q.x=100;q.y=15;LisaActorReply result;if(!d.send(q,result))return false;
 if(result.value){LisaActorCall notice(kLisaGeometryNotice);notice.sourceAddress=0x572400;notice.a=1;notice.b=0x1a;notice.p=previous;if(!d.send(notice))return false;
  LisaActorCall sound(kLisaBoundSound);sound.sourceAddress=0x4e0d10;sound.a=1;sound.b=0x1a;sound.p=previous;if(!d.send(sound))return false;d.s.commonFlags|=8;d.s.geometry=nullptr;hit=true;return true;}}
 return true;
}
static bool pushDirection(Driver &d){auto &s=d.s;const float heading=float(atan2l(s.knockbackDirection.x(),s.knockbackDirection.z()));
 const float angle=normalized(add(heading,-s.yaw));if(fabsf(angle)<.7853981852531433)s.field1683=0;else if(fabsf(angle)>2.35619455575943)s.field1683=1;else s.field1683=2+(angle>=0);
 return d.yaw(normalized(s.field1683==0?heading:s.field1683==1?add(heading,3.1415927410125732f):s.field1683==2?add(heading,1.5707963705062866f):add(heading,-1.5707963705062866f)));
}
static bool curveValue(Driver &d,uint curve,bool relative,float &value){LisaActorCall q(kLisaCurveValue);q.sourceAddress=0x481630;q.a=curve;q.b=relative;LisaActorReply out;if(!d.send(q,out))return false;value=out.x;return true;}
static bool terminalNotice(Driver &d){LisaActorCall q(kLisaDeathNotify);q.sourceAddress=0x5e1880;q.a=1;if(!d.send(q))return false;q.operation=kLisaPersistentDeath;q.sourceAddress=0x4919a0;q.a=2;q.b=d.s.persistentId;return d.send(q)&&d.voice(0x25);}
static bool action9(Driver &d){auto &s=d.s;s.commonFlags|=0x10;bool finished=false;float unused=0;
 switch(s.phase){case 1:{if(!d.query(0xc,false))return false;s.hitValue=1;float threshold=0;uint32 clip;if(!d.channel(0,clip))return false;if(clip==0x16)threshold=7;if(!d.channel(0,clip))return false;if(clip==0x17)threshold=6;if(!d.channel(0,clip))return false;if(clip==0x18)threshold=2;
   if(!s.subphase&&threshold<=s.motionFrame){if(!d.curve(0,0,s.position.x(),unused)||!d.curve(0,1,s.position.z(),unused))return false;
    for(uint i=0;i<9;++i){threshold=1.f/float(9-i);const float previous=add(1,-threshold);float x,z,priorX,priorZ;
     if(!curveValue(d,0,true,x)||!curveValue(d,1,true,z)||!curveValue(d,0,true,priorX))return false;
     const float targetX=add(mul(threshold,s.knockbackPoint.x()),mul(x,previous)),targetZ=add(mul(threshold,s.knockbackPoint.z()),mul(z,previous));
     if(!d.curve(1,0,add(targetX,-priorX),unused)||!curveValue(d,1,true,priorZ)||!d.curve(1,1,add(targetZ,-priorZ),unused))return false;}
    s.subphase=1;}
   if(threshold<=s.motionFrame&&s.motionFrame<=add(threshold,8)){if(!d.curve(2,0,s.units,s.position.x())||!d.curve(2,1,s.units,s.position.z()))return false;}
   if(!d.advance(finished))return false;if(finished){s.duration=150;select(s,1,9,2);}return true;}
 case 2:if(!d.query(0xc,false))return false;if(!s.subphase){if(!d.motion(0x1a,s.field1683==2?0x101:1,0))return false;s.subphase=1;}else if(!d.advance(finished))return false;
   if(s.duration<=0)select(s,1,9,3);s.duration=add(s.duration,-s.units);return true;
 case 3:s.flags|=0x400;if(!d.query(0xc,false))return false;if(!s.subphase){if(!d.motion(0x1d,s.field1683==2?0x110:0x10,0))return false;s.subphase=1;}
   else {if(!d.advance(finished))return false;if(finished){if(!d.query(0xc,true)||!refresh(d,-30))return false;bool changed;if(!postGate(d,changed))return false;if(changed)return true;select(s,1,2);}}
   if(s.motionFrame>20)s.hitValue=1;return true;
 case 4:if(!d.query(0xc,false))return false;s.clock16C8=65535;
   if(!s.subphase){if(!terminalNotice(d)||!d.motion(0x1c,0x10,0))return false;s.subphase=1;}else{if(!d.advance(finished))return false;if(finished)select(s,3,0);}
   if(s.motionFrame>=25){if(!d.query(0x10,false))return false;s.flags&=~0x80U;}return true;
 case 5:if(!d.query(0xc,false))return false;s.hitValue=1;s.clock16C8=65535;
   if(!s.subphase){if(!pushDirection(d)||!terminalNotice(d))return false;
    if(s.field1683<4&&!d.motion(s.field1683==0?0x33:s.field1683==1?0x32:0x35,s.field1683==2?0x110:0x10,5))return false;s.subphase=1;
   }else{if(!d.advance(finished))return false;if(finished)select(s,3,0);}
   if(s.motionFrame>=20){if(!d.query(0x10,false))return false;s.flags&=~0x80U;}return true;
 default:if(!pushDirection(d)||!d.query(0xc,false))return false;s.hitValue=1;
  float offset=-35;if(s.field1683==0){if(!d.motion(0x17,0x10,5))return false;offset=-40;}
  else if(s.field1683==1){if(!d.motion(0x16,0x10,5))return false;offset=-25;}
  else if(s.field1683==2||s.field1683==3){if(!d.motion(0x18,s.field1683==2?0x110:0x10,5))return false;}
  for(uint i=0;i<3;++i)s.knockbackPoint.getData()[i]=add(s.knockbackPoint.getData()[i],mul(offset,s.knockbackDirection.getData()[i]));
  if(!childPair(d,0x5b5bc0,0x5b5b30))return false;select(s,1,9,1);return true;
 }
}
static void decay(float &clock,float units){if(clock!=0){clock=add(clock,-units);if(clock<=0)clock=0;}}
static bool action(Driver &d){auto &s=d.s;if(!(s.frameFlags&1))switch(s.action){case 1:if(!action1(d))return false;break;case 2:if(!action2(d))return false;break;
 case 3:if(!action3(d))return false;break;case 4:if(!action4(d))return false;break;case 5:if(!action5(d))return false;break;case 6:if(!action6(d))return false;break;
 case 7:if(!action7(d))return false;break;case 8:if(!action8(d))return false;break;case 9:if(!action9(d))return false;break;case 10:if(!action10(d))return false;break;case 11:if(!action11(d))return false;break;default:break;}
 if(!(s.commonFlags&1)){decay(s.clock16A8,s.units);decay(s.clock16B0,s.units);decay(s.clock16B4,s.units);decay(s.clock16B8,s.units);decay(s.clock16BC,s.units);decay(s.clock16AC,s.units);decay(s.clock16C8,s.units);
 LisaTargetView p;if(!d.player(p))return false;if(p.actor){uint32 action;if(!d.read(kLisaPlayerAction,0x69d990,action))return false;if(action==0xb){decay(s.clock16B0,s.units);decay(s.clock16B4,s.units);decay(s.clock16BC,s.units);}}}return true;
}
static bool falling(Driver &d){auto &s=d.s;s.commonFlags|=0x10;if(!d.query(0x10,false))return false;bool ignored;if(!d.advance(ignored))return false;s.position.y()=add(s.position.y(),-mul(s.units,40));
 if(s.position.y()<-1000){if(!d.query(0x22,false))return false;LisaTargetView chain;if(!d.target(s.chain,chain))return false;if(chain.actor){LisaActorCall q(kLisaSetQuery);q.sourceAddress=0x476120;q.actor=chain.actor;q.a=0x22;q.b=0;if(!d.send(q))return false;}}
 s.flags&=~0x80U;return true;
}
static bool frame(Driver &d){auto &s=d.s;
 if(!d.op(kLisaBaseFrame,0x5e2a40))return false;s.field1740=0;
 for(uint i=0;i<5;++i)if(s.children[i]){uint32 lifetime;if(!d.read(kLisaActorLifetime,0x5b40a0,lifetime,i))return false;if((lifetime&7)!=1&&(lifetime&7)!=2)s.children[i]=false;}
 if(!d.query(0x10,(s.query&2)!=0)||!sourceTarget(d))return false;
 LisaTargetView target;if(!d.target(s.target,target))return false;LisaActorCall route(kLisaRouteTarget);route.sourceAddress=0x4f0110;route.actor=target.actor;
 // The source passes its already resolved handle to the real route service;
 // retaining a stale null for one frame is deliberate when fallback assigns.
 if(!target.actor){LisaTargetView p;if(!d.player(p))return false;s.target=p.actor;}
 LisaActorReply path;if(!d.send(route,path))return false;s.path=path.p;
 if(!incoming(d))return false;const uint32 old=s.commonFlags;s.commonFlags&=~0x8010U;if(old&4)s.commonFlags|=0x10;s.flags&=~0x400U;
 switch(s.main){case 0:return false;case 1:if(!action(d))return false;break;case 2:if(!reaction(d))return false;break;case 3:if(!falling(d))return false;break;
 case 4:if(!d.op(kLisaCommonScriptMotion,0x4fb250))return false;break;default:return false;}
 //5B42D7..42EB publishes this actor query bit after its action and
 // before reading the frame's sound markers. It is not a post callback.
 if((s.flags&0x2000)&&!d.query(0x40,true))return false;
 bool mark;if(!d.flags(0x40,mark))return false;if(mark){uint32 word;if(!d.rnd(word)||!d.voice((word&1)?2:0))return false;}
 if(!d.flags(0x80,mark))return false;if(mark){uint32 word;if(!d.rnd(word)||!d.voice((word&1)?3:1))return false;}
 if((s.commonFlags&4)&&!(s.flags&0x20)){if(!d.children(0x5b5bd0,.009999999776482582f,120))return false;s.flags=(s.flags&~0x80U)|0x20;}
 if(s.flags&0x80){if(s.clock16D4!=0)decay(s.clock16D4,s.units);else{uint32 sound,period;if(!d.rnd(sound)||!d.rnd(period))return false;s.clock16D4=float((byte(period)*15>>8)+45);if(!d.voice(0x36-bool(byte(sound)*2>>8)))return false;}}
 uint32 cut;if(!d.read(kLisaCurrentCut,0x5b40a0,cut,0xe4758))return false;s.previousCut=uint16(cut);
 Math::Vector3d root;if(!d.bone(0,false,root))return false;LisaActorCall floor(kLisaFloorHeight);floor.sourceAddress=0x471420;floor.p=root;LisaActorReply height;if(!d.send(floor,height))return false;
 if(!std::isnan(height.x)&&height.x!=-10000){s.bodyHeight1104=add(add(height.x,10),-root.y());if(s.bodyHeight1104<-100)s.bodyHeight1104=-100;}else s.bodyHeight1104=-100;
 s.bodyFall1118=120;s.bodySpeed1108=30;if(s.commonFlags&0x10){s.bodyHeight1104=0;s.bodyFall1118=10;s.bodySpeed1108=-30;}
 if(!(s.commonFlags&1)){decay(s.stun,s.units);decay(s.clock16C0,s.units);if(s.clock16C8<=0){uint32 word;if(!d.rnd(word))return false;s.clock16C8=float(byte(word)+450);if(!d.rnd(word)||!d.voice(0x3e - bool(byte(word)*2>>8)))return false;}
 if(!d.op(kLisaPartsInitialize,0x5e1c90))return false;}
 return true;
}
} // private
bool initializeLisaActor(LisaActorState &s,uint room,uint configuration,uint setting,uint variant,const Math::Vector3d &position,float yaw,LisaActorHost *host){
 // Only the complete Cabin314 owner is admitted. Later Lisa arenas have
 // separate target/terrain/story owners and cannot reuse this adapter silently.
 if(!host||room!=0x314||configuration>3||setting>2||!std::isfinite(yaw)){s.refused=true;return false;}
 LisaActorState next;next.room=room;next.configuration=configuration;next.setting=setting;next.variant=variant;next.position=position;next.yaw=yaw;next.persistentId=s.persistentId;Driver d(next,*host);
 next.flags|=0x800;
 if(!d.op(kLisaResourcePreflight,0x5b3390)||!d.op(kLisaBaseInitialize,0x5e2670))return false;
 next.health=lisaSourceHealth(configuration);next.bodyFlags=5;
 // Original body/mask construction is mandatory, with the exact shape
 // profile carried by the concrete host; it is not an AABB approximation.
 if(!d.op(kLisaApplyCollision,0x5b3390,1,0x200,1,1))return false;
 if(setting==1||setting==2){if(!d.query(0xc,false))return false;next.commonFlags|=1;next.bodyFlags|=0x80000000;}
 if(!d.motion(setting==1?0xc:setting==2?2:0,setting==1?0:0x11,0))return false;select(next,1,setting==1?10:setting==2?11:1);
 for(uint i=0;i<5;++i){LisaActorCall child(kLisaChildrenInitialize);child.sourceAddress=0x5b59d0;child.a=i;LisaActorReply out;if(!d.send(child,out))return false;next.children[i]=out.value;}
 if(variant&1)next.flags|=0x80;
 if(!period(d,next.clock16AC,15,30)||!period(d,next.clock16B0)||!period(d,next.clock16B4)||!period(d,next.clock16B8)||!period(d,next.clock16BC,15,30))return false;
 LisaActorCall chain(kLisaChainInitialize);chain.sourceAddress=0x694390;chain.a=0x16;LisaActorReply out;if(!d.send(chain,out))return false;next.chain=out.target.actor;
 if(!d.op(kLisaEffectInitialize,0x5b3390))return false;next.initialized=true;s=next;return true;
}
bool advanceLisaActor(LisaActorState &s,float units,LisaActorHost *host){
 if(!host||!s.initialized||s.refused||s.room!=0x314||!std::isfinite(units)||units<0){s.refused=true;return false;}
 s.units=units;Driver d(s,*host);if(!frame(d)){s.refused=true;return false;}
 return true;
}
bool postLisaActor(LisaActorState &s,LisaActorHost *host){
 if(!host||!s.initialized||s.refused||s.room!=0x314){s.refused=true;return false;}
 Driver d(s,*host);
 if(!d.op(kLisaBodyPublish,0x5e2d70)){s.refused=true;return false;}
 if((s.field1740&1)&&s.secondary){LisaActorCall q(kLisaSetQuery);q.sourceAddress=0x476160;q.actor=s.secondary;q.a=0x40;q.b=1;if(!d.send(q)){s.refused=true;return false;}}return true;
}
} }
