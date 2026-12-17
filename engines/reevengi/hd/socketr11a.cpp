/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/socketr11a.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
const uint32 kReturnCallback=0x611d30;
const Math::Vector3d kDefault(91.79280853271484f,138.94509887695312f,-697.33837890625f),kDefaultEuler(-.2617993950843811f,.6632251143455505f,0);
const Math::Vector3d kInspect(95.69999694824219f,137.6999969482422f,-704.0999755859375f),kInspectEuler(-.3490658700466156f,.6632251143455505f,0);
const Math::Vector3d kScenePose(100.20000457763672f,139.1999969482422f,-701.7000122070312f),kDogSound(-65.70000457763672f,0,339.5f);
struct Dispatch {
 SocketR11aHost &host;uint32 event;Dispatch(SocketR11aHost &h,uint32 e=0):host(h),event(e){}
 bool send(SocketR11aCall r,SocketR11aReply &out){r.sourceEvent=event;return host.call(r,out);}
 bool send(SocketR11aCall r){SocketR11aReply out;return send(r,out);}
 bool op(SocketR11aOperation op,uint32 a=0,uint32 b=0,uint32 c=0,uint32 d=0,SocketR11aActor actor=nullptr){SocketR11aCall r(op);r.a=a;r.b=b;r.c=c;r.d=d;r.actor=actor;return send(r);}
 bool read(SocketR11aOperation op,uint32 &a,uint32 p=0,uint32 q=0){SocketR11aCall r(op);r.a=p;r.b=q;SocketR11aReply out;if(!send(r,out))return false;a=out.a;return true;}
 bool actor(SocketR11aOperation op,SocketR11aActor &a,uint32 slot=0){SocketR11aCall r(op);r.a=slot;SocketR11aReply out;if(!send(r,out))return false;a=out.actor;return true;}
 bool bit(uint32 bank,uint32 bit,uint32 &v){return read(kSocketCampaignRead,v,bank,bit);}
 bool putBit(uint32 bank,uint32 bit,bool set){return op(kSocketCampaignWrite,bank,bit,set);}
 bool global(uint32 bit,bool set){return op(kSocketGlobalBit,0x30,bit,set);}
 bool pose(SocketR11aActor actor,const Math::Vector3d &p,const Math::Vector3d &q){if(!actor)return true;SocketR11aCall r(kSocketActorPose);r.actor=actor;r.p=p;r.q=q;return send(r);}
 bool pickup(){SocketR11aCall r(kSocketPickupFixed);r.a=53;r.b=1;r.c=320;r.d=4;r.e=0;r.f=19;return send(r);}
 bool playerReset(){SocketR11aActor a;if(!actor(kSocketPlayer,a))return false;return !a||op(kSocketPlayerControllerReset,0,0,0,0,a);}
 bool presentation(uint32 v){return op(kSocketRoomPresentation,1,v)&&playerReset()&&op(kSocketRoomPresentation,0,v);}
 bool remove(SocketR11aTask &s){if(!op(kSocketRemoveEvent))return false;s.removed=true;return true;}
};
static bool validEvent(uint32 e){return (e>=100&&e<=103)||(e>=105&&e<=110);}
static void timer(SocketR11aTask &s,float f){s.remaining=f;s.wait=kSocketTimerWait;}
static bool camera(Dispatch &d,SocketR11aTask &s,uint32 cut){if(!d.op(kSocketSelectCamera,cut,0,0)||!d.op(kSocketCameraNotification,1))return false;s.wait=kSocketCameraWait;return true;}
static bool fade(Dispatch &d){SocketR11aCall r(kSocketFadeIn);r.x=5;return d.send(r);}
static bool dispatch(Dispatch &,SocketR11aTask &,float,uint32);
static bool cleanup(Dispatch &d,SocketR11aTask &s){
 SocketR11aActor item;if(!d.actor(kSocketItem,item))return false;
 if(s.phase==0){if(!d.global(3,true))return false;++s.phase;return camera(d,s,s.savedCamera);}
 if(s.phase==1){return d.pose(item,kDefault,kDefaultEuler)&&d.presentation(1)&&d.global(8,false)&&d.global(1,false)&&d.op(kSocketAevEnabled,1,1)&&d.global(3,false)&&d.remove(s);}
 return true;
}
static bool placement(Dispatch &d,SocketR11aTask &s,float delta,uint32 recursion){
 SocketR11aActor item;if(!d.actor(kSocketItem,item))return false;
 switch(s.phase){
 case 0:
  if(!d.read(kSocketCurrentCamera,s.savedCamera)||!d.global(0,true)||!d.global(1,true)||!d.global(8,true)||!d.global(3,true)||!d.global(3,true))return false;
  ++s.phase;return camera(d,s,5);
 case 1:
  if(!d.pose(item,kInspect,kInspectEuler)||!fade(d)||!d.presentation(0))return false;
  s.elapsed=1;++s.phase;
  // fall through
 case 2:
  if(s.elapsed>=60){if(!d.op(kSocketRoomSound,1,0x14))return false;
   SocketR11aActor current;if(!d.actor(kSocketItem,current)|| (current&&!d.op(kSocketActorQuery,2,1,0,0,current))||!d.op(kSocketAevEnabled,4,0)||!d.op(kSocketAevEnabled,2,0))return false;++s.phase;}
  // fall through: original compares100 even when60 was not reached.
 case 3:
  if(s.elapsed>=100){++s.phase;timer(s,10);return true;}
  s.elapsed+=delta;return true;
 case 4:
  if(!d.op(kSocketAdrEnabled,1,1)||!d.op(kSocketRoomSound,1,0x29)||!d.global(3,true))return false;
  ++s.phase;return camera(d,s,s.savedCamera);
 case 5:
  if(!d.pose(item,kDefault,kDefaultEuler))return false;++s.phase;
  // fall through
 case 6:
  if(!d.presentation(1)||!d.global(8,false)||!d.global(3,false)||!d.global(0,false)||!d.global(1,false)||!d.op(kSocketAevEnabled,3,1))return false;
  if(s.depth){--s.depth;const uint32 cb=s.returnCallback[s.depth];if(cb){s.callback=cb;s.phase=s.returnPhase[s.depth];s.wait=kSocketNoWait;s.remaining=0;return dispatch(d,s,delta,recursion+1);}}
  return true;
 default:return true;
 }
}
static bool inspect(Dispatch &d,SocketR11aTask &s,float delta,uint32 recursion){
 SocketR11aActor item;if(!d.actor(kSocketItem,item))return false;uint32 v=0;
 switch(s.phase){
 case 0:
  if(!d.read(kSocketCurrentCamera,s.savedCamera)||!d.op(kSocketAevEnabled,0,0)||!d.op(kSocketAevEnabled,5,0)||!d.global(8,true)||!d.global(3,true)||!d.global(1,true)||!d.global(3,true))return false;
  ++s.phase;return camera(d,s,5);
 case 1:if(!d.pose(item,kInspect,kInspectEuler)||!d.presentation(0))return false;++s.phase;return true;
 case 2:
  if(!d.bit(1,139,v)||!d.op(kSocketRoomMessage,v?1:0,0))return false;s.phase=v?10:20;s.wait=kSocketMessageWait;return true;
 case 10:{
  if(!d.op(kSocketAevEnabled,4,1)||!d.op(kSocketAevMode480360,4,0))return false;
  SocketR11aCall r(kSocketPickupBegin);r.a=2;r.b=0;r.c=4;r.d=0;r.e=0;r.f=1;if(!d.send(r))return false;++s.phase;return true;}
 case 11:
  if(!d.read(kSocketPickupSettled,v))return false;if(!v)return true;
  if(!d.bit(3,320,v))return false;
  if(v){if((item&&!d.op(kSocketActorQuery,2,0,0,0,item))||!d.op(kSocketAevEnabled,2,1)||!d.op(kSocketAdrEnabled,1,0)||!d.op(kSocketQueueTask,15,102,0,0)||!d.putBit(1,139,false)||!d.putBit(4,81,false)||!d.op(kSocketAevEnabled,0,1)||!d.op(kSocketAevEnabled,5,1))return false;}
  break;
 case 20:if(!d.op(kSocketAevEnabled,0,1)||!d.op(kSocketAevEnabled,5,1))return false;break;
 default:return true;
 }
 s.callback=kReturnCallback;s.phase=0;s.remaining=0;s.wait=kSocketNoWait;return dispatch(d,s,delta,recursion+1);
}
static bool monitor(Dispatch &d,SocketR11aTask &s,float delta,uint32 recursion){
 uint32 v;if(!d.read(kSocketMailboxRead,v))return false;if(v!=53)return true;
 if(!d.bit(1,139,v))return false;if(v)return fade(d);
 if(s.depth>=4)return false;
 if(!d.op(kSocketMailboxWrite,0)||!d.putBit(1,139,true)||!d.putBit(4,81,true)||!d.putBit(3,320,false)||!d.op(kSocketAevEnabled,0,0)||!d.op(kSocketAevEnabled,5,0)||!d.op(kSocketAevEnabled,3,0)||!d.pickup()||!d.op(kSocketAevEnabled,4,0))return false;
 s.returnCallback[s.depth]=s.callback;s.returnPhase[s.depth]=s.phase;++s.depth;s.callback=103;s.phase=0;s.remaining=0;s.wait=kSocketNoWait;return dispatch(d,s,delta,recursion+1);
}
static bool dispatch(Dispatch &d,SocketR11aTask &s,float delta,uint32 recursion){
 if(recursion>8)return false;uint32 v=0;SocketR11aActor actor=nullptr;
 switch(s.callback){
 case 100:return monitor(d,s,delta,recursion);
 case 101:return inspect(d,s,delta,recursion);
 case 102:if(s.phase==0){++s.phase;timer(s,5);return true;}return s.phase!=1||(d.op(kSocketRoomSound,1,0x15)&&d.remove(s));
 case 103:return placement(d,s,delta,recursion);
 case 105:
  if(s.phase==0){if(!d.op(kSocketScenePrepare)||!d.read(kSocketCurrentCamera,v))return false;SocketR11aCall r(kSocketSceneRequest);r.a=0;r.b=0;r.c=v;r.d=8;if(!d.send(r))return false;++s.phase;}
  else if(s.phase!=1)return true;
  if(!d.read(kSocketSceneSettled,v,0,2))return false;if(!v)return true;
  if(!d.putBit(3,335,true)||!d.actor(kSocketPlayer,actor)||(actor&&!d.op(kSocketPlayerResume,0,0,0,0,actor))||!d.putBit(0,130,true)||!d.op(kSocketAevEnabled,3,0))return false;return d.remove(s);
 case 106:return d.op(kSocketQueueTask,3,105,0,0)&&d.remove(s);
 case 107:
  if(s.phase==0){SocketR11aCall r(kSocketPositionSound);r.a=1;r.b=0x1a;r.c=1;r.p=kDogSound;if(!d.send(r))return false;++s.phase;timer(s,30);return true;}
  if(s.phase!=1)return true;
  {SocketR11aCall r(kSocketEnemySpawn);r.a=1;r.b=0;SocketR11aReply out;if(!d.send(r,out))return false;actor=out.actor;}
  if(actor&&(!d.op(kSocketBindEnemy,0,0,0,0,actor)||!d.op(kSocketEnemyBits,0x1444,0x8000,0,0,actor)))return false;
  if(actor){SocketR11aCall r(kSocketEnemySound);r.actor=actor;r.a=2;r.b=0xb;r.c=0xffffffffU;r.d=1;r.p=kDogSound;if(!d.send(r))return false;}
  return d.putBit(1,175,true)&&d.remove(s);
 case 108:case 109:
  if(!d.actor(kSocketItem,actor)||!d.pose(actor,s.callback==108?kScenePose:kDefault,kDefaultEuler))return false;return d.remove(s);
 case 110:
  if(!d.read(kSocketRandomWord,v))return false;
  {uint32 cut=0;if(!d.read(kSocketCurrentCamera,cut))return false;if(cut!=4)return true;}
  switch(v&3){case 0:v=0x6a;break;case 1:v=0x6b;break;case 2:return true;default:if(!d.read(kSocketRandomWord,v))return false;v=(v&1)?0x6b:0x6a;}
  if(!d.op(kSocketRoomSound,1,v))return false;timer(s,90);return true;
 case kReturnCallback:return cleanup(d,s);
 default:return false;
 }
}
} // namespace
bool initializeSocketR11aRoom(uint32 room,SocketR11aRoomState &s,SocketR11aHost *host){
 if(!host||s.refused||room!=0x11a){s.refused=true;return false;}if(s.initialized)return true;
 Dispatch d(*host);SocketR11aCall display(kSocketDisplay);display.a=53;display.b=19;display.p=kDefault;display.q=kDefaultEuler;SocketR11aReply out;
 bool ok=d.send(display,out);SocketR11aActor actor=out.actor;
 if(ok&&actor)ok=d.op(kSocketBindItem,0,0,0,0,actor)&&d.op(kSocketActorQuery,0x200,1,0,0,actor);
 uint32 v=0;if(ok)ok=d.bit(1,139,v);
 if(ok&&!v)ok=(!actor||d.op(kSocketActorQuery,2,0,0,0,actor))&&d.op(kSocketAevEnabled,2,1)&&d.op(kSocketAevEnabled,0,1)&&d.op(kSocketAevEnabled,5,1)&&d.op(kSocketAdrEnabled,1,0);
 else if(ok)ok=(!actor||d.op(kSocketActorQuery,2,1,0,0,actor))&&d.op(kSocketAevEnabled,2,0)&&d.op(kSocketAevEnabled,0,0)&&d.op(kSocketAevEnabled,5,0)&&d.pickup()&&d.op(kSocketAdrEnabled,1,1);
 if(ok)ok=d.op(kSocketIdentityBind,583,1)&&d.bit(1,175,v);
 if(ok&&!v)ok=d.op(kSocketEnemyPreload,9)&&d.op(kSocketRegisterCallback,3,107,0,0);
 else if(ok){ok=d.bit(3,69,v);if(ok&&!v)ok=d.op(kSocketEnemyRevisit,1);if(ok)ok=d.op(kSocketAevEnabled,6,0);}
 if(ok)ok=d.op(kSocketAevEnabled,4,0)&&d.op(kSocketRegisterCallback,2,101,0,0);
 for(uint32 i=0;ok&&i<6;++i){SocketR11aCall r(kSocketAmbientSpawn);r.a=0;r.p=Math::Vector3d(-142.5f,0,31);ok=d.send(r);}
 if(ok)ok=d.read(kSocketRandomWord,v);uint32 count=(v&1)+3;
 for(uint32 i=0;ok&&i<count;++i){ok=d.read(kSocketRandomWord,v);if(ok){SocketR11aCall r(kSocketAmbientSpawn);r.a=((v&1)^1)+2;r.p=Math::Vector3d(279.8000183105469f,217,-620.1000366210938f);ok=d.send(r);}}
 if(ok)ok=d.op(kSocketQueueTask,15,100,0,0)&&d.op(kSocketQueueTask,15,110,0,0)&&d.read(kSocketCharacter,v);
 if(ok&&v==0)ok=d.op(kSocketAevEnabled,3,0);
 else if(ok&&v==1){uint32 f=0;bool eligible=true;
  ok=d.bit(0,130,f);eligible=!f;
  if(ok&&eligible){ok=d.bit(3,219,f);eligible=!f;}
  if(ok&&eligible){ok=d.bit(3,69,f);eligible=bool(f);}
  if(ok&&eligible){ok=d.read(kSocketPreviousRoom,f);eligible=f!=0x10a;}
  if(ok)ok=eligible?d.op(kSocketRegisterCallback,1,106,0,0):d.op(kSocketAevEnabled,3,0);
 }else if(ok)ok=false;
 s.initialized=ok;s.refused=!ok;return ok;
}
bool initializeSocketR11aTask(uint32 event,SocketR11aTask &s){s=SocketR11aTask();if(!validEvent(event)){s.refused=true;return false;}s.event=s.callback=event;s.initialized=true;return true;}
bool advanceSocketR11aTask(SocketR11aTask &s,float delta,SocketR11aHost *host){
 if(!host||!s.initialized||s.refused||!validEvent(s.event)||(!validEvent(s.callback)&&s.callback!=kReturnCallback)||s.phase>20||s.depth>4||s.wait>kSocketMessageWait||!std::isfinite(delta)||delta<0||!std::isfinite(s.remaining)||!std::isfinite(s.elapsed)){s.refused=true;return false;}
 if(s.removed)return true;Dispatch d(*host,s.event);SocketR11aReply pause;
 if(!d.send(SocketR11aCall(kSocketPauseWords),pause)){s.refused=true;return false;}if((pause.a|pause.b)&0x20)return true;
 if(s.wait==kSocketTimerWait){s.remaining-=delta;if(s.remaining>0)return true;s.wait=kSocketNoWait;}
 else if(s.wait!=kSocketNoWait){uint32 settled=0;SocketR11aOperation op=s.wait==kSocketCameraWait?kSocketCameraSettled:kSocketMessageSettled;if(!d.read(op,settled)){s.refused=true;return false;}if(!settled)return true;s.wait=kSocketNoWait;if(op==kSocketCameraSettled&&!d.op(kSocketCameraNotification,0)){s.refused=true;return false;}}
 const bool ok=dispatch(d,s,delta,0);if(!ok)s.refused=true;return ok;
}
} }
