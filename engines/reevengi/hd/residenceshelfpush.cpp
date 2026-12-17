/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "residenceshelf.h"
#include "engine.h"
#include "residencebookcase.h"
#include "nativeenemybody.h"
#include "playerscript.h"
#include "sourceeuler-body-extension.h"
#include <cmath>
namespace Reevengi { namespace HD {
uint32 residenceMovablePushInput(const ProbeEngine&e){
 return (e._keys[0]?1:0)|(e._keys[1]?2:0)|(e._keys[2]?4:0)|(e._keys[3]?8:0)|(e._running?0x20:0);
}
MovablePushPlayer residenceMovablePushPlayer(const ProbeEngine&e){
 MovablePushPlayer out;const auto&p=e._nativePlayer;const auto live=e._nativeActorLives.resolve4EC610(p.life.handle);
 out.present=live.life==&p.life&&live.owner==&e;out.controller=p.primary1430;out.action=p.action1434;
 out.position=e._playerPosition;out.yaw=e._playerYaw;out.input=residenceMovablePushInput(e);
 if(std::isfinite(out.yaw)){
  while(out.yaw>float(M_PI))out.yaw-=float(2*M_PI);
  while(out.yaw<-float(M_PI))out.yaw+=float(2*M_PI);
 }
 if(p.primary1430==1&&p.action1434==2){
  out.action=1;
  out.input&=~0x20U;
 }
 out.contactDirection=p.pairContact11B0;out.contactCategory=p.pairLow11B4;out.contactVersion=int16(p.pairHigh11B8>>16);
 out.busyState=e._capture.active()||e._playerDamage.reaction>=0||(e._playerScript&&!e._playerScript->directControl);
 return out;
}
bool resolveResidencePushTarget(ProbeEngine&e,PlayerPushAnchorTarget(&targets)[3],uint32 low,uint32 high,PlayerPushAnchorTarget*&out){
 CabinNativeHandle handle;handle.low=low;handle.high=high;const auto live=e._nativeActorLives.resolve4EC610(handle);out=nullptr;if(!live.life)return true;
 for(uint i=0;i<ARRAYSIZE(e._residenceBookcases);++i){const auto&book=e._residenceBookcases[i];if(book&&book->ready()&&live.life==&book->life()&&live.owner==book.get()){targets[i]=book->anchorBody();out=&targets[i];return true;}}return false;
}
bool residencePushTargetYaw(const ProbeEngine&e,const PlayerPushAnchorTarget&t,float&yaw){
 for(const auto&book:e._residenceBookcases)if(book&&book->ready()&&book.get()==t.actor){yaw=book->euler().y();return true;}return false;
}
bool residencePushTargetSinCos(ProbeEngine&e,float yaw,float&sy,float&cy){
 SourceBodyTrig trig;if(!sourceEulerBodyTrig(Math::Vector3d(0,0,yaw),kSourceModernPacked,trig,e._status))return false;sy=trig.z[0];cy=trig.z[1];return true;
}
bool runResidenceBookcaseController(ProbeEngine&e,NativePlayerPush&push,ResidenceBookcase&book){
 class Host:public MovablePushPostHost,public MovableBoxActorsHost,public MovableProbeActorHost {
  ProbeEngine&e;NativePlayerPush&push;ResidenceBookcase&book;
  MovableBoxActorReference own,other;Common::Array<CabinNativeLifeBinding> actors;uint at=0;
  ResidenceBookcase*find(void*ptr){for(const auto&b:e._residenceBookcases)if(b&&b->ready()&&b.get()==ptr)return b.get();return nullptr;}
  bool reference(const CabinNativeLifeBinding&binding,MovableBoxActorReference&r){
   if(auto*b=find(binding.owner)){if(binding.life!=&b->life())return false;r.actor=b;r.geometry=b->geometry();r.shapeFlags=3;return true;}
   if(binding.life&&binding.life->category()==4){NativeEnemyBodyView v;if(!e.nativeEnemyBody(binding,v))return false;
    r.actor=binding.owner;r.geometry.position=v.shape.position;r.geometry.box.center=v.shape.offset;r.geometry.box.halfX=v.shape.extentX;r.geometry.box.halfZ=v.shape.extentZ;r.geometry.box.halfY=v.shape.extentY;r.shapeFlags=v.shape.shapeFlags;return true;}
   e._status="Shelf query reached an unbound registered body";return false;
  }
 public:
  bool ok=true;
  Host(ProbeEngine&engine,NativePlayerPush&p,ResidenceBookcase&b):e(engine),push(p),book(b){}
  bool query471c20(const MovablePushActor&a)override{uint32 result=0;if(&a!=&book.controller()||!book.resolveScene(*e._roomCollision,result,e._status))ok=false;return !ok||result!=0;}
  bool query471b10(const MovablePushActor&a)override{uint32 result=0;if(&a!=&book.controller()||!e.validateNativeEnemyBodies()||!queryOriginalMovableBoxActors(*this,result))ok=false;return !ok||result!=0;}
  bool currentBoxOwner(MovableBoxActorReference*&out)override{own.actor=&book;own.geometry=book.geometry();own.shapeFlags=3;out=&own;return book.ready();}
  bool boxActorQueryFlags(const MovableBoxActorReference&r,uint32&flags)override{
   if(auto*b=find(r.actor)){flags=b->life().query;return true;}
   for(const auto&binding:actors)if(binding.owner==r.actor){NativeEnemyBodyView v;if(!e.nativeEnemyBody(binding,v))return false;flags=v.queryFF4;return true;}return false;
  }
  bool beginOtherBoxes(const MovableBoxActorReference&)override{at=0;return e._nativeActorLives.enumerate4EB650(4,6,0xffffffffU,book.life().handle.low,true,actors,e._status);}
  bool currentOtherBox(MovableBoxActorReference*&out)override{out=nullptr;if(at>=actors.size())return true;if(!reference(actors[at],other))return false;out=&other;return true;}
  bool nextOtherBox()override{++at;return true;}
  bool otherBoxesIntersect(const MovableBoxActorReference&a,const MovableBoxActorReference&b,bool&hit)override{return intersectOriginalMovableBoxes(a.geometry,b.geometry,hit);}
  bool lateralFacing68dfa0(uint32 direction)override{
   const auto&m=book.rootWorld().words;const auto&v=book.box().center;Math::Vector3d center;
   for(uint c=0;c<3;++c){volatile float x=m[c]*v.x(),y=m[c+4]*v.y(),z=m[c+8]*v.z(),xy=x+y,xyz=xy+z;center.getData()[c]=xyz+m[c+12];}
   const auto p=residenceMovablePushPlayer(e);return originalMovableLateralFacing(direction,p.present,center,book.box(),book.euler().y(),p.position,p.yaw);
  }
  bool actorContacts68ccc0(uint32 direction)override{bool clear=false;if(!e.residenceBookcaseEnemyContacts(book,direction,clear))ok=false;return ok&&clear;}
  void requestPlayerYaw(float delta)override{if(!e.requestNativePlayerPushYaw(delta))ok=false;}
  void enterPlayerPush(uint32 direction,uint32 low,uint32 high)override{if(!push.request(direction,low,high))ok=false;}
  void releasePlayer6a4960()override{
   if(!push.active()){if(e._nativePlayer.primary1430==1&&e._nativePlayer.action1434==7&&e._nativePlayer.phase1438<4)ok=false;return;}
   if(!push.release())ok=false;
  }
  void playerMatrix(float(&out)[16])override{
   if(e._playerScript&&e._playerScript->directControl&&e._playerScript->motion.currentWorldCache){memcpy(out,e._playerScript->motion.currentWorldCache->root.words,sizeof(out));return;}
   if(!e._playerScript&&e._nativePlayer.normalPhysical){memcpy(out,e._nativePlayer.normalPhysical->root.words,sizeof(out));return;}
   memset(out,0,sizeof(out));ok=false;
  }
  void beginCategories5And6()override{at=0;if(!e._nativeActorLives.enumerate4EB650(5,6,0xffffffffU,0,true,actors,e._status))ok=false;}
  bool currentProbeActor(void*&out)override{out=nullptr;if(!ok||at>=actors.size())return false;if(!find(actors[at].owner)){ok=false;return false;}out=actors[at].owner;return true;}
  uint32 probeActorQueryFlags(void*ptr)override{auto*b=find(ptr);if(!b){ok=false;return 0;}return b->life().query;}
  bool intersect470230(void*ptr,const Math::Vector3d&a,const Math::Vector3d&b,uint32 mode,Math::Vector3d&point)override{
   auto*target=find(ptr);bool hit=false;if(!target||!queryRouteActorBody(target->routeBody(),a,b,mode,hit,point)){ok=false;return false;}return hit;
  }
  void nextProbeActor()override{++at;}
  void probeActorSegment4719d0(const Math::Vector3d&a,const Math::Vector3d&b,uint32 mode,Math::Vector3d&out)override{originalMovableProbeActorSegment(a,b,mode,out,*this);}
 }host(e,push,book);
 MovableControllerPreparation prepared;if(!book.prepareController(prepared,e._status))return false;
 const auto p=residenceMovablePushPlayer(e);
 if(prepared.dispatch==kMovableAdmission)originalMovablePushAdmission(book.controller(),p,e._stage,e._room,host);
 else if(prepared.dispatch==kMovablePushing){
  MovablePushFrame frame;frame.player=p;frame.phase=e._nativePlayer.phase1438;
  frame.secondPlayerPresent=p.present;
  if(p.present&&frame.phase>=2&&e._playerScript){
   if(e._motionIndex>=e._motions.size())return false;frame.motion.frame=e._playerScript->motion.controller.frame;frame.motion.frames=e._motions[e._motionIndex].frames;frame.motion.sex=e._progress.character;frame.motion.stage=e._stage;frame.motion.room=e._room;
  }
  if(!originalMovablePushFrame(book.controller(),frame,host))return false;
 }
 return host.ok;
}
uint32 ResidenceShelfOwner::input()const{return residenceMovablePushInput(_e);}
MovablePushPlayer ResidenceShelfOwner::player()const{return residenceMovablePushPlayer(_e);}
bool ResidenceShelfOwner::resolvePushTarget(uint32 low,uint32 high,PlayerPushAnchorTarget*&out){return resolveResidencePushTarget(_e,_targets,low,high,out);}
bool ResidenceShelfOwner::pushTargetYaw(const PlayerPushAnchorTarget&t,float&yaw){return residencePushTargetYaw(_e,t,yaw);}
bool ResidenceShelfOwner::pushTargetSinCos(float yaw,float&sy,float&cy){return residencePushTargetSinCos(_e,yaw,sy,cy);}
bool ResidenceShelfOwner::controller(ResidenceBookcase&book){return runResidenceBookcaseController(_e,_push,book);}
} }
