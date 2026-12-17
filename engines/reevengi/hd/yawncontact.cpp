/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/yawncontact.h"
#include <cmath>
namespace Reevengi { namespace HD {
static bool finitePoint(const Math::Vector3d &p) {
 return std::isfinite(p.x()) && std::isfinite(p.y()) && std::isfinite(p.z());
}
static float product(float a,float b) {volatile float v=a*b;return v;}
static float normalized(float value) {
 const float pi=3.1415927410125732f,twoPi=6.2831854820251465f;
 float result=value-product(float(int(product(value,.15915493667125702f))),twoPi);
 if(value<0)result+=twoPi;if(result>pi)result-=twoPi;return result;
}
// Source656fd0 folds second-first, with the original >=pi tie and one wrap.
static float relative(float first,float second) {
 const float pi=3.1415927410125732f,twoPi=6.2831854820251465f;
 float result=second-first;if(result<0)result+=twoPi;
 if(result<pi)return MIN(result,pi);
 result-=twoPi;return pi> -result ? result:-pi;
}
static float heading(const Math::Vector3d &from,const Math::Vector3d &to) {
 return normalized(float(atan2l(to.x()-from.x(),to.z()-from.z())));
}
static bool playerRead(YawnContactHost &host,YawnContactPlayer &player) {
 if(!host.contactPlayer(player))return false;
 return !player.present || (finitePoint(player.position) && fabsf(player.heading)<10000 && std::isfinite(player.actionFrame));
}
static bool reaction(YawnContactHost &host,uint kind) {
 return host.contactPlayerReaction(kind,1,10,0,Math::Vector3d(),0);
}
PlayerContactProfile yawnAttackContactProfile(uint mode) {
 PlayerContactProfile profile;profile.radius=mode==2 ? 150.f:75.f;
 profile.damage=mode==1 ? 300:mode==2 ? 150:200;profile.flags=mode==2 ? 12:8;return profile;
}
bool enterYawnContactSpecial(YawnControlState &state,YawnContactHost &host) {
 YawnContactPlayer player;if(!playerRead(host,player))return false;if(!player.present)return true;
 const float angle=relative(1.5700000524520874f,player.heading),amount=fabsf(angle);
 state.damage.flags|=0x100;state.captureClock=45;
 const uint kind=amount<.7853981852531433f ? 0x1f:amount>2.356194496154785f ? 0x20:angle>0 ? 0x21:0x22;
 return reaction(host,kind);
}
bool checkYawnContactSpecial(YawnControlState &state,YawnContactHost &host,bool &triggered) {
 YawnContactPlayer player;if(!playerRead(host,player))return false;
 if(!player.present || state.damage.setting!=1 || (state.damage.flags&0x100) || player.health<=0 || player.action ||
    !(player.actionFrame> -1 && player.actionFrame<1) || state.routeIndex<4){triggered=false;return true;}
 const float plane=(-279.4652099609375f-product(player.position.x(),.9999997019767761f))+
                   product(.0007962742820382118f,player.position.z());
 if(plane>0){triggered=false;return true;}
 if(!enterYawnContactSpecial(state,host))return false;triggered=true;return true;
}
// Source c00920/c02050 sine lane, preserving scalar SSE rounding. The
// cosine lane is the same sine polynomial after the source half-pi shift.
static float packedSine(float value) {
 const float scaled=product(value,.31830987334251404f),base=floorf(scaled),fraction=scaled-base;
 int whole=int(base);if(fraction>.5f || (fraction==.5f && (whole&1)))++whole;
 const float count=float(whole);float reduced=value-product(count,3.140625f);
 reduced-=product(count,.0009675025939941406f);reduced-=product(count,1.5099067240953445e-07f);
 const float precise=reduced-product(count,5.126688136514179e-12f),square=product(reduced,reduced);
 float result=product(2.6079999315697933e-06f,square)-.0001981069945031777f;
 result=product(result,square)+.008333074860274792f;result=product(result,square)-.16666658222675323f;
 result=product(product(result,square),precise)+precise;return (whole&1) ? -result:result;
}
static float randomScale(CampaignRandom &random,float scale) {return product(float(random.next()),scale);}
static bool blood(YawnContactHost &host,uint kind,const Math::Vector3d &origin,float yaw,float sine,float cosine,const Math::Vector3d &local) {
 YawnContactEffect effect;effect.kind=kind;effect.angles=Math::Vector3d(0,yaw,0);
 effect.position=Math::Vector3d((product(cosine,local.x())+product(sine,local.z()))+origin.x(),local.y()+origin.y(),
                              (product(-sine,local.x())+product(cosine,local.z()))+origin.z());
 return finitePoint(effect.position) && host.contactEffect(effect);
}
bool emitYawnContactEffects(YawnControlState &state,uint bone,CampaignRandom &random,YawnContactHost &host) {
 YawnContactPlayer player;if(!playerRead(host,player))return false;if(!player.present)return true;
 if(!finitePoint(state.position))return false;
 Math::Vector3d first,second,point;
 if(!host.contactActorPoint(bone,first) || !finitePoint(first))return false;first.y()+=10;
 if(!host.contactActorPoint(bone,second) || !finitePoint(second))return false;
 const float yaw=heading(first,second);
 const bool tiny=fabsf(yaw)<.0001220703125f;
 const float sine=tiny ? yaw:packedSine(yaw);
 const float cosine=tiny ? 1-product(product(yaw,yaw),.5f):packedSine(fabsf(yaw)+1.5707963705062866f);
 if(!host.contactActorPoint(bone,point) || !finitePoint(point))return false;
 if(!blood(host,0x25,player.position,yaw,sine,cosine,Math::Vector3d(0,point.y()-state.position.y(),10)))return false;
 for(uint index=0;index<3;++index) {
  if(!host.contactActorPoint(bone,point) || !finitePoint(point))return false;
  float x=0,y=point.y()-state.position.y(),z=10;
  if(index==2)x+=randomScale(random,3.4924596548080444e-09f);
  else {const float offset=randomScale(random,2.3283064365386963e-09f)+5;x=index ? x-offset:x+offset;}
  const float offset=randomScale(random,2.3283064365386963e-09f)+5;y=index==2 ? y-offset:y+offset;
  z+=randomScale(random,3.4924596548080444e-09f);
  if(!blood(host,0x26,player.position,yaw,sine,cosine,Math::Vector3d(x,y,z)))return false;
 }
 return true;
}
bool attackYawnContact(YawnControlState &state,uint requestedMode,CampaignRandom &random,YawnContactHost &host,bool &accepted) {
 YawnContactPlayer player;if(!playerRead(host,player))return false;
 if(!player.present || (state.damage.flags&0x1000000) || state.damage.health<=0){accepted=false;return true;}
 const uint mode=(state.damage.flags&0x80) && !requestedMode ? 1:requestedMode;
 const PlayerContactProfile profile=yawnAttackContactProfile(mode);
 const byte bones[3]={2,byte(state.damage.headBone),18};
 for(uint index=0;index<3;++index) {
  Math::Vector3d point,previous;bool present=false;
  if(!host.contactBone(bones[index],point,present))return false;if(!present)continue;
  if(!finitePoint(point) || !host.previousContactPoint(bones[index],previous) || !finitePoint(previous))return false;
  uint status=0;if(!host.queryPlayer(profile,point,previous,10,0,random,status) || status>2)return false;
  if(!status)continue;
  if(mode==2){if(!enterYawnContactSpecial(state,host))return false;}
  else {
   if(!playerRead(host,player))return false;
   if(player.present) {
    Math::Vector3d root;if(!host.contactActorPoint(0,root) || !finitePoint(root))return false;
    const float angle=relative(heading(player.position,root),player.heading);
    if(fabsf(angle)>=.7853981852531433f && !reaction(host,angle>=0 ? 0x24:0x25))return false;
   }
  }
  if(!emitYawnContactEffects(state,2,random,host) || !host.contactCombatVoice(0x12) || !host.contactHeadSound(0x24,-1))return false;
  accepted=true;return true;
 }
 accepted=false;return true;
}
} }
