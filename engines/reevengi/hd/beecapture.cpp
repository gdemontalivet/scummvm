/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/beecapture.h"
#include <cmath>
namespace Reevengi { namespace HD {
static bool same(const BeeCaptureIdentity &a,const BeeCaptureIdentity &b){return a.low==b.low && a.high==b.high;}
static bool shared(const BeeCaptureIdentity &a,const BeeCaptureIdentity &b){return a.low==b.low && (a.high>>16)==(b.high>>16);}
static bool operation(BeeCaptureActor &p,BeeCaptureOwner &o,BeeCaptureOperation op,uint32 a=0,uint32 b=0,uint32 c=0,uint32 *out=nullptr){
 BeeCaptureCall call(op);call.a=a;call.b=b;call.c=c;BeeCaptureReply reply;
 if(!o.call(p,call,reply))return false;if(out)*out=reply.a;return true;
}
static bool resolve(BeeCaptureOwner &o,const BeeCaptureIdentity &id,BeeCaptureActor *&p){
 p=nullptr;if(!o.resolve(id,p))return false;return !p || same(id,p->identity);
}
bool beePlayerBusy(uint32 flags,float timer,bool &busy){
 if(flags){busy=true;return true;}
 if(!(timer>=-4294967296.f && timer<4294967296.f))return false;
 busy=uint32(int64(timer))!=0;return true;
}
int32 beeCaptureDamage(bool present,uint32 selector,uint32 type,int32 base){
 if(!present || selector!=3)return base;
 const bool exception=type==0x11 || type==0x12 || type==0x13 || type==0x19 || type==0x1a || type==0x1c || type==0x22 || type==0x31;
 volatile float result=float(base)*(exception ? .75f:.5f);return int32(result);
}
bool requestBeePlayerCapture(BeeCaptureActor &bee,BeeCaptureActor &player,BeeCaptureManager &m,BeeCaptureOwner &o,bool &accepted){
 if(!m.bound || !m.present)return false;
 auto &link=bee.capture;link.profile=9;link.offset=Math::Vector3d();link.yaw=0;link.capturer=bee.identity;
 link.captured=player.identity;link.origin=bee.position;link.state=0;link.requestFlags60=7;
 int free=-1;
 for(uint i=0;i<4;++i){const auto *old=m.slots[i];if(!old){if(free<0)free=i;continue;}
  if(shared(old->captured,link.captured) || shared(old->captured,link.capturer) ||
   shared(old->capturer,link.captured) || shared(old->capturer,link.capturer)){accepted=false;return true;}
 }
 if(free<0){accepted=false;return true;}
 BeeCaptureActor *target=nullptr;if(!resolve(o,link.captured,target))return false;
 if(!target){accepted=false;return true;}
 auto &dst=target->capture;dst.phase44=dst.mash54=dst.w58=0;dst.flags5C&=~0x2000U;
 dst.state=link.state;dst.profile=link.profile;dst.origin=link.origin;dst.offset=link.offset;dst.yaw=link.yaw;
 dst.capturer=link.capturer;dst.captured=link.captured;dst.requestFlags60=link.requestFlags60;
 bool result=false;if(!o.accept(*target,result))return false;
 if(result){m.slots[free]=&link;link.phase44=link.mash54=link.w58=0;link.flags5C=(link.flags5C&~4U)|3;}
 accepted=result;return true;
}
bool acceptBeePlayerCapture(BeeCaptureActor &p,BeeCaptureOwner &o,bool &accepted){
 if(!(p.capture.requestFlags60&8)){bool busy=false;if(!beePlayerBusy(p.busy13D8,p.timer13E0,busy))return false;
  if(busy){accepted=false;return true;}}
 BeeCaptureActor *attacker=nullptr;if(!resolve(o,p.capture.capturer,attacker))return false;
 if(!attacker){accepted=false;return true;}
 p.captureParameter1500=0;p.captureProfile1608=p.capture.profile;
 p.primary1430=5;p.action1434=p.phase1438=p.subphase143C=0;
 p.busy13D8|=1;p.timer13E0=10;p.w18A0=0;
 if((p.model1530&4) && !operation(p,o,kBeeCaptureGameFlagClear,5))return false;
 p.timer13E0=18000;p.capture.flags5C|=0x400;accepted=true;return true;
}
bool releaseBeeCapture(BeeCaptureLink &link,BeeCaptureManager &m){
 if((link.flags5C&1) && !m.bound)return false;link.state=0xffffffffU;
 if(link.flags5C&1){if(m.present)for(uint i=0;i<4;++i)if(m.slots[i]==&link){m.slots[i]=nullptr;break;}link.flags5C&=~1U;}
 return true;
}
static void motionSource(BeeCaptureActor &p,uint mode){
 if(!mode){const bool held=p.motionSource15EC==1;p.motionSource15EC=held ? 2:0;p.motionSource15F0=held ? 4:0;}
 else {p.motionSource15EC=1;p.motionSource15F0=0;}p.motionSource15F4=0;
}
static bool updateMash(BeeCaptureActor &p,BeeCaptureOwner &o){
 BeeCaptureActor *target=nullptr;if(!resolve(o,p.capture.captured,target))return false;
 if(target && ((target->identity.low&0x3e0)==0x60)){
  uint32 pressed=0;if(!operation(*target,o,kBeeCaptureMashInput,0,0,0,&pressed))return false;
  if(pressed)++p.capture.mash54;
 }
 return true;
}
bool advanceBeePlayerCapture9(BeeCaptureActor &p,BeeCaptureOwner &o){
 if(p.captureProfile1608!=9 || p.capture.requestFlags60!=7 || !std::isfinite(p.frame1018))return false;
 BeeCaptureActor *attacker=nullptr;if(!resolve(o,p.capture.capturer,attacker))return false;
 if(!attacker)return operation(p,o,kBeeCaptureCleanup);
 uint32 finished=0;
 switch(p.action1434){
 case 0:
  if(!operation(p,o,kBeeCaptureQueryClear,0xfffffff7))return false;p.queryFF4&=0xfffffff7;
  p.capture.mash54=0;motionSource(p,2);++p.action1434;
  // Source phase0 deliberately falls through into phase1 in the same call.
 case 1:
  if(!updateMash(p,o) || !operation(p,o,kBeeCaptureMotionTick,24,0x10,3,&finished))return false;
  if(finished)++p.action1434;break;
 case 2:{
  if(!operation(p,o,kBeeCaptureMotionTick,25,0x11,0) || !updateMash(p,o))return false;
  Common::Array<BeeCapturePeer> peers;if(!o.peers(p,peers))return false;
  uint females=0;for(const auto &bee:peers)if((bee.queryFlags&1) && bee.family==12 && bee.setting==4 && (bee.flags1444&1))++females;
  bool eligible=!females;
  if(females){peers.clear();if(!o.peers(p,peers))return false;uint ready=0;
   for(const auto &bee:peers)if((bee.queryFlags&1) && bee.family==12 && bee.setting==4 && (bee.flags1444&0x200))++ready;
   eligible=ready>4;}
  if(eligible){peers.clear();if(!o.peers(p,peers))return false;uint attackers=0;
   for(const auto &bee:peers)if((bee.queryFlags&1) && bee.family==12 && bee.primary==1 && (bee.action==1 || bee.action==6))++attackers;
   if(attackers*3<=p.capture.mash54)++p.action1434;
  }
  if(p.action1434==3)motionSource(p,0);
  if(p.frame1018!=0 && (p.model1530&4))p.model1530|=8;
  break;
 }
 case 3:
  if(!operation(p,o,kBeeCaptureMotionTick,26,0x10,5,&finished))return false;
  if(finished && !operation(p,o,kBeeCaptureCleanup))return false;
  return operation(p,o,kBeeCaptureRecovery,4);
 default:break;
 }
 return true;
}
} }
