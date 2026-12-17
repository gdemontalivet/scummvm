/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/playerclimb.h"
#include <cmath>
namespace Reevengi { namespace HD {
namespace {
float product(float a,float b){volatile float value=a*b;return value;}
bool finite(float v){return std::isfinite(v) && fabsf(v)<1e9f;}
bool finite(const Math::Vector3d &p){return finite(p.x()) && finite(p.y()) && finite(p.z());}
float sine(float value){
 const float scaled=product(value,.31830987334251404f),base=floorf(scaled),fraction=scaled-base;
 int whole=int(base);if(fraction>.5f || (fraction==.5f && (whole&1)))++whole;
 const float count=float(whole);float reduced=value-product(count,3.140625f);
 reduced-=product(count,.0009675025939941406f);reduced-=product(count,1.5099067240953445e-07f);
 const float precise=reduced-product(count,5.126688136514179e-12f),square=product(reduced,reduced);
 float result=product(2.6079999315697933e-06f,square)-.0001981069945031777f;
 result=product(result,square)+.008333074860274792f;result=product(result,square)-.16666658222675323f;
 result=product(product(result,square),precise)+precise;return (whole&1) ? -result:result;
}
void sinCos(float angle,float &s,float &c){
 if(fabsf(angle)<.0001220703125f){s=angle;c=1-product(product(angle,angle),.5f);}
 else{s=sine(angle);c=sine(fabsf(angle)+1.5707963705062866f);}
}
float bounded(float first,float second,float bound){
 float d=second-first;if(d<0)d+=6.2831854820251465f;
 if(d<3.1415927410125732f)return d<bound ? d:bound;
 d-=6.2831854820251465f;return bound> -d ? d:-bound;
}
bool call(PlayerClimbState &s,PlayerClimbHost &h,PlayerClimbOperation op,uint32 a=0,uint32 b=0,uint32 c=0,uint32 d=0){
 PlayerClimbRequest r(op);r.a=a;r.b=b;r.c=c;r.d=d;return h.climbCall(s,r);
}
bool motion(PlayerClimbState &s,PlayerClimbHost &h,uint clip,uint flags,uint blend){return call(s,h,kPlayerClimbMotion,clip,0,flags,blend);}
bool queryAnd(PlayerClimbState &s,PlayerClimbHost &h,uint32 mask){if(!call(s,h,kPlayerClimbQueryAnd,mask))return false;s.queryFF4&=mask;return true;}
bool queryOr(PlayerClimbState &s,PlayerClimbHost &h,uint32 mask){if(!call(s,h,kPlayerClimbQueryOr,mask))return false;s.queryFF4|=mask;return true;}
bool finish(PlayerClimbState &s,PlayerClimbHost &h,bool down){
 if(!call(s,h,kPlayerClimbController,1,0,0,1))return false;
 s.primary1430=1;s.action1434=s.phase1438=0;s.parameter143C=1;s.busy13D8=0;
 if(down && !call(s,h,kPlayerClimbBodyShape,20,10,0))return false;
 if(!queryOr(s,h,12) || !queryAnd(s,h,0xffffffbfU))return false;s.floorReady1884=1;return true;
}
bool marker(PlayerClimbHost &h,uint at,uint cue,uint &sound){bool crossed=false;if(!h.climbMarker(at,crossed))return false;if(crossed)sound=cue;return true;}
bool initialize(PlayerClimbState &s,uint room,bool down,PlayerClimbHost &h,uint downFlags){
 s.alignClock18A0=15;s.directionW1C1C=0;s.direction1C10=s.anchor1C20-s.position;
 float offset=0;bool add=false;
 if(room==0x216){offset=s.character1580 ? 5.f:down ? 10.f:15.f;add=down;}
 else if(down && (room==0x319 || room==0x301 || room==0x40d || room==0x411))offset=s.character1580 ? 20.f:15.75f;
 if(offset){float sn,cs;sinCos(s.targetYaw1C48,sn,cs);const float direction=add ? 1.f:-1.f;
  s.direction1C10.x()=(s.anchor1C20.x()+product(product(sn,offset),direction))-s.position.x();
  s.direction1C10.z()=(s.anchor1C20.z()+product(product(cs,offset),direction))-s.position.z();
 }
 s.direction1C10.y()=0;
 const float square=(product(s.direction1C10.x(),s.direction1C10.x())+product(s.direction1C10.y(),s.direction1C10.y()))+product(s.direction1C10.z(),s.direction1C10.z());
 s.distance15AC=sqrtf(square);s.speed15B0=s.distance15AC/s.alignClock18A0;
 if(s.distance15AC>1.1920928955078125e-7f){const float reciprocal=1/s.distance15AC;s.direction1C10.x()=product(s.direction1C10.x(),reciprocal);s.direction1C10.z()=product(s.direction1C10.z(),reciprocal);}
 if(down)s.field1594=5;
 if(!motion(s,h,down ? 11:8,down ? downFlags:0x18,4))return false;
 s.busy13D8|=1;if(!queryAnd(s,h,0xfffffff3U) || !queryOr(s,h,0x40))return false;
 s.floorReady1884=0;s.phase1438=1;return true;
}
bool align(PlayerClimbState &s,float units,uint flags,PlayerClimbHost &h){
 if(!(s.alignClock18A0>0))return true;
 float distance=product(s.speed15B0,units);if(s.distance15AC<=distance)distance=s.distance15AC;
 s.distance15AC-=distance;s.position.z()+=product(distance,s.direction1C10.z());s.position.y()+=product(distance,s.direction1C10.y());s.position.x()+=product(distance,s.direction1C10.x());
 s.yaw=bounded(s.yaw,s.targetYaw1C48,product(units,.20943951606750488f))+s.yaw;
 s.alignClock18A0-=units;
 if(s.alignClock18A0<=0){
  if(!call(s,h,kPlayerClimbMotionFlags,flags))return false;
  s.position.x()+=product(s.distance15AC,s.direction1C10.x());s.position.z()+=product(s.distance15AC,s.direction1C10.z());s.yaw=s.targetYaw1C48;
 }return true;
}
bool exitMotion(PlayerClimbState &s,bool down,uint downExitFlags,PlayerClimbHost &h){
 s.position.y()+=down ? (s.character1580 ? 17.f:3.5f):(s.character1580 ? 5.6999998092651367f:3.7000000476837158f);
 if(!motion(s,h,down ? 13:10,down ? downExitFlags:0x10,down ? 0:4))return false;s.phase1438=6;return true;
}
}
bool requestPlayerClimb(PlayerClimbState &s,const Math::Vector3d &request,int32 height,PlayerClimbHost &h){
 if(!finite(request) || !finite(s.position) || height< -128 || height>127)return false;
 s.anchor1C20=Math::Vector3d(request.x(),s.position.y(),request.z());s.targetYaw1C48=request.y();
 const uint action=height<1 ? 13:12;if(!call(s,h,kPlayerClimbController,1,action,0,0))return false;
 s.primary1430=1;s.action1434=action;s.phase1438=s.parameter143C=0;
 const uint32 absolute=height<0 ? uint32(-height):uint32(height);s.remaining1C98=absolute-2;
 return call(s,h,kPlayerClimbGameFlagClear,5);
}
bool advancePlayerClimb(PlayerClimbState &s,uint room,float units,PlayerClimbHost &h){
 if(s.primary1430!=1 || (s.action1434!=12 && s.action1434!=13) || room>0xffff || !(units>=0 && units<=3) ||
    !finite(s.position) || !finite(s.anchor1C20) || !finite(s.direction1C10) || !finite(s.yaw) || !finite(s.targetYaw1C48) || fabsf(s.targetYaw1C48)>10000 ||
    !finite(s.alignClock18A0) || !finite(s.distance15AC) || !finite(s.speed15B0))return false;
 const bool down=s.action1434==13,library=room==0x216;
 const uint downFlags=library ? 0x110:0x10,downLoop=library ? 0x2110:0x2010,downExit=library ? 0x111:0x11;
 uint sound=0;uint16 status=0;
 switch(s.phase1438){
 case 0:return initialize(s,room,down,h,downFlags);
 case 1:
  if(!align(s,units,down ? downFlags:0x10,h))return false;
  if(down){if(!marker(h,0x24,0x63,sound) || !marker(h,0x32,0x62,sound))return false;}
  else if(!marker(h,0x10,0x63,sound))return false;
  if(!h.climbModelStatus(status))return false;if(status&5)s.phase1438=s.remaining1C98==0 ? 4:2;break;
 case 2:
  s.anchor1C20.y()+=down ? -170.f:30.f;s.position.y()=s.anchor1C20.y();
  if(!motion(s,h,down ? 12:9,down ? downFlags:0x10,6))return false;s.phase1438=3;return true;
 case 3:
  if(down){if(!marker(h,1,0x63,sound) || !marker(h,0x0e,0x62,sound))return false;}
  else if(!marker(h,2,0x62,sound) || !marker(h,0x11,0x63,sound))return false;
  if(!h.climbModelStatus(status))return false;
  if(status&4){--s.remaining1C98;s.anchor1C20.y()+=down ? -100.f:100.f;s.position.y()=s.anchor1C20.y();
   if(!s.remaining1C98){if(!exitMotion(s,down,downExit,h))return false;if(down)sound=0x63;}
   else if(!motion(s,h,down ? 12:9,down ? downLoop:0x2010,0))return false;
  }break;
 case 4:s.anchor1C20.y()+=down ? -170.f:30.f;s.position.y()=s.anchor1C20.y();s.phase1438=5;
  // Original fallthrough to5: same update, no invented waiting phase.
  // fall through
 case 5:if(!exitMotion(s,down,downExit,h))return false;if(down)sound=0x63;else return true;break;
 case 6:
  if(!down && (!marker(h,2,0x62,sound) || !marker(h,0x14,0x63,sound)))return false;
  if(!h.climbModelStatus(status))return false;if((status&4) && !finish(s,h,down))return false;break;
 default:return true;
 }
 return !sound || call(s,h,kPlayerClimbSound,sound,sound==0x62 ? 0x13:0x17);
}
} }
