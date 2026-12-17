/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/movablepushsource.h"
#include <cmath>
namespace Reevengi { namespace HD {
MovablePushBox originalR20cStatueBox(){
 MovablePushBox b;b.center=Math::Vector3d(0,83.36875152587890625f,-2.5781300067901611328125f);
 b.halfX=30.043750762939453125f;b.halfZ=32.62187957763671875f;b.halfY=83.36875152587890625f;return b;
}
bool originalResidenceBookcaseBox(uint32 type,MovablePushBox &box){
 MovablePushBox b;
 if(type==0x37){b.center=Math::Vector3d(0,50.f,0);b.halfX=50.f;b.halfZ=50.f;b.halfY=50.f;}
 else if(type==0x39){b.center=Math::Vector3d(-.40625f,118.55000305175781f,0);b.halfX=28.506250381469727f;b.halfZ=66.75f;b.halfY=118.55000305175781f;}
 else if(type==0x3a){b.center=Math::Vector3d(13.699999809265137f,96.0999984741211f,30.399999618530273f);b.halfX=52.900001525878906f;b.halfZ=32.5f;b.halfY=93.69999694824219f;}
 else if(type==0x3b){b.center=Math::Vector3d(.30000001192092896f,103.30000305175781f,33.099998474121094f);b.halfX=70.5f;b.halfZ=32.599998474121094f;b.halfY=101.4000015258789f;}
 else if(type==0x43){b.center=Math::Vector3d(-.5910000205039978f,67.76100158691406f,-3.2360000610351562f);b.halfX=61.922000885009766f;b.halfZ=68.1050033569336f;b.halfY=62.347999572753906f;}
 else return false;
 box=b;return true;
}
MovableControllerPreparation prepareOriginalMovableController(MovablePushActor &a,const Math::Vector3d &before){
 const float x=a.position.x()-before.x(),y=a.position.y()-before.y(),z=a.position.z()-before.z();
 volatile float xx=x*x,yy=y*y,zz=z*z,xy=xx+yy,total=xy+zz;
 if(total<=1.1920928955078125e-7f)a.flags&=~0x100U;else a.flags|=0x100U;
 MovableControllerPreparation out;out.queryPreviousPosition=before;
 if(!a.controller){a.dwell=0;a.controller=1;}
 else if(a.controller==1)out.dispatch=kMovableAdmission;
 else if(a.controller==2)out.dispatch=kMovablePushing;
 return out;
}
uint32 storedMovableContact(const MovablePushActor &a,const MovablePushPlayer &p){
 return p.present && a.category==p.contactCategory && int16(a.identity>>16)==p.contactVersion ? p.contactDirection:0;
}
uint32 originalMovableYawQuadrant(float yaw){
 if(yaw<=2.35619449615478515625f && -2.35619449615478515625f<=yaw){
  if(.785398185253143310546875f<yaw)return 1;
  return yaw<-.785398185253143310546875f ? 3:0;
 }return 2;
}
bool originalMovableLateralFacing(uint32 d,bool present,const Math::Vector3d &center,const MovablePushBox &b,
 float actorYaw,const Math::Vector3d &feet,float yaw){
 if(!present)return false;
 const bool odd=originalMovableYawQuadrant(actorYaw)&1;
 const float zRadius=odd ? b.halfX:b.halfZ,xRadius=odd ? b.halfZ:b.halfX;
 // Source commonstack14 retains halfZ in BOTH yaw branches.
 if(d==1 || d==3){if(fabsf(center.z()-feet.z())>b.halfZ+zRadius)return false;}
 else if(d==2 || d==4){if(fabsf(center.x()-feet.x())>b.halfZ+xRadius)return false;}
 switch(d){
 case 1:return yaw<=-.785398185253143310546875f && -2.35619449615478515625f<=yaw;
 case 2:return yaw<=-2.35619449615478515625f || yaw>=2.35619449615478515625f;
 case 3:return yaw<=2.35619449615478515625f && .785398185253143310546875f<=yaw;
 case 4:return yaw<=.785398185253143310546875f && -.785398185253143310546875f<=yaw;
 default:return true; // Source unsigned direction-1 jump-table fallback.
 }
}
float originalMovableYawDelta(float from,float target,float step){
 float delta=target-from;
 if(delta<0)delta+=6.283185482025146484375f;
 if(delta>=3.1415927410125732421875f){delta-=6.283185482025146484375f;if(step<=-delta)return -step;}
 else if(step<=delta)delta=step;
 return delta;
}
bool originalMovableStepProbe(MovablePushActor &a,uint32 d,const MovablePushPlayer &p,uint32 stage,uint32 room,MovablePushAdmissionHost &h){
 const Math::Vector3d original=a.position;
 if(p.present){const float amount=(stage==3 && room==21 ? 1.f:2.f)*a.units;
  if(d==1)a.position.x()-=amount;if(d==2)a.position.z()-=amount;
  if(d==3)a.position.x()+=amount;if(d==4)a.position.z()+=amount;
 }
 const bool clear=!h.query471c20(a) && !h.query471b10(a);
 a.position=original;a.positionW=0;return clear;
}
void originalMovablePushAdmission(MovablePushActor &a,const MovablePushPlayer &p,uint32 stage,uint32 room,MovablePushAdmissionHost &h){
 if(!p.present)return;
 //681350 uses the integer-truncated unsigned13E0 clock, so a fractional
 //clock below1 is eligible. Source owner is required to provide finite clock.
 if(p.controller!=1 || (p.action!=1 && p.action!=3) || (a.flags&0x101) || p.busyState || uint32(int32(p.busyClock))){a.dwell=0;return;}
 const uint32 direction=storedMovableContact(a,p);
 if(!direction){a.dwell=0;return;}
 if(a.flags&(4U<<((direction-1)&31)))return; // Disabled side preservesdwell.
 if(!(p.input&0x2c) && originalMovableStepProbe(a,direction,p,stage,room,h)){
  static const float target[]={0,-1.57079637050628662109375f,3.1415927410125732421875f,1.57079637050628662109375f,0};
  const float desired=target[direction<5 ? direction:0];
  if(double(fabsf(desired-p.yaw))<1.308996975421905517578125){
   const float step=a.units*.10471975803375244140625f;
   h.requestPlayerYaw(originalMovableYawDelta(p.yaw,desired,step));
  }
 }
 a.dwell+=a.units;
 if(a.dwell<15)return;
 if(!originalMovableStepProbe(a,direction,p,stage,room,h) || !h.lateralFacing68dfa0(direction) || !h.actorContacts68ccc0(direction))return;
 h.enterPlayerPush(direction,a.category,a.identity);a.direction=direction;a.controller=2;
}
static float mul32(float a,float b){volatile float value=a*b;return value;}
static float add32(float a,float b){volatile float value=a+b;return value;}
bool originalMovableContactSegments(const MovablePushActor &a,const MovablePushBox &b,float sy,float cy,uint32 quadrant,uint32 d,MovablePushSegments &out){
 if(d<1 || d>4)return false;
 //68CCC0 yaw-only center path, distinct from68DFA0's full actor matrix.
 const float x=add32(add32(mul32(b.center.z(),sy),mul32(b.center.x(),cy)),a.position.x());
 const float z=add32(mul32(b.center.z(),cy)-mul32(b.center.x(),sy),a.position.z());
 const float y=add32(a.position.y(),30);
 const float hx=quadrant&1 ? b.halfZ:b.halfX,hz=quadrant&1 ? b.halfX:b.halfZ;
 MovablePushSegments s;s.center=Math::Vector3d(x,y,z);s.halfX=hx;s.halfZ=hz;
 if(d==1 || d==3){
  const float edge=d==1 ? x-hx:x+hx;
  const float front=d==1 ? edge-20:edge+20,end=d==1 ? edge-60:edge+60;
  s.bodyFrom=Math::Vector3d(front,y,z+hz);s.bodyTo=Math::Vector3d(front,y,z-hz);
  const float transverse=mul32(hz,.699999988079071044921875f);
  s.sceneFrom[0]=Math::Vector3d(x,y,z+transverse);s.sceneTo[0]=Math::Vector3d(end,y,z+transverse);
  s.sceneFrom[1]=Math::Vector3d(x,y,z-transverse);s.sceneTo[1]=Math::Vector3d(end,y,z-transverse);
 }else{
  const float edge=d==2 ? z-hz:z+hz;
  const float front=d==2 ? edge-20:edge+20,end=d==2 ? edge-60:edge+60;
  s.bodyFrom=Math::Vector3d(x+hx,y,front);s.bodyTo=Math::Vector3d(x-hx,y,front);
  const float transverse=mul32(hx,.699999988079071044921875f);
  s.sceneFrom[0]=Math::Vector3d(x+transverse,y,z);s.sceneTo[0]=Math::Vector3d(x+transverse,y,end);
  s.sceneFrom[1]=Math::Vector3d(x-transverse,y,z);s.sceneTo[1]=Math::Vector3d(x-transverse,y,end);
 }
 out=s;return true;
}
} }
