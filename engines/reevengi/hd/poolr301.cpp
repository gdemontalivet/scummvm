/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "poolr301.h"
#include <cmath>
namespace Reevengi { namespace HD {
namespace {
struct D {
 PoolR301Host &h;uint32 event;D(PoolR301Host&host,uint32 e=0):h(host),event(e){}
 bool send(PoolR301Call r,PoolR301Reply&o){r.sourceEvent=event;return h.call(r,o);}
 bool send(PoolR301Call r){PoolR301Reply o;return send(r,o);}
 bool op(PoolR301Operation o,uint32 a=0,uint32 b=0,uint32 c=0,uint32 d=0,PoolR301Actor actor=nullptr){PoolR301Call r(o);r.a=a;r.b=b;r.c=c;r.d=d;r.actor=actor;return send(r);}
 bool read(PoolR301Operation o,uint32&v,uint32 a=0,uint32 b=0){PoolR301Call r(o);r.a=a;r.b=b;PoolR301Reply p;if(!send(r,p))return false;v=p.a;return true;}
 bool actor(PoolR301Operation o,PoolR301Actor&v,uint32 a=0){PoolR301Call r(o);r.a=a;PoolR301Reply p;if(!send(r,p))return false;v=p.actor;return true;}
 bool point(PoolR301Operation o,PoolR301Actor actor,Math::Vector3d&p){PoolR301Call r(o);r.actor=actor;PoolR301Reply q;if(!send(r,q))return false;p=q.p;return true;}
 bool put(PoolR301Actor a,const Math::Vector3d&p){PoolR301Call r(kPoolPositionWrite);r.actor=a;r.p=p;return send(r);}
 bool bit(uint32 word,uint32 b,bool set){return op(kPoolGlobalBit,word,b,set);}
 bool flag(uint32 bank,uint32 b,uint32&v){return read(kPoolCampaignRead,v,bank,b);}
 bool removed(PoolR301Task&s){if(!op(kPoolRemoveEvent))return false;s.removed=true;return true;}
 bool fade(float units,uint32 from,uint32 to){PoolR301Call r(kPoolFade);r.x=units;r.a=from;r.b=to;r.c=0;return send(r);}
 bool sound(uint32 bank,uint32 cue){return op(kPoolRoomSound,bank,cue);}
 bool context(uint32&v){PoolR301Reply q;if(!send(PoolR301Call(kPoolTaskContext),q))return false;v=q.a?((q.b<<8)|q.c):0;return true;}
};
static float product(float a,float b){volatile float p=a*b;return p;}
static void timer(PoolR301Task&s,float n){s.remaining=n;s.wait=kPoolTimerWait;}
static void change(PoolR301Task&s,PoolR301Mode mode){s.mode=mode;s.phase=0;s.wait=kPoolNoWait;s.remaining=0;}
static bool remap(D&d,bool drained){return d.op(kPoolCutSwap,drained?1:8,drained?8:1)&&d.op(kPoolCutSwap,drained?9:3,drained?3:9)&&d.op(kPoolCutSwap,drained?7:10,drained?10:7);}
static bool aevLadders(D&d,bool enabled){for(uint32 i=0;i<4;++i)if(!d.op(kPoolAevEnabled,i,enabled))return false;return true;}
static bool camera(D&d,PoolR301Task&s){if(!d.op(kPoolCameraNotification,1))return false;s.wait=kPoolCameraWait;return true;}
static bool align(D&d,PoolR301Actor a){PoolR301Call r(kPoolPlayerAlign);r.actor=a;r.p=Math::Vector3d(1163,500,-1140);r.q=Math::Vector3d(0,-2.9845130443573f,0);return d.send(r);}
static bool platformBegin(PoolR301Task&s,PoolR301Mode back,uint32 phase,uint32 arg164,uint32 arg168){s.returnMode=back;s.returnPhase=phase;s.arg160=1;s.arg164=arg164;s.arg168=arg168;s.arg16c=0;change(s,arg164==0xff?kPoolPlatformUpper:kPoolPlatformLower);return true;}
static bool platformReturn(PoolR301Task&s){const auto mode=s.returnMode;const uint32 phase=s.returnPhase;change(s,mode);s.phase=phase;return true;}
static bool bodyAndPlayer(D&d,const PoolR301Task&s,PoolR301Actor &player,PoolR301Actor&body){return d.actor(kPoolPlayer,player)&&d.actor(kPoolItem,body,s.arg160);}
static bool query(D&d,PoolR301Actor a,bool entering){PoolR301Call r(kPoolActorQueryRead);r.actor=a;PoolR301Reply p;if(!d.send(r,p))return false;return d.op(kPoolActorQueryWrite,entering?(p.a&0xfffffffbU)|0x40:(p.a&0xffffffbfU)|4,0,0,0,a);}
static bool platformMotion(D&d,PoolR301Task&s,PoolR301Actor player,PoolR301Actor body,float delta){
 Math::Vector3d p;
 if(player){if(!d.point(kPoolPositionRead,player,p))return false;p.y()=samplePoolR301Curve(s.curve,delta)+s.platformOffset;
  PoolR301Call r(kPoolYawRead);r.actor=player;PoolR301Reply out;if(!d.send(r,out))return false;
  r=PoolR301Call(kPoolPlayerAlign);r.actor=player;r.p=p;r.x=out.x;if(!d.send(r)||!d.op(kPoolActorPost,0,0,0,0,player))return false;
 }
 if(body){if(!d.point(kPoolPositionRead,body,p))return false;p.y()=samplePoolR301Curve(s.curve,delta);if(!d.put(body,p))return false;}
 return true;
}
static bool upper(D&d,PoolR301Task&s,float delta,bool&again){
 PoolR301Actor player=nullptr,body=nullptr;if(!bodyAndPlayer(d,s,player,body))return false;Math::Vector3d p;
 if(!s.phase){
  if(player&&!d.op(kPoolPlayerResume,10,0,0,0,player))return false;
  if(!d.bit(0x30,8,true))return false;
  if(player){if(!query(d,player,true)||!d.point(kPoolPositionRead,player,p))return false;p.y()+=s.arg168==2?100.f:-100.f;if(!d.put(player,p))return false;}
  if(body){if(!d.point(kPoolPositionRead,body,p))return false;p.y()+=s.arg168==2?100.f:-100.f;if(!d.put(body,p))return false;}
  if(!d.op(kPoolRumbleStart,0x18,0xffffffffU,1))return false;++s.phase;return true;
 }
 if(s.phase==1){
  float y=0;if(body){if(!d.point(kPoolPositionRead,body,p))return false;y=p.y();}
  beginPoolR301Curve(s.curve,y,true,s.arg168);s.phase=2;s.soundMarker=false;if(!d.bit(0x30,0,false))return false;
  if(body){if(!d.point(kPoolPositionRead,body,p))return false;}else p=Math::Vector3d();
  const float endpoint=s.curve.base+s.curve.values[85];PoolR301Call r(kPoolFloorProbe);r.p=Math::Vector3d(p.x(),endpoint+150,p.z());r.q=Math::Vector3d(p.x(),endpoint-150,p.z());PoolR301Reply out;if(!d.send(r,out))return false;s.platformOffset=out.a?out.x-endpoint:0;
 }
 if(s.phase!=2)return true;
 if(!platformMotion(d,s,player,body,delta))return false;
 if(s.curve.clock>=83&&!s.soundMarker){s.soundMarker=true;if(!d.sound(0,0xf6))return false;}
 if(s.curve.complete){if(!d.bit(0x30,8,false))return false;
  if(player&&(!query(d,player,false)||!d.op(kPoolPlayerVirtual44,0,0xffffffffU,0,0,player)))return false;
  if(!d.op(kPoolRumbleStop))return false;platformReturn(s);again=true;
 }return true;
}
static bool lower(D&d,PoolR301Task&s,float delta,bool&again){
 PoolR301Actor player=nullptr,body=nullptr;if(!bodyAndPlayer(d,s,player,body))return false;Math::Vector3d p,b;
 switch(s.phase){
 case 0:if(player&&!d.op(kPoolPlayerResume,10,0,0,0,player))return false;if(!d.bit(0x30,8,true))return false;++s.phase;timer(s,5);return true;
 case 1:if(player&&!query(d,player,true))return false;if(!d.op(kPoolRumbleStart,0x18,0xffffffffU,1)||!d.sound(0,0xf7))return false;++s.phase; // source fallthrough
 case 2:
  // Original668AC9 reads body44 unconditionally for this offset. No fakezero
  // actor fallback can satisfy the actual lower-platform dependency.
  if(!body||!d.point(kPoolPositionRead,body,b))return false;
  beginPoolR301Curve(s.curve,b.y(),false,s.arg168);if(!d.bit(0x30,0,false))return false;
  if(player){if(!d.point(kPoolPositionRead,player,p))return false;}else p=Math::Vector3d();
  s.platformOffset=p.y()-b.y();++s.phase;break;
 case 3:break;
 case 4:goto finish;
 default:return true;
 }
 if(!platformMotion(d,s,player,body,delta))return false;
 if(!s.curve.complete)return true;
 if(!d.op(kPoolAdrEnabled,s.arg164,1)||!d.op(kPoolScenarioStart,s.arg164))return false;++s.phase;
 finish:
 if(!d.bit(0x30,8,false)||!d.op(kPoolRumbleStop))return false;platformReturn(s);again=true;return true;
}
static bool monitor(D&d,PoolR301Task&s){
 uint32 context=0,flag=0;if(!d.context(context)||!d.flag(1,44,flag))return false;
 if(!flag){if(!d.op(kPoolCollisionNamed,0,2)||!aevLadders(d,false))return false;}else if(!remap(d,true))return false;
 if(!d.op(kPoolEnemyIds,10,153)||!d.flag(3,69,flag))return false;
 if(!flag){for(uint32 i=7;i<11;++i)if(!d.op(kPoolAevEnabled,i,0))return false;}
 else{if(context==0x300){for(uint32 i=0;i<3;++i)if(!d.op(kPoolEnemyPattern,i))return false;}
  else if(!d.op(kPoolEnemyPreload,11)||!d.op(kPoolRegisterCallback,2,101,0,0)||!d.op(kPoolRegisterCallback,3,102,0,0)||!d.op(kPoolRegisterCallback,4,103,0,0))return false;
  if(!d.op(kPoolCollisionArea,9,2))return false;
 }return d.removed(s);
}
static bool entry(D&d,PoolR301Task&s,bool&again){
 uint32 context=0,flag=0;if(!d.context(context))return false;
 if(!s.phase){if(!d.flag(1,361,flag))return false;
  if(flag){if(!d.op(kPoolCollisionArea,12,0))return false;change(s,kPoolMonitor100);again=true;return true;}
  PoolR301Call r(kPoolFactory);r.a=0x23;r.b=0x13;r.p=Math::Vector3d(556,513.6300048828125f,-598);PoolR301Reply o;if(!d.send(r,o))return false;
  if(o.actor){if(!d.op(kPoolActorCreate,0,0,0,0,o.actor))return false;r=PoolR301Call(kPoolActorRotate);r.actor=o.actor;r.p=Math::Vector3d(0,3.1415927410125732f,0);
   if(!d.send(r)||!d.op(kPoolActorQueryWrite,0x200,1,0,0,o.actor)||!d.op(kPoolBindItem,1,0,0,0,o.actor)||!d.op(kPoolActorPost,0,0,0,0,o.actor))return false;}
  ++s.phase;if(context==0x302){platformBegin(s,kPoolEntry100,1,0xff,1);again=true;return true;}
 }else if(s.phase!=1)return true;
 if(!d.op(kPoolDynamicCallback,1,104,0,0))return false;change(s,kPoolMonitor100);again=true;return true;
}
static bool playerCrank(D&d){PoolR301Actor p=nullptr;uint32 flag=0;if(!d.actor(kPoolPlayer,p))return false;if(!p)return true;
 if(!d.op(kPoolPlayerSuspend,0,0,0,0,p))return false;PoolR301Call r(kPoolActorQueryRead);r.actor=p;PoolR301Reply o;if(!d.send(r,o)||!d.op(kPoolActorQueryWrite,o.a&0xfffffffbU,0,0,0,p)||!d.flag(1,44,flag))return false;
 r=PoolR301Call(kPoolPlayerCrankRequest);r.actor=p;r.a=60;r.b=3;r.c=flag;r.d=0;r.p=Math::Vector3d(1085.6929931640625f,500,-1143.5159912109375f);r.x=1.5707963705062866f;return d.send(r);
}
static bool operate(D&d,PoolR301Task&s,bool&again){uint32 flag=0;
 switch(s.phase){
 case 0:if(!d.bit(0x30,8,true)||!d.bit(0x30,1,true)||!d.bit(0x30,3,true)||!d.bit(0x2c,17,true)||!d.op(kPoolQueueTask,15,110,0,0)||!playerCrank(d)||!d.fade(15,0xff000000U,0xff000000U))return false;++s.phase;timer(s,2);return true;
 case 1:if(!d.fade(10,0xff000000U,0))return false;++s.phase;timer(s,198);return true;
 case 2:if(!d.flag(1,44,flag))return false;
  if(!flag){if(!d.fade(1,0xff000000U,0xff000000U)||!remap(d,true))return false;s.phase=10;if(!d.op(kPoolSelectCamera,10,1,0)||!d.bit(0x2c,15,false)||!camera(d,s))return false;}
  else{if(!d.fade(15,0,0xff000000U))return false;s.phase=20;timer(s,5);}return true;
 case 10:if(!d.op(kPoolMovieRequest,9))return false;++s.phase; // source fallthrough
 case 11:if(!d.read(kPoolGlobalRead,flag,0x2c))return false;if(flag&4)return true;
  if(!d.fade(15,0xff000000U,0xff000000U)||!d.op(kPoolCampaignSet,1,44)||!aevLadders(d,true)||!d.op(kPoolCollisionRemove,0)||!d.op(kPoolSoundWord,0x5c860,0)||!d.op(kPoolSoundWord,0x5c868,0))return false;change(s,kPoolFinish);again=true;return true;
 case 20:if(!d.sound(1,0x14))return false;++s.phase;timer(s,210);return true;
 case 21:if(!d.op(kPoolCollisionNamed,0,2)||!aevLadders(d,false)||!d.op(kPoolCampaignClear,1,44)||!remap(d,false)||!d.op(kPoolSoundWord,0x5c860,1)||!d.op(kPoolSoundWord,0x5c868,1)||!d.bit(0x30,3,true)||!d.op(kPoolSelectCamera,10,1,0))return false;change(s,kPoolFinish);again=true;return true;
 default:return true;
 }
}
static bool finish(D&d,PoolR301Task&s){PoolR301Actor p=nullptr;uint32 value=0;
 switch(s.phase){
 case 0:++s.phase;return camera(d,s);
 case 1:if(!d.fade(5,0xff000000U,0)||!d.actor(kPoolPlayer,p)|| (p&&!align(d,p))||!d.actor(kPoolPlayer,p)||(p&&!d.op(kPoolPlayerCrankFinish,0,0,0,0,p)))return false;++s.phase;timer(s,5);return true;
 case 2:++s.phase;if(!d.flag(1,44,value)||!d.op(kPoolRoomMessage,value?1:2,0))return false;s.wait=kPoolMessageWait;return true;
 case 3:if(!d.bit(0x2c,5,true))return false;{PoolR301Call r(kPoolInventoryReturn);r.a=1;r.b=0;r.c=1;r.d=0;r.e=0;r.f=1;if(!d.send(r))return false;}++s.phase;timer(s,1);return true;
 case 4:if(!d.bit(0x30,8,true)||!d.read(kPoolGlobalRead,value,0x50f0))return false;
  if(!value){if(!d.actor(kPoolPlayer,p)||(p&&!align(d,p))||!d.actor(kPoolPlayer,p)||(p&&!d.op(kPoolPlayerCrankFinish,0,0,0,0,p))||!d.bit(0x30,8,false)||!d.bit(0x30,1,false)||!d.bit(0x30,3,false)||!d.bit(0x2c,17,false))return false;}
  return d.op(kPoolQueueTask,15,106,0,0)&&d.removed(s);
 default:return true;
 }
}
static bool other(D&d,PoolR301Task&s,bool&again){uint32 value=0;
 if(s.room==0x302){
  if(s.event!=106&&s.event!=108)return false;
  if(!s.phase){
   if(s.event==106&&!d.op(kPoolCampaignClear,1,361))return false;
   s.returnMode=kPoolOther;s.returnPhase=1;s.arg160=2;s.arg164=s.event==106?2:0xff;s.arg168=s.event==106?1:2;s.arg16c=0;
   change(s,s.event==106?kPoolPlatformLower:kPoolPlatformUpper);again=true;return true;
  }
  return s.phase==1?d.removed(s):true;
 }
 switch(s.event){
 case 101:case 102:case 103:return d.op(kPoolEnemyPattern,s.event-101)&&d.removed(s);
 case 104:if(!s.phase){if(!d.bit(0x30,0,true)||!d.op(kPoolCampaignSet,1,361))return false;++s.phase;platformBegin(s,kPoolOther,1,1,2);again=true;return true;}
  if(s.phase==1)return d.bit(0x30,0,false)&&d.removed(s);return true;
 case 108:case 109:return playerCrank(d);
 case 110:if(s.phase==0||s.phase==2||s.phase==4){++s.phase;timer(s,16);return true;}
  if(s.phase==1||s.phase==3||s.phase==5){if(!d.sound(1,0x40))return false;++s.phase;timer(s,56);return true;}
  return s.phase==6?d.removed(s):true;
 case 111:case 112:
  if(!s.phase){if(!d.read(kPoolAmbientPlaying,value,0x69))return false;if(value)++s.phase;}
  else if(s.phase!=1){timer(s,1);return true;}
  if(!d.read(kPoolGlobalRead,value,0x2c))return false;
  if((value&0x80)||!s.phase){uint32 volume=0;if(!d.flag(1,44,value))return false;
   if(value){if(!d.read(kPoolGlobalRead,value,0xe4758))return false;static const uint32 gain[]={30,70,110,90,70,50,40,80,60,90,40};if(value<11)volume=gain[value];}
   if(!d.op(kPoolAmbientVolume,0x69,volume))return false;
  }timer(s,1);return true;
 default:return false;
 }
}
}
bool poolR301LadderVector(uint number,Math::Vector3d &out){
 static const float v[4][3]={{1700,-300,-890},{1700,300,-950},{1700,300,-1840.0001220703125f},{1700,-300,-1900.0001220703125f}};
 if(number>=4)return false;out=Math::Vector3d(v[number][0],v[number][1],v[number][2]);return true;
}
void beginPoolR301Curve(PoolR301Curve&s,float base,bool upper,uint profile){s=PoolR301Curve();s.base=base;const bool positive=profile?profile==1:upper;float sum=0;for(uint32 k=0;k<85;++k){const uint32 i=upper?84-k:k;sum+=product(float(i*i),positive?.0005000000237487257f:-.0005000000237487257f);s.values[k+1]=sum;}}
float samplePoolR301Curve(PoolR301Curve&s,float delta){s.clock+=delta;const int at=int(s.clock);float out=0;if(at>=0){if(at>=85)out=s.values[85];else out=product(s.values[at+1]-s.values[at],s.clock-float(at))+s.values[at];}s.complete=at>=85;return out+s.base;}
bool initializePoolR301Room(PoolR301Room&s,PoolR301Host*host){if(!host||s.initialized||s.refused)return false;D d(*host);uint32 word=0;
 for(uint32 group=0;group<2;++group){if(!d.read(kPoolRandomWord,word))goto refused;const uint32 count=(word&1)+3;
  for(uint32 i=0;i<count;++i){if(!d.read(kPoolRandomWord,word))goto refused;PoolR301Call r(kPoolAmbientSpawn);r.a=((word&1)^1)+2;r.p=group?Math::Vector3d(1197,599.5f,-1634.5f):Math::Vector3d(1700,818,-289.5f);if(!d.send(r))goto refused;}
 }
 if(!d.op(kPoolQueueTask,15,111,0,0))goto refused;
 {for(uint32 i=0;i<4;++i){PoolR301Call r(kPoolRoomVector);r.a=0x3c0+i*16;if(!poolR301LadderVector(i,r.p)||!d.send(r))goto refused;}}
 if(!d.op(kPoolQueueTask,15,106,0,0)||!d.op(kPoolQueueTask,15,100,0,0)||!d.op(kPoolQueueTask,15,112,0,0))goto refused;
 s.initialized=true;return true;
 refused:s.refused=true;return false;
}
bool initializePoolR301Task(uint32 event,PoolR301Task&s,PoolR301Host*host){if(!host||s.initialized||event<100||event>112||event==105)return false;D d(*host,event);if(!d.op(kPoolSharedDispatch,event)){s.refused=true;return false;}s=PoolR301Task();s.initialized=true;s.event=event;s.mode=event==100?kPoolEntry100:event==106?kPoolWatch106:event==107?kPoolOperate107:kPoolOther;return true;}
bool initializePoolR302LiftTask(uint event,PoolR301Task&s,PoolR301Host*host){
 if(!host||s.initialized||(event!=106&&event!=108))return false;D d(*host,event);
 if(!d.op(kPoolSharedDispatch,event)){s.refused=true;return false;}
 s=PoolR301Task();s.initialized=true;s.room=0x302;s.event=event;return true;
}
bool initializePoolR301ArrivalLift(PoolR301Task&s,PoolR301Host*host){
 if(!host||s.initialized)return false;D d(*host,100);if(!d.op(kPoolSharedDispatch,100)){s.refused=true;return false;}
 s=PoolR301Task();s.initialized=true;s.event=100;platformBegin(s,kPoolLiftReturned,1,0xff,1);return true;
}
bool advancePoolR301Task(PoolR301Task&s,float delta,PoolR301Host*host){
 if(!host||!s.initialized||s.refused||!std::isfinite(delta)||delta<0||s.mode>kPoolLiftReturned||s.wait>kPoolMessageWait||!std::isfinite(s.remaining)){s.refused=true;return false;}if(s.removed)return true;D d(*host,s.event);PoolR301Reply pause;if(!d.send(PoolR301Call(kPoolPauseWords),pause))goto refused;if((pause.a|pause.b)&0x20)return true;
 if(s.wait==kPoolTimerWait){s.remaining-=delta;if(s.remaining>0)return true;s.wait=kPoolNoWait;}
 else if(s.wait!=kPoolNoWait){uint32 ready=0;if(!d.read(s.wait==kPoolCameraWait?kPoolCameraSettled:kPoolMessageSettled,ready))goto refused;if(!ready)return true;if(s.wait==kPoolCameraWait&&!d.op(kPoolCameraNotification,0))goto refused;s.wait=kPoolNoWait;}
 for(unsigned recursion=0;recursion<8;++recursion){bool again=false,ok=false;switch(s.mode){
 case kPoolEntry100:ok=entry(d,s,again);break;case kPoolMonitor100:ok=monitor(d,s);break;
 case kPoolWatch106:{uint32 item=0;ok=d.read(kPoolGlobalRead,item,0x50f0);if(ok&&item==60){ok=d.bit(0x2c,5,false);if(ok){change(s,kPoolOperate107);again=true;}}break;}
 case kPoolOperate107:ok=operate(d,s,again);break;case kPoolFinish:ok=finish(d,s);break;
 case kPoolPlatformUpper:ok=upper(d,s,delta,again);break;case kPoolPlatformLower:ok=lower(d,s,delta,again);break;
 case kPoolOther:ok=other(d,s,again);break;
 case kPoolLiftReturned:s.removed=true;ok=true;break;
 }if(!ok)goto refused;if(!again||s.wait!=kPoolNoWait||s.removed)return true;
 }
 refused:s.refused=true;return false;
}
} }
