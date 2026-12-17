/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "residencebookcase.h"
#include "playerscript.h"
#include "cabinplayercontrol.h"
#include "cabinposecache.h"
#include "nativeenemybody.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::resolveResidenceBookcaseBodies(ResidenceBookcase&book){
 if(!book.ready()||!validateNativeEnemyBodies())return false;
 //Box/nonbox is a valid source472F20 miss. Still read the actual registered
 //body, rather than treating category3(player) or4(enemy) as an empty list.
 class NonboxHost:public LisaPairHost {
 public:
  bool bone(uint32,uint16,bool&,Math::Vector3d&)override{return false;}
  bool attached(uint32,uint32,LisaBodyAttached&)override{return false;}
  bool moveOwn(LisaGroundState&,const Math::Vector3d&)override{return false;}
  bool defer(uint32,const Math::Vector3d&)override{return false;}
 }nonbox;
 Common::Array<CabinNativeLifeBinding> actors;
 if(!_nativeActorLives.enumerate4EB650(3,6,0xffffffffU,book.life().handle.low,true,actors,_status))return false;
 for(const auto&binding:actors){
  if(!binding.life||!binding.owner)return false;
  ResidenceBookcase *otherBook=nullptr;
  for(const auto&candidate:_residenceBookcases)if(candidate&&binding.life==&candidate->life()&&binding.owner==candidate.get())otherBook=candidate.get();
  uint32 result=0;
  if(otherBook){if(!book.resolveBookPair(*otherBook,result,_status))return false;continue;}
  LisaPairActor other;auto&body=other.body;body.bound=body.actorPresent=true;body.actor=binding.life->handle.low;body.queryFlags=binding.life->query;
  if(binding.life==&_nativePlayer.life&&binding.owner==this){
   const auto&p=_nativePlayer;body.position=_playerPosition;body.root.offset=p.rootOffset1100;
   body.root.radius=p.radius1110;body.root.lower=p.radius1114;body.root.height=p.height1118;body.root.bone=p.rootBone111C;body.root.flags=p.rootFlags111E;
  }else if(binding.life->category()==4){
   NativeEnemyBodyView v;if(!nativeEnemyBody(binding,v))return false;body.queryFlags=v.queryFF4;body.position=v.shape.position;
   body.root.offset=v.shape.offset;body.root.radius=v.shape.extentX;body.root.lower=v.shape.extentZ;body.root.height=v.shape.extentY;body.root.flags=v.shape.shapeFlags;
  }else{_status="Residence book body pass reached an unbound category3..6 owner";return false;}
  if(body.root.flags&2){_status="Residence registered nonbox owner unexpectedly has a box body";return false;}
  auto own=book.pairBody(book.previousRoot());
  if(!resolveOriginalBodyPair(own,other,nonbox,result,_status)||result){_status="Residence source box/nonbox body branch refused";return false;}
 }
 return true;
}
bool ProbeEngine::residenceBookPlayerBone(uint16 id,bool&mapped,Math::Vector3d&point){
 mapped=false;for(const auto&bone:_bones)if(bone.animationId==byte(id)){mapped=true;break;}
 if(!mapped)return true;
 if(_playerScript){Math::Matrix4 world;if(!playerScriptWorldJoint(id,false,world))return false;point=world.getPosition();return true;}
 if(!_nativePlayer.normalPhysical){_status="Normal player bone query has no current physical publication";return false;}
 CabinSourceWorldMatrix matrix;bool fallback=false;
 if(!selectCabinParentWorldMatrix(*_nativePlayer.normalPhysical,_nativePlayer.normalWorldRevision,id,matrix,fallback,_status))return false;
 mapped=!fallback;point=Math::Vector3d(matrix.words[12],matrix.words[13],matrix.words[14]);return true;
}
bool ProbeEngine::residenceBookPlayerBody(LisaPairActor&out){
 const auto live=_nativeActorLives.resolve4EC610(_nativePlayer.life.handle);
 if(live.life!=&_nativePlayer.life||live.owner!=this||(_playerScript&&!_playerScript->directControl)||_capture.active()||_playerDamage.reaction>=0||!_progress.health){_status="Residence book contact has no current normal/push player body owner";return false;}
 const auto&p=_nativePlayer;LisaPairActor a;a.identityBound=true;a.identityLow=p.life.handle.low;a.identityHigh=p.life.handle.high;a.packedCategory=p.life.flags0C;a.addressOrder=uint64(reinterpret_cast<uintptr_t>(&p));
 auto&b=a.body;b.bound=b.actorPresent=true;b.actor=p.life.handle.low;b.queryFlags=p.life.query;b.position=_playerPosition;b.trig=kSourceModernPacked;
 if(!sourceEuler78D2B0(kSourceActorConstructorOrder38,_playerScript?_playerScript->motion.actor.rotation:p.normalRotation,b.angles,_status))return false;
 b.root.offset=p.rootOffset1100;b.root.radius=p.radius1110;b.root.lower=p.radius1114;b.root.height=p.height1118;b.root.bone=p.rootBone111C;b.root.flags=p.rootFlags111E;b.root.storedCenter=p.rootCenter1140;
 b.attachedLow=p.attached1130.low;b.attachedHigh=p.attached1130.high;out=a;return true;
}
bool ProbeEngine::prepareResidenceBookcasePlayer(){
 LisaPairActor player;bool mapped=false;Math::Vector3d bone,center;
 if(!residenceBookPlayerBody(player)||!residenceBookPlayerBone(player.body.root.bone,mapped,bone)||!sourceLisaGroundCenter(player.body,player.body.root,mapped,bone,center,_status))return false;
 _nativePlayer.rootCenter1140=center;_nativePlayer.rootCenterKnown=true;return true;
}
bool ProbeEngine::resolveResidenceBookcasePlayer(bool&changed){
 changed=false;auto&p=_nativePlayer;p.pairContact11B0=0;p.pairLow11B4=0xffffffffU;p.pairHigh11B8=0xffff0000U;
 if(!p.rootCenterKnown){_status="Residence book contact requires the actual prephysics body-center publication";return false;}
 LisaPairActor player;if(!residenceBookPlayerBody(player))return false;
 if(!(p.life.query&8))return true;
 class Host:public LisaPairHost {
  ProbeEngine&_e;bool&_changed;
  ResidenceBookcase*find(uint32 key){for(const auto&b:_e._residenceBookcases)if(b&&b->ready()&&b->life().handle.low==key)return b.get();return nullptr;}
 public:
  Host(ProbeEngine&e,bool&changed):_e(e),_changed(changed){}
  bool bone(uint32 key,uint16 id,bool&mapped,Math::Vector3d&point)override{return key==_e._nativePlayer.life.handle.low&&_e.residenceBookPlayerBone(id,mapped,point);}
  bool attached(uint32 low,uint32 high,LisaBodyAttached&out)override{
   CabinNativeHandle h;h.low=low;h.high=high;const auto live=_e._nativeActorLives.resolve4EC610(h);
   if(!live.life){out=LisaBodyAttached();return true;}
   auto*b=find(low);if(!b||live.owner!=b||live.life!=&b->life())return false;
   out.present=true;out.identity=low;out.flags=3;out.position=b->controller().position;return true;
  }
  bool moveOwn(LisaGroundState&body,const Math::Vector3d&delta)override{
   auto&p=_e._nativePlayer;if(body.actor!=p.life.handle.low)return false;
   LisaBodyMoveState move;move.position=_e._playerPosition;move.home10C0=p.home10C0;move.flags1440=p.bodyFlags1440;
   if(!moveLisaBodyCachedWorld(move,delta,false))return false;
   if(move.position==_e._playerPosition)return true;
   if(_e._playerScript){auto&s=_e._playerScript->motion;
    if(!_e._playerScript->directControl||!translateCabinPlayerCurrentPhysicalPose(s,delta,_e._status))return false;s.actor.position=move.position;
   }else{
    if(!p.normalPhysical)return false;Common::SharedPtr<CabinParentPoseFrame> physical(new CabinParentPoseFrame(*p.normalPhysical));
    if(!translateCabinCachedWorldJoints(*physical,delta,_e._status))return false;p.normalPhysical=physical;
   }
   _e._playerPosition=body.position=move.position;p.home10C0=move.home10C0;p.bodyFlags1440=move.flags1440;_changed=true;return true;
  }
  bool defer(uint32 key,const Math::Vector3d&delta)override{auto*b=find(key);return b&&b->defer6811C0(delta,_e._status);}
  bool boxYaw(uint32 key,float&yaw)override{auto*b=find(key);if(!b)return false;yaw=b->euler().y();return true;}
  bool boxEuler(uint32 key,Math::Vector3d&angles)override{auto*b=find(key);if(!b)return false;angles=b->euler();return true;}
 }host(*this,changed);
 Common::Array<CabinNativeLifeBinding> books;
 if(!_nativeActorLives.enumerate4EB650(5,5,0xffffffffU,p.life.handle.low,true,books,_status))return false;
 for(const auto&binding:books){ResidenceBookcase*target=nullptr;
  for(const auto&book:_residenceBookcases)if(book&&book->ready()&&binding.owner==book.get()&&binding.life==&book->life()){target=book.get();break;}
  if(!target){_status="Residence player contact reached an unbound category5 body";return false;}
  uint32 result=0;if(!resolveOriginalBodyPair(player,target->pairBody(target->previousRoot()),host,result,_status))return false;
 }
 p.pairContact11B0=player.body.pairContact11B0;p.pairLow11B4=player.body.pairLow11B4;p.pairHigh11B8=player.body.pairHigh11B8;return true;
}
} }
