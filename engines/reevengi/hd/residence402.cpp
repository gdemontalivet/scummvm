/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "residence402.h"
#include <cmath>
namespace Reevengi { namespace HD {
namespace {
struct D {
 Residence402Host &host;uint32 event;
 D(Residence402Host &h,uint32 e=0):host(h),event(e){}
 bool send(Residence402Call r,Residence402Reply &out){r.sourceEvent=event;return host.call(r,out);}
 bool send(Residence402Call r){Residence402Reply out;return send(r,out);}
 bool op(Residence402Operation op,uint32 a=0,uint32 b=0,uint32 c=0,Residence402Actor actor=nullptr){Residence402Call r(op);r.a=a;r.b=b;r.c=c;r.actor=actor;return send(r);}
 bool read(Residence402Operation op,uint32 &value,uint32 a=0,uint32 b=0){Residence402Call r(op);r.a=a;r.b=b;Residence402Reply out;if(!send(r,out))return false;value=out.a;return true;}
 bool actor(Residence402Operation op,Residence402Actor &actor,uint32 a=0,uint32 b=0){Residence402Call r(op);r.a=a;r.b=b;Residence402Reply out;if(!send(r,out))return false;actor=out.actor;return true;}
 bool bit(uint32 word,uint32 bit,bool set){return op(kBathGlobalBit,word,bit,set);}
 bool pickup(Residence402Actor &actor){Residence402Call r(kBathPickup);r.a=110;r.b=1;r.c=340;r.d=0;r.e=0x18;r.p=Math::Vector3d(0,24.5f,-20.700000762939453f);r.x=-1.3089969158172607f;Residence402Reply out;if(!send(r,out))return false;actor=out.actor;return true;}
 bool spawn(Residence402Actor &actor,uint32 pattern,uint32 a1,uint32 a2){Residence402Call r(kBathSpawn);r.a=pattern;r.b=a1;r.c=a2;Residence402Reply out;if(!send(r,out))return false;actor=out.actor;return true;}
 bool remove(Residence402Task &s){if(!op(kBathRemove))return false;s.removed=true;return true;}
 bool camera(Residence402Task &s){if(!op(kBathCameraNotify,1))return false;s.wait=kBathCameraWait;return true;}
 bool fade(uint32 zero){Residence402Call r(kBathFade);r.x=20;r.a=zero;return send(r);}
 bool restore(){uint32 word=0;if(!read(kBathRoomWordRead,word,1))return false;
  if((word&2)&&!bit(0x2c,17,false))return false;
  if((word&4)&&(!op(kBathPresentation,0,1)||!bit(0x30,1,false)))return false;
  return !(word&8)||op(kBathPresentation,1,1);
 }
 bool finish(Residence402Task &s){return restore()&&bit(0x30,0,false)&&bit(0x30,3,false)&&op(kBathRoomWordWrite,1,0)&&bit(0x30,8,false)&&op(kBathContextClear,0)&&remove(s);}
};
void timer(Residence402Task&s,float units){s.remaining=units;s.wait=kBathTimerWait;}
// Match source SSE round-to-float before the following subtraction.
float multiply(float a,float b){volatile float x=a*b;return x;}
bool task100(D&d,Residence402Task&s){
 uint32 value=0;if(!s.phase){
  if(!d.read(kBathCampaignRead,value,3,340))return false;if(!value)return true;
  if(!d.read(kBathRandom,value))return false;const float waits[]={10,30,60};timer(s,waits[value%3]);s.phase=1;return true;
 }
 if(s.phase!=1)return true;Residence402Actor actor=nullptr;
 return d.actor(kBathEnemy,actor,1)&&(!actor||d.op(kBathEnemyBits,0x1444,0x100,0,actor))&&d.remove(s);
}
bool task101(D&d,Residence402Task&s,float delta){
 switch(s.phase){
 case 0:
  s.cameraFloor=0;
  if(!d.op(kBathContextSet,0)||!d.restore()||!d.bit(0x30,0,true)||!d.bit(0x30,3,true)||!d.op(kBathRoomWordWrite,1,0)||!d.op(kBathMessage,0,0))return false;
  s.wait=kBathMessageWait;s.phase=1;return true;
 case 1:{
  uint32 answer=0;if(!d.read(kBathChoice,answer))return false;
  if(answer)return d.op(kBathAevEnabled,1,1)&&d.finish(s);
  if(!d.bit(0x30,0,false)||!d.bit(0x30,8,true)||!d.bit(0x2c,17,true)||!d.bit(0x30,3,true)||!d.op(kBathSelectCamera,0,0,0)||!d.op(kBathRoomWordWrite,0,1)||!d.camera(s))return false;
  s.phase=2;return true;
 }
 case 2:{
  Residence402Actor player=nullptr;
  if(!d.op(kBathCameraMode,1)||!d.actor(kBathPlayer,player)|| (player&&!d.op(kBathPlayerResume,10,0,0,player))||!d.op(kBathSound,1,0x14))return false;
  Residence402Reply out;if(!d.send(Residence402Call(kBathCameraPosition),out))return false;
  s.cameraFloor=out.p.y()-18;s.phase=3;
 }
 // Source phase2 intentionally continues into phase3 in the same call.
 /* fall through */
 case 3:{
  Residence402Reply out;if(!d.send(Residence402Call(kBathCameraPosition),out))return false;
  auto p=out.p;p.y()-=multiply(delta,.10000000149011612f);
  if(s.cameraFloor>=p.y()){p.y()=s.cameraFloor;if(!d.fade(0))return false;timer(s,15);s.phase=4;}
  Residence402Call r(kBathCameraPositionWrite);r.p=p;r.x=2.9000000953674316f;return d.send(r);
 }
 case 4:
  if(!d.bit(0x30,3,true)||!d.op(kBathSelectCamera,1,0,0)||!d.camera(s))return false;s.phase=5;return true;
 case 5:{
  Residence402Actor item=nullptr;
  if(!d.fade(1)||!d.pickup(item)||(item&&!d.op(kBathBindItem,0,0,0,item))||!d.bit(0x2c,17,false)||!d.op(kBathCameraMode,0)||!d.op(kBathMessage,1,0))return false;
  s.wait=kBathMessageWait;s.phase=6;return true;
 }
 case 6:return d.bit(0x30,3,false)&&d.op(kBathCampaignSet,1,166)&&d.finish(s);
 default:return true;
 }
}
bool task102(D&d,Residence402Task&s){
 if(!s.phase){timer(s,60);s.phase=1;return true;}
 if(s.phase==1){uint32 context=0;if(!d.read(kBathContextTest,context,0))return false;
  if(context){timer(s,1);return true;}
  if(!d.op(kBathCampaignSet,1,178)||!d.op(kBathSound,1,0x16))return false;timer(s,30);s.phase=2;return true;
 }
 return s.phase!=2||(d.op(kBathSound,1,0x17)&&d.op(kBathMusic,0x5c71c)&&d.op(kBathSoundWord,0x5c8d4,1)&&d.op(kBathSoundWord,0x5c8d0,1)&&d.remove(s));
}
bool task104(D&d,Residence402Task&s){
 uint32 drained=0,word=0,cut=0;
 if(!d.read(kBathCampaignRead,drained,1,166))return false;
 if(drained)return d.remove(s);
 if(!d.read(kBathRoomWordRead,word,0))return false;if(word)return d.remove(s);
 return d.read(kBathCurrentCut,cut)&&d.op(kBathCameraMode,cut==0);
}
}
bool initializeResidence402Room(Residence402Room&s,Residence402Host*host){
 if(!host||s.initialized||s.refused)return false;D d(*host);uint32 drained=0,collected=0;Residence402Actor actor=nullptr;
 bool ok=d.op(kBathRoomWordWrite,0,0)&&d.op(kBathIdentity,530,1)&&d.read(kBathCampaignRead,drained,1,166);
 if(ok&&!drained){
  ok=d.op(kBathCameraMode,1)&&d.op(kBathAevEnabled,0,0)&&d.op(kBathRegister,1,101)&&d.spawn(actor,1,0,0)&&(!actor||d.op(kBathBindEnemy,1,0,0,actor))&&d.op(kBathQueue,15,100)&&d.op(kBathQueue,15,104);
 }else if(ok){
  ok=d.read(kBathCampaignRead,collected,3,340);
  if(ok&&!collected){
   ok=d.pickup(actor)&&(!actor||d.op(kBathBindItem,0,0,0,actor))&&d.spawn(actor,1,0,0)&&(!actor||d.op(kBathBindEnemy,1,0,0,actor))&&d.op(kBathStartTask,15,100);
  }else if(ok)ok=d.spawn(actor,3,2,2)&&(!actor||d.op(kBathBindEnemy,1,0,0,actor));
  if(ok)ok=d.op(kBathAevEnabled,1,0);
 }
 if(ok)ok=d.op(kBathQueue,15,64);
 s.initialized=ok;s.refused=!ok;return ok;
}
bool initializeResidence402Task(uint32 event,Residence402Task&s,Residence402Host*host){
 if(!host||event<100||event>104)return false;
 Residence402Call r(kBathSharedDispatch);r.a=event;r.sourceEvent=event;Residence402Reply out;
 if(!host->call(r,out))return false;
 s=Residence402Task();s.event=event;s.initialized=true;return true;
}
bool advanceResidence402Task(Residence402Task&s,float delta,Residence402Host*host){
 if(!host||!s.initialized||s.refused||!std::isfinite(delta)||delta<0||!std::isfinite(s.remaining)||!std::isfinite(s.cameraFloor)||s.wait>kBathMessageWait){s.refused=true;return false;}
 if(s.removed)return true;D d(*host,s.event);Residence402Reply pause;
 bool ok=d.send(Residence402Call(kBathPauseWords),pause);
 if(ok&&((pause.a|pause.b)&0x20))return true;
 if(ok&&s.wait==kBathTimerWait){s.remaining-=delta;if(s.remaining>0)return true;s.wait=kBathNoWait;}
 else if(ok&&s.wait!=kBathNoWait){uint32 ready=0;ok=d.read(s.wait==kBathCameraWait?kBathCameraSettled:kBathMessageSettled,ready);if(ok&&!ready)return true;
  if(ok&&s.wait==kBathCameraWait)ok=d.op(kBathCameraNotify,0);s.wait=kBathNoWait;
 }
 if(ok)switch(s.event){case 100:ok=task100(d,s);break;case 101:ok=task101(d,s,delta);break;case 102:ok=task102(d,s);break;case 103:break;case 104:ok=task104(d,s);break;default:ok=false;break;}
 if(!ok)s.refused=true;return ok;
}
} }
