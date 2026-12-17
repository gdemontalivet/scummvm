/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "playerpush.h"
#include "movablepushsource.h"
#include <cmath>
namespace Reevengi { namespace HD {
namespace {
struct D {
 PlayerPushState &s;PlayerPushHost &host;
 bool call(PlayerPushCall r,PlayerPushReply &o){return host.pushCall(s,r,o);}
 bool op(PlayerPushOperation op,uint32 a=0,uint32 b=0,uint32 c=0,uint32 d=0){PlayerPushCall r(op);r.a=a;r.b=b;r.c=c;r.d=d;PlayerPushReply o;return call(r,o);}
 bool read(PlayerPushOperation op,uint32 &a,uint32 input=0){PlayerPushCall r(op);r.a=input;PlayerPushReply o;if(!call(r,o))return false;a=o.a;return true;}
 bool number(PlayerPushOperation op,float &x){PlayerPushReply o;if(!call(PlayerPushCall(op),o))return false;x=o.x;return true;}
 bool controller(uint32 action,uint32 phase,uint32 parameter){
  if(!op(kPushController,1,action,phase,parameter))return false;s.primary=1;s.action=action;s.phase=phase;s.parameter=parameter;return true;
 }
 bool sound(){return op(kPushSoundStart,1,0x2d,0x13,1)&&op(kPushVibration,10);}
};
float mul(float a,float b){volatile float v=a*b;return v;}
float add(float a,float b){volatile float v=a+b;return v;}
bool update(D&d,uint32 stage,uint32 room){
 auto&s=d.s;
 switch(s.phase){
 case 0:{
  PlayerPushReply out;if(!d.call(PlayerPushCall(kPushRootMatrix),out))return false;const auto &m=out.matrix;const auto &p=s.bodyOffset;
  const float w=add(add(mul(p.x(),m[3]),mul(p.y(),m[7])),add(mul(p.z(),m[11]),m[15]));volatile float inverse=w!=0?1.f/w:0.f;
  const float x=mul(add(add(mul(p.x(),m[0]),mul(p.y(),m[4])),add(mul(p.z(),m[8]),m[12])),inverse);
  const float z=mul(add(add(mul(p.x(),m[2]),mul(p.y(),m[6])),add(mul(p.z(),m[10]),m[14])),inverse);
  s.position.x()=x;s.position.z()=z;s.positionW=0;
  if(!d.op(kPushMotion,3,0,0x10,5))return false;s.phase=1;return d.op(kPushAnchor);
 }
 case 1:{
  static const float headings[]={0,-1.5707963705062866f,3.1415927410125732f,1.5707963705062866f,0};
  const float heading=headings[s.direction<5?s.direction:0];float first=0,second=0;
  if(!d.number(kPushYawRead,first))return false;const float delta=originalMovableYawDelta(first,heading,.10471975803375244f);
  if(!d.number(kPushYawRead,second))return false;PlayerPushCall r(kPushYawWrite);r.x=delta+second;PlayerPushReply o;if(!d.call(r,o))return false;
  if(!(s.input&0x10001)){
   float frame=0;if(!d.number(kPushFrameRead,frame)||!std::isfinite(frame)||frame<0||frame>4294967040.f)return false;
   if(!d.op(kPushMotion,3,uint32(frame),0x50,5))return false;s.phase=5;
  }else{uint32 complete=0;if(!d.read(kPushMotionComplete,complete))return false;if(complete)s.phase=2;}
  return d.op(kPushAnchor);
 }
 case 2:if(!d.op(kPushMotion,4,0,0x11,1)||!d.sound())return false;s.phase=3;return d.op(kPushAnchor);
 case 3:{
  uint32 crossed=0,complete=0;if(!d.read(kPushFrameCrossed,crossed,0)||(crossed&&!d.sound())||!d.read(kPushMotionComplete,complete))return false;
  if(stage==3&&room==21){s.motionScale=Math::Vector3d(.5f,.5f,.5f);s.motionScaleW=0;}
  if(!(s.input&0x10001))s.phase=4;return d.op(kPushAnchor);
 }
 case 4:if(!d.op(kPushMotion,5,0,0x10,5)||!d.op(kPushSoundStop,1,0x2d))return false;s.phase=5;return true;
 case 5:{uint32 complete=0;float frame=0;if(!d.read(kPushMotionComplete,complete)||!d.number(kPushFrameRead,frame))return false;
  if((frame>30&&(s.input&0x1008f))||complete)return d.controller(0,0,1);return true;
 }
 default:return true;
 }
}
}
bool requestOriginalPlayerPush(PlayerPushState&s,uint32 direction,uint32 category,uint32 identity,PlayerPushHost&host){
 if(s.refused)return false;s.direction=direction;s.category=category;s.identity=identity;D d{s,host};
 if(d.controller(7,0,0))return true;s.refused=true;return false;
}
bool releaseOriginalPlayerPush(PlayerPushState&s,PlayerPushHost&host){
 if(s.refused)return false;if(s.primary!=1||s.action!=7||s.phase>=4)return true;
 D d{s,host};if(d.controller(7,4,0))return true;s.refused=true;return false;
}
bool advanceOriginalPlayerPush(PlayerPushState&s,uint32 stage,uint32 room,PlayerPushHost&host){
 if(s.refused||s.primary!=1||s.action!=7)return false;D d{s,host};
 if(update(d,stage,room))return true;s.refused=true;return false;
}
} }
