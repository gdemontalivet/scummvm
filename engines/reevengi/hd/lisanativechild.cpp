/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "lisanative.h"
#include "lisanativechild.h"
#include "sourceeuler.h"
#include "render.h"
#include "cabinchildsweeps.h"
#include <cmath>
namespace Reevengi { namespace HD {
LisaNativeChild::LisaNativeChild(LisaNativeActor&p,uint i):_parent(p),_index(i),_model(p._resources->assets,_motion,p._engine._status){
 cabinNativeConstructIdentity5F66C0(p._engine._nativeActorSerial,_life);
 cabinNativeIdentityBits(_life,0xfffffc9fU,0x80U);_life.handle.high=0xffff0002U;
}
LisaNativeChild::~LisaNativeChild(){retire();}
bool LisaNativeChild::publishCaptureLink(){return _alive&&_parent.bound()&&_parent._engine.publishNativeCapture(_captureFields,_life);}
bool LisaNativeChild::retire(){
 if((_life.handle.high>>16)!=0xffffU){
  if(!_parent._engine._nativeActorLives.unregister4EC260(_life,_parent._engine._status))return false;
  _life.handle.high|=0xffff0000U;
 }
 cabinNativeMarkRemovedFlags5356A0(_life);_life.present=false;_alive=_published=false;_retired=true;return true;
}
void LisaNativeChild::importModel(){_control.motion=_motion.controller;_control.model=_motion.model;}
void LisaNativeChild::exportModel(const CabinChildControl&s){_motion.controller=s.motion;_motion.model=s.model;for(uint i=0;i<3;++i)_motion.signals.markers[i]=s.motion.markers[i];}
bool LisaNativeChild::create(){
 if(_retired||_index>=5||!_parent.valid()||_alive)return false;auto&e=_parent._engine;const auto&r=*_parent._resources;
 _world.orderAndFlags=kSourceActorConstructorOrder38;
 if(!sourceLocalMatrix78DFE0(_world,e._status)||!sourceModelWorld7F41D0(_world,nullptr,0,&r.bounds.child,e._status))return false;
 SceneActorTransform local;
 if(!initializeCabinMotionRuntimeWithSourceWorld(r.assets,int(_index),local,_world,0,_motion,e._status)||!bindCabinMotionMirrorModel(r.assets,_motion,r.mirrors.child,e._status))return false;
 _control.presentation.index=_index;_control.presentation.local.eulerOrder=kSourceActorConstructorOrder38;
 _control.parentIdentity=_parent._life.token();_control.query=0x2f;
 _life.present=true;_life.flags0C=1;_life.query=_control.query;bool registered=false;
 if(!e._nativeActorLives.register4EC3A0(_life,this,_life.handle.low,2,registered,e._status)||!registered){_life.present=false;return false;}
 if(!initializeCabinChild(_control,e._campaignRandom,*this))return false;
 exportModel(_control);_alive=!_control.destroyed;
 //5F6910's completed initializer and the actual child execution group16.
 _life.flags0C|=0xc00U|(16U<<3);_life.query=_control.query;return _alive;
}
bool LisaNativeChild::setEuler78D510(CabinChildLocalTransform&local,const Math::Vector3d&euler){Math::Vector4d q;if(!sourceEuler78D510(local.eulerOrder,euler,kSourceModernPacked,q,_parent._engine._status))return false;memcpy(local.quaternion,q.getData(),16);return true;}
bool LisaNativeChild::parent5E24F0(uint64 token,CabinChildActorView&out){
 out=CabinChildActorView();CabinNativeHandle handle;handle.low=uint32(token);handle.high=uint32(token>>32);
 const auto binding=_parent._engine._nativeActorLives.resolve4EC610(handle);
 if(!binding.life)return true; //Confirmed absent/stale source handle, not an unbound manager.
 if(binding.owner!=&_parent||binding.life!=&_parent._life)return false;
 if(!_parent.valid()||!_parent._created)return false;const auto&s=_parent._childParentControl;
 out.present=true;out.identity=_parent._life.token();out.position=_parent.position();out.query=_parent._life.query;
 // Native Cabin steering bypasses the unbound parent physical-pair pass.
 // Its attached, scripted children still need their scale/presentation update.
 // This view does not enable the parent model's source20 dispatcher.
 if(_parent._engine._cabinEncounter && _parent._engine._cabinEncounter->live)out.query|=0x20;
 out.flags1444=s.commonFlags;out.flags1448=s.variant;out.setting144C=s.setting;return true;
}
bool LisaNativeChild::parentJoint50(const CabinChildActorView&p,int32 id,Math::Vector3d&out){if(!p.present||p.identity!=_control.parentIdentity)return false;Math::Matrix4 m;if(!_parent.worldJoint(id,false,m))return false;out=m.getPosition();return true;}
bool LisaNativeChild::currentJoint(int32 id,Math::Vector3d&out){if(!_parent.valid()||!_motion.bound)return false;Math::Matrix4 m;bool fallback=false;if(!cabinMotionWorldJoint(_motion,false,id,_motion.worldEpoch,m,fallback,_parent._engine._status))return false;out=m.getPosition();return true;}
bool LisaNativeChild::childJoint50(const CabinChildControl&,int32 id,Math::Vector3d&out){return currentJoint(id,out);}
bool LisaNativeChild::bindResources5B60A0(CabinChildControl&s,uint profile){if(profile!=_index||_motion.child!=int(profile)||!_motion.bound||_motion.refresh.channelCount!=2)return false;s.modelBound=s.signalsBound=true;s.modelChannelCount=2;s.motion=_motion.controller;s.model=_motion.model;s.motion.signalsBound=true;return true;}
bool LisaNativeChild::initializeCommon5E2670(CabinChildControl&s){
 MotionControllerBinding b;b.channel=0;b.motion=0;b.start=10;b.speed=1;b.options=0;b.main=true;if(!_model.bind(s.model,b))return false;
 for(uint id=0;id<16;++id)if(!appendCabinMotionPartSelector(_motion,id,_parent._engine._status))return false;
 return true;
}
bool LisaNativeChild::attach47F4E0(CabinChildControl&,const CabinChildActorView&p,uint id){if(!p.present||p.identity!=_control.parentIdentity||id!=cabinChildAttachmentProfile(_index).animationId)return false;_selector=id;_attached=true;_world.parentToken=_parent._life.handle.low;_world.parentSelector=int32(id);return true;}
bool LisaNativeChild::destroyVirtual3C(CabinChildControl&){return retire();}
bool LisaNativeChild::prepareCommonFrame5E2A40(CabinChildControl&s){
 class Common final:public LisaBodyCommonHost{LisaNativeChild&_child;public:explicit Common(LisaNativeChild&c):_child(c){}
  bool actorBaseBone(byte id,Math::Vector3d&p,bool&present)override{present=_child._motion.animationMap[id]!=255;return !present||_child.currentJoint(id,p);}
  bool playerPosition(bool&present,Math::Vector3d&p)override{present=_child._parent._engine._roomMode;p=_child._parent._engine._playerPosition;return _child._parent.valid();}
 }host(*this);
 _common.position=_motion.actor.position;_common.units=s.model.units;return advanceLisaBodyCommonFrame(_common,host,_parent._engine._status);
}
bool LisaNativeChild::player5E2590(CabinChildActorView&out){return _parent._engine.nativePlayerView(out);}
bool LisaNativeChild::parentTarget5B39B0(const CabinChildActorView&parent,CabinChildActorView&out){
 out=CabinChildActorView();if(parent.identity!=_control.parentIdentity)return false;
 if(!_parent._childParentControl.secondary)return true;
 LisaTargetView target;CabinNativeHandle identity;
 if(!_parent.resolveTarget(_parent._childParentControl.secondary,target,&identity))return false;
 if(!target.actor)return true;
 if(!player5E2590(out)||!out.present||out.identity!=identity.token())return false;
 return true;
}
bool LisaNativeChild::boneContact5E0FB0(const CabinChildControl&,const CabinChildActorView&target,uint id,float radius,bool&hit){
 auto&e=_parent._engine;CabinChildActorView current;if(!e.nativePlayerView(current))return false;
 if(!current.present||current.identity!=target.identity){hit=false;return true;}
 if(id>=256||_motion.animationMap[id]==255){hit=false;return true;}
 const uint physical=_motion.animationMap[id];const auto&bones=_parent._resources->assets.childModel.bones;
 if(physical+1>=bones.size()){hit=false;return true;}
 const uint next=bones[physical+1].animationId;
 CabinChildBoneSweeps query;query.currentAndPreviousPosesBound=_motion.published&&_motion.previous;
 query.previousA=cabinMotionPreviousPartPoint(_motion,id);query.previousB=cabinMotionPreviousPartPoint(_motion,next);
 if(!_motion.published||physical+1>=_motion.published->worldJoints.size()||!currentJoint(id,query.currentA))return false;
 query.currentB=_motion.published->worldJoints[physical+1].getPosition();
 query.targetPosition=e._playerPosition;query.targetRadius1114=e._nativePlayer.radius1114;query.targetHeight1118=e._nativePlayer.height1118;query.sourceRadius=radius;
 uint tested=0;return testCabinChildBoneSweeps(query,hit,tested);
}
bool LisaNativeChild::playerHit5AF660(const CabinChildActorView&parent,const CabinChildActorView&target,const Math::Vector3d&p,uint kind){
 auto&e=_parent._engine;
 if(parent.identity!=_parent._life.token()||target.identity!=e._nativePlayer.life.token())return false;
 return _parent.queuePlayerHit(p,kind);
}
bool LisaNativeChild::command(const LisaActorCall&r){
 if(!_alive||!_parent.valid())return false;auto&s=_control;
 switch(r.sourceAddress){
 case 0x5b5b20:s.primary=1;s.action=1;s.phase=s.parameter=0;return true;
 case 0x5b5bc0:s.primary=1;s.action=0;s.phase=s.parameter=0;return true;
 case 0x5b5b30:return retargetCabinChildScale(s,_parent._engine._campaignRandom);
 case 0x5b5bd0:if(!std::isfinite(r.x)||!std::isfinite(r.y))return false;s.scaleFlags&=~byte(1);s.scaleTarget=r.x;s.scaleFrom=s.presentation.scaleY;s.scaleElapsed=0;s.scaleDuration=r.y;return true;
 default:return false;
 }
}
bool LisaNativeChild::otherHit5AF8F0(const CabinChildActorView&,const CabinChildActorView&,const Math::Vector3d&){_parent._engine._status="Lisa child other-actor damage owner is unbound";return false;}
bool LisaNativeChild::actorSound4E0E20(const CabinChildControl&s,uint cue,int32 joint){
 if(s.family1460!=9||!_parent.valid()||!_parent._engine._sound)return false;Math::Vector3d point;if(!currentJoint(joint,point))return false;bool miss=false;return _parent._engine._sound->lisaChildCue(cue,point,miss);
}
bool LisaNativeChild::finishSounds572BC0(CabinChildControl&s){
 auto&e=_parent._engine;const auto&r=*_parent._resources;exportModel(s);
 const auto&local=s.presentation.local;
 for(uint i=0;i<3;++i){_motion.actor.position.getData()[i]=local.position[i];_motion.actor.scale.getData()[i]=local.scale[i];}
 for(uint i=0;i<4;++i)_motion.actor.rotation.getData()[i]=local.quaternion[i];
 if(!beginCabinMotionFrame(_motion,s.model.units,e._status)||!maintainCabinMotionFrame(r.assets,_motion,e._status)||!advanceCabinMotionRegistered94(r.assets,_motion,e._status)||!blendCabinMotionTransitions(r.assets,_motion,e._status))return false;
 for(uint i=0;i<3;++i){_world.position[i]=_motion.actor.position.getData()[i];_world.scale[i]=_motion.actor.scale.getData()[i];}
 for(uint i=0;i<4;++i)_world.quaternion[i]=_motion.actor.rotation.getData()[i];
 CabinParentPoseFrame frame;if(!_attached||!cabinMotionParentFrame(_parent._motion,_parent._motion.worldEpoch,frame,e._status))return false;
 CabinPoseWorldMatrixOwner lookup(frame,frame.epoch);SourceWorldParent parent;parent.token=_parent._life.handle.low;parent.flags0c=_parent._life.flags0C;parent.worldAndHierarchyComplete=true;parent.epoch=frame.epoch;parent.root=frame.root;parent.matrixOwner=&lookup;
 if(!sourceLocalMatrix78DFE0(_world,e._status)||!sourceModelWorld7F41D0(_world,&parent,frame.epoch,&r.bounds.child,e._status)||!publishCabinMotionSourceWorld(_motion,_world,_motion.updateEpoch,e._status)||!publishCabinMotionControllerFrame(_motion,e._status))return false;
 s.motion=_motion.controller;s.model=_motion.model;_published=true;return true;
}
bool LisaNativeChild::advance(float units){
 if(!_alive||(_life.stateLow3()!=1&&_life.stateLow3()!=2)||!_parent.valid())return false;importModel();
 if(!updateCabinChildFrame(_control,_parent._engine._campaignRandom,units,*this)||!dispatchCabinChildMarkerSounds(_control,*this))return false;
 exportModel(_control);_life.query=_control.query;return true;
}
bool LisaNativeChild::reposition(){
 if(!_parent.valid()||!_published)return !_published;CabinParentPoseFrame frame;auto&e=_parent._engine;
 if(!cabinMotionParentFrame(_parent._motion,_parent._motion.worldEpoch,frame,e._status))return false;
 CabinPoseWorldMatrixOwner lookup(frame,frame.epoch);SourceWorldParent p;p.token=_parent._life.handle.low;p.flags0c=_parent._life.flags0C;p.worldAndHierarchyComplete=true;p.epoch=frame.epoch;p.root=frame.root;p.matrixOwner=&lookup;
 return sourceLocalMatrix78DFE0(_world,e._status)&&sourceModelWorld7F41D0(_world,&p,frame.epoch,&_parent._resources->bounds.child,e._status)&&reposeCabinMotionSourceWorld(_parent._resources->assets,_motion,_world,e._status);
}
void LisaNativeChild::draw(Graphics::Surface&screen,const RoomProjection&projection,Common::Array<float>&depth,const ActorFlash&flash){
 if(!_parent.valid()||!_alive||(_life.stateLow3()!=1&&_life.stateLow3()!=2)||!_published||!(_control.query&2))return;const auto&p=*_motion.published;const auto&m=_parent._resources->assets.childModel;
 drawPlayer(screen,m.mesh,projection,Math::Vector3d(),0,depth,_parent._engine._showTextures?&m.materials:nullptr,_parent._engine._showTextures?&m.textures:nullptr,&p.worldVertices,&flash,&p.worldNormals);
}
bool LisaNativeChild::scriptedModel5027A0(CabinChildControl&s){
 //The common dispatcher stages this actor's controller before committing it.
 if(!_alive||!_parent.valid()||s.parentIdentity!=_control.parentIdentity)return false;
 uint ignored;if(!queryMotionCompletion(s.motion,&s.model,ignored))return false;
 exportModel(s);return true;
}
bool LisaNativeChild::scriptMotion571E20(uint clip,uint frame,uint flags,uint blend){
 if(!_alive||!_parent.valid())return false;CabinActorMovieFields f;f.queryFF4=_control.query;f.spatialKnown=_life.spatialBindingKnown;f.spatialBound=_life.spatialBound;f.spatialFlags10=_life.spatialFlags10;f.movie1540=_control.scripted1540;f.parameter1500=_control.parameter1500;
 f.primary1430=_control.primary;f.action1434=_control.action;f.phase1438=_control.phase;f.parameter143C=_control.parameter;
 if(!scriptCabinActorMotion571E20(_parent._resources->assets,_motion,f,clip,frame,flags,blend,_parent._engine._status))return false;
 _control.primary=f.primary1430;_control.action=f.action1434;_control.phase=f.phase1438;_control.parameter=f.parameter143C;_control.scripted1540=f.movie1540;_control.parameter1500=f.parameter1500;_life.query=_control.query=f.queryFF4;_life.spatialFlags10=f.spatialFlags10;importModel();return true;
}
bool LisaNativeChild::endMovie571EA0(){
 if(!_alive||!_parent.valid())return false;CabinActorMovieFields f;f.queryFF4=_control.query;f.spatialKnown=_life.spatialBindingKnown;f.spatialBound=_life.spatialBound;f.spatialFlags10=_life.spatialFlags10;f.movie1540=_control.scripted1540;f.parameter1500=_control.parameter1500;
 if(!endCabinActorMovie571EA0(f,_parent._engine._status))return false;
 _control.scripted1540=f.movie1540;_control.parameter1500=f.parameter1500;_life.query=_control.query=f.queryFF4;_life.spatialFlags10=f.spatialFlags10;return true;
}
bool LisaNativeActor::createChildModel(uint index,uint setting,uint variant,uint flags){
 if(!valid()||!_created||index>=5||_children[index]||setting>2)return false;
 if(!_engine._sound||!_engine._sound->prepareLisaChildAudio(_engine._status))return false;
 _childParentControl.setting=setting;_childParentControl.variant=variant;_childParentControl.commonFlags=flags;
 _children[index].reset(new LisaNativeChild(*this,index));
 if(!_children[index]->create()){_children[index].reset();return false;}return true;
}
bool LisaNativeActor::createChildModels(uint setting,uint variant,uint flags){
 if(!valid()||!_created||setting>2)return false;for(const auto&c:_children)if(c)return false;
 for(uint i=0;i<5;++i)if(!createChildModel(i,setting,variant,flags)){for(auto&c:_children)c.reset();return false;}
 return true;
}
bool LisaNativeActor::advanceChildren(uint32 elapsed){
 if(!valid()||!elapsed)return false;bool changed=false;
 for(auto&c:_children)if(c){if(!c->advance(MIN<uint32>(elapsed,100)*.03f))return false;changed=true;}
 return changed;
}
} }
