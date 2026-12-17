/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/yawncapture.h"
#include "actorcapturelink.h"
#include <cmath>
namespace Reevengi { namespace HD {
static float product(float a,float b){volatile float value=a*b;return value;}
static bool finitePoint(const Math::Vector3d &p){return fabsf(p.x())<100000 && fabsf(p.y())<100000 && fabsf(p.z())<100000;}
static float packedSine(float value){
 const float scaled=product(value,.31830987334251404f),base=floorf(scaled),fraction=scaled-base;
 int whole=int(base);if(fraction>.5f || (fraction==.5f && (whole&1)))++whole;
 const float count=float(whole);float reduced=value-product(count,3.140625f);
 reduced-=product(count,.0009675025939941406f);reduced-=product(count,1.5099067240953445e-07f);
 const float precise=reduced-product(count,5.126688136514179e-12f),square=product(reduced,reduced);
 float result=product(2.6079999315697933e-06f,square)-.0001981069945031777f;
 result=product(result,square)+.008333074860274792f;result=product(result,square)-.16666658222675323f;
 result=product(product(result,square),precise)+precise;return (whole&1) ? -result:result;
}
static void sincos(float angle,float &sine,float &cosine){
 const bool tiny=fabsf(angle)<.0001220703125f;sine=tiny ? angle:packedSine(angle);
 cosine=tiny ? 1-product(product(angle,angle),.5f):packedSine(fabsf(angle)+1.5707963705062866f);
}
bool yawnCaptureAnchor(const BeeCaptureLink &link,const Math::Vector3d &physical,const Math::Vector3d *bone,const Math::Vector3d &position,float heading,YawnCaptureAnchorResult &result){
 if(!finitePoint(physical) || !finitePoint(position) || !finitePoint(link.origin) || !finitePoint(link.offset) || !(fabsf(link.yaw)<10000 && fabsf(heading)<10000))return false;
 YawnCaptureAnchorResult next;next.position=position;next.heading=next.rawHeading=heading;
 if(!(link.requestFlags60&4)){
  const Math::Vector3d *angles=&physical;if(link.requestFlags60&0x10){if(!bone || !finitePoint(*bone))return false;angles=bone;}
  float sx,cx,sy,cy,sz,cz;sincos(angles->x(),sx,cx);sincos(angles->y(),sy,cy);sincos(angles->z(),sz,cz);
  const float xx=product(product(sz,sx),sy)+product(cz,cy),xy=product(sz,cx),xz=product(product(cy,sx),sz)-product(sy,cz);
  const float yx=product(product(cz,sx),sy)-product(cy,sz),yy=product(cz,cx),yz=product(product(cy,sx),cz)+product(sy,sz);
  const float zx=product(cx,sy),zy=-sx,zz=product(cx,cy);
  const auto &v=link.offset;next.position=Math::Vector3d((product(yx,v.y())+product(xx,v.x()))+product(v.z(),zx),
   (product(yy,v.y())+product(xy,v.x()))+product(v.z(),zy),(product(yz,v.y())+product(xz,v.x()))+product(v.z(),zz));
  next.position+=link.origin;next.positionChanged=true;
 }
 if(!(link.requestFlags60&2)){
  volatile float first=physical.y()+3.1415927410125732f;volatile float angle=first+link.yaw;next.rawHeading=angle;
  const float scaled=product(angle,.15915493667125702f);float normalized=angle-product(float(int(scaled)),6.2831854820251465f);
  if(angle<0)normalized+=6.2831854820251465f;if(normalized>3.1415927410125732f)normalized-=6.2831854820251465f;
  next.heading=normalized;next.headingChanged=true;
 }
 result=next;return true;
}
static bool same(const BeeCaptureIdentity&a,const BeeCaptureIdentity&b){return a.low==b.low && a.high==b.high;}
static bool shared(const BeeCaptureIdentity&a,const BeeCaptureIdentity&b){return a.low==b.low && (a.high>>16)==(b.high>>16);}
static bool resolve(BeeCaptureOwner&o,const BeeCaptureIdentity&id,BeeCaptureActor*&actor){actor=nullptr;if(!o.resolve(id,actor))return false;return !actor || same(id,actor->identity);}
static bool beeCall(BeeCaptureActor&p,BeeCaptureOwner&o,BeeCaptureOperation op,uint32 a=0){BeeCaptureCall call(op);call.a=a;BeeCaptureReply reply;return o.call(p,call,reply);}
static bool captureCall(BeeCaptureActor&p,YawnCaptureHost&o,YawnCaptureOperation op,uint32 a=0,uint32 b=0,uint32 c=0,uint32 d=0,uint32*out=nullptr){YawnCaptureCall call(op);call.a=a;call.b=b;call.c=c;call.d=d;YawnCaptureReply reply;if(!o.captureCall(p,call,reply))return false;if(out)*out=reply.value;return true;}
bool requestYawnPlayerCapture(BeeCaptureActor&yawn,BeeCaptureActor&player,BeeCaptureManager&m,BeeCaptureOwner&o,bool&accepted){
 if(!m.bound || !m.present)return false;
 auto&link=yawn.capture;link.profile=19;link.offset=Math::Vector3d(0,0,174.2f);link.yaw=0;
 link.capturer=yawn.identity;link.captured=player.identity;link.origin=yawn.position;link.state=0;link.requestFlags60=1;
 int free=-1;
 for(uint i=0;i<4;++i){const auto*old=m.slots[i];if(!old){if(free<0)free=i;continue;}
  if(shared(old->captured,link.captured) || shared(old->captured,link.capturer) || shared(old->capturer,link.captured) || shared(old->capturer,link.capturer)){accepted=false;return true;}}
 if(free<0){accepted=false;return true;}
 BeeCaptureActor*target=nullptr;if(!resolve(o,link.captured,target))return false;if(!target){accepted=false;return true;}
 auto&dst=target->capture;dst.phase44=dst.mash54=dst.w58=0;dst.flags5C&=~0x2000U;
 dst.state=link.state;dst.profile=link.profile;dst.origin=link.origin;dst.offset=link.offset;dst.yaw=link.yaw;
 dst.capturer=link.capturer;dst.captured=link.captured;dst.requestFlags60=link.requestFlags60;
 bool result=false;if(!o.accept(*target,result))return false;
 if(result){m.slots[free]=&link;link.phase44=link.mash54=link.w58=0;link.flags5C=(link.flags5C&~4U)|3;}
 accepted=result;return true;
}
bool publishYawnCaptureLink(BeeCaptureActor&actor,YawnCaptureNotificationFields&fields,BeeCaptureActor&player,YawnPlayerCaptureState&state,BeeCaptureOwner&o){
 class Host final:public ActorCaptureLinkHost {
  BeeCaptureActor&_player;YawnPlayerCaptureState&_fields;BeeCaptureOwner&_owner;bool _captured=true;
 public:Host(BeeCaptureActor&p,YawnPlayerCaptureState&f,BeeCaptureOwner&o):_player(p),_fields(f),_owner(o){}
  bool resolveCapture(const BeeCaptureIdentity&id,ActorCaptureLinkView&out)override{
   out=ActorCaptureLinkView();BeeCaptureActor*target=nullptr;if(!resolve(_owner,id,target))return false;const bool captured=_captured;_captured=false;if(!target)return true;if(captured&&target!=&_player)return false;
   out.link=&target->capture;if(target==&_player){out.parameter48=&_fields.parameter14D8;out.statusOn4C=&_fields.statusOn14DC;out.statusOff50=&_fields.statusOff14E0;}return true;
  }
 }host(player,state,o);
 ActorCaptureLinkView source;source.link=&actor.capture;source.parameter48=&fields.parameter48;source.statusOn4C=&fields.statusOn4C;source.statusOff50=&fields.statusOff50;
 Common::String error;return publishActorCaptureLink(source,host,error);
}
bool advanceYawnPlayerCapture19(BeeCaptureActor&p,YawnPlayerCaptureState&s,YawnCaptureHost&o){
 if(p.captureProfile1608!=19)return false;
 BeeCaptureActor*capturer=nullptr;if(!resolve(o,p.capture.capturer,capturer))return false;
 if(!capturer)return beeCall(p,o,kBeeCaptureCleanup);
 if(p.model1530&4)p.model1530|=8;
 if(p.phase1438==0){
  p.busy13D8=1;
  if(!beeCall(p,o,kBeeCaptureQueryClear,0xfffffff3))return false;p.queryFF4&=0xfffffff3;
  //4FB600's intervening concrete getter only reads1580; its result is unused.
  if(!captureCall(p,o,kYawnCaptureAssignMotion,350,0,0x10,5) || !captureCall(p,o,kYawnCaptureRumble,16))return false;
  ++p.phase1438;
 }else if(p.phase1438==1){uint32 completed=0;if(!captureCall(p,o,kYawnCaptureMotionFinished,0,0,0,0,&completed))return false;if(completed)s.health13BC=0;}
 return true;
}
static bool consume(uint32&flags,uint32 bit){const bool set=(flags&bit)!=0;flags&=~bit;return set;}
bool advanceYawnPlayerCapture(BeeCaptureActor&p,YawnPlayerCaptureState&s,YawnCaptureHost&o){
 if(p.captureProfile1608!=19)return false;
 auto&link=p.capture;
 if(consume(link.flags5C,0x800)){BeeCaptureActor*capturer=nullptr;if(!resolve(o,link.capturer,capturer))return false;if(capturer && !o.anchor(p,*capturer))return false;}
 if(consume(link.flags5C,0x20000) && !captureCall(p,o,kYawnCaptureBodyClear))return false;
 if(consume(link.flags5C,0x10000) && !captureCall(p,o,kYawnCaptureBodyPair,link.capturer.low,link.capturer.high))return false;
 if(consume(link.flags5C,0x80000) && !captureCall(p,o,kYawnCaptureOtherClear))return false;
 if(consume(link.flags5C,0x40000) && !captureCall(p,o,kYawnCaptureOtherPair,link.capturer.low,link.capturer.high))return false;
 if(consume(link.flags5C,0x2000)){p.action1434=link.phase44;p.phase1438=p.subphase143C=p.w18A0=0;}
 if(consume(link.flags5C,0x4000) && !captureCall(p,o,kYawnCaptureParameter,s.parameter14D8))return false;
 if(consume(link.flags5C,0x8000)){
  if(s.statusOn14DC && !captureCall(p,o,kYawnCaptureStatus,s.statusOn14DC,1))return false;
  if(s.statusOff14E0 && !captureCall(p,o,kYawnCaptureStatus,s.statusOff14E0,0))return false;
 }
 return advanceYawnPlayerCapture19(p,s,o);
}
} }
