/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/statuer20c.h"
#include <cmath>
namespace Reevengi { namespace HD {
namespace {
struct Dispatch {
 StatueR20cHost &host; uint32 event;
 Dispatch(StatueR20cHost &h,uint32 e=0):host(h),event(e){}
 bool send(StatueR20cCall r,StatueR20cReply &out){r.sourceEvent=event;return host.call(r,out);}
 bool send(StatueR20cCall r){StatueR20cReply out;return send(r,out);}
 bool op(StatueR20cOperation op,uint32 a=0,uint32 b=0,uint32 c=0,uint32 d=0,StatueR20cActor actor=nullptr){
  StatueR20cCall r(op);r.a=a;r.b=b;r.c=c;r.d=d;r.actor=actor;return send(r);
 }
 bool read(StatueR20cOperation op,uint32 &value,uint32 a=0,uint32 b=0,StatueR20cActor actor=nullptr){
  StatueR20cCall r(op);r.a=a;r.b=b;r.actor=actor;StatueR20cReply out;if(!send(r,out))return false;value=out.a;return true;
 }
 bool actor(StatueR20cOperation op,StatueR20cActor &value,uint32 slot=0){StatueR20cCall r(op);r.a=slot;StatueR20cReply out;if(!send(r,out))return false;value=out.actor;return true;}
 bool vector(StatueR20cOperation op,StatueR20cActor a,const Math::Vector3d &p,float x=0){StatueR20cCall r(op);r.actor=a;r.p=p;r.x=x;return send(r);}
 bool flag(uint32 bit,uint32 &value){return read(kStatueSceneFlagRead,value,bit);}
 bool flagWrite(uint32 bit,bool value){return op(kStatueSceneFlagWrite,bit,value);}
 bool word(uint32 offset,uint32 &value){return read(kStatueRoomWordRead,value,offset);}
 bool wordWrite(uint32 offset,uint32 value){return op(kStatueRoomWordWrite,offset,value);}
 bool campaign(uint32 bank,uint32 bit,uint32 &value){return read(kStatueCampaignRead,value,bank,bit);}
 bool global(uint32 word,uint32 bit,bool set){return op(kStatueGlobalBit,word,bit,set);}
 bool pos(uint32 slot,Math::Vector3d &p){StatueR20cActor a=nullptr;if(!actor(kStatueItem,a,slot))return false;
  if(!a){p=Math::Vector3d();return true;} // Source DAT_d58df0 is the zero vector.
  StatueR20cCall r(kStatuePositionRead);r.actor=a;StatueR20cReply out;if(!send(r,out))return false;p=out.p;return true;
 }
 bool playerPos(Math::Vector3d &p,StatueR20cActor *value=nullptr){StatueR20cActor a=nullptr;if(!actor(kStatuePlayer,a))return false;if(value)*value=a;
  if(!a){p=Math::Vector3d();return true;}StatueR20cCall r(kStatuePositionRead);r.actor=a;StatueR20cReply out;if(!send(r,out))return false;p=out.p;return true;}
 bool put(uint32 slot,const Math::Vector3d &p){StatueR20cActor a=nullptr;if(!actor(kStatueItem,a,slot))return false;return !a || vector(kStatuePositionWrite,a,p);}
 bool query(uint32 slot,uint32 mask,bool set){StatueR20cActor a=nullptr;if(!actor(kStatueItem,a,slot))return false;return !a || op(kStatueActorQuery,mask,set,0,0,a);}
 bool boundSound(uint32 slot,uint32 cue){StatueR20cActor a=nullptr;if(!actor(kStatueItem,a,slot))return false;return op(kStatueBoundSound,1,cue,0xffffffffU,1,a);}
 bool attach(uint32 index,uint32 offset,uint32 slot){StatueR20cActor context=nullptr;if(!actor(kStatueSceneContext,context))return false;return !context || op(kStatueEffectAttach,index,0,offset,slot,context);}
 bool release(uint32 offset){StatueR20cActor context=nullptr;if(!actor(kStatueSceneContext,context))return false;return !context || op(kStatueEffectRelease,offset,0,0,0,context);}
 bool remove(StatueR20cTask &s){if(!op(kStatueRemoveEvent))return false;s.removed=true;return true;}
};
static void timer(StatueR20cTask &s,float units){s.remaining=units;s.wait=kStatueTimerWait;}
static bool camera(Dispatch &d,StatueR20cTask &s,uint32 cut){if(!d.op(kStatueSelectCamera,cut,0,0)||!d.op(kStatueCameraNotification,1))return false;s.wait=kStatueCameraWait;return true;}
static bool resume(Dispatch &d){StatueR20cActor player=nullptr;return d.actor(kStatuePlayer,player)&&(!player||d.op(kStatuePlayerResume,10,0,0,0,player));}
static bool restoreModal(Dispatch &d,bool close){
 uint32 flags=0;if(!d.word(0x668,flags))return false;
 if((flags&2)&&!d.global(0x2c,17,false))return false;
 if((flags&4)&&(!d.op(kStatueRoomPresentation,0,1)||!d.global(0x30,1,false)))return false;
 if((flags&8)&&!d.op(kStatueRoomPresentation,1,1))return false;
 if(close&&(!d.global(0x30,0,false)||!d.global(0x30,3,false)))return false;
 return close?d.wordWrite(0x668,0):true;
}
static bool beginMessage(Dispatch &d,StatueR20cTask &s,uint32 message){
 if(!restoreModal(d,false)||!d.global(0x30,0,true)||!d.global(0x30,3,true)||!d.wordWrite(0x668,0)||!d.op(kStatueRoomMessage,message,0))return false;
 s.wait=kStatueMessageWait;return true;
}
static bool remap(Dispatch &d,bool left){
 return d.op(kStatueCutRemap,5,left?11:5)&&d.op(kStatueCutRemap,6,left?12:6)&&d.op(kStatueCutRemap,11,left?11:5)&&d.op(kStatueCutRemap,12,left?12:6)&&d.op(kStatueCutRemap,13,left?13:6);
}
static bool raw(Dispatch &d,StatueR20cActor actor,uint32 offset,uint32 value){return d.op(kStatueActorRawWrite,offset,value,0,0,actor);}
static bool pickup(Dispatch &d,uint32 mask,uint32 item,uint32 collected,uint32 aev,uint32 flags,uint32 slot,const Math::Vector3d &p,float w=0,StatueR20cActor *result=nullptr){
 StatueR20cCall r(kStatuePickup481e80);r.a=mask;r.b=item;r.c=1;r.d=collected;r.e=aev;r.f=flags;r.p=p;r.x=w;StatueR20cReply out;
 if(!d.send(r,out))return false;if(result)*result=out.actor;return !out.actor||d.op(kStatueBindItem,slot,0,0,0,out.actor);
}
static bool prop(Dispatch &d,uint32 type,uint32 group,uint32 slot,const Math::Vector3d &p,const Math::Vector3d &angles,float parameter=0,bool complete=true,StatueR20cActor *result=nullptr){
 StatueR20cCall r(kStatueFactory);r.a=type;r.b=group;r.p=p;r.x=parameter;StatueR20cReply out;if(!d.send(r,out))return false;
 if(result)*result=out.actor;if(!out.actor)return true;
 if(!d.op(kStatueActorCreate,0,0,0,0,out.actor))return false;
 if(complete&&(!d.vector(kStatueActorRotate,out.actor,angles)||!d.op(kStatueActorQuery,0x200,1,0,0,out.actor)))return false;
 return d.op(kStatueBindItem,slot,0,0,0,out.actor)&&(!complete||d.op(kStatueActorPost,0,0,0,0,out.actor));
}
// 61df10: two wall actors; movement remains frame-stepped, including each
// original inclusive/strict clamp, one RNG draw even in idle state, and the
// source's pre-decrement integer comparison for intermittent scraping sound.
static bool wallTask(Dispatch &d,StatueR20cTask &s,float delta){
 if(!d.flagWrite(3,false)||!d.flagWrite(7,false))return false;
 uint32 state=0,random=0;if(!d.word(0x66c,state)||!d.read(kStatueRandomWord,random))return false;
 uint32 step=random%3+1;bool scrape=int(s.elapsed)==int(step);s.elapsed-=float(step)*delta;
 Math::Vector3d left,right;uint32 flag=0;
 switch(state){
 case 0:scrape=false;break;
 case 1:
  if(!d.op(kStatueRumbleStart,0x25,0xffffffffU,1)||!d.op(kStatueRoomSound,1,0x15)||!d.flagWrite(6,true)||
   !d.attach(0,0x188,14)||!d.attach(1,0x190,15)||!d.wordWrite(0x66c,2)||!d.op(kStatueAevEnabled,3,1))return false;
  // fall through
 case 2:
  if(!d.flag(8,flag))return false;
  if(!flag){
   if(!d.flag(6,flag))return false;if(!flag&&!d.op(kStatueRoomSound,1,0x15))return false;
   if(!d.flagWrite(6,true)||!d.flagWrite(3,true)||!d.pos(14,left))return false;
   left.x()+=delta*.6000000238418579f;
   if(left.x()>=1407.1500244140625f){left.x()=1407.1500244140625f;if(!d.release(0x188))return false;}
   if(!d.put(14,left)||!d.pos(15,right))return false;right.x()-=delta*.6000000238418579f;
   if(right.x()<=1443.1500244140625f){right.x()=1443.1500244140625f;
    if(!d.release(0x190)||!d.op(kStatueStopRoomSound,1,0x15)||!d.op(kStatueRoomSound,1,0x16)||!d.op(kStatueRumbleStop)||!d.flagWrite(6,false)||!d.wordWrite(0x66c,0))return false;}
  }else{
   if(!d.pos(14,left))return false;left.x()+=delta*.6000000238418579f;if(left.x()>=1377.1500244140625f)left.x()=1377.1500244140625f;
   if(!d.put(14,left)||!d.pos(15,right))return false;right.x()-=delta*.6000000238418579f;
   if(right.x()<=1473.1500244140625f){right.x()=1473.1500244140625f;
    if(!d.release(0x188)||!d.release(0x190)||!d.flag(6,flag))return false;
    if(flag&&(!d.op(kStatueRumbleStop)||!d.op(kStatueStopRoomSound,1,0x15)||!d.op(kStatueRoomSound,1,0x16)))return false;
    if(!d.flagWrite(6,false)||!d.flagWrite(7,true))return false;}
  }
  if(!d.put(15,right))return false;break;
 case 3:case 5:
  if(!d.op(kStatueRumbleStop)||!d.flag(6,flag))return false;
  if(!flag&&!d.op(kStatueRoomSound,1,0x15))return false;
  if(!d.flagWrite(6,true)||!d.wordWrite(0x66c,state==3?4:6))return false;
  // fall through: source states3/5 immediately perform4/6 movement.
 case 4:case 6:{
  bool fast=state==5||state==6;float speed=fast?.800000011920929f:.699999988079071f;
  if(!d.pos(14,left))return false;left.x()-=delta*speed;
  if(fast?left.x()<=1151.7000732421875f:left.x()<1151.7000732421875f){left.x()=1151.7000732421875f;if(!d.release(0x188))return false;}
  if(!d.put(14,left)||!d.pos(15,right))return false;right.x()+=delta*speed;
  if(right.x()>=1698.5999755859375f){right.x()=1698.5999755859375f;
   if(!d.release(0x190)||!d.op(kStatueStopRoomSound,1,0x15)||!d.flagWrite(6,false)||!d.wordWrite(0x66c,fast?0:1))return false;}
  if(!d.put(15,right))return false;break;
 }
 default:break;
 }
 if(s.elapsed<=0){if(scrape&&!d.boundSound(14,0x1b))return false;s.elapsed+=60;}
 return true;
}
// 61d020: actual shared AEV context flags80..84 are supplied by the AEV owner.
static bool monitorTask(Dispatch &d){
 uint32 value=0,cut=0;
 if(!d.campaign(3,500,value))return false;if(value&&!d.query(2,2,false))return false;
 StatueR20cActor book=nullptr;if(!d.actor(kStatueItem,book,1))return false;
 if(book&&(!d.read(kStatueCurrentCamera,cut)||!d.op(kStatueActorQuery,2,cut==0||cut==1||cut==2,0,0,book)))return false;
 if(!d.campaign(1,15,value))return false;
 if(!value){StatueR20cActor statue=nullptr;if(!d.actor(kStatueItem,statue,11))return false;
  if(statue&&!d.op(kStatueProbeStatueAev,0,0,0,0,statue))return false;
  Math::Vector3d p;if(!d.pos(11,p)||!d.flagWrite(8,!(p.z()<=-1139.4000244140625f))||!d.flag(0x84,value))return false;
  if(value){if(!d.flag(5,value))return false;if(!value&&(!d.flagWrite(5,true)||!d.wordWrite(0x66c,5)||!d.op(kStatueQueueTask,15,104,0,0)))return false;}
 }
 for(uint32 i=0;i<2;++i){uint32 region=0x81-i,offset=0x670+i*4,handle=0;
  if(!d.flag(region,value))return false;
  if(value){StatueR20cCall request(kStatueDynamicCallback);request.a=i?3:1;request.b=i?102:105;request.c=i?1:0;
   StatueR20cReply out;if(!d.send(request,out)||!d.wordWrite(offset,out.a))return false;
  }else{if(!d.word(offset,handle))return false;if(handle!=16&&(!d.op(kStatueRemoveCallback,handle)||!d.wordWrite(offset,16)))return false;}
 }
 if(!d.read(kStatueCurrentCamera,cut)||!d.query(12,2,cut!=5&&cut!=9)||!d.flag(4,value))return false;
 if(!value){Math::Vector3d left,player;StatueR20cActor actor=nullptr;
  if(!d.pos(14,left)||!d.playerPos(player,&actor)||!remap(d,!actor||player.x()<=left.x()))return false;}
 if(!d.flag(0x83,value))return false;if(!value)return true;
 Math::Vector3d right,left,statue,player;
 if(!d.pos(15,right)||!d.pos(14,left)||!d.pos(11,statue)||!d.playerPos(player))return false;
 uint32 side=0;
 if(right.x()<=player.x()||player.x()<=left.x()){
  if(left.x()<=player.x())return true;
  if(!d.word(0x66c,value))return false;if(value<3||left.x()>=1247.7000732421875f)return true;
  if(!remap(d,false))return false;side=1;
 }else{
  if(!d.flag(8,value))return false;
  float clearance=0,threshold=0;
  if(!value){clearance=right.x()-left.x();threshold=96;}
  else{if(!d.flag(7,value))return false;if(value)return true;
   if(player.z()<=statue.z()-50||statue.z()+50.029998779296875f<=player.z())return true;
   clearance=std::fabs((statue.x()<player.x()?right.x():left.x())-statue.x());threshold=90;
  }
  if(threshold<=clearance)return true;if(!remap(d,true))return false;
 }
 if(!d.flag(4,value))return false;
 if(!value&&(!d.global(0x30,8,true)||!d.global(0x30,4,true)||!d.op(kStatueQueueTask,15,107,1,side)))return false;
 return d.flagWrite(4,true);
}
static bool switchTask(Dispatch &d,StatueR20cTask &s){
 uint32 value=0;
 switch(s.phase){
 case 0:{
  if(!d.campaign(1,15,value))return false;if(value)return d.remove(s);
  Math::Vector3d left,player;if(!d.pos(14,left)||!d.playerPos(player))return false;
  if(!(player.x()<=left.x()))return d.op(kStatueAevEnabled,3,1)&&d.remove(s);
  if(!beginMessage(d,s,0))return false;s.phase=1;return true;
 }
 case 1:
  if(!d.read(kStatueChoiceAnswer,value))return false;
  if(!value){if(!d.op(kStatueRoomSound,1,0x1d)||!d.wordWrite(0x66c,3))return false;timer(s,15);s.phase=2;return true;}
  if(!d.op(kStatueAevEnabled,3,1))return false;s.phase=2;
  // fall through
 case 2:return restoreModal(d,true)&&d.remove(s);
 }
 return false;
}
static bool graveTask(Dispatch &d,StatueR20cTask &s,float delta){
 uint32 value=0;
 switch(s.phase){
 case 0:
  s.auxiliary=0;s.elapsed=0;s.noiseX=0;s.noiseZ=0;s.noiseRemaining=0;s.phase=1;
  if(!d.campaign(3,500,value))return false;
  if(!value){StatueR20cCall r(kStatueFileAcquireBegin);r.a=0xe2;r.b=500;r.c=1;r.d=2;r.e=0xff;r.f=2;r.g=1;
   if(!d.send(r))return false;s.wait=kStatueFileWait;return true;}
  // fall through
 case 1:if(!beginMessage(d,s,1))return false;s.phase=2;return true;
 case 2:
  if(!d.global(0x30,8,true)||!restoreModal(d,true)||!d.read(kStatueChoiceAnswer,value))return false;
  if(!value){if(!d.op(kStatueRoomSound,1,0x1d)||!resume(d))return false;timer(s,15);s.phase=3;return true;}
  return d.op(kStatueAevEnabled,1,1)&&d.global(0x30,8,false)&&d.remove(s);
 case 3:
  if(!d.attach(2,0x198,10)||!d.op(kStatueRumbleStart,0x24,0xffffffffU,0))return false;s.phase=4;
  // fall through
 case 4:{
  Math::Vector3d p;if(!d.pos(10,p))return false;
  if(p.x()<=611.4000244140625f){p.x()=611.4000244140625f;
   return d.put(10,p)&&d.release(0x198)&&d.op(kStatueCampaignSet,1,14)&&d.op(kStatueAdrEnabled,1,1)&&d.global(0x30,8,false)&&d.remove(s);}
  s.noiseRemaining-=delta;
  if(s.noiseRemaining<=0){if(!d.read(kStatueRandomWord,value))return false;s.noiseX=(float(value)*2.3283064365386963e-10f)*2-1;
   if(!d.read(kStatueRandomWord,value))return false;s.noiseZ=(float(value)*2.3283064365386963e-10f)*2-1;s.noiseRemaining=1;}
  if(!s.auxiliary){s.elapsed+=delta;if(s.elapsed>=5){if(!d.boundSound(10,0x17))return false;s.auxiliary=1;}}
  p.x()-=(s.noiseX*.10000000149011612f+.5f)*delta;p.z()+=s.noiseZ*.10000000149011612f*delta;
  return d.put(10,p);
 }
 }
 return false;
}
static bool solveTask(Dispatch &d,StatueR20cTask &s,float delta){
 uint32 random=0;Math::Vector3d p;StatueR20cActor actor=nullptr;
 switch(s.phase){
 case 0:
  if(!d.global(0x30,8,true)||!d.global(0x2c,17,true)||!d.actor(kStatueItem,actor,11))return false;
  if(actor&&(!d.op(kStatueActorLock,1,0,0,0,actor)||!d.vector(kStatuePositionWrite,actor,Math::Vector3d(1564.449951171875f,400,-534.7559814453125f))))return false;
  if(!d.boundSound(11,0x19)||!resume(d)||!d.boundSound(11,0x14)||!d.op(kStatueAuxRemove,13))return false;s.phase=1;
  // fall through
 case 1:
  if(!d.pos(11,p))return false;
  if(p.z()>=-473.29998779296875f){p.z()=-473.29998779296875f;if(!d.put(11,p)||!d.attach(4,0x1a8,11))return false;timer(s,15);s.phase=2;return true;}
  if(!d.read(kStatueRandomWord,random))return false;p.z()+=(float(random)*2.3283064365386963e-10f+1)*delta;return d.put(11,p);
 case 2:{
  StatueR20cActor context=nullptr;if(!d.actor(kStatueSceneContext,context))return false;
  if(context&&!d.op(kStatueEffectPosition,3,0,0x1a0,0,context))return false;
  if(!d.boundSound(12,0x18)||!d.op(kStatueRumbleStart,0x18,0xffffffffU,0))return false;s.phase=3;
 }
  // fall through
 case 3:
  if(!d.pos(12,p))return false;
  if(p.y()>=600){p.y()=600;return d.put(12,p)&&d.release(0x1a0)&&d.op(kStatueCampaignSet,1,15)&&d.global(0x2c,17,false)&&d.global(0x30,8,false)&&d.remove(s);}
  if(!d.read(kStatueRandomWord,random))return false;p.y()+=(float(random)*2.3283064365386963e-10f+3)*delta;return d.put(12,p);
 }
 return false;
}
static bool jumpTask(Dispatch &d,StatueR20cTask &s){
 uint32 answer=0;StatueR20cActor player=nullptr;
 switch(s.phase){
 case 0:if(!beginMessage(d,s,2))return false;s.phase=1;return true;
 case 1:
  if(!d.read(kStatueChoiceAnswer,answer))return false;
  if(!answer){StatueR20cCall r(kStatueFade);r.a=0;r.x=5;if(!d.send(r))return false;timer(s,15);s.phase=2;return true;}
  return restoreModal(d,true)&&d.op(kStatueAevEnabled,0,1)&&d.remove(s);
 case 2:
  if(!d.actor(kStatuePlayer,player)||!d.op(kStatueBoundSound,1,0x1a,0xffffffffU,1,player))return false;timer(s,5);s.phase=3;return true;
 case 3:
  if(!d.actor(kStatuePlayer,player))return false;
  if(player&&!d.vector(kStatueAlignBase,player,Math::Vector3d(1208.5999755859375f,0,-383.3000183105469f),-1.4137167930603027f))return false;
  if(!d.actor(kStatuePlayer,player))return false;
  if(player&&(!d.op(kStatuePlayerSuspend,0,0,0,0,player)||!d.op(kStatuePlayerWeaponRead,0,0,0,0,player)||!d.op(kStatueMotion571e20,2,0,0x10,0,player)))return false;
  if(!d.global(0x30,3,true)||!camera(d,s,0))return false;s.phase=4;return true;
 case 4:{StatueR20cCall r(kStatueFade);r.a=1;r.x=5;if(!d.send(r)||!restoreModal(d,true))return false;timer(s,30);s.phase=5;return true;}
 case 5:return resume(d)&&d.op(kStatueAevEnabled,0,1)&&d.remove(s);
 }
 return false;
}
static bool alignCrushedPlayer(Dispatch &d){StatueR20cActor player=nullptr;uint32 mode=0;
 if(!d.actor(kStatuePlayer,player))return false;if(!player)return true;
 if(!d.read(kStatuePlayerMode,mode,0,0,player))return false;
 return d.vector(mode?kStatueAlignBase:kStatueAlignPlayer,player,Math::Vector3d(800,400,-898));
}
static bool deathTask(Dispatch &d,StatueR20cTask &s){
 uint32 value=0;StatueR20cActor player=nullptr;
 switch(s.phase){
 case 0:
  if(!d.global(0x30,8,true)||!d.global(0x2c,20,true)||!d.global(0x30,3,true)||!camera(d,s,s.auxiliary?11:6))return false;s.phase=1;return true;
 case 1:if(!alignCrushedPlayer(d))return false;timer(s,1);s.phase=2;return true;
 case 2:if(!alignCrushedPlayer(d))return false;timer(s,19);s.phase=3;return true;
 case 3:if(!d.read(kStatueCharacter,value)||!d.op(kStatueRoomSound,1,value==1?0x1f:0x1e)||!d.wordWrite(0x66c,0))return false;timer(s,10);s.phase=4;return true;
 case 4:if(!d.flag(6,value))return false;if(value&&!d.op(kStatueStopRoomSound,1,0x15))return false;
  if(!d.op(kStatueRoomSound,1,0x16))return false;timer(s,30);s.phase=5;return true;
 case 5:return d.global(0x2c,20,false)&&d.op(kStatueRumbleStop)&&d.actor(kStatuePlayer,player)&&(!player||d.op(kStatueCrushPlayer,0,0,0,0,player))&&d.remove(s);
 }
 return false;
}
static bool initializeRoom(Dispatch &d){
 if(!d.op(kStatueStageBind))return false;
 for(uint32 i=0;i<6;++i)if(!d.vector(kStatueAmbientSpawn,nullptr,Math::Vector3d(1306,0,-417.20001220703125f)))return false;
 const Math::Vector3d defence(1649.9000244140625f,505,-369.4100036621094f);
 if(!pickup(d,0x32,112,33,16,0x14,0,defence,2.440000057220459f)||!pickup(d,0x21,121,33,16,0x14,0,defence,2.440000057220459f)||!pickup(d,0x11,113,33,16,0x14,0,defence,2.440000057220459f))return false;
 StatueR20cActor book=nullptr;
 if(!pickup(d,0x37,91,34,2,0x15,1,Math::Vector3d(1046.5999755859375f,1,-404),0,&book))return false;
 uint32 value=0;if(!d.campaign(3,34,value))return false;
 if(!value&&book&&(!d.vector(kStatueActorRotate,book,Math::Vector3d(.04363323375582695f,0,-.01745329238474369f))||!raw(d,book,0x1480,0xbfc90fdb)||!raw(d,book,0x1484,0x3edc28f6)||!raw(d,book,0x1488,0)||!raw(d,book,0x148c,0)))return false;
 StatueR20cCall display(kStatueDisplay481f10);display.a=0xe2;display.b=19;display.p=Math::Vector3d(688.2999877929688f,31.25f,-372.3450012207031f);display.q=Math::Vector3d(3.8399999141693115f,1.5700000524520874f,0);
 StatueR20cReply out;if(!d.send(display,out))return false;
 if(out.actor&&(!d.op(kStatueBindItem,2,0,0,0,out.actor)||!raw(d,out.actor,0x60,0x40800000)||!raw(d,out.actor,0x64,0x40800000)||!raw(d,out.actor,0x68,0x40800000)||!raw(d,out.actor,0x6c,0)))return false;
 const Math::Vector3d zero;
 StatueR20cActor left=nullptr,right=nullptr,statue=nullptr,socket=nullptr;
 if(!prop(d,0x76,19,9,Math::Vector3d(1282.2999267578125f,400,-469.6000061035156f),zero)||
  !prop(d,0x10,19,14,Math::Vector3d(1151.7000732421875f,400,-813.7999877929688f),zero,0,true,&left)||
  !prop(d,0x11,19,15,Math::Vector3d(1698.5999755859375f,400,-813.7999877929688f),zero,0,true,&right)||
  !prop(d,0x56,19,8,Math::Vector3d(1151.7000732421875f,400,-813.7999877929688f),zero))return false;
 if((left&&!d.op(kStatueActorLock,1,0,0,0,left))||(right&&!d.op(kStatueActorLock,1,0,0,0,right)))return false;
 if(!d.op(kStatueAuxRestore,7,3)||!d.op(kStatueAuxRestore,8,0)||!d.op(kStatueAuxRestore,9,0)||!d.op(kStatueAuxRestore,10,0x20)||!d.campaign(1,15,value))return false;
 if(!value){
  if(!d.op(kStatueRegisterCallback,4,106,0,0)||!prop(d,0x20,20,11,Math::Vector3d(1425.1500244140625f,400,-1282.0999755859375f),zero,0,false,&statue)||
   !prop(d,0x21,19,12,Math::Vector3d(1434.375f,400,-462.4940185546875f),zero,0,true,&socket)||!d.op(kStatueAuxRestore,13,3))return false;
 }else{
  if(!prop(d,0x20,19,11,Math::Vector3d(1566.4000244140625f,400,-469.6000061035156f),zero,0,true,&statue))return false;
  if(statue&&(!d.op(kStatueActorLock,1,0,0,0,statue)||!d.op(kStatueActorQuery,8,0,0,0,statue)))return false;
  if(!prop(d,0x21,19,12,Math::Vector3d(1434.375f,600,-462.4940185546875f),zero,0,true,&socket))return false;
 }
 if(socket&&!d.op(kStatueActorLock,1,0,0,0,socket))return false;
 if(!d.campaign(1,14,value))return false;
 if(!value){if(!d.op(kStatueAdrEnabled,1,0)||!prop(d,0x1f,19,10,Math::Vector3d(681.4000244140625f,3.1500000953674316f,-374.8450012207031f),zero)||!d.op(kStatueRegisterCallback,2,103,0,0))return false;}
 else if(!prop(d,0x1f,19,10,Math::Vector3d(611.4000244140625f,3.1500000953674316f,-374.8450012207031f),zero))return false;
 return d.op(kStatueQueueTask,4,101,0,0)&&d.op(kStatueQueueTask,15,100,0,0)&&d.wordWrite(0x66c,0)&&d.wordWrite(0x670,16)&&d.wordWrite(0x674,16);
}
}
bool initializeStatueR20cRoom(uint32 room,StatueR20cRoomState &s,StatueR20cHost *host){
 if(room!=0x20c||!host||s.refused||s.initialized)return false;
 Dispatch d(*host);if(!initializeRoom(d)){s.refused=true;return false;}s.initialized=true;return true;
}
bool initializeStatueR20cTask(uint32 event,StatueR20cTask &s,uint32 deathSide){
 if(event<100||event>107||s.initialized)return false;s=StatueR20cTask();s.event=event;s.auxiliary=event==107?deathSide:0;s.initialized=true;return true;
}
bool advanceStatueR20cTask(StatueR20cTask &s,float delta,StatueR20cHost *host){
 const uint32 maxPhase[8]={0,0,2,4,3,5,0,5};
 if(!host||!s.initialized||s.refused||!std::isfinite(delta)||delta<0||s.event<100||s.event>107||s.phase>maxPhase[s.event-100]||s.wait>kStatueFileWait||
  !std::isfinite(s.remaining)||!std::isfinite(s.elapsed)||!std::isfinite(s.noiseX)||!std::isfinite(s.noiseZ)||!std::isfinite(s.noiseRemaining)){s.refused=true;return false;}
 if(s.removed)return true;
 Dispatch d(*host,s.event);uint32 done=0;StatueR20cReply pause;
 if(!d.send(StatueR20cCall(kStatuePauseWords),pause)){s.refused=true;return false;}if((pause.a|pause.b)&0x20)return true;
 if(s.wait==kStatueTimerWait){s.remaining-=delta;if(s.remaining>0)return true;s.wait=kStatueNoWait;}
 else if(s.wait!=kStatueNoWait){StatueR20cOperation op=s.wait==kStatueMessageWait?kStatueMessageSettled:s.wait==kStatueCameraWait?kStatueCameraSettled:kStatueFileAcquireSettled;
  if(!d.read(op,done)){s.refused=true;return false;}if(!done)return true;s.wait=kStatueNoWait;
  if(op==kStatueCameraSettled&&!d.op(kStatueCameraNotification,0)){s.refused=true;return false;}}
 bool ok=false;
 switch(s.event){
 case 100:ok=wallTask(d,s,delta);break;
 case 101:ok=monitorTask(d);break;
 case 102:ok=switchTask(d,s);break;
 case 103:ok=graveTask(d,s,delta);break;
 case 104:ok=solveTask(d,s,delta);break;
 case 105:ok=jumpTask(d,s);break;
 case 106:ok=d.op(kStatueAevEnabled,3,1)&&d.wordWrite(0x66c,1)&&d.remove(s);break;
 case 107:ok=deathTask(d,s);break;
 }
 if(!ok)s.refused=true;return ok;
}
} }
