/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/libraryyawn.h"
#include <cmath>
namespace Reevengi { namespace HD {
namespace {
struct Dispatch {
 LibraryYawnHost &host; uint32 event;
 Dispatch(LibraryYawnHost &h,uint32 e=0):host(h),event(e){}
 bool send(LibraryYawnCall r,LibraryYawnReply &out){r.sourceEvent=event;return host.call(r,out);}
 bool send(LibraryYawnCall r){LibraryYawnReply out;return send(r,out);}
 bool op(LibraryYawnOperation op,uint32 a=0,uint32 b=0,uint32 c=0,uint32 d=0,LibraryYawnActor actor=nullptr){
  LibraryYawnCall r(op);r.a=a;r.b=b;r.c=c;r.d=d;r.actor=actor;return send(r);
 }
 bool read(LibraryYawnOperation op,uint32 &value,uint32 a=0,uint32 b=0,LibraryYawnActor actor=nullptr){
  LibraryYawnCall r(op);r.a=a;r.b=b;r.actor=actor;LibraryYawnReply out;if(!send(r,out))return false;value=out.a;return true;
 }
 bool actor(LibraryYawnOperation op,LibraryYawnActor &actor,uint32 slot=0){
  LibraryYawnCall r(op);r.a=slot;LibraryYawnReply out;if(!send(r,out))return false;actor=out.actor;return true;
 }
 bool scalar(LibraryYawnActor actor,uint32 offset,uint32 &value){if(!actor)return false;return read(kLibraryActorScalar,value,offset,0,actor);}
 bool vectors(LibraryYawnOperation op,LibraryYawnActor actor,const Math::Vector3d &p,const Math::Vector3d &q=Math::Vector3d(),float yaw=0){
  LibraryYawnCall r(op);r.actor=actor;r.p=p;r.q=q;r.x=yaw;return send(r);
 }
 bool global(uint32 word,uint32 bit,bool set){return op(kLibraryGlobalBit,word,bit,set);}
 bool queue(uint32 task){return op(kLibraryQueueTask,15,task,0,0);}
 bool campaign(uint32 bank,uint32 bit,uint32 &value){return read(kLibraryCampaignRead,value,bank,bit);}
 bool motion(LibraryYawnActor actor,uint32 clip,uint32 start=0,uint32 flags=0,uint32 blend=0){return actor && op(kLibraryMotion571e20,clip,start,flags,blend,actor);}
 bool remove(uint32 kind=0){return op(kLibraryRemoveEvent,event,kind);}
};
static void timer(LibraryYawnTask &s,float units){s.wait=kLibraryTimerWait;s.remaining=units;}
static bool camera(Dispatch &d,LibraryYawnTask &s,uint32 cut){
 if(!d.op(kLibrarySelectCamera,cut,0,0) || !d.op(kLibraryCameraNotification,1))return false;
 s.wait=kLibraryCameraWait;return true;
}
static bool effect(Dispatch &d,LibraryYawnActor boss,uint32 index,bool retain,LibraryYawnHandle *handle=nullptr){
 LibraryYawnCall r(kLibraryEffectRequest);r.actor=boss;r.a=index;r.b=0;r.c=retain;LibraryYawnReply out;
 if(!d.send(r,out))return false;if(handle)*handle=out.handle;return true;
}
static bool prop(Dispatch &d,uint32 selector,uint32 slot,const Math::Vector3d &position,const Math::Vector3d &angles,bool frozen){
 LibraryYawnCall r(kLibraryFactoryProp);r.a=selector;r.b=19;r.p=position;r.x=0;LibraryYawnReply out;
 if(!d.send(r,out))return false;if(!out.actor)return true;LibraryYawnActor a=out.actor;
 return d.op(kLibraryActorCreate,0,0,0,0,a) && d.vectors(kLibraryRotateActor,a,angles) &&
  d.op(kLibraryActorQueryOr,0x200,0,0,0,a) && d.op(kLibraryMotion680fb0,0,0,1,0,a) &&
  d.op(kLibraryBindItem,slot,0,0,0,a) && d.op(kLibraryActorPost,0,0,0,0,a) &&
  (!frozen || d.op(kLibraryActorQueryOr,0x8000,0,0,0,a));
}
static bool reward(Dispatch &d){
 LibraryYawnCall r(kLibraryPickup481c40);r.a=92;r.b=1;r.c=364;r.d=4;r.e=9;r.f=19;
 r.p=Math::Vector3d(0,15.800000190734863f,0);r.x=0;LibraryYawnReply out;
 if(!d.send(r,out))return false;if(!out.actor)return true;
 return d.op(kLibraryBindItem,0,0,0,0,out.actor) && d.vectors(kLibraryRotateActor,out.actor,
  Math::Vector3d(1.6580628156661987f,.3490658700466156f,.2617993950843811f));
}
static bool deleteItem(Dispatch &d,uint32 slot){
 LibraryYawnActor item=nullptr;if(!d.actor(kLibraryItem,item,slot))return false;
 return !item || (d.op(kLibraryRemoveActor,0,0,0,0,item) && d.op(kLibraryBindItem,slot));
}
static bool fade(Dispatch &d,bool in,float units){LibraryYawnCall r(in?kLibraryFadeIn:kLibraryFadeOut);r.x=units;return d.send(r);}
static bool restoreModal(Dispatch &d,uint32 flags){
 return (!(flags&2) || d.global(0x2c,17,false)) &&
  (!(flags&4) || (d.op(kLibraryRoom4f1ab0,1) && d.global(0x30,1,false))) &&
  (!(flags&8) || d.op(kLibraryRoom4f1bb0,1));
}
static bool task100(Dispatch &d,LibraryYawnTask &s){
 if(!s.phase){timer(s,60);s.phase=1;return true;}
 LibraryYawnActor boss=nullptr;if(!d.actor(kLibrarySpawnEnemy,boss,0))return false;
 if(boss && !d.op(kLibraryBindEnemy,0,0,0,0,boss))return false;
 if(!d.remove())return false;s.removed=true;return true;
}
static bool task102(Dispatch &d,LibraryYawnTask &s){
 uint32 done=0;if(!d.campaign(2,584,done))return false;
 if(!done){timer(s,1);return true;}
 if(!d.op(kLibraryMusicStop,0,0,3000,1) || !d.op(kLibraryMusicSelectorWrite,0x5c83c,0) || !d.remove())return false;
 s.removed=true;return true;
}
static bool task103(Dispatch &d,LibraryYawnTask &s){
 LibraryYawnActor player=nullptr,boss=nullptr;if(!d.actor(kLibraryPlayer,player))return false;
 uint32 raw=0;
 switch(s.phase){
 case 0:
  if(!d.campaign(1,179,raw))return false;if(raw)return true;
  if(!d.read(kLibraryCurrentCamera,raw))return false;if(raw!=5)return true;
  if(!d.global(0x2c,17,true) || !d.global(0x30,8,true))return false;s.phase=1;
  // Literal source fallthrough from phase0 into phase1.
  // fall through
 case 1:
  if(!player)return true;
  {LibraryYawnActor latest=nullptr;
   if(!d.actor(kLibraryPlayer,latest) || (latest && !d.vectors(kLibraryPose6818c0,latest,Math::Vector3d(-487,400,-160),Math::Vector3d(),-3.1415927410125732f)))return false;
  }
  if(!d.op(kLibrarySuspendPlayer,0,0,0,0,player) || !d.op(kLibraryRoomSound,1,20) || !d.queue(100) ||
   !deleteItem(d,2) || !d.op(kLibraryMusicStart,0x5c71c) || !d.op(kLibraryMusicSelectorWrite,0x5c83c,1) ||
   !d.queue(102) || !d.motion(player,79,0,0x10,0))return false;
  s.phase=2;timer(s,1);return true;
 case 2:
  if(!d.read(kLibraryCharacter,raw))return false;timer(s,raw==0?60:70);s.phase=3;return true;
 case 3:
  if(!player)return true;if(!d.motion(player,518,2,0x10,10))return false;s.phase=4;timer(s,1);return true;
 case 4:
  if(!player)return true;
  // 487760 is exactly the controller1000+44 word, actor offset1044.
  if(!d.scalar(player,0x1044,raw))return false;if(!raw)return true;
  if(!d.op(kLibraryCutRemap,2,17) || !d.op(kLibraryCutRemap,3,18) ||
   !d.op(kLibraryResumePlayer,5,0,0,0,player) || !d.global(0x30,8,false) || !d.global(0x2c,17,false))return false;
  s.phase=5;
  // fall through
 case 5:
  if(!d.actor(kLibraryEnemy,boss,0))return false;
  if(player){if(!d.scalar(player,0x1a40,raw))return false;
   if(raw==10){if(!d.global(0x30,3,true) || !camera(d,s,7))return false;s.phase=6;return true;}}
  if(boss){if(!d.scalar(boss,0x1444,raw))return false;
   if(raw&2){if(!d.global(0x30,3,true) || !d.op(kLibrarySelectCamera,8,0,0) ||
    !d.op(kLibraryGlobalE478cWrite,8) || !d.op(kLibraryCameraNotification,1))return false;
    s.phase=10;s.wait=kLibraryCameraWait;return true;}}
  return true;
 case 6:
  if(!d.actor(kLibraryEnemy,boss,0))return false;
  if(!boss || !player)return true;if(!d.scalar(player,0x1a40,raw))return false;if(raw!=10)return true;
  if(!d.op(kLibraryController,1,9,0,1,boss))return false;s.phase=7;timer(s,90);return true;
 case 7:
  if(!d.actor(kLibraryEnemy,boss,0) || !effect(d,boss,0,false) || !d.op(kLibraryCampaignSet,1,179))return false;
  s.phase=8;timer(s,60);return true;
 case 8:
  if(!d.global(0x30,3,true) || !camera(d,s,8))return false;s.phase=9;return true;
 case 9:
  if(!d.global(0x30,3,false) || !d.queue(104) || !d.remove(1))return false;s.removed=true;return true;
 case 10:
  if(!d.actor(kLibraryEnemy,boss,0))return false;if(!boss)return true;
  if(!d.scalar(boss,0x1444,raw))return false;if(!(raw&2))return true;
  if(!effect(d,boss,1,false) || !d.op(kLibraryController,1,9,0,0,boss) || !d.op(kLibraryCampaignSet,1,179))return false;
  s.phase=11;timer(s,120);return true;
 case 11:
  if(!d.global(0x30,3,false) || !d.queue(104) || !d.remove(1))return false;
  s.removed=true;timer(s,1);return true;
 }
 return false;
}
static bool task104(Dispatch &d,LibraryYawnTask &s,float units){
 LibraryYawnActor player=nullptr,boss=nullptr,context=nullptr;
 if(!d.actor(kLibraryPlayer,player) || !d.actor(kLibraryEnemy,boss,0))return false;
 uint32 raw=0;
 const Math::Vector3d playerP(-1.7000000476837158f,0,-455.8999938964844f),playerQ(0,7,0);
 switch(s.phase){
 case 0:
  if(!boss)return true;if(!d.scalar(boss,0x13bc,raw))return false;if(int32(raw)>0)return true;
  s.auxiliary=0;s.elapsed=0;s.phase=1;
  return d.global(0x2c,17,true) && d.global(0x30,8,true) && d.global(0x30,0,true) &&
   d.global(0x30,3,true) && d.global(0x30,3,true) && camera(d,s,14);
 case 1:
  if(!boss)return true;
  if(!d.op(kLibrarySuspendBoss,0,0,0,0,boss))return false;
  {LibraryYawnActor latest=nullptr;
   if(!d.actor(kLibraryEnemy,latest,0) || (latest && !d.vectors(kLibraryPose6818c0,latest,Math::Vector3d())) ||
    !d.vectors(kLibraryRotateActor,boss,Math::Vector3d()) || !d.op(kLibraryRoom4f1bb0,0) ||
    !d.actor(kLibraryPlayer,latest) || (latest && !d.op(kLibraryPlayer6a4c40,0,0,0,0,latest)) ||
    !d.actor(kLibraryPlayer,latest) || (latest && !d.vectors(kLibraryPose681790,latest,playerP,playerQ)) ||
    !d.actor(kLibrarySceneContext,context))return false;
   if(context && (!d.actor(kLibraryEnemy,latest,0) || !effect(d,latest,3,true,&s.effect)))return false;
  }
  if(!d.motion(boss,26,0,0,0))return false;s.phase=2;return true;
 case 2:
  if(boss){if(!d.scalar(boss,0x1044,raw))return false;
   if(!raw){s.elapsed+=units;
    switch(s.auxiliary){
    case 0:if(s.elapsed>=15){if(!d.op(kLibraryRoomSound,1,22))return false;s.auxiliary=1;}return true;
    case 1:if(s.elapsed>=60){if(!d.global(0x2c,19,true))return false;s.auxiliary=2;
      if(!d.op(kLibraryRoomSound,1,21) || !d.op(kLibraryRumble,29,0xffffffffU,0))return false;}return true;
    case 2:if(s.elapsed>=73){if(!d.global(0x2c,19,false))return false;s.auxiliary=3;}return true;
    case 3:if(s.elapsed>=89){if(!d.global(0x2c,19,true))return false;s.auxiliary=4;}return true;
    default:return true;
    }
   }}
  s.phase=3;
  // Literal source fallthrough when the actual model completes or is absent.
  // fall through
 case 3:
  if(!d.global(0x2c,19,false))return false;s.phase=4;timer(s,60);return true;
 case 4:
  if(!fade(d,false,20))return false;s.phase=5;timer(s,15);return true;
 case 5:
  if(!d.global(0x30,3,true) || !d.op(kLibrarySelectCamera,16,0,0) || !d.op(kLibraryCutRemap,11,16) ||
   !d.op(kLibraryCameraNotification,1))return false;s.phase=6;s.wait=kLibraryCameraWait;return true;
 case 6:
  if(!deleteItem(d,0) || !deleteItem(d,5) || !d.op(kLibraryAreaEnabled,5,0) || !reward(d) ||
   !d.op(kLibraryRoomValue4d5100,6,1) || !d.actor(kLibrarySceneContext,context))return false;
  if(context){LibraryYawnCall r(kLibraryEffectRelease);r.handle=s.effect;LibraryYawnReply out;
   if(!d.send(r,out))return false;s.effect=out.handle;}
  if(!fade(d,true,30))return false;s.phase=7;timer(s,150);return true;
 case 7:
  if(!fade(d,false,20))return false;s.phase=8;timer(s,15);return true;
 case 8:
  if(!d.global(0x30,3,true) || !camera(d,s,9))return false;s.phase=9;return true;
 case 9:
  if(!player)return true;
  {LibraryYawnActor latest=nullptr;
   if(!d.actor(kLibraryPlayer,latest) || (latest && !d.vectors(kLibraryPose681790,latest,playerP,playerQ)))return false;
  }
  if(!d.global(0x30,0,false) || !d.op(kLibraryResumePlayer,0,0,0,0,player) || !fade(d,true,30) || !d.op(kLibraryRoom4f1bb0,1))return false;
  // Source explicitly rereads4ec600 here, after resuming the player.
  if(!d.actor(kLibraryPlayer,player))return false;if(player && !d.op(kLibraryPlayer6a4c40,0,0,0,0,player))return false;
  s.phase=10;return true;
 case 10:
  if(!d.global(0x30,3,false) || !d.global(0x2c,17,false) || !d.global(0x30,8,false) || !d.read(kLibraryCharacter,raw))return false;
  if(raw==1 && !d.op(kLibraryJillCompletion,0,14))return false;
  if(!d.remove(1))return false;s.removed=true;timer(s,1);return true;
 }
 return false;
}
static bool task105(Dispatch &d,LibraryYawnTask &s,float units){
 if(!s.phase){s.position=Math::Vector3d(75,600,330);s.auxiliary=0;s.phase=1;}
 if(s.position.x()<=-880){if(!d.remove())return false;s.removed=true;return true;}
 const volatile float movement=15*units;s.position.x()-=movement;
 if(s.auxiliary){--s.auxiliary;timer(s,1);return true;}
 s.auxiliary=12;uint32 rng=0;if(!d.read(kLibraryRandomWord,rng))return false;uint32 cue=37+(rng&3);
 if(!d.read(kLibraryRandomWord,rng))return false;if(!(rng&15))cue=41;
 LibraryYawnCall r(kLibraryRoomPositionalSound);r.a=2;r.b=cue;r.c=1;r.p=s.position;
 if(!d.send(r))return false;timer(s,1);return true;
}
static bool task106(Dispatch &d,LibraryYawnTask &s){
 uint32 flags=0;
 switch(s.phase){
 case 0:
  if(!d.read(kLibraryCurrentCamera,s.auxiliary) || !d.global(0x30,0,true) || !d.global(0x30,1,true) ||
   !d.global(0x30,7,true) || !d.global(0x30,3,true) || !camera(d,s,15))return false;s.phase=1;return true;
 case 1:
  if(!d.read(kLibraryRoom668Read,flags) || !restoreModal(d,flags) || !d.op(kLibraryRoom4f1ab0,0) ||
   !d.global(0x30,1,true) || !d.op(kLibraryRoom4f1bb0,0) || !d.global(0x30,0,true) || !d.global(0x30,3,true) ||
   !d.op(kLibraryRoom668Write,12) || !d.op(kLibraryModalBegin,0,0))return false;
  s.wait=kLibraryModalWait;s.phase=2;return true;
 case 2:
  if(!d.global(0x30,3,true) || !camera(d,s,s.auxiliary))return false;s.phase=3;return true;
 case 3:
  if(!d.global(0x30,0,false) || !d.global(0x30,1,false) || !d.global(0x30,7,false) ||
   !d.read(kLibraryRoom668Read,flags) || !restoreModal(d,flags) || !d.global(0x30,0,false) ||
   !d.global(0x30,3,false) || !d.op(kLibraryRoom668Write,0))return false;s.phase=4;timer(s,2);return true;
 case 4:
  if(!d.op(kLibraryAreaEnabled,5,1) || !d.remove())return false;s.removed=true;return true;
 }
 return false;
}
} // namespace
bool initializeLibraryYawnRoom(uint32 room,LibraryYawnRoomState &s,LibraryYawnHost *host){
 if(room!=0x216 || !host || s.refused){s.refused=true;return false;}if(s.initialized)return true;
 Dispatch d(*host);bool ok=d.op(kLibraryStageBind) && d.op(kLibraryCampaignSet,1,48) &&
  d.vectors(kLibraryRoomVectors,nullptr,Math::Vector3d(-220,-400,-700),Math::Vector3d(-145,400,-699)) &&
  prop(d,82,1,Math::Vector3d(-447.93902587890625f,660,232.42800903320312f),Math::Vector3d(),true) &&
  prop(d,82,3,Math::Vector3d(28.968000411987305f,660.0450439453125f,232.42800903320312f),Math::Vector3d(),true) &&
  prop(d,82,4,Math::Vector3d(147.7239990234375f,660,349.45501708984375f),Math::Vector3d(0,-1.5707963705062866f,0),true);
 if(ok)for(uint32 i=0;i<2;++i){LibraryYawnCall r(kLibraryPickup481e50);r.a=0x33;r.b=0x22;r.c=1;r.d=i?329:324;r.e=11+i;r.f=1;LibraryYawnReply out;
  if(!d.send(r,out) || (out.actor && !d.op(kLibraryBindItem,6+i,0,0,0,out.actor))){ok=false;break;}}
 uint32 seen=0,dead=0;
 if(ok)ok=d.op(kLibraryRoomValue4d5100,6,0) && d.op(kLibraryBindEnemyIdentity,0,584) && d.campaign(1,179,seen);
 if(ok && !seen){ok=prop(d,82,2,Math::Vector3d(-212.52200317382812f,660,232.42800903320312f),Math::Vector3d(),true) &&
  d.op(kLibraryPreloadEnemy,26) && d.op(kLibraryAreaEnabled,2,1) && d.op(kLibraryRegisterCallback,1,105,0,0) && d.queue(103);
 }else if(ok){
  ok=d.op(kLibraryCutRemap,2,17) && d.op(kLibraryCutRemap,3,18) && d.op(kLibraryAreaEnabled,2,0) && d.campaign(2,584,dead);
  if(ok && dead){ok=d.op(kLibraryCutRemap,11,16) && d.op(kLibraryAreaEnabled,4,1) && d.op(kLibraryAreaEnabled,5,0) &&
    reward(d) && d.op(kLibraryRoomValue4d5100,6,1);
   s.initialized=ok;s.refused=!ok;return ok;
  }
  if(ok){LibraryYawnCall r(kLibrarySpawnEnemy);r.a=1;r.b=0;LibraryYawnReply out;ok=d.send(r,out);
   if(ok && out.actor)ok=d.op(kLibraryBindEnemy,0,0,0,0,out.actor);
   if(ok)ok=d.op(kLibraryMusicSelectorWrite,0x5c7cc,1) && d.queue(102) && d.queue(104);}
 }
 if(ok){LibraryYawnCall r(kLibraryDisplay481f10);r.a=92;r.b=19;r.p=Math::Vector3d(19.200000762939453f,166,135.8000030517578f);
  r.q=Math::Vector3d(-.1745329350233078f,0,0);LibraryYawnReply out;ok=d.send(r,out);
  if(ok && out.actor)ok=d.op(kLibraryBindItem,0,0,0,0,out.actor);
 }
 if(ok)ok=prop(d,153,5,Math::Vector3d(28.66499900817871f,197.2969970703125f,144.21701049804688f),Math::Vector3d(),false) &&
  d.op(kLibraryRegisterCallback,2,106,0,0) && d.op(kLibraryAreaEnabled,4,0);
 s.initialized=ok;s.refused=!ok;return ok;
}
bool initializeLibraryYawnTask(uint32 event,LibraryYawnTask &s){
 if(event!=100 && (event<102 || event>106))return false;
 s=LibraryYawnTask();s.event=event;s.initialized=true;return true;
}
bool advanceLibraryYawnTask(LibraryYawnTask &s,float units,LibraryYawnHost *host){
 if(!s.initialized || s.refused || !host || !std::isfinite(units) || units<0 || s.wait>kLibraryModalWait ||
  !std::isfinite(s.remaining) || !std::isfinite(s.elapsed) || s.event==101 || s.event<100 || s.event>106){s.refused=true;return false;}
 if(s.removed)return true;
 Dispatch d(*host,s.event);LibraryYawnReply pause;
 if(!d.send(LibraryYawnCall(kLibraryPauseWords),pause)){s.refused=true;return false;}
 if((pause.a|pause.b)&0x20)return true;
 bool ok=true;uint32 ready=0;
 if(s.wait==kLibraryTimerWait){s.remaining-=units;if(!(s.remaining<=0))return true;s.wait=kLibraryNoWait;}
 else if(s.wait==kLibraryCameraWait){
  if(!d.read(kLibraryCameraSettled,ready)){s.refused=true;return false;}if(!ready)return true;
  s.wait=kLibraryNoWait;if(!d.op(kLibraryCameraNotification,0)){s.refused=true;return false;}
 }else if(s.wait==kLibraryModalWait){if(!d.read(kLibraryModalSettled,ready)){s.refused=true;return false;}if(!ready)return true;s.wait=kLibraryNoWait;}
 switch(s.event){
 case 100:ok=s.phase<=1 && task100(d,s);break;
 case 102:ok=task102(d,s);break;
 case 103:ok=task103(d,s);break;
 case 104:ok=task104(d,s,units);break;
 case 105:ok=s.phase<=1 && task105(d,s,units);break;
 case 106:ok=task106(d,s);break;
 default:ok=false;
 }
 if(!ok)s.refused=true;return ok;
}
} }
