/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "lisanativelegs.h"
#include "engine.h"
#include "lisanative.h"
#include "lisanativechild.h"
#include "lisanativechain.h"
#include "cabinnativemotion.h"
#include "capsulepair.h"
#include "cabinnative.h"
#include "beescenequeries.h"
#include "sourceeuler.h"
#include "render.h"
#include "motionframeevent.h"
#include "common/config-manager.h"
#include <cmath>
namespace Reevengi { namespace HD {
LisaNativeActor::LisaNativeActor(ProbeEngine&e,uint slot,const Common::SharedPtr<const LisaNativeResources>&r):_engine(e),_slot(slot),_resources(r){
 cabinNativeConstructIdentity5F66C0(e._nativeActorSerial,_life);
 // Actual5AEFA0 ->5DFFB0: enemy category4 and source registration level2.
 cabinNativeIdentityBits(_life,0xfffffc9fU,0x80U);_life.handle.high=0xffff0002U;
}
LisaNativeActor::~LisaNativeActor(){retire();}
bool LisaNativeActor::retire(){
 if(_chain&&!_chain->retire())return false;
 for(auto&child:_children)if(child&&!child->retire())return false;
 for(auto&child:_removedChildren)if(child&&!child->retire())return false;
 _legs.reset();_effectProvider15B0.reset();
 //5E0320 releases the actor's retained15A4 bits before its common teardown.
 if(_hitAdmission.word15A4){_hitAdmission.word15A0=0;if(!releaseHitAdmission())return false;}
 if((_life.handle.high>>16)!=0xffffU){
  if(!_engine._nativeActorLives.unregister4EC260(_life,_engine._status))return false;
  _life.handle.high|=0xffff0000U;
 }
 cabinNativeMarkRemovedFlags5356A0(_life);_life.present=false;_created=false;_retired=true;return true;
}

bool LisaNativeActor::valid()const{return !_retired&&_slot<2&&_engine._lisaNative[_slot].get()==this&&_engine._roomMode&&!_engine._customRoom&&_engine._stage==3&&_engine._room==0x14&&_engine._roomCollision;}
bool LisaNativeActor::refuse(LisaActorOperation op){_engine._status=Common::String::format("Lisa operation%u has no live native owner",uint(op));return false;}
LisaBodySceneQueries LisaNativeActor::queries(){return LisaBodySceneQueries(*_engine._roomCollision,_notification,_sphere,_sphereFrames);}
bool LisaNativeActor::queryRoomSoundScale(const Math::Vector3d&camera,const Math::Vector3d&sound,float&scale){return bound()&&queries().soundRoomScale(camera,sound,scale);}
bool LisaNativeActor::sourceLocal(SourceActorWorldState&w){
 for(uint i=0;i<3;++i){w.position[i]=_motion.actor.position.getData()[i];w.scale[i]=_motion.actor.scale.getData()[i];}
 for(uint i=0;i<4;++i)w.quaternion[i]=_motion.actor.rotation.getData()[i];
 return sourceLocalMatrix78DFE0(w,_engine._status);
}
bool LisaNativeActor::sourceWorld(SourceActorWorldState&w){return sourceLocal(w)&&sourceModelWorld7F41D0(w,nullptr,_motion.updateEpoch,&_resources->bounds.main,_engine._status);}
bool LisaNativeActor::publishPlacement(){SourceActorWorldState w;return sourceWorld(w)&&(_legs?_legs->publish(_resources->assets,_motion,w,false,_engine._status):reposeCabinMotionSourceWorld(_resources->assets,_motion,w,_engine._status));}
bool LisaNativeActor::createModel(const Math::Vector3d&p,float yaw,uint clip,uint flags){
 if(!valid()||_created||!_resources||!std::isfinite(yaw)||clip>=_resources->assets.lisaMotions.clips.size()||!_resources->assets.lisaMotions.clips[clip].frames)return false;
 _motion.actor.position=p;_euler=Math::Vector3d(0,yaw,0);
 if(!sourceEuler78D510(kSourceActorConstructorOrder38,_euler,kSourceModernPacked,_motion.actor.rotation,_engine._status))return false;
 SourceActorWorldState w;
 if(!sourceWorld(w)||!initializeCabinMotionRuntimeWithSourceWorld(_resources->assets,-1,_motion.actor,w,0,_motion,_engine._status)||!bindCabinMotionMirrorModel(_resources->assets,_motion,_resources->mirrors.main,_engine._status))return false;
 for(uint id:{1U,8U,13U,26U})if(!appendCabinMotionPartSelector(_motion,id,_engine._status))return false;
 if(!assignCabinMotion(_resources->assets,_motion,clip,0,flags,0,_engine._status))return false;
 // Source constructor profile has no selected-contact notification owner.
 _notification.bound=true;_notification.ownerPresent=false;
 _created=true;
 _life.present=true;_life.flags0C=1;_life.query=0x2f;bool registered=false;
 if(!_engine._nativeActorLives.register4EC3A0(_life,this,_life.handle.low,2,registered,_engine._status)||!registered){
  _created=false;_life.present=false;return false;
 }
 _legs.reset(new LisaNativeLeg1570(_engine,_life,this));
 if(!_resources->legs||!_legs->bind(*_resources->legs,_motion,w,_engine._status)||!modelPass(0)||!initializeLisaGroundState(_body,_life.handle.low,0x2f,p,_euler,kSourceModernPacked,*this,_engine._status))return false;
 _home=p;
 return true;
}
bool LisaNativeActor::initializeSource(uint configuration,uint setting,uint variant,uint persistentId){
 if(!bound() || _constructingSource || _childParentControl.initialized || configuration>3 || setting>2 || persistentId>=CampaignFlags::capacity(2))return false;
 LisaActorState source;source.persistentId=persistentId;_constructingSource=true;
 // Actual7C4570 then535520 constructor flags. The low-level model
 // fixture's flags1 are not the source actor's execution priority/header.
 _life.flags0C=(((_life.flags0C&0xfc0f4ff9U)|0x000f4ff9U)&0xfc01ffffU)|0x00010000U;
 const bool ok=initializeLisaActor(source,0x314,configuration,setting,variant,_motion.actor.position,_euler.y(),this);
 _constructingSource=false;if(!ok)return false;
 _childParentControl=source;_body.queryFlags=_life.query=source.query;
 _body.flags1684=source.flags;importSourceBodyFields();return true;
}
bool LisaNativeActor::advanceSourceLogic(float units){
 if(!bound() || !_childParentControl.initialized || _childParentControl.refused || !std::isfinite(units) || units<0)return false;
 // The84 skeletal tail may have published since the preceding AI call.
 // Read those current fields once, before virtual90 begins writing them.
 importMotion(_childParentControl);importSourceBodyFields();
 const bool ok=advanceLisaActor(_childParentControl,units,this);
 // The last direct writes occur after the floor callback. Keep reached
 // writes even when a later primitive refuses; no model clock runs here.
 const bool published=publishSourceFields(_childParentControl);return ok&&published;
}
bool LisaNativeActor::assign(uint clip,uint frame,uint flags,float blend){
 if(!valid()||!_created||clip>=_resources->assets.lisaMotions.clips.size()||frame>=_resources->assets.lisaMotions.clips[clip].frames)return false;
 return assignCabinMotion(_resources->assets,_motion,clip,frame,flags,blend,_engine._status);
}
bool LisaNativeActor::place(const Math::Vector3d&p,const Math::Vector3d&euler){
 if(!valid()||!_created)return false;auto candidate=_motion;const auto oldEuler=_euler;
 candidate.actor.position=p;
 if(!sourceEuler78D510(kSourceActorConstructorOrder38,euler,kSourceModernPacked,candidate.actor.rotation,_engine._status))return false;
 const auto old=_motion;_motion=candidate;
 if(!publishPlacement()){_motion=old;_euler=oldEuler;return false;}
 _euler=euler;_body.position=p;_body.angles=euler;_home=p;
 if(_childParentControl.initialized)importSourceBodyFields();
 for(auto&c:_children)if(c&&!c->reposition())return false;if(_chain&&!_chain->reposition())return false;return true;
}
bool LisaNativeActor::scriptMotion571E20(LisaActorState&s,uint clip,uint frame,uint flags,uint blend){
 if(!bound())return false;CabinActorMovieFields f;f.queryFF4=_life.query;f.spatialKnown=_life.spatialBindingKnown;f.spatialBound=_life.spatialBound;f.spatialFlags10=_life.spatialFlags10;f.movie1540=_movie1540;f.parameter1500=_parameter1500;
 f.primary1430=s.main;f.action1434=s.action;f.phase1438=s.phase;f.parameter143C=s.subphase;
 if(!scriptCabinActorMotion571E20(_resources->assets,_motion,f,clip,frame,flags,blend,_engine._status))return false;
 _life.query=_body.queryFlags=s.query=f.queryFF4;_life.spatialFlags10=f.spatialFlags10;_movie1540=f.movie1540;_parameter1500=f.parameter1500;s.main=f.primary1430;s.action=f.action1434;s.phase=f.phase1438;s.subphase=f.parameter143C;importMotion(s);return true;
}
bool LisaNativeActor::endMovie571EA0(LisaActorState&s){
 if(!bound())return false;CabinActorMovieFields f;f.queryFF4=_life.query;f.spatialKnown=_life.spatialBindingKnown;f.spatialBound=_life.spatialBound;f.spatialFlags10=_life.spatialFlags10;f.movie1540=_movie1540;f.parameter1500=_parameter1500;
 if(!endCabinActorMovie571EA0(f,_engine._status))return false;
 _life.query=_body.queryFlags=s.query=f.queryFF4;_life.spatialFlags10=f.spatialFlags10;_movie1540=f.movie1540;_parameter1500=f.parameter1500;return true;
}
bool LisaNativeActor::advance(uint32 elapsed,bool *failed){
 if(failed)*failed=false;const auto fail=[&](){if(failed)*failed=true;return false;};
 if(!bound()||!elapsed)return false;
 auto&e=_engine;
 if(e._paused||e._focusPaused||e._gameMenuOpen||e._inventoryOpen||e._boxOpen||e._examineOpen||e._filesOpen||e._mapOpen||!e._dialogPages.empty()||e._saveMenuMode!=ProbeEngine::kSaveMenuNone)return false;
 // Real20 prelude precedes this still-partial681410/model path. The full
 //logic/model scheduler must replace the remaining phase, not call it twice.
 bool entered=false;if(!prepareFrame20(entered))return fail();if(!entered)return false;
 if(_childParentControl.initialized){e._status="Source-initialized Lisa requires the complete20/24/28 scheduler";return fail();}
 resetActorRoute5726E0(_route);
 // Actual5B40A0 starts with5E2A40, even for a dormant/scripted actor.
 // The complete AI owner will consume this same phase, not run it twice.
 LisaActorCall common(kLisaBaseFrame);common.sourceAddress=0x5e2a40;LisaActorReply reply;
 if(_life.query&0x20){
  _units1C=_childParentControl.units=MIN<uint32>(elapsed,100)*.03f;
  if(!prepareBodyRootFrame()||!call(common,_childParentControl,reply))return fail();
  if(!resolveBody())return fail();
 }
 // This partial model owner has no full681410/5B40A0 AI stage yet.
 // Actual5E2E00's virtualDC is462C70 (no-op) for C4246C;5B5890
 // post handling belongs after model stage24, not inside that callback.
 if(!advanceSourceMotion572BC0())return fail();
 if(_chain&&!_chain->advance(MIN<uint32>(elapsed,100)*.001f))return fail();
 if(!(_childParentControl.commonFlags&1)&&!releaseHitAdmission())return fail();return true;
}
bool LisaNativeActor::advanceSourceMotion572BC0(){
 if(!bound()||!modelPass(_units1C))return false;
 class Anchor final:public LisaMotionAnchorHost {
  LisaNativeActor &_actor;LisaGroundState &_body;
 public:
  Anchor(LisaNativeActor&a,LisaGroundState&b):_actor(a),_body(b){}
  bool actorBaseBone(byte id,Math::Vector3d&p,bool&mapped)override{
   mapped=_actor.motion().animationMap[id]!=255;
   return !mapped||_actor.bone(id,mapped,p);
  }
  bool moveAnchor681070(const Math::Vector3d&delta,Common::String&)override{return _actor.moveOwn(_body,delta);}
 }host(*this,_body);
 return finishLisaMotionAnchor572BC0(_common.base,_parameter1500,_flags1440,host,_engine._status);
}
bool LisaNativeActor::modelPass(float units){
 auto&e=_engine;
 auto candidate=_motion;
 if(!beginCabinMotionFrame(candidate,units,e._status)||!maintainCabinMotionFrame(_resources->assets,candidate,e._status))return false;
 //94=5E2E60 tails681C20->7FDEF0: sampling AND8000E0 precede48.
 if(!advanceCabinMotionRegistered94(_resources->assets,candidate,e._status))return false;
 const auto old=_motion;const auto oldHome=_home;const auto oldFlags=_flags1440;_motion=candidate;SourceActorWorldState w;
 const auto fail=[&](){_motion=old;_home=oldHome;_flags1440=oldFlags;return false;};
 //48=572B50:1570 first,then681BA0->7C9430 local BEFORE7FDC00.
 if((_legs&&!_legs->prepareFrame48(_motion,e._status))||!sourceLocal(w)||!blendCabinMotionTransitions(_resources->assets,_motion,e._status))return fail();
 //Actual681BA0 publishes the sampled root home and bit40 before4C.
 _home=_motion.actor.position;_flags1440|=0x40;
 if(!sourceModelWorld7F41D0(w,nullptr,_motion.updateEpoch,&_resources->bounds.main,e._status)||!(_legs?_legs->publish(_resources->assets,_motion,w,true,e._status):(publishCabinMotionSourceWorld(_motion,w,_motion.updateEpoch,e._status)&&publishCabinMotionControllerFrame(_motion,e._status))))return fail();
 _body.position=_motion.actor.position;_body.angles=_euler;
 if(_childParentControl.initialized){importMotion(_childParentControl);importSourceBodyFields();}return true;
}
bool LisaNativeActor::worldJoint(int32 id,bool previous,Math::Matrix4&out){if(!valid()||!_created)return false;bool root=false;return cabinMotionWorldJoint(_motion,previous,id,previous?_motion.snapshotEpoch:_motion.worldEpoch,out,root,_engine._status);}
bool LisaNativeActor::bone(uint16 id,bool&present,Math::Vector3d&out){Math::Matrix4 matrix;if(!worldJoint(id,false,matrix))return false;present=_motion.animationMap[id&255]!=255;out=matrix.getPosition();return true;}
bool LisaNativeActor::segment(const CollisionExtendedQuery&p,const Math::Vector3d&a,const Math::Vector3d&b,bool&hit,Math::Vector3d&point,Math::Vector3d&normal){if(!valid())return false;LisaGroundHit result;result.normal=normal;if(!queries().line(p,a,b,true,result))return false;hit=result.classification!=0;point=hit?result.point:b;normal=result.normal;return true;}
bool LisaNativeActor::sphere(const CollisionExtendedQuery&p,const Math::Vector3d&a,const Math::Vector3d&b,float r,Math::Vector3d&out){return valid()&&queries().sphere(p,a,b,r,out);}
bool LisaNativeActor::floor(const CollisionExtendedQuery&p,const Math::Vector3d&a,const Math::Vector3d&b,LisaGroundHit&out){return valid()&&queries().line(p,a,b,false,out);}
bool LisaNativeActor::defer(uint32 key,const Math::Vector3d&delta){
 if(!bound())return false;
 //Body kernels carry native body keys; resolve the actual current model
 //owner and its source lifetime before touching that actor's10D0 fields.
 for(const auto&target:_engine._lisaNative)if(target&&target->_body.actor==key&&target->bound())return accumulateLisaDisplacement6811C0(target->_displacement10D0,delta,_engine._status);
 _engine._status="Deferred movement has no current native body owner";return false;
}
bool LisaNativeActor::cacheOnlyMove681070(const Math::Vector3d&delta,Common::String&e){
 if(!bound()||!translateCabinMotionCurrentJointCache(_motion,delta,e))return false;
 return !_legs||_legs->translatePhysical(delta,e);
}
bool LisaNativeActor::refreshCenters4741B0(Common::String&e){
 if(!bound()||!sourceEuler78D2B0(kSourceActorConstructorOrder38,_motion.actor.rotation,_euler,e))return false;
 _body.position=_motion.actor.position;_body.angles=_euler;
 bool needsWorld=(_body.root.flags&0x20)!=0;for(const auto&n:_body.auxiliary)needsWorld|=(n.flags&0x20)!=0;
 SourceEulerMatrix world;if(needsWorld){Math::Matrix4 matrix;if(!worldJoint(0,false,matrix))return false;for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)world.words[c*4+r]=matrix(r,c);}
 return cacheLisaBodyCenters4741B0(_body,*this,needsWorld?&world:nullptr,e);
}
bool LisaNativeActor::prepareBodyRootFrame(){
 if(!bound())return false;LisaRootFrameFields state;state.position=_motion.actor.position;state.home10C0=_home;state.previous10B0=_previous10B0;state.displacement10D0=_displacement10D0;state.flags1440=_flags1440;
 if(!prepareLisaRootFields681410(state,*this,_engine._status))return false;
 _motion.actor.position=_body.position=state.position;_home=state.home10C0;_previous10B0=state.previous10B0;_displacement10D0=state.displacement10D0;_flags1440=state.flags1440;
 if(_childParentControl.initialized)importSourceBodyFields();return true;
}
bool LisaNativeActor::move(LisaGroundState&body,const Math::Vector3d&delta){
 if(!valid()||body.actor!=_life.handle.low)return false;
 LisaBodyMoveState state;state.position=_motion.actor.position;state.home10C0=_home;state.flags1440=_flags1440;
 if(!moveLisaBodyCachedWorld(state,delta,false))return false;
 if(state.position==_motion.actor.position)return true;
 if(!translateCabinMotionCurrentJointCache(_motion,delta,_engine._status))return false;
 if(_legs&&!_legs->translatePhysical(delta,_engine._status))return false;
 _motion.actor.position=state.position;_home=state.home10C0;_flags1440=state.flags1440;body.position=state.position;
 if(_childParentControl.initialized)_childParentControl.position=state.position;return true;
}
bool LisaNativeActor::resolveBody(){
 if(!valid()||!_created||!advanceYawnBodyDimensions(_dimensions))return false;_body.position=_motion.actor.position;_body.angles=_euler;_body.root.radius=_dimensions.radius;_body.root.lower=_dimensions.offset;
 // Source681070 changes CURRENT physical nodes before5E2E60 snapshots
 // previous points. The following model pass publishes the moved root once.
 const bool resolved=resolveLisaBodySkipOwner(_body,*this,_engine._status);
 if(_childParentControl.initialized)importSourceBodyFields();if(!resolved)return false;
 bool present=false;Math::Vector3d point;return bone(_body.root.bone,present,point)&&sourceLisaGroundCenter(_body,_body.root,present,point,_body.root.storedCenter,_engine._status);
}
void LisaNativeActor::draw(Graphics::Surface&screen,const RoomProjection&projection,Common::Array<float>&depth,const ActorFlash&flash){
 if(!bound()||!_visible||!_motion.published)return;const auto&p=*_motion.published;const auto&m=_resources->assets.lisa;
 drawPlayer(screen,m.mesh,projection,Math::Vector3d(),0,depth,_engine._showTextures?&m.materials:nullptr,_engine._showTextures?&m.textures:nullptr,&p.worldVertices,&flash,&p.worldNormals);
 if(_chain)_chain->draw(screen,projection,depth,flash);
 for(auto&c:_children)if(c)c->draw(screen,projection,depth,flash);
}
void LisaNativeActor::importMotion(LisaActorState&s)const{
 const auto&c=_motion.controller;s.motionA=c.motion;s.motionB=c.secondary;
 s.motionFrame=c.frame;s.motionDuration=c.end;s.motionFlags=c.flags;s.motionSpeed=c.speed;s.blendWeight=c.weight;
}
void LisaNativeActor::importSourceBodyFields(){
 auto&s=_childParentControl;s.position=_motion.actor.position;s.yaw=_euler.y();
 s.flags=_body.flags1684;s.query=_life.query;
 s.bodyFlags111E=_body.root.flags;s.bodyHeight1104=_body.root.offset.y();
 s.bodySpeed1108=_body.root.offset.z();s.bodyFall1118=_body.root.height;
}
bool LisaNativeActor::publishSourceFields(LisaActorState&s){
 // Diagnostic callers may supply detached states. Only the initialized
 // canonical actor owns these live fields; construction imports them first.
 if(&s!=&_childParentControl || !s.initialized)return true;
 if(!std::isfinite(s.motionSpeed) || !std::isfinite(s.bodyHeight1104) || !std::isfinite(s.bodySpeed1108) || !std::isfinite(s.bodyFall1118) ||
    !std::isfinite(s.position.x()) || !std::isfinite(s.position.y()) || !std::isfinite(s.position.z())){_engine._status="Lisa source field publication is nonfinite";return false;}
 // Direct1010/100C writes affect the wrapper.487290/487C40 retain
 // ownership of propagation into model slots; do not synchronize early.
 _motion.controller.speed=s.motionSpeed;_motion.controller.weight=s.blendWeight;
 _motion.actor.position=_body.position=s.position;_body.flags1684=s.flags;
 _body.root.flags=s.bodyFlags111E;_body.root.offset.y()=s.bodyHeight1104;
 _body.root.offset.z()=s.bodySpeed1108;_body.root.height=s.bodyFall1118;return true;
}
bool LisaNativeActor::releaseHitAdmission(){
 auto&manager=_engine._nativeHitAdmission;if(!manager.bound)return false;
 if(!manager.present){_hitAdmission=LisaHitAdmissionFields();return true;}
 const uint changed=_hitAdmission.word15A4^_hitAdmission.word15A0;
 _hitAdmission.word15A4&=~changed;manager.wordC0D0&=~changed;return true;
}
bool LisaNativeActor::publishCaptureLink(){return bound()&&_engine.publishNativeCapture(_captureFields,_life);}
bool LisaNativeActor::bound()const{return valid()&&_created&&_life.present&&_engine._nativeActorLives.resolve4EC610(_life.handle).owner==this;}
bool LisaNativeActor::queueDirectDamage(const PlayerDirectDamagePacket&p,CampaignRandom&){
 if(!bound()||p.attackerLow!=_life.handle.low||p.attackerHigh!=_life.handle.high)return false;
 auto&player=_engine._nativePlayer;if(p.targetLow!=player.life.handle.low||p.targetHigh!=player.life.handle.high)return false;
 LisaNativePlayerPacket packet;packet.family=3;packet.target=player.life.handle;packet.direct=p;_playerMessages.push_back(packet);++player.queuedDirect;return true;
}
bool LisaNativeActor::reaction(const PlayerContactReaction&r,CampaignRandom&){
 if(!bound()||!validDamageReaction(r.reaction))return false;
 const uint motion=damageMotion(r.reaction);if(motion>=_engine._motions.size()||!_engine._motions[motion].frames)return false;
 auto&player=_engine._nativePlayer;LisaNativePlayerPacket p;p.family=4;p.target=player.life.handle;p.contact.hit=r;p.contact.attackerLow=_life.handle.low;p.contact.attackerHigh=_life.handle.high;
 _playerMessages.push_back(p);++player.queuedContact;return true;
}
bool LisaNativeActor::relativeHeading680FF0(const PlayerDirectDamageState&t,const Math::Vector3d&p,float&heading){
 if(!bound()||t.identityLow!=_engine._nativePlayer.life.handle.low||t.identityHigh!=_engine._nativePlayer.life.handle.high)return false;
 heading=atan2f(p.x()-_engine._playerPosition.x(),p.z()-_engine._playerPosition.z())-_engine._playerYaw;
 while(heading>float(M_PI))heading-=2*float(M_PI);while(heading<-float(M_PI))heading+=2*float(M_PI);return std::isfinite(heading);
}
bool LisaNativeActor::hitVisual5B4EA0(const PlayerDirectDamageState&t,const Math::Vector3d&p){
 if(!bound()||_resources->assets.sourceLisaEffect.empty()||t.identityLow!=_engine._nativePlayer.life.handle.low||t.identityHigh!=_engine._nativePlayer.life.handle.high)return false;
 HitEffect request;request.target=_engine._nativePlayer.life.handle;request.point=p;_hitEffects.push_back(request);return true; //Real resource/request owner; EFL presentation remains separate.
}
bool LisaNativeActor::queuePlayerHit(const Math::Vector3d&p,uint kind){
 if(!bound())return false;CabinChildActorView view;if(!_engine.nativePlayerView(view))return false;
 PlayerDirectDamageState target;target.bound=true;target.present=view.present;target.identityLow=_engine._nativePlayer.life.handle.low;target.identityHigh=_engine._nativePlayer.life.handle.high;target.health=_engine._progress.health;
 PlayerDirectDamageOwner sender;sender.bound=true;sender.attackerLow=_life.handle.low;sender.attackerHigh=_life.handle.high;
 LisaPlayerHitRequest request;request.room=0x314;request.configuration=_childParentControl.configuration;request.damage=_childParentControl.attackDamage;request.kind=kind;request.point=p;
 bool published=false;return queueLisaCabinPlayerHit(request,target,sender,_hitAdmission,_engine._nativeHitAdmission,_engine._campaignRandom,*this,published,_engine._status);
}
bool LisaNativeActor::call(const LisaActorCall&r,LisaActorState&s,LisaActorReply&o){
 if(!valid()||!_created)return false;
 // Original AI and these primitives access the same actor fields. Publish
 // pending direct writes BEFORE a completion/assignment can import them.
 if(!publishSourceFields(s))return false;
 switch(r.operation){
 case kLisaResourcePreflight:
  // Constructor admission is a distinct entered owner. A bare model or
  // a fully constructed actor does not grant the still-incomplete room/AI scheduler.
  if(!_constructingSource || r.sourceAddress!=0x5b3390 || !_resources || !_resources->assets.loaded || !_legs || !_motion.published || _resources->assets.sourceLisaEffect.empty())return refuse(r.operation);
  for(const auto &child:_children)if(child)return false;
  if(_chain)return false;
  return _engine._sound!=nullptr;
 case kLisaEffectInitialize:
  if(!_constructingSource || r.sourceAddress!=0x5b3390 || _resources->assets.sourceLisaEffect.empty())return false;
  //5B374E first binds family19 sound through753BB0, then47E2D0.
  {Common::Array<uint> noCues;if(!_engine._sound || !_engine._sound->prepareLisaAudio(noCues,_engine._status))return false;}
  //47E2D0 replaces its retained resource reference at15B0. This is the
  //actual loaded em0a EFL provider, not an effect-instance/1610 handle.
  _effectProvider15B0=_resources;return true;
 case kLisaBaseInitialize:{
  if(r.sourceAddress!=0x5e2670)return false;
  //5E2670 binds model channel0 at frame10, updates current world/bounds,
  // then virtualE0=5E1C90. This reuses the actual allocated native model;
  // it never constructs/registers another parent or substitutes a pose.
  CabinNativeMotionHost model(_resources->assets,_motion,_engine._status);MotionControllerBinding binding;binding.channel=0;binding.motion=0;binding.start=10;binding.speed=1;binding.options=0;binding.main=true;
  if(!model.bind(_motion.model,binding)||!publishPlacement()||!releaseHitAdmission())return false;
  s.position=_motion.actor.position;s.yaw=_euler.y();s.bodyFlags111E=_body.root.flags;return true;
 }
 case kLisaBaseFrame:{
  if(r.sourceAddress!=0x5e2a40)return false;
  if(!sourceEuler78D2B0(kSourceActorConstructorOrder38,_motion.actor.rotation,_euler,_engine._status))return false;
  _body.angles=_euler;
  class Host final:public LisaBodyCommonHost {LisaNativeActor&_actor;public:explicit Host(LisaNativeActor&a):_actor(a){}
   bool actorBaseBone(byte id,Math::Vector3d&p,bool&present)override{return _actor.bone(id,present,p);}
   bool playerPosition(bool&present,Math::Vector3d&p)override{CabinChildActorView player;if(!_actor._engine.nativePlayerView(player))return false;present=player.present;p=player.position;return true;}
  }host(*this);
  _common.position=_motion.actor.position;_common.units=s.units;
  if(!advanceLisaBodyCommonFrame(_common,host,_engine._status))return false;
  // Main5B40A0 clears its per-frame admission bits before child callbacks.
  _hitAdmission.word15A0=0;s.position=_motion.actor.position;s.yaw=_euler.y();importMotion(s);return true;
 }
 case kLisaBodyPublish:
  if(r.sourceAddress!=0x5e2d70||!bound())return refuse(r.operation);
  return _engine.postNativeLisaBody5E2D70(*this);
 case kLisaChainInitialize:
  if(r.sourceAddress!=0x694390||r.a!=22||_chain)return false;
  _chain.reset(new LisaNativeChain(*this));if(!_chain->bind(r.a)){_chain.reset();return false;}_chain1738=_chain->life().handle;o.target.actor=_chain.get();return true;
 case kLisaTargetCapsule:{
  if(r.sourceAddress!=0x5b3cc0)return false;LisaTargetView target;if(!resolveTarget(r.actor,target)||!target.actor)return false;
  // Ordinary69FA64 player body: zero horizontal offset, animation-ID1.
  //5B3CC0's final Y is lower1114 + actorY; the attack overwrites it with
  //the actual player's feet when constructing its vertical160 capsule.
  if(!_engine._nativePlayer.rootBone111C || _engine._playerScript)return refuse(r.operation);
  if(!targetBonePoint(r.actor,_engine._nativePlayer.rootBone111C,o.p))return false;
  o.p.y()=target.position.y()+_engine._nativePlayer.radius1114;return true;
 }
 case kLisaCapsuleSweep:{
  if(r.sourceAddress!=0x46d7d0)return false;SourceContactCapsule target,bone;target.start=r.p;target.end=r.q;target.radius=r.x;bone.start=r.r;bone.end=r.s;bone.radius=r.y;return sourceCapsulePairContact(target,bone,o.value);
 }
 case kLisaHitAdmission:
  if(r.sourceAddress!=0x5e2c30)return false;return admitLisaPlayerHit(_hitAdmission,_engine._nativeHitAdmission,r.a,r.b,o.value);
 case kLisaPlayerHit:{
  if(r.sourceAddress!=0x474aa0)return false;LisaTargetView view;CabinNativeHandle identity;if(!resolveTarget(r.actor,view,&identity)||!view.actor)return false;
  PlayerDirectDamageState target;target.bound=target.present=true;target.identityLow=identity.low;target.identityHigh=identity.high;target.health=view.health;
  PlayerDirectDamageOwner sender;sender.bound=bound();sender.attackerLow=_life.handle.low;sender.attackerHigh=_life.handle.high;
  // The main decision kernel has already scaled damage and admitted the
  //shared mask. Never repeat either producer before actual474AA0 publication.
  return requestPlayerDirectDamage(target,int32(r.a),r.b,r.c,sender,_engine._campaignRandom,*this,o.value);
 }
 case kLisaPlayerReaction:{
  if(r.sourceAddress!=0x475380)return false;LisaTargetView target;CabinNativeHandle identity;if(!resolveTarget(r.actor,target,&identity)||!target.actor||identity.low!=_engine._nativePlayer.life.handle.low||identity.high!=_engine._nativePlayer.life.handle.high)return false;
  PlayerContactReaction hit;hit.reaction=r.a;hit.flags=r.b;hit.parameter=r.x;hit.vector=r.p;hit.secondary=r.y;return reaction(hit,_engine._campaignRandom);
 }
 case kLisaPlayer:return currentPlayerTarget(o.target);
 case kLisaPlayerAction:{
  if(r.sourceAddress!=0x69d990)return false;
  const auto&player=_engine._nativePlayer;const auto live=_engine._nativeActorLives.resolve4EC610(player.life.handle);
  if(live.owner!=&_engine||live.life!=&player.life||!live.life->present||!player.playerState1A40Known)return false;
  if(r.actor){bool current=false;for(const auto&ref:_engine._nativePlayerReferences)if(ref.get()==r.actor){const auto owner=_engine._nativeActorLives.resolve4EC610(ref->identity);current=owner.life==&player.life&&owner.owner==&_engine;break;}if(!current)return false;}
  // No reconstruction, motion assignment, input polling or actor creation.
  o.a=player.playerState1A40;return true;
 }
 case kLisaPlayerEquipment:{
  //4FB600 reads character1580, NOT equipped gear. Use the actual current
  //player constructor field even in script/pain/capture, without inventing
  //a normal pose/view merely to read it. Resolve the owned identity first.
  if(r.sourceAddress!=0x4fb600||!r.actor)return false;
  for(const auto&ref:_engine._nativePlayerReferences)if(ref.get()==r.actor){
   const auto binding=_engine._nativeActorLives.resolve4EC610(ref->identity);
   if(binding.life!=&_engine._nativePlayer.life||binding.owner!=&_engine||!binding.life->present)return false;
   o.a=_engine._nativePlayer.character1580;o.value=o.a!=0;return true;
  }
  return false;
 }
 case kLisaResolveTarget:return resolveTarget(r.actor,o.target);
 case kLisaRouteTarget:{
  if(r.sourceAddress!=0x4f0110)return refuse(r.operation);
  LisaTargetView target;if(!resolveTarget(r.actor,target))return false;
  if(!target.actor){o.p=s.path;return true;}
  RouteActorRegistry actors;if(!_engine._cabinNative||!_engine._cabinNative->routeActors(actors))return false;
  // This manager's2C/30 are NOT the campaign's2C pause/global words.
  auto filter=_engine._nativeRouteManager;filter.limited|=(_body.root.flags&0x80)!=0;
  BeeSceneQueries query(0x314,filter,_engine._roomCollision->lineScene,_body.profile,_notification,actors,sourceCollisionLineConfig());
  auto route=_route;Math::Vector3d waypoint;
  if(!query.prediction(_engine._roomRoutes,s.position,target.position,route,waypoint))return false;
  _route=route;s.actorFlags1578=route.flags;o.p=waypoint;return true;
 }
 case kLisaChildCommand:
  if(r.a>=5||!_children[r.a])return false;_childParentControl=s;return _children[r.a]->command(r);
 case kLisaPartsInitialize:if(r.sourceAddress!=0x5e1c90)return false;return releaseHitAdmission();
 case kLisaChildrenInitialize:
  if(r.sourceAddress!=0x5b59d0||r.a>=5)return false;
  _childParentControl=s;
  if(!createChildModel(r.a,s.setting,s.variant,s.commonFlags))return false;
  o.value=true;return true;
 case kLisaActorLifetime:
  if(r.sourceAddress!=0x5b40a0||r.a>=5)return false;
  o.a=_children[r.a]?_children[r.a]->life().flags0C:0;return true;
 case kLisaRandomWord:o.a=_engine._campaignRandom.next();return true;
 case kLisaCurrentCut:o.a=_engine._cameraIndex;return true;
 case kLisaSetYaw:{
  if(r.sourceAddress!=0x78df50)return false;Math::Vector4d q;Math::Vector3d angles;
  if(!sourceYaw78DF50(kSourceActorConstructorOrder38,_motion.actor.rotation,r.x,kSourceModernPacked,q,_engine._status)||!sourceEuler78D2B0(kSourceActorConstructorOrder38,q,angles,_engine._status))return false;
  //78DF50 writes physical quaternion50 only. Current/previous bone and
  //world caches remain owned by their later original model frame.
  _motion.actor.rotation=q;_euler=_body.angles=angles;s.yaw=r.x;return true;
 }
 case kLisaSetQuery:if(r.actor&&r.actor!=this){if(_chain&&r.actor==_chain.get())return _chain->setQuery(r.a,r.b);return false;}if(r.b)s.query|=r.a;else s.query&=~r.a;_body.queryFlags=s.query;_life.query=s.query;_visible=(s.query&0x12)==0x12;return true;
 case kLisaMotionAssign:if(!assign(r.a,r.b,r.c,float(r.d)))return false;importMotion(s);return true;
 case kLisaMotionTick:{
  o.value=false;if(_motion.controller.motion!=r.a){if(!assign(r.a,0,r.b,float(r.c)))return false;importMotion(s);return true;}
  uint result;if(!queryCabinMotionCompletion(_motion,result,_engine._status))return false;o.value=result!=0;importMotion(s);return true;}
 case kLisaMotionBlend:if(!blendCabinMotion(_resources->assets,_motion,r.a,r.b,r.c,r.d,float(r.e),byte(r.f),_engine._status))return false;importMotion(s);return true;
 case kLisaMotionAdvance:{uint result;if(!queryCabinMotionCompletion(_motion,result,_engine._status))return false;o.value=result!=0;importMotion(s);return true;}
 case kLisaCommonScriptMotion:{
  if(r.sourceAddress!=0x4fb250)return false;
  // Inherited1540==0 is a proved RET.1540==1 tail-calls5027A0,
  //which synchronizes487290 on this SAME model, never another clock.
  if(_movie1540==1){uint result;if(!queryCabinMotionCompletion(_motion,result,_engine._status))return false;o.value=result!=0;importMotion(s);}return true;
 }
 case kLisaChannelMotion:if(r.a>=2)return false;o.a=_motion.model.slots[r.a].id;return true;
 case kLisaBonePrevious:if(r.actor&&r.actor!=this)return false;o.p=cabinMotionPreviousPartPoint(_motion,r.a);return true;
 case kLisaBoneCurrent:{if(r.actor&&r.actor!=this)return targetBonePoint(r.actor,uint16(r.a),o.p);Math::Matrix4 matrix;if(!worldJoint(int32(r.a),false,matrix))return false;o.p=matrix.getPosition();return true;}
 case kLisaMotionWindow:o.value=cachedMotionSignalFlags(_motion.signals,r.a);return true;
 case kLisaMotionMarker:o.value=motionSignalFlags(_motion.signals,byte(r.a))!=0;return true;
 case kLisaMotionEdge:return crossedControllerMotionFrame(_motion.controller,&_motion.model,r.a,o.value);
 case kLisaHeightBand:{int32 a,b;if(!sourceLisaHeightBand(r.p,a)||!sourceLisaHeightBand(r.q,b))return false;o.a=uint32(a);o.b=uint32(b);return true;}
 case kLisaAreaContains:return sourceLisaArea(r.a,r.p,o.value);
 case kLisaFloorHeight:{Math::Vector3d normal;return queries().floorHeight(_body.profile,_body.floorReach,r.p,o.x,normal);}
 case kLisaTypedLine:{if(r.a!=0x11c0)return false;LisaGroundHit hit;if(!queries().line(_body.profile,r.p,r.q,false,hit))return false;o.value=hit.classification!=0;o.a=hit.category;o.p=hit.point;o.q=hit.normal;return true;}
 case kLisaCollisionRefresh:return refreshLisaBodyDimensions(_dimensions,r.x,r.y,int32(r.a));
 case kLisaApplyCollision:if(r.sourceAddress!=0x5b3390)return refuse(r.operation);if(r.a!=1||r.b!=0x200||r.c!=1||r.d!=1)return false;_body.profile=sourceLisaInitializedBodyProfile();return true;
 case kLisaCurveBegin:case kLisaCurveAppend:case kLisaCurveSample:case kLisaCurveValue:return dispatchLisaCurveCall(_curves,r,o,_engine._status);
 default:return refuse(r.operation);
 }
}
} }
