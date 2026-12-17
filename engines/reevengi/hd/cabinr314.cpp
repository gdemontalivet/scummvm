/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/cabinr314.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
struct Dispatch {
 CabinR314Host &host;uint32 event;Dispatch(CabinR314Host &h,uint32 e=0):host(h),event(e){}
 bool send(CabinR314Call r,CabinR314Reply &out){r.sourceEvent=event;return host.call(r,out);}
 bool send(CabinR314Call r){CabinR314Reply out;return send(r,out);}
 bool op(CabinR314Operation op,uint32 a=0,uint32 b=0,uint32 c=0,uint32 d=0,CabinR314Actor actor=nullptr){CabinR314Call r(op);r.a=a;r.b=b;r.c=c;r.d=d;r.actor=actor;return send(r);}
 bool read(CabinR314Operation op,uint32 &a,uint32 p=0,uint32 q=0){CabinR314Call r(op);r.a=p;r.b=q;CabinR314Reply out;if(!send(r,out))return false;a=out.a;return true;}
 bool actor(CabinR314Operation op,CabinR314Actor &a,uint32 slot=0){CabinR314Call r(op);r.a=slot;CabinR314Reply out;if(!send(r,out))return false;a=out.actor;return true;}
 bool bit(uint32 bank,uint32 bit,uint32 &v){return read(kCabinCampaignRead,v,bank,bit);}
 bool global(uint32 word,uint32 bit,bool set){return op(kCabinGlobalBit,word,bit,set);}
 bool pose(CabinR314Actor a,const Math::Vector3d &p,const Math::Vector3d &q){if(!a)return true;CabinR314Call r(kCabinActorPose);r.actor=a;r.p=p;r.q=q;return send(r);}
 bool align(CabinR314Actor a,const Math::Vector3d &p,const Math::Vector3d &q){if(!a)return true;uint32 stance;if(!read(kCabinPlayerStance,stance))return false;if(stance)return pose(a,p,q);CabinR314Call r(kCabinPlayerAlign);r.actor=a;r.p=p;r.x=q.y();return send(r);}
 bool enemyPose(uint32 slot,const Math::Vector3d &p,const Math::Vector3d &q){CabinR314Actor a=nullptr;return actor(kCabinEnemy,a,slot)&&pose(a,p,q);}
 bool enemyBits(uint32 slot,uint32 mask,bool set){CabinR314Actor a=nullptr;return actor(kCabinEnemy,a,slot)&&(!a||op(kCabinActorBits,0x1444,mask,set,0,a));}
 bool reset(){CabinR314Actor a=nullptr;return actor(kCabinPlayer,a)&&(!a||op(kCabinPlayerControllerReset,0,0,0,0,a));}
 bool fade(float units,uint32 from,uint32 to){CabinR314Call r(kCabinFade);r.x=units;r.a=from;r.b=to;return send(r);}
 bool bound(CabinR314Actor a,uint32 bank,uint32 cue){CabinR314Call r(kCabinBoundSound);r.actor=a;r.a=bank;r.b=cue;r.c=0xffffffffU;r.d=1;return send(r);}
 bool motion(CabinR314Actor a,uint32 motion,uint32 flags,uint32 blend){return op(kCabinActorMotion,motion,0,flags,blend,a);}
 bool pickup(uint32 item,uint32 collected,uint32 aev,uint32 flags,uint32 slot,const Math::Vector3d &p,float yaw){CabinR314Call r(kCabinPickup481c40);r.a=item;r.b=1;r.c=collected;r.d=aev;r.e=flags;r.f=19;r.p=p;r.x=yaw;CabinR314Reply out;return send(r,out)&&(!out.actor||op(kCabinBindItem,slot,0,0,0,out.actor));}
 bool remove(CabinR314Task &s){if(!op(kCabinRemoveEvent))return false;s.removed=true;return true;}
};
static bool validEvent(uint32 e){return e==100||e==101||(e>=103&&e<=108);}
static void timer(CabinR314Task &s,float units){s.remaining=units;s.wait=kCabinTimerWait;}
static bool camera(Dispatch &d,CabinR314Task &s,uint32 cut){if(!d.op(kCabinSelectCamera,cut,0,0)||!d.op(kCabinCameraNotification,1))return false;s.wait=kCabinCameraWait;return true;}
static bool mainEncounter(Dispatch &d,CabinR314Task &s){
 CabinR314Actor player=nullptr,enemy=nullptr;uint32 v=0;if(!d.actor(kCabinPlayer,player))return false;if(!player)return true;
 switch(s.phase){
 case 0:
  if(!d.global(0x2c,17,true)||!d.global(0x30,8,true)||!d.global(0x30,3,true)||!d.global(0x2c,18,true)||!d.global(0x30,9,true)||!d.op(kCabinContextWrite,0)||!d.op(kCabinCameraRegionEnabled,3,1)||
   !d.op(kCabinAevNumber,12,3)||!d.op(kCabinAevType,12,10)||!d.op(kCabinAevNumber,1,3)||!d.op(kCabinAevType,1,10)||!d.global(0x30,3,true))return false;
  ++s.phase;return camera(d,s,18);
 case 1:{
  CabinR314Call r(kCabinEnemySpawn);r.a=1;r.b=0;CabinR314Reply out;if(!d.send(r,out)||!out.actor)return false;enemy=out.actor;
  if(!d.op(kCabinBindEnemy,0,0,0,0,enemy)||!d.op(kCabinActorQuery,4,0,0,0,player)||!d.op(kCabinActorBits,0x1444,2,1,0,enemy)||!d.op(kCabinPlayerBegin,0,0,0,0,player)||!d.op(kCabinPlayerWeaponMode,1,0,0,0,player)||
   !d.motion(player,0x51,0x10,0))return false;
  if(!d.actor(kCabinPlayer,player)||!d.align(player,Math::Vector3d(-90.30000305175781f,100,-173.8000030517578f),Math::Vector3d(0,-2.949606418609619f,0)))return false;
  ++s.phase;timer(s,30);return true;}
 case 2:if(!d.motion(player,0x24,0x10,4))return false;++s.phase;timer(s,4);return true;
 case 3:
  if(!d.op(kCabinPlayerVoice,0x2c,0xffffffffU,0)||!d.actor(kCabinPlayer,player)||!d.bound(player,2,0x29)||!d.op(kCabinStreamPause,0,0,3000,1))return false;
  ++s.phase;timer(s,40);return true;
 case 4:if(!d.actor(kCabinPlayer,player)||!d.bound(player,1,4)||!d.fade(20,0,0xff000000U))return false;++s.phase;timer(s,20);return true;
 case 5:++s.phase;timer(s,10);return true;
 case 6:if(!d.actor(kCabinPlayer,player)||!d.bound(player,1,5))return false;++s.phase;timer(s,10);return true;
 case 7:++s.phase;timer(s,60);return true;
 case 8:if(!d.global(0x30,3,true))return false;++s.phase;return camera(d,s,18);
 case 9:
  if(!d.actor(kCabinPlayer,player)||!d.pose(player,Math::Vector3d(-70,0,-620),Math::Vector3d(0,1.5707963705062866f,0))||
   !d.enemyPose(0,Math::Vector3d(307,0,-382),Math::Vector3d(0,-2.2514748573303223f,0))||!d.op(kCabinRoomPresentation,0,0)||!d.fade(10,0xff000000U,0)||!d.motion(player,0x42,0x10,0))return false;
  ++s.phase;timer(s,55);return true;
 case 10:if(!d.read(kCabinCharacter,v)||!d.op(kCabinRoomSound,1,v==1?0x15:0x14))return false;++s.phase;timer(s,v==1?200.f:100.f);return true;
 case 11:if(!d.global(0x30,3,true))return false;++s.phase;return camera(d,s,15);
 case 12:if(!d.actor(kCabinPlayer,player)||!d.pose(player,Math::Vector3d(-90,0,-620),Math::Vector3d(0,1.4835299253463745f,0)))return false;++s.phase;timer(s,89);return true;
 case 13:if(!d.global(0x30,3,true))return false;++s.phase;return camera(d,s,19);
 case 14:
  if(!d.op(kCabinMusicRequest,0x5c730)||!d.enemyBits(0,2,true)||!d.enemyPose(0,Math::Vector3d(307,0,-382),Math::Vector3d(0,-2.2514748573303223f,0))||!d.op(kCabinRoomPresentation,0,1))return false;
  ++s.phase;timer(s,90);return true;
 case 15:if(!d.global(0x30,3,true))return false;++s.phase;return camera(d,s,20);
 case 16:
  if(!d.op(kCabinRoomPresentation,1,0)||!d.reset()||!d.enemyPose(0,Math::Vector3d(181.3000030517578f,0,-491.20001220703125f),Math::Vector3d(0,-1.9024089574813843f,0)))return false;
  ++s.phase;timer(s,65);return true;
 case 17:if(!d.global(0x30,3,true))return false;++s.phase;return camera(d,s,16);
 case 18:{
  if(!d.op(kCabinRoomPresentation,1,1)||!d.reset()||!d.read(kCabinCharacter,v)||!d.actor(kCabinPlayer,player))return false;
  const Math::Vector3d p(-67,v==1?7.f:0.f,-600),q(0,1.7453292608261108f,0);
  if(!d.align(player,p,q)||!d.enemyPose(0,Math::Vector3d(252,0,-475),Math::Vector3d(0,-1.9198622703552246f,0))||!d.op(kCabinRoomSound,2,0x3c))return false;
  ++s.phase;timer(s,10);return true;}
 case 19:if(!d.motion(player,0x206,0x11,3))return false;++s.phase;timer(s,13);return true;
 case 20:if(!d.global(0x30,3,true))return false;++s.phase;return camera(d,s,17);
 case 21:
  if(!d.motion(player,0,0,3)||!d.enemyPose(0,Math::Vector3d(252,0,-475),Math::Vector3d(0,-1.9198622703552246f,0))||!d.op(kCabinActorQuery,4,1,0,0,player)||!d.actor(kCabinPlayer,player)||
   !d.align(player,Math::Vector3d(-25,0,-609.5f),Math::Vector3d(0,1.3962634801864624f,0)))return false;
  ++s.phase;timer(s,39);return true;
 case 22:if(!d.motion(player,0x206,0x11,3))return false;++s.phase;timer(s,110);return true;
 case 23:if(!d.enemyBits(0,2,false))return false;++s.phase;timer(s,1);return true;
 case 24:if(!d.global(0x30,3,true))return false;++s.phase;return camera(d,s,14);
 case 25:
  return d.enemyPose(0,Math::Vector3d(14.300000190734863f,0,-561),Math::Vector3d(0,-1.6231563091278076f,0))&&d.enemyBits(0,2,true)&&d.op(kCabinPlayerWeaponMode,0,0,0,0,player)&&d.op(kCabinPlayerResume,0,0,0,0,player)&&
   d.global(0x2c,18,false)&&d.global(0x30,8,false)&&d.global(0x30,3,false)&&d.global(0x2c,17,false)&&d.global(0x30,9,false)&&d.op(kCabinCampaignWrite,1,45,1)&&d.op(kCabinMusicSelect,3,0x14,0)&&d.remove(s);
 default:return true;
 }
}
static bool dispatch(Dispatch &d,CabinR314Task &s){
 uint32 v=0,random=0;CabinR314Actor player=nullptr,enemy=nullptr;
 switch(s.callback){
 case 100:return mainEncounter(d,s);
 case 101:
  if(!d.bit(3,96,v))return false;if(!v)return true;
  return d.op(kCabinAevEnabled,5,1)&&d.op(kCabinRegisterCallback,1,100,0,0)&&d.op(kCabinCameraRegionEnabled,3,0)&&d.op(kCabinAevEnabled,4,0)&&d.op(kCabinQueueTask,15,103,0,0)&&d.op(kCabinQueueTask,15,104,0,0)&&d.remove(s);
 case 103:
  if(!d.actor(kCabinPlayer,player))return false;
  if(s.phase==0){if(!d.read(kCabinCurrentCamera,v))return false;if(v!=5)return true;
   if(!d.global(0x2c,17,true)||!d.global(0x30,8,true)||!d.global(0x30,3,true)||!d.op(kCabinMusicRequest,0x5c71c)||!d.op(kCabinMusicSelect,3,0x14,1)||(player&&!d.op(kCabinPlayerBegin,0,0,0,0,player))||!d.op(kCabinQueueTask,15,105,0,0))return false;
   ++s.phase;timer(s,40);return true;}
  if(s.phase==1)return (!player||d.op(kCabinPlayerResume,3,0,0,0,player))&&d.global(0x30,8,false)&&d.global(0x30,3,false)&&d.global(0x2c,17,false)&&d.remove(s);
  return true;
 case 104:
  if(s.phase==0){if(!d.read(kCabinContextRead,v,0))return false;if(v)return d.remove(s);if(!d.read(kCabinCurrentCamera,v))return false;if(v!=12)return true;
   CabinR314Call r(kCabinEnemySpawn);r.a=2;CabinR314Reply out;if(!d.send(r,out))return false;
   if(out.actor&&(!d.op(kCabinBindEnemy,1,0,0,0,out.actor)||!d.op(kCabinActorBits,0x1444,2,1,0,out.actor)))return false;
   ++s.phase;timer(s,50);return true;}
  if(s.phase==1){if(!d.actor(kCabinEnemy,enemy,1))return false;
   if(enemy){CabinR314Call r(kCabinActorPositionRead);r.actor=enemy;CabinR314Reply out;if(!d.send(r,out))return false;out.p.y()=500;r.operation=kCabinActorPositionWrite;r.p=out.p;if(!d.send(r)||!d.op(kCabinActorQuery,0x22,0,0,0,enemy))return false;}
   return d.remove(s);}
  return true;
 case 105:
  if(s.phase==0){if(!d.op(kCabinRoomSound,0,0x7d))return false;++s.phase;timer(s,42);return true;}
  return s.phase!=1||(d.op(kCabinRoomSound,0,0x7c)&&d.remove(s));
 case 106:
  if(s.phase==0){++s.phase;timer(s,1);return true;}
  if(s.phase==1){CabinR314Call r(kCabinPositionSound);r.a=1;r.b=0x3e;r.c=1;r.p=Math::Vector3d(30,50,-760);if(!d.send(r))return false;++s.phase;}return true;
 case 107:
  if(!d.read(kCabinRandomWord,random)||!d.read(kCabinCurrentCamera,v))return false;if(v!=10)return true;
  random=(byte(random)>>4)&3;if(random==3){if(!d.read(kCabinRandomWord,random))return false;random=(random&1)?1:0;}
  if(random<2&&!d.op(kCabinRoomSound,1,random==0?0x6a:0x6b))return false;
  timer(s,90);return true;
 case 108:
  if(s.phase==0){if(!d.op(kCabinRoomMessage,6,0))return false;++s.phase;s.wait=kCabinMessageWait;return true;}
  if(s.phase==1){if(!d.read(kCabinChoiceAnswer,v))return false;if(v==0&&(!d.op(kCabinAdrEnabled,1,1)||!d.op(kCabinScenarioStart,1)))return false;return d.op(kCabinAevEnabled,10,1)&&d.remove(s);}
  return true;
 }
 return false;
}
} // namespace
bool initializeCabinR314Room(uint32 room,CabinR314RoomState &s,CabinR314Host *host){
 if(room!=0x314||!host||s.refused){s.refused=true;return false;}if(s.initialized)return true;Dispatch d(*host);uint32 random=0,v=0;
 const auto run=[&](){
  for(uint which=0;which<2;++which){if(!d.read(kCabinRandomWord,random))return false;const uint count=(random&1)+3;
   for(uint i=0;i<count;++i){if(!d.read(kCabinRandomWord,random))return false;CabinR314Call r(kCabinAmbientSpawn);r.a=((random&1)^1)+2;r.p=which?Math::Vector3d(154.90000915527344f,375.1000061035156f,190):Math::Vector3d(-365.5f,114.0999984741211f,-337.1000061035156f);if(!d.send(r))return false;}}
  if(!d.op(kCabinQueueTask,15,107,0,0)||!d.op(kCabinQueueTask,15,106,0,0)||!d.pickup(0xe5,502,0,4,15,Math::Vector3d(-198.8000030517578f,181.40000915527344f,-176.1999969482422f),0)||!d.op(kCabinIdentityBind,410,1)||!d.op(kCabinEnemyPreload,19))return false;
  CabinR314Call r(kCabinFactory);r.a=0xb;r.b=19;r.p=Math::Vector3d(129.3000030517578f,100,196.90000915527344f);CabinR314Reply out;if(!d.send(r,out))return false;
  if(out.actor){CabinR314Call e(kCabinActorEuler);e.actor=out.actor;e.q=Math::Vector3d(0,-1.5707963705062866f,0);if(!d.op(kCabinActorCreate,0,0,0,0,out.actor)||!d.send(e)||!d.op(kCabinActorQuery,0x200,1,0,0,out.actor)||!d.op(kCabinBindItem,0,0,0,0,out.actor)||!d.op(kCabinActorPost,0,0,0,0,out.actor))return false;}
  if(!d.pickup(60,96,6,0x18,2,Math::Vector3d(0,38.79999923706055f,0),0)||!d.pickup(0x130,468,11,0,5,Math::Vector3d(13.90000057220459f,138.5f,-8),-3.1415927410125732f)||!d.bit(1,45,v))return false;
  if(!v){if(!d.bit(3,96,v))return false;
   if(!v){if(!d.op(kCabinQueueTask,15,101,0,0)||!d.op(kCabinAevEnabled,5,0)||!d.op(kCabinAevEnabled,7,0))return false;}
   else if(!d.op(kCabinAevEnabled,4,0)||!d.op(kCabinAevEnabled,7,0)||!d.op(kCabinRegisterCallback,1,100,0,0)||!d.op(kCabinCameraRegionEnabled,3,0))return false;}
  if(!d.bit(1,210,v))return false;
  if(!v)return d.op(kCabinAevEnabled,10,0);
  return d.op(kCabinVariantMapRefresh)&&d.op(kCabinCutRemap,10,11)&&d.op(kCabinCutRemap,8,9)&&d.op(kCabinRegisterCallback,3,108,0,0);
 };
 s.initialized=run();s.refused=!s.initialized;return s.initialized;
}
bool initializeCabinR314Task(uint32 event,CabinR314Task &s){s=CabinR314Task();if(!validEvent(event)){s.refused=true;return false;}s.event=s.callback=event;s.initialized=true;return true;}
bool advanceCabinR314Task(CabinR314Task &s,float delta,CabinR314Host *host){
 if(!s.initialized||s.refused||!host||!validEvent(s.event)||s.callback!=s.event||s.phase>25||s.wait>kCabinMessageWait||!std::isfinite(s.remaining)||!std::isfinite(delta)||delta<0){s.refused=true;return false;}if(s.removed)return true;Dispatch d(*host,s.event);
 if(s.cancelRequested){if(!d.remove(s)){s.refused=true;return false;}return true;}
 uint32 a=0,b=0;CabinR314Call pause(kCabinPauseWords);CabinR314Reply out;if(!d.send(pause,out)){s.refused=true;return false;}a=out.a;b=out.b;if((a|b)&0x20)return true;
 if(s.wait==kCabinTimerWait){s.remaining-=delta;if(s.remaining>0)return true;s.wait=kCabinNoWait;}
 else if(s.wait==kCabinCameraWait){if(!d.read(kCabinCameraSettled,a)){s.refused=true;return false;}if(!a)return true;if(!d.op(kCabinCameraNotification,0)){s.refused=true;return false;}s.wait=kCabinNoWait;}
 else if(s.wait==kCabinMessageWait){if(!d.read(kCabinMessageSettled,a)){s.refused=true;return false;}if(!a)return true;s.wait=kCabinNoWait;}
 if(!dispatch(d,s)){s.refused=true;return false;}return true;
}
} }
