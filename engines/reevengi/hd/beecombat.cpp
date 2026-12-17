/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/beecombat.h"
#include "engines/reevengi/hd/beeflight.h"
#include <cmath>
namespace Reevengi { namespace HD {
namespace {
bool call(BeeState &s,BeeOwner &owner,BeeOperation op,BeeReply &reply,uint32 a=0,uint32 b=0,uint32 c=0,uint32 d=0){BeeCall request;request.operation=op;request.a=a;request.b=b;request.c=c;request.d=d;return owner.call(s,request,reply);}
bool querySet(BeeState &s,BeeOwner &owner,uint32 mask){if(!beeCall(s,owner,kBeeQuerySet,mask))return false;s.queryFlags|=mask;return true;}
bool queryClear(BeeState &s,BeeOwner &owner,uint32 mask){if(!beeCall(s,owner,kBeeQueryClear,mask))return false;s.queryFlags&=mask;return true;}
bool markDefeat(BeeState &s,BeeOwner &owner){return beeCall(s,owner,kBeeMarkDefeat,2,s.persistentId);}
bool recycledScale(BeeState &s,BeeOwner &owner){BeeReply reply;if(!call(s,owner,kBeeRandomSigned,reply,1))return false;const float scale=int32(reply.a)%6==5 ? 1.75f:1.f;s.scale=Math::Vector3d(scale,scale,scale);return true;}
}
uint32 beeWeaponDamage(uint32 weaponClass,uint32 hitFlags){
 static const uint32 damage[]={0,250,300,9999,600,9999,9999,9999,750,9999,9999,9999,9999,300,9999,300,9999};
 return hitFlags&4 ? 99999:damage[weaponClass<17 ? weaponClass:0];
}
bool beeHealthFromSample(uint hpSetting,uint difficulty,bool settingOverride,uint sample,uint &health){
 if(hpSetting>2 || difficulty>3 || sample>255)return false;
 uint low=settingOverride ? 400:200,high=settingOverride ? 800:600;
 if(hpSetting==1)high=(low+high)/2;else if(hpSetting==2)low=(low+high)/2;
 uint result=low+sample*(high-low)/255;if(difficulty==3)result/=2;health=result;return true;
}
bool beeHealthFromRandom(uint hpSetting,uint difficulty,bool settingOverride,uint32 word,uint &health){
 if(hpSetting>2 || difficulty>3)return false;
 const float uniform=float(word&65535)*.0000152587890625f;
 const float exponent=1.f/1.7999999523162842f;
 //571c91 deliberately rounds the normalizing pow result to float before
 // promoting it back to double for division and the remaining products.
 const double normalization=1.0/double(float(std::pow(.5,double(exponent))));
 const float weight=float(uniform<.5f ? std::pow(double(uniform),double(exponent))*.5*normalization:
  1.0-std::pow(double(1.f-uniform),double(exponent))*.5*normalization);
 const uint sample=uint(256.f*CLIP(weight,0.f,1.f));
 return beeHealthFromSample(hpSetting,difficulty,settingOverride,sample,health);
}
bool consumeBeeHit(BeeState &s,BeeOwner &owner){
 BeeReply reply;if(!call(s,owner,kBeePlayer,reply))return false;if(!reply.present || !s.w13dc)return true;
 const uint32 hit=s.w13dc;uint32 sound=0x13,kind=1,flash=0;
 if(hit==1){sound=0x12;kind=0;}else if(hit==2)kind=0;else if(hit==10){kind=16;flash=1;}else if(hit==11){kind=14;flash=1;}
 uint32 amount=beeWeaponDamage(hit,s.flags1580);
 const bool silent=s.setting==4 && hit==15;
 if(s.setting==4)amount=silent ? 0:9999;
 if(!silent){
  if(!beeCall(s,owner,kBeeSound,sound,~0U) || !call(s,owner,kBeeReadAngles,reply))return false;
  BeeCall feedback;feedback.operation=kBeeFeedback;feedback.a=kind;feedback.d=flash;feedback.p=s.position;feedback.q=reply.p;
  if(!owner.call(s,feedback,reply))return false;
 }
 if(!querySet(s,owner,4))return false;
 if(hit==1){if(!call(s,owner,kBeePlayerSex,reply))return false;if(reply.a)amount=uint32(amount*3)/5;}
 if(!beeCall(s,owner,kBeeDamageSubtract,amount,0))return false;
 s.w13d8=0;
 if(s.setting==4){
  if(s.health<=0){if(!beeCall(s,owner,kBeeNotify,0))return false;setBeeAction(s,1,3,0,0);}
 }else if(s.setting==3 && (hit==3 || hit==6 || hit==8 || hit==9 || hit==10 || hit==11 || hit==14)){
  setBeeAction(s,1,3,0,0);if(!beeCall(s,owner,kBeeNotify,0) || !recycledScale(s,owner))return false;
 }else{s.w13d8=1;setBeeAction(s,2,0,0,0);}
 s.w13dc=0;return true;
}
bool advanceBeeDamage(BeeState &s,BeeOwner &owner){
 if(s.health<=0 && !markDefeat(s,owner))return false;
 s.flags1444|=0x100;BeeReply reply;
 if(!call(s,owner,kBeeEnsureMotion,reply,21,0,5))return false;
 const float before=s.forwardVelocity,acceleration=s.speedScale*.5f;s.forwardPrevious=before;
 if(before<0){s.forwardVelocity=acceleration*s.frameStep+before;if(s.forwardVelocity>0)s.forwardVelocity=0;}
 else if(before>0){s.forwardVelocity=before-acceleration*s.frameStep;if(s.forwardVelocity<0)s.forwardVelocity=0;}
 BeeFlightHeightState height;height.previousVelocity=s.verticalPrevious;height.velocity=s.verticalVelocity;
 if(!advanceBeeFlightHeight(height,s.position.y(),s.position.y()-100.f,s.speedScale,1.f,50.f,s.frameStep))return false;
 s.verticalPrevious=height.previousVelocity;s.verticalVelocity=height.velocity;
 if(!beeIntegrateFlight(s,owner))return false;
 const auto &v=s.velocity1170;const float speed=(v.x()*v.x()+v.y()*v.y())+v.z()*v.z();
 if(speed>1.1920928955078125e-7f){
  if(!call(s,owner,kBeeStageRoom,reply))return false;bool roomSafe=false;
  if(reply.a==0x408){BeeCall area;area.operation=kBeeArea;area.a=0xcce4d0;area.p=s.position;if(!owner.call(s,area,reply))return false;roomSafe=reply.a!=0;}
  if(roomSafe){if(s.health<=0)s.health=1;setBeeAction(s,1,0,0,0);}
  else{if(!beeCall(s,owner,kBeeSound,8,~0U))return false;setBeeAction(s,s.health>0 ? 1:3,s.health>0 && s.setting==4 ? 4:0,0,0);}
  s.w13d8=0;
 }
 return true;
}
bool advanceBeeDeath(BeeState &s,BeeOwner &owner){
 BeeReply reply;if(!call(s,owner,kBeePlayer,reply))return false;if(!reply.present)return true;
 if(!s.action){
  if(!s.b16f0){s.b16f0=1;if(!beeCall(s,owner,kBeeNotify,0))return false;}
  if(!markDefeat(s,owner) || !queryClear(s,owner,0xfffffff3U))return false;
 }
 if(s.action<=2){const uint32 action=s.action;if(!call(s,owner,kBeeEnsureMotion,reply,22+action,0,action ? 0:5))return false;if(reply.a)s.action=action+1;}
 else if(s.action==3){
  if(s.currentMotion1004!=28){
   if(!beeCall(s,owner,kBeeAssignPrimary,28,0,1,0) || !call(s,owner,kBeeReadAngles,reply))return false;
   BeeCall yaw;yaw.operation=kBeeSetYaw;yaw.x=reply.p.y()-2.094395160675049f;if(!owner.call(s,yaw,reply))return false;
  }else if(!call(s,owner,kBeePrimaryFinished,reply))return false;
 }
 if(s.action!=3)return true;
 BeeCall near;near.operation=kBeeNearPlayer;near.p=s.position;near.x=25.f;if(!owner.call(s,near,reply))return false;if(!reply.a)return true;
 BeeCall effect;effect.operation=kBeeEffect;effect.a=2;if(!owner.call(s,effect,reply) || !call(s,owner,kBeeRandomByte,reply,~0U))return false;
 if(!beeCall(s,owner,kBeeSound,(~reply.a&1)+34,~0U))return false;
 if(s.setting!=3)return markDefeat(s,owner) && queryClear(s,owner,0xffffffddU);
 s.b16f0=0;setBeeAction(s,1,3,0,0);return recycledScale(s,owner);
}
} }
