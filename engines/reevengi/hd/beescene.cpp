/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/beescenequeries.h"
#include "engines/reevengi/hd/beecombat.h"
#include "engines/reevengi/hd/motionrootsample.h"
#include "engines/reevengi/hd/motionmodelupdate.h"
#include "common/debug.h"
#include "common/system.h"
#include "math/quat.h"
#include <cmath>
namespace Reevengi { namespace HD {
namespace {
float wrapBeeAngle(float x){const float turn=6.2831854820251465f;float result=x-float(int32(x*.15915493667125701904f))*turn;if(x<0)result+=turn;if(result>3.1415927410125732f)result-=turn;return result;}
bool identityRotation(const Math::Vector4d&q){return q.x()==0 && q.y()==0 && q.z()==0 && q.w()==1;}
bool retainLocalPose(MotionRefreshState &refresh,const Common::Array<PlayerBone> &bones,const Common::Array<Math::Matrix4> &world){
 if(refresh.bones.size()!=bones.size() || world.size()!=bones.size())return false;
 for(uint b=0;b<bones.size();++b){auto local=world[b];
  if(bones[b].parent!=255){if(bones[b].parent>=world.size())return false;auto parent=world[bones[b].parent];if(!parent.inverse())return false;local=parent*local;}
  auto &out=refresh.bones[b];out.position=local.getPosition();
  for(uint c=0;c<3;++c){const float scale=sqrtf(local(0,c)*local(0,c)+local(1,c)*local(1,c)+local(2,c)*local(2,c));if(!(scale>0 && std::isfinite(scale)))return false;out.scale.getData()[c]=scale;for(uint r=0;r<3;++r)local(r,c)/=scale;}
  out.rotation=Math::Quaternion(local);
 }return true;
}

}
// The actor/controller/physics paths own real loaded scene data. Skeletal
// presentation uses native decoded layered poses; full801AA0 interpolation
// parity remains an explicit visual limitation, not a replacement AI owner.
class BeeNativeOwner final:public BeeOwner,public MotionControllerHost,public MotionAssignmentHost,
 public MotionRefreshHost,public MotionBindingHost,public MotionRootSampleHost,public MotionChannelClockHost,
 public MotionSignalFrameHost,public MotionSignalIntervalHost,public BeeBodyOwner,public BeeCaptureOwner,public PlayerDirectDamageEvents,public YawnActorBaseHost {
 ProbeEngine &_e;BeeSceneState &_n;const EnemyModel &_asset;
 Common::Array<BeeSceneState> *_peers=nullptr;
 uint32 _currentPeerFlags=0;
 BeeCaptureManager _manager;
 CollisionLineSceneNotification _notification;
 YawnSphereManager _sphereManager;
 bool _playerResource=false;
 MotionControllerModel _boundSignalModel;bool _boundSignalModelPresent=false,_boundSignalPlayer=false;
 struct PlayerScope{bool &mode;explicit PlayerScope(bool &v):mode(v){mode=true;}~PlayerScope(){mode=false;}};
 const Common::Array<MotionClip>&clips()const{return _playerResource ? _e._motions:_asset.motions;}
 const Common::Array<PlayerBone>&skeleton()const{return _playerResource ? _e._bones:_asset.bones;}
 const Common::Array<MotionChannelResource>&resources()const{return _playerResource ? _e._playerMotionChannels:_asset.motionChannels;}
 const Common::Array<Common::Array<EnemyModel::Signal> >&signals()const{return _playerResource ? _e._playerCommonSignals:_asset.signals;}
 MotionRefreshState &refresh(){return _playerResource ? _n.playerRefresh:_n.refresh;}
 MotionAssignmentState &assignment(uint channel){return _playerResource ? _n.playerAssignments[channel]:_n.assignments[channel];}

 Common::Array<BeeCaptureLink *> _links;
 const MotionTrack *track(uint32 handle)const{
  if(!handle)return nullptr;const uint clip=handle>>16,index=(handle&65535)-1;
  return clip<clips().size() && index<clips()[clip].tracks.size() ? &clips()[clip].tracks[index]:nullptr;
 }
 bool rootReader(const MotionRefreshReader &reader,float frame,Math::Vector4d &sample)const{
  if(!reader.words[0]){sample=Math::Vector4d(0,0,0,1);return true;}
  const auto *source=track(reader.words[0]);if(!source)return false;sample=sampleTrack(*source,frame);
  for(uint i=0;i<4;++i)if(!std::isfinite(sample.getData()[i]))return false;return true;
 }
 bool boneWorld(uint id,bool player,Math::Vector3d &out,bool &present)const{
  const auto &bones=player ? _e._bones:_asset.bones;const auto &pose=player ? ((_n.scripted || _n.playerCapture.primary1430==5) ? _n.playerBones:_e._playerBonePose):_n.bones;
  if(pose.size()!=bones.size())return false;present=false;
  for(uint b=0;b<bones.size();++b)if(bones[b].animationId==byte(id)){
   auto p=pose[b].getPosition();const auto &origin=player ? (_n.scripted ? _e._specimenPlayerTransform.position:_e._playerPosition):_n.actor.position;
   const float yaw=player ? _e._playerYaw:_n.actor.angles.y();const auto scale=player ? Math::Vector3d(1,1,1):_n.actor.scale;
   for(uint a=0;a<3;++a)p.getData()[a]*=scale.getData()[a];
   out=origin+Math::Vector3d(p.x()*cosf(yaw)+p.z()*sinf(yaw),p.y(),p.z()*cosf(yaw)-p.x()*sinf(yaw));present=true;break;
  }
  return true;
 }
 BeeSceneQueries queries(const CollisionExtendedQuery &profile)const{
  return BeeSceneQueries((_e._stage<<8)|_e._room,CrowRouteFilter(),_e._roomCollision->lineScene,profile,_notification,_n.routes,sourceCollisionLineConfig());
 }
 MotionSignalState &signalState(){return _playerResource ? _n.playerSignals:_n.signals;}
 MotionSignalIntervals &intervalState(){return _playerResource ? _n.playerIntervals:_n.intervals;}
 MotionSignalFrameState &signalFrame(){return _playerResource ? _n.playerSignalFrame:_n.signalFrame;}
 const Common::Array<Common::Array<EnemyModel::Signal> > *signalBank(uint bank)const{
  if(!_playerResource)return bank==0 ? &_asset.signals:nullptr;
  if(!bank)return &_e._playerCommonSignals;
  if(bank==2)return _e._activeWeaponBank==11 ? &_e._magnum.signals:_e._activeWeaponBank==6 ? &_e._shotgunSignals:_e._activeWeaponBank==3 ? &_e._handgunSignals:&_e._knifeSignals;
  return nullptr;
 }
 bool syncSignalSlots(MotionControllerModel &model){
  auto &state=intervalState();state.bound=state.modelPresent=state.enabled=true;state.channelCount=refresh().channelCount;
  for(uint bank=0;bank<16;++bank){const auto *resource=signalBank(bank);state.resourcePresent[bank]=resource && !resource->empty();}
  for(uint c=0;c<refresh().channelCount;++c){const auto &slot=motionRefreshSlot(refresh(),model,c);auto &channel=state.channels[c];channel.frame=slot.frame;channel.weight=slot.weight;channel.end=slot.end;}
  return true;
 }
 bool executeFrame(uint bank,uint clip,int32 frame)override{
  const auto *resource=signalBank(bank);if(!resource || resource->empty())return false;
  if(clip>=resource->size())return true;
  for(const auto &command:(*resource)[clip])if(int32(command.frame)==frame){
   enqueueMotionSignal(signalState(),command.flags,command.sound);
   if(!_playerResource && command.sound && (!_e._sound || !_e._sound->beeCue(command.sound&0x3f,(_n.actor.position-_e._playerPosition).length())))return false;
  }
  return true;
 }
 bool loopStart(uint32 motion,bool &present,int32 &frame)override{
  if(motion>=clips().size()){present=false;frame=0;return true;}
  const auto &clip=clips()[motion];present=clip.frames!=0;frame=clip.loopFrame;return true;
 }
 bool executeFrame(MotionSignalState &,uint channel,int32 frame)override{return sampleMotionSignalFrame(intervalState(),channel,frame,*this);}
 bool advanceIntervals(MotionSignalState &)override{return advanceMotionSignalIntervals(intervalState(),*this);}
 bool advanceSignals(MotionControllerState &controller,MotionControllerModel &model){
  if(!syncSignalSlots(model))return false;
  auto &frame=signalFrame();frame.signalsBound=controller.signalsBound;frame.modelBound=true;
  frame.controllerFrame=controller.frame;frame.modelFrame=model.slots[0].frame;frame.modelSpeed=model.slots[0].speed;frame.sampleChanged=controller.sampleChanged;frame.signalsAssigned=controller.signalsAssigned;
  if(!advanceMotionSignalFrame(signalState(),frame,*this))return false;
  controller.sampleChanged=frame.sampleChanged;controller.signalsAssigned=frame.signalsAssigned;controller.event50=frame.event50;
  for(uint i=0;i<3;++i){controller.markers[i]=signalState().markers[i];controller.previousMarkers[i]=frame.previousMarkers[i];}
  return true;
 }
 bool refreshExternalPlayerSignals(){
  PlayerScope resource(_playerResource);const uint motion=_e._motionIndex;
  if(motion>=_e._motions.size() || !_e._motions[motion].frames || !signalBank((motion>>8)&15))return false;
  MotionControllerModel mirror;mirror.slots[0].id=motion;mirror.slots[0].frame=_e._motionFrame;mirror.slots[0].end=_e._motions[motion].frames-1;mirror.slots[0].weight=1;mirror.slots[0].speed=1;
  if(!syncSignalSlots(mirror))return false;
  MotionControllerState controller;controller.signalsBound=true;controller.motion=motion;controller.frame=_e._motionFrame;
  if(_n.externalPlayerMotion!=motion){
   if(!resetMotionSignals(signalState(),controller.frame) || !resetMotionSignalInterval(intervalState(),0))return false;
   intervalState().channels[0].motion=motion;
   if(!executeMotionSignalInterval(intervalState(),0,int32(controller.frame),int32(controller.frame)+1,true,*this))return false;
   controller.signalsAssigned=true;_n.externalPlayerMotion=motion;
  }
  if(!advanceSignals(controller,mirror))return false;
  //69DE60 clears onlylow2, then actual487950 markerlowbytes select18/22.
  _n.playerCapture.model1530&=~3U;
  if(motionSignalFlags(signalState(),1))_n.playerCapture.model1530|=1;
  else if(motionSignalFlags(signalState(),2))_n.playerCapture.model1530|=2;
  return true;
 }
 bool publishMotion(BeeState&s){s.currentMotion1004=_n.controller.motion;s.primaryFrame1018=_n.controller.frame;s.secondaryFrame1048=_n.model.slots[1].frame;s.blendWeight100c=_n.controller.weight;return true;}
 bool motion(BeeState&s,uint id,uint start,uint flags,float duration){
  if(!assignControllerMotion(_n.controller,&_n.model,id,start,flags,duration,Math::Vector3d(),this))return false;
  return publishMotion(s);
 }
public:
 BeeNativeOwner(ProbeEngine&e,BeeSceneState&n,const EnemyModel&asset,Common::Array<BeeSceneState>*peers=nullptr):_e(e),_n(n),_asset(asset),_peers(peers){
  _notification.bound=true;_sphereManager=sourceYawnSphereManager();
  _manager.bound=_manager.present=true;
  if(_n.beeCapture.capture.flags5C&1)_manager.slots[0]=&_n.beeCapture.capture;
 }
 explicit BeeNativeOwner(ProbeEngine&e):BeeNativeOwner(e,e._specimenNormal,e._specimen.beeModel,nullptr){}
 bool bind(MotionControllerModel &model,const MotionControllerBinding&r)override{
  const MotionChannelResource *resource=r.motion<resources().size() ? &resources()[r.motion]:nullptr;
  if(r.channel>=3)return false;bool resolved=false;
  if(!assignMotionChannel(model.slots[r.channel],assignment(r.channel),r,resource,true,*this,resolved))return false;
  _boundSignalModel=model;_boundSignalModelPresent=true;_boundSignalPlayer=_playerResource;return true;
 }
 bool sampleAssignedCache(MotionChannelSlot&,MotionAssignmentState&s,uint,float)override{return !s.auxiliaryCount && !s.auxiliaryOffset && s.auxiliaryCache.size()==4;}
 bool assignSignals(MotionControllerState&s,uint32 clip,uint32 start)override{
  const auto *resource=signalBank((clip>>8)&15);if(!resource || resource->empty())return false;
  if(!_boundSignalModelPresent || _boundSignalPlayer!=_playerResource)return false;auto &model=_boundSignalModel;
  if(!syncSignalSlots(model) || !resetMotionSignals(signalState(),s.frame) || !resetMotionSignalInterval(intervalState(),0))return false;
  intervalState().channels[0].motion=clip;
  //4923C0's auxiliary model-flag owner284 is absent in the freshlycreated
  // sequence object; supported uMotionCtrl-only MSL commands never set it.
  return executeMotionSignalInterval(intervalState(),0,int32(start),int32(start)+1,true,*this);
 }
 bool refreshSignal(MotionControllerState&s,uint index)override{
  uint32 flags=0;if(!refreshMotionSignal(signalState(),s.frame,index,flags))return false;
  if(index<3)s.markers[index]=signalState().markers[index];return true;
 }
 bool signalWindow(MotionControllerState&s,byte mask,uint index,bool &present)override{return queryMotionSignalWindow(signalState(),s.frame,mask,index,present);}
 bool bindChannel(MotionRefreshState&s,MotionControllerModel&m,uint channel)override{
  const uint id=motionRefreshSlot(s,m,channel).id;Common::Array<MotionBindingTrack> tracks;byte mapping[256];memset(mapping,255,256);
  for(uint b=0;b<skeleton().size();++b)if(skeleton()[b].animationId!=255)mapping[skeleton()[b].animationId]=b;
  if(id!=0xffff){if(id>=clips().size() || id>=resources().size())return false;
   for(uint i=0;i<clips()[id].tracks.size();++i){const auto&t=clips()[id].tracks[i];MotionBindingTrack bound;bound.bone=t.boneId;bound.service=t.usage;bound.handle=(id<<16)|(i+1);bound.initialDataOffset=t.sourceDataOffset;bound.weight=t.sourceWeight;tracks.push_back(bound);}}
  return bindOrdinaryMotionChannel(s,m,channel,id==0xffff ? nullptr:&resources()[id],tracks,mapping,s.channelCount,*this);
 }
 bool resetPose(MotionRefreshState&s,MotionControllerModel&)override{
  for(uint i=0;i<s.bones.size();++i){s.bones[i].position=s.bones[i].bindPosition;s.bones[i].rotation=Math::Quaternion(skeleton()[i].localBind);s.bones[i].scale=Math::Vector3d(1,1,1);}return true;
 }
 bool sampleRoot(MotionRefreshState&s,uint channel,float frame,Math::Vector3d &p,Math::Vector4d&q)override{
  if(channel>=s.channelCount)return false;Math::Vector4d position;
  if(!rootReader(s.channels[channel].positionReader,frame,position) || !rootReader(s.channels[channel].rotationReader,frame,q))return false;
  p=Math::Vector3d(position.x(),position.y(),position.z());return true;
 }
 bool sampleRoot(uint channel,float frame,Math::Vector3d&p,Math::Vector4d&q)override{return sampleRoot(refresh(),channel,frame,p,q);}
 bool transitionCurve(MotionChannelSlot&,uint,float ratio,float &out)override{return evaluateMotionTransitionCurve(0,0,ratio,out);}
 bool releaseBoneOwners(MotionChannelSlot&,uint channel)override{for(auto &bone:refresh().transitions)if(bone.owner==int(channel))bone.owner=-1;return true;}
 bool wrapRoot(MotionChannelSlot&,uint channel,bool reverse,uint count)override{
  auto &r=refresh().channels[channel];if(!identityRotation(r.roots.previousRotation) || !identityRotation(r.loopRotation))return false;
  return advanceIdentityMotionRootTranslation(r.roots.previousPosition,r.loopPosition,reverse,count);
 }
 bool sampleCache(MotionChannelSlot&,uint channel,float)override{
  if(channel>=4)return false;auto&s=assignment(channel);if(s.auxiliaryCount || s.auxiliaryOffset || s.auxiliaryCache.size()!=4)return false;
  for(auto &record:s.auxiliaryCache)record.previous=record.current;return true;
 }
 bool actorBaseBone(byte id,Math::Vector3d &point,bool &present)override{return boneWorld(id,false,point,present);}
 bool call(BeeState&s,const BeeCall&c,BeeReply&r)override;
 bool actors(uint category,uint mask,uint32 self,Common::Array<BeeBodyActor>&out)override;
 bool actorPair(BeeBodyState&,const BeeBodyActor&,uint32&)override{return false;}
 bool center(const BeeBodyState&s,Math::Vector3d&p)override{Math::Vector3d bone;bool present=false;if(!boneWorld(s.bone,false,bone,present))return false;return sourceBeeRootBodyCenter(s,present,bone,p);}
 bool segment(const CollisionExtendedQuery&profile,const Math::Vector3d&a,const Math::Vector3d&b,bool&hit,Math::Vector3d&p,Math::Vector3d&normal)override{
  CollisionSceneSegmentResult result;result.normal=normal;if(!queries(profile).probe(a,b,result))return false;hit=result.classification!=0;p=result.point;normal=result.normal;return true;
 }
 bool sphere(const CollisionExtendedQuery&profile,const Math::Vector3d&a,const Math::Vector3d&b,float radius,Math::Vector3d&out)override{
  auto p=sourceYawnConstructedRootSphereProfile();p.filter=profile.filter;
  YawnSceneSphere backend(*_e._roomCollision,_sphereManager,p,_n.sphereFrames);bool hit=false;return backend.sweep(a,b,radius,out,hit);
 }
 bool height(const BeeBodyState&s,float y,const Math::Vector3d&requested,bool&hit,float&out,Math::Vector3d&normal)override{
  BeeHeightContact result;result.normal=normal;if(!queries(s.profile).bodyHeight(y,requested,result))return false;hit=result.classification!=0;out=result.height;normal=result.normal;return true;
 }
 bool attached(const BeeBodyState&s,bool&present,uint32&id)override{present=false;id=0;return !s.attachedActorPresent;}
 bool separateOther(BeeBodyState&,uint32,const Math::Vector3d&)override{return false;}
 bool move(BeeBodyState&s,const Math::Vector3d&delta)override{s.actorPosition+=delta;_n.actor.position=s.actorPosition;return true;}
 bool resolve(const BeeCaptureIdentity &id,BeeCaptureActor*&actor)override;
 bool accept(BeeCaptureActor &player,bool&accepted)override{return acceptBeePlayerCapture(player,*this,accepted);}
 bool call(BeeCaptureActor &player,const BeeCaptureCall&call,BeeCaptureReply&reply)override;
 bool peers(const BeeCaptureActor&,Common::Array<BeeCapturePeer>&out)override;
 bool queueDirectDamage(const PlayerDirectDamagePacket&p,CampaignRandom&)override{_n.damageQueue.push_back(p);return true;}
 bool frame(float units,bool updateSpecimenGlobals=true);
 bool setup(bool scripted);
 bool setupCustom(uint32 persistentId,uint32 setting,uint32 seed,const Math::Vector3d &position,float yaw,bool enabled);
 bool snapshotRoutes();
 bool advancePlayerModel(float units);
};
bool BeeNativeOwner::call(BeeState&s,const BeeCall&c,BeeReply&r){
 _n.lastOperation=c.operation;switch(c.operation){
 case kBeeBaseConstruct:s.queryFlags=0x2e;s.w1494=0xffffffffU;_n.path=sourceBeePathLineProfile();return true;
 case kBeeModelLoad:return c.text=="model\\em\\em03\\em03" && !_asset.mesh.vertices.empty() && !_asset.bones.empty();
 case kBeeMotionLoad:return c.text=="motion\\em\\em03\\em03_000" && _asset.motionChannels.size()==34;
 case kBeeSequenceBind:return c.a==0xcee4d0;
 case kBeeSequenceResource:_n.controller.signalsBound=true;return c.text=="motseq\\em\\em03\\em03_000" && _asset.signals.size()==256;
 case kBeeParts:s.queryFlags|=0x11;return motion(s,0,0,0,10); //5E2670 main bind; remaining update owners run in frame.
 case kBeeBodyInitialize:
  if(c.p!=Math::Vector3d() || c.q!=Math::Vector3d(25,0,25) || c.x!=20 || c.a!=1 || c.b!=5 || c.c)return false;
  _n.body.radius=25;_n.body.height=20;_n.body.lower=0;_n.body.bone=1;_n.body.flags=1;_n.base.body.radius=25;_n.base.body.offset=25;_n.base.body.targetRadius=25;_n.base.body.targetOffset=25;_n.base.body.updates=0;return true;
 case kBeePartDefinitions:{uint hp=0;if(!beeHealthFromRandom(0,_e._progress.supplyDifficulty,false,_e._campaignRandom.next(),hp))return false;s.health=s.maxHealth=hp;return true;}
 case kBeeHealth:{uint hp=0;if(!beeHealthFromRandom(0,_e._progress.supplyDifficulty,true,_e._campaignRandom.next(),hp))return false;s.health=s.maxHealth=hp;return true;}
 case kBeeEffectResource:++_n.effectRequests;return c.text=="effect\\prov\\em\\em03"; // Original output resources, EFL visual executor remains separate.
 case kBeeCommonFrame:
  if(!advanceYawnActorBase(_n.base,*this))return false;
  if(s.w13e0>0 && s.w13e0<18000.f)s.w13e0=MAX(0.f,s.w13e0-s.frameStep);
  return beeContactNotification(s,*this);
 case kBeePlayer:r.present=true;r.p=_n.scripted ? _e._specimenPlayerTransform.position:_e._playerPosition;r.a=_e._progress.health;r.b=_e._progress.character;return true;
 case kBeePlayerSex:r.a=_n.player1580;return true;
 case kBeeRandomByte:case kBeeRandomGlobal:r.a=_e._campaignRandom.next();return true;
 case kBeeRandomSigned:_n.counter+=c.a;r.a=_n.counter;return true;
 case kBeeReadAngles:r.p=s.angles;return true;
 case kBeeSetYaw:s.angles.y()=c.x;return true;
 case kBeeSetAngles:s.angles=c.p;return true;
 case kBeeQuerySet:s.queryFlags|=c.a;_n.body.queryFlags=s.queryFlags;return true;
 case kBeeQueryClear:s.queryFlags&=c.a;_n.body.queryFlags=s.queryFlags;return true;
 case kBeeQueryTest:r.a=(s.queryFlags&c.a)!=0;return true;
 case kBeeMotionId:if(c.a>2)return false;r.a=_n.model.slots[c.a].id;return true;
 case kBeeAssignPrimary:return motion(s,c.a,c.b,c.c,float(c.d));
 case kBeeAssignAuxiliary:if(!assignControllerHead(_n.controller,&_n.model,c.a,c.b,c.c,this))return false;return publishMotion(s);
 case kBeeAssignBlend:
  if(!assignControllerBlend(_n.controller,&_n.model,c.a,c.b,c.c,c.d,float(c.e),byte(c.f),Math::Vector3d(),this))return false;return publishMotion(s);
 case kBeeBlendWeight:_n.controller.weight=byte(c.a);s.blendWeight100c=byte(c.a);return true;
 case kBeePrimaryFinished:if(!queryMotionCompletion(_n.controller,&_n.model,r.a))return false;return publishMotion(s);
 case kBeeSecondaryFinished:{bool finished=false;if(!queryHeadMotionCompletion(&_n.model,finished))return false;r.a=finished;return true;}
 case kBeeMotionTick:
  if(_n.controller.motion!=c.a){r.a=0;return motion(s,c.a,0,c.b,float(c.c));}
  if(!queryMotionCompletion(_n.controller,&_n.model,r.a))return false;return publishMotion(s);
 case kBeeDirectMotion:return motion(s,c.a,c.b,c.c,float(c.d));
 case kBeeModelMarker:{bool crossed=false;if(!crossedControllerMotionFrame(_n.controller,&_n.model,c.a,crossed))return false;r.a=crossed;return true;}
 case kBeePrimary4:return true; // Inherited ctor1540==0;4FB250 has no reached completion leaf.
 case kBeeAngleBetween:r.x=atan2f(c.q.x()-c.p.x(),c.q.z()-c.p.z());return true;
 case kBeeBoundedHeading:r.x=CLIP(wrapBeeAngle(atan2f(c.q.x()-c.p.x(),c.q.z()-c.p.z())-c.x),-c.y,c.y);return true;
 case kBeeSinCos:r.x=sinf(c.x);r.y=cosf(c.x);return true;
 case kBeeDistanceSquared:{const float dx=c.p.x()-c.q.x(),dz=c.p.z()-c.q.z();r.x=dz*dz+dx*dx;return true;}
 case kBeeStageRoom:r.a=(_e._stage<<8)|_e._room;r.b=_e._cameraIndex;return true;
 case kBeeRoomIdentity:r.a=(_e._stage<<8)|_e._room;return true;
 case kBeeArea:{bool inside=false;if(!sourceBeeArea(c.a,c.p,inside))return false;r.a=inside;return true;}
 case kBeeSegment:{CollisionSceneSegmentResult result;if(!queries(_n.path).probe(c.p,c.q,result))return false;r.a=result.classification!=0;r.p=result.point;r.q=result.normal;return true;}
 case kBeePrediction:return queries(_n.path).prediction(_e._roomRoutes,s.position,c.p,s.route,r.p);
 case kBeeRouteCached:return queries(_n.path).cached(&_e._roomRoutes,s.position,c.p,s.route,r.p);
 case kBeePlayerJoint:{bool present=false;if(!boneWorld(c.a,true,r.p,present))return false;if(!present)r.p=_e._playerPosition;return true;}
 case kBeeIdentityRead:r.a=1U<<(_n.beeCapture.identity.high&31);return true;
 case kBeePeerStart:
  _n.peerCursor=0;r.present=false;
  if(_peers){
   while(_n.peerCursor<_peers->size()){const auto &p=(*_peers)[uint(_n.peerCursor++)];if(&p==&_n||!p.active)continue;r.present=true;r.b=p.actor.family;r.c=p.actor.setting;r.d=uint32(MAX<int32>(0,p.actor.health));_currentPeerFlags=p.actor.queryFlags;return true;}
   return true;
  }
  return _e._enemies.actors.empty();
 case kBeePeerNext:
  r.present=false;
  if(_peers){
   while(_n.peerCursor<_peers->size()){const auto &p=(*_peers)[uint(_n.peerCursor++)];if(&p==&_n||!p.active)continue;r.present=true;r.b=p.actor.family;r.c=p.actor.setting;r.d=uint32(MAX<int32>(0,p.actor.health));_currentPeerFlags=p.actor.queryFlags;return true;}
   return true;
  }
  ++_n.peerCursor;return true;
 case kBeePeerFlags:r.a=_peers?_currentPeerFlags:s.queryFlags;return true;
 case kBeeCaptureActive:{bool busy=false;const auto&p=_n.playerCapture;if(!beePlayerBusy(p.busy13D8,p.timer13E0,busy))return false;r.a=busy;return true;}
 case kBeeLatch:{_n.beeCapture.position=s.position;bool accepted=false;if(!requestBeePlayerCapture(_n.beeCapture,_n.playerCapture,_manager,*this,accepted))return false;if(accepted){memset(_e._keys,0,sizeof(_e._keys));_e._knifeInput=KnifeInput();_e._handgunReload=false;_e._running=false;}s.w1494=_n.beeCapture.capture.state;r.a=accepted;return true;}
 case kBeeReleaseEffect:if(!releaseBeeCapture(_n.beeCapture.capture,_manager))return false;s.w1494=_n.beeCapture.capture.state;return true;
 case kBeeCaptureDamage:r.a=beeCaptureDamage(true,_e._progress.supplyDifficulty,12,int32(c.a));return true;
 case kBeeApplyPlayerDamage:{PlayerDirectDamageState player;player.bound=player.present=true;player.health=_e._progress.health;player.identityLow=_n.playerCapture.identity.low;player.identityHigh=_n.playerCapture.identity.high;PlayerDirectDamageOwner sender;sender.bound=true;sender.attackerLow=_n.beeCapture.identity.low;sender.attackerHigh=_n.beeCapture.identity.high;bool lethal=false;if(!requestPlayerDirectDamage(player,int32(c.b),c.c,c.d,sender,_e._campaignRandom,*this,lethal))return false;r.a=lethal;return true;}
 case kBeeSoundTimer:case kBeeChanceSound:{bool allowed=false;if(!insertEnemyCooldown(_e._enemyCooldowns,c.operation==kBeeSoundTimer ? 1:2,c.a,c.x,allowed))return false;r.a=allowed;return true;}
 case kBeeCombatVoice:++_n.vibrationRequests;return true; // Actual vibration request; native backend capability explicitly declined, no substitute audio.
 case kBeePlayerVoice:if(c.a)return false;return !_e._sound || _e._sound->playerCombatCue(playerPainCue(_e._campaignRandom));
 case kBeeSound:if(!_e._sound)return false;return _e._sound->beeCue(c.a,(s.position-_e._playerPosition).length());
 case kBeeDamageSubtract:{uint32 draw=_e._campaignRandom.next();int32 amount=int32(c.a);if(c.b)amount+=int32((draw&65535)%(c.b*2))-int32(c.b);s.health-=amount;return true;}
 case kBeeMarkDefeat:
  if(c.a!=2)return false;
  if(!_peers && c.b!=262)return false;
  _n.defeated=true;
  if(_peers && (!c.b || c.b>=640))return true;
  return _e._progress.campaign.set(2,c.b);
 case kBeeNotify:_n.kills=MIN(_n.kills+1,999U);return true; // Achievement output remains separate from gameplay death flag.
 case kBeeFeedback:case kBeeEffect:++_n.effectRequests;return true; // Recorded original EFL output; temporary visual approximation is explicit.
 case kBeeNearPlayer:
  r.a=0;for(uint foot=0;foot<2;++foot)if(_n.playerCapture.model1530&(1U<<foot)){
   Math::Vector3d point;bool present=false;if(!boneWorld(foot ? 0x16:0x12,true,point,present))return false;if(!present)continue;
   const auto delta=c.p-point;volatile float dx=delta.x()*delta.x(),dy=delta.y()*delta.y(),dz=delta.z()*delta.z();
   if((dy+dx)+dz<c.x*c.x){r.a=foot+1;break;}
  }return true;
 case kBeeKnockback:return false; // Unit r20a bee uses source nonlethal request; oversized/other enemy profiles remain unsupported.
 default:return false;
 }
}
bool BeeNativeOwner::actors(uint category,uint mask,uint32,Common::Array<BeeBodyActor>&out){
 if(category!=3 || mask!=6 || (!_peers && !_e._enemies.actors.empty()))return false;
 BeeBodyActor player;player.identity=_n.playerCapture.identity.low;player.queryFlags=_n.playerCapture.queryFF4;player.lower=10;player.mode=0;out.push_back(player);return true;
}
bool BeeNativeOwner::resolve(const BeeCaptureIdentity&id,BeeCaptureActor*&actor){
 actor=nullptr;
 if(id.low==_n.playerCapture.identity.low && id.high==_n.playerCapture.identity.high){actor=&_n.playerCapture;return true;}
 if(_n.active && id.low==_n.beeCapture.identity.low && id.high==_n.beeCapture.identity.high)actor=&_n.beeCapture;
 return true;
}
bool BeeNativeOwner::peers(const BeeCaptureActor&,Common::Array<BeeCapturePeer>&out){
 if(!_peers && !_e._enemies.actors.empty())return false;
 if(_peers){
  for(const auto &p:*_peers){if(!p.active)continue;BeeCapturePeer bee;bee.queryFlags=p.actor.queryFlags;bee.family=12;bee.setting=p.actor.setting;bee.flags1444=p.actor.flags1444;bee.primary=p.actor.primary;bee.action=p.actor.action;out.push_back(bee);}
  return true;
 }
 BeeCapturePeer bee;bee.queryFlags=_n.actor.queryFlags;bee.family=12;bee.setting=_n.actor.setting;bee.flags1444=_n.actor.flags1444;bee.primary=_n.actor.primary;bee.action=_n.actor.action;out.push_back(bee);return true;
}
bool BeeNativeOwner::call(BeeCaptureActor&player,const BeeCaptureCall&c,BeeCaptureReply&r){
 switch(c.operation){
 case kBeeCaptureQueryClear:player.queryFF4&=c.a;return true;
 case kBeeCaptureGameFlagClear:if(c.a!=5)return false;_n.playerGameFlags&=~(1U<<5);++_n.playerGameFlagClears;return true;
 case kBeeCaptureMashInput:r.a=_n.playerMashPressed;_n.playerMashPressed=false;return true;
 case kBeeCaptureMotionTick:{
  PlayerScope resource(_playerResource);
  if(c.a<24 || c.a>26 || c.a>=resources().size())return false;
  if(_n.playerMotion!=c.a){
   if(!assignControllerMotion(_n.playerController,&_n.playerModel,c.a,0,c.b,float(c.c),Math::Vector3d(),this))return false;
   _n.playerMotion=c.a;_n.playerMotionFrame=0;
  }
  uint finished=0;if(!queryMotionCompletion(_n.playerController,&_n.playerModel,finished))return false;r.a=finished;
  player.frame1018=_n.playerModel.slots[0].frame;return true;
 }
 case kBeeCaptureCleanup:
  if(_n.playerGameFlags&0x400)return true;
  player.captureParameter1500=0;player.busy13D8=0;player.timer13E0=0;player.primary1430=1;player.action1434=player.phase1438=0;player.subphase143C=1;player.queryFF4|=12;
  {const bool held=player.motionSource15EC==1;player.motionSource15EC=held ? 2:0;player.motionSource15F0=held ? 4:0;player.motionSource15F4=0;}
  _n.playerMotion=0xffff;_n.externalPlayerMotion=0xffff;_n.playerMotionFrame=0;_e._specimenPlayerPose.clear();_e._motionIndex=0;_e._motionFrame=0;return _e.updatePose();
 case kBeeCaptureRecovery:
  if(c.a!=4)return false;_e._beeBroadcastPending|=0x10;return true;
 default:return false;
 }
}
bool BeeNativeOwner::setupCustom(uint32 persistentId,uint32 setting,uint32 seed,const Math::Vector3d &position,float yaw,bool enabled){
 if(!_e._roomCollision || !_e._roomCollision->lineRegistries.bound || _asset.motions.size()!=34 || _e._playerMotionChannels.size()<=26 || (!_peers && !_e._enemies.actors.empty())){warning("HD bee setup: collision%u motions%u playerHeaders%u actors%u",bool(_e._roomCollision),_asset.motions.size(),_e._playerMotionChannels.size(),_e._enemies.actors.size());return false;}
 _n.refresh.resourceBound=true;_n.refresh.channelCount=4;_n.refresh.fourthSlot.status=2;
 _n.refresh.bones.resize(_asset.bones.size());_n.refresh.transitions.resize(_asset.bones.size());
 for(uint b=0;b<_asset.bones.size();++b){auto &bone=_n.refresh.bones[b];bone.position=bone.bindPosition=_asset.bones[b].localBind.getPosition();bone.rotation=Math::Quaternion(_asset.bones[b].localBind);bone.scale=Math::Vector3d(1,1,1);}
 for(uint channel=0;channel<4;++channel){_n.refresh.channels[channel].bones.resize(_asset.bones.size());_n.assignments[channel].auxiliaryCache.resize(4);}
 for(auto &slot:_n.model.slots){slot.weight=1;slot.previousStep=1;slot.status=2;}
 _n.playerRefresh.resourceBound=true;_n.playerRefresh.channelCount=2;_n.playerRefresh.fourthSlot.status=2;
 _n.playerRefresh.bones.resize(_e._bones.size());_n.playerRefresh.transitions.resize(_e._bones.size());
 for(uint b=0;b<_e._bones.size();++b){auto &bone=_n.playerRefresh.bones[b];bone.position=bone.bindPosition=_e._bones[b].localBind.getPosition();bone.rotation=Math::Quaternion(_e._bones[b].localBind);bone.scale=Math::Vector3d(1,1,1);}
 for(uint c=0;c<4;++c){_n.playerRefresh.channels[c].bones.resize(_e._bones.size());_n.playerAssignments[c].auxiliaryCache.resize(4);}
 for(auto &slot:_n.playerModel.slots){slot.weight=1;slot.previousStep=1;slot.status=2;}_n.playerController.signalsBound=true;
 _n.actor.persistentId=persistentId;_n.actor.setting=setting;_n.actor.seed1568=seed;_n.actor.position=position;_n.actor.angles.y()=yaw;
 _n.beeCapture.identity.low=(_n.generation<<10)|0x80;_n.beeCapture.identity.high=((_n.generation&31U)<<16)|((_n.generation%28U)+2U);
 _n.playerCapture.identity.low=(_e._nativePlayerSerial<<10)|0x60;_n.playerCapture.identity.high=1;
 _n.player1580=_e._playerCharacter;
 _n.playerCapture.position=_e._playerPosition;_n.playerCapture.primary1430=1;_n.playerCapture.queryFF4=0x403f;_n.playerCapture.model1530|=4;
 _n.body.actor=_n.beeCapture.identity.low;_n.body.actorPresent=true;
 if(!constructBee(_n.actor,*this) || !initializeBee(_n.actor,*this)){warning("HD bee initialize: refused sourceoperation%x signals%u",_n.lastOperation,_asset.signals.size());return false;}
 prepareBeePathLineProfile(_n.path);_n.body.profile=_n.path;
 if(setting==2)setBeeAction(_n.actor,1,0,0,0);
 _n.actor.scale=Math::Vector3d(1,1,1);
 _n.body.actorPosition=_n.body.previousActorPosition=_n.body.storedCenter=_n.actor.position;_n.body.queryFlags=_n.actor.queryFlags;
 _n.beeCapture.position=_n.actor.position;_n.beeCapture.capture.state=0xffffffffU;
 _n.active=_n.initialized=true;_n.scripted=!enabled;_n.enabled=enabled;
 return true;
}
bool BeeNativeOwner::setup(bool scripted){
 return setupCustom(262,scripted ? 1:2,1,scripted ? Math::Vector3d(510.0666f,200,-173.1694f):Math::Vector3d(269.7379150390625f,200,-176.04269409179688f),scripted ? -1.3613568544387817f:-1.5707963705062866f,!scripted);
}
bool BeeNativeOwner::frame(float units,bool updateSpecimenGlobals){
 _n.ownerStage=1;if(!_n.active || !snapshotRoutes())return false;
 // Family3 direct damage is delivered on the subsequent queue phase, with
 // real target lifetime identity and its separate receiver RNG draw.
 for(const auto &packet:_n.damageQueue){PlayerDirectDamageState target;target.bound=target.present=true;target.identityLow=_n.playerCapture.identity.low;target.identityHigh=_n.playerCapture.identity.high;target.health=_e._progress.health;bool accepted=false;if(!receivePlayerDirectDamage(_e._progress,target,packet,_e._campaignRandom,accepted))return false;}
 _n.damageQueue.clear();
 auto &s=_n.actor;s.frameStep=units;_n.model.units=units;
 _n.playerCapture.position=_e._playerPosition;
 if(_n.playerCapture.timer13E0>0 && _n.playerCapture.timer13E0<10000000000.f)_n.playerCapture.timer13E0=MAX(0.f,_n.playerCapture.timer13E0-units);
 if(!advanceEnemyCooldowns(_e._enemyCooldowns,units))return false;
 if(_n.enabled && _n.playerCapture.primary1430!=5 && !refreshExternalPlayerSignals())return false;
 _n.ownerStage=2;if(_n.enabled && !advanceBee(s,*this))return false;
 _n.ownerStage=3;_n.controller.previousInteger=uint32(_n.controller.frame);
 if(!maintainMotionController(_n.controller,&_n.model,this) || !refreshMotionChannels(_n.refresh,_n.model,*this))return false;
 // Real bound roots and source clock are separate from native skeletal skin
 // interpolation, whose complete special-pose correspondence is unfinished.
 MotionRootState roots[4];MotionChannelSlot slots[4];for(uint c=0;c<4;++c){roots[c]=_n.refresh.channels[c].roots;slots[c]=motionRefreshSlot(_n.refresh,_n.model,c);}
 SceneActorTransform transform;transform.position=s.position;transform.scale=s.scale;transform.rotation=Math::Vector4d(0,sinf(s.angles.y()/2),0,cosf(s.angles.y()/2));MotionRootResult root;
 if(!sampleMotionRoots(slots,roots,4,units,*this,transform,root))return false;s.position=transform.position;
 for(uint c=0;c<4;++c)_n.refresh.channels[c].roots=roots[c];
 const auto prior=_n.model.slots[0];(void)prior;
 for(uint c=0;c<4;++c)if(!advanceMotionChannel(motionRefreshSlot(_n.refresh,_n.model,c),units,c,*this))return false;
 if(!publishMotionControllerFrame(_n.controller,&_n.model))return false;publishMotion(s);
 if(!advanceSignals(_n.controller,_n.model))return false;
 EnemyActor localActor;
 _n.ownerStage=4;auto &actor=updateSpecimenGlobals ? _e._specimenBee:localActor;actor.motion=_n.controller.motion;actor.frame=_n.model.slots[0].frame;actor.scale=1;actor.position=s.position;actor.yaw=s.angles.y();actor.health=MAX<int32>(0,s.health);actor.maxHealth=s.maxHealth;
 actor.secondaryMotion=_n.model.slots[1].id;actor.secondaryFrame=_n.model.slots[1].frame;actor.secondaryWeight=actor.secondaryMotion==0xffff ? 0:uint(CLIP(_n.model.slots[1].weight,0.f,1.f)*255);
 actor.tertiaryMotion=_n.model.slots[2].id;actor.tertiaryFrame=_n.model.slots[2].frame;actor.tertiaryWeight=actor.tertiaryMotion==0xffff ? 0:uint(CLIP(_n.model.slots[2].weight,0.f,1.f)*255);
 if(!poseEnemy(_asset,actor,_e._status))return false;_n.bones=actor.bonePose;if(!retainLocalPose(_n.refresh,_asset.bones,_n.bones))return false;
 _n.body.previousActorPosition=_n.body.actorPosition;_n.body.actorPosition=s.position;_n.body.queryFlags=s.queryFlags;_n.body.profile=_n.path;
 _n.ownerStage=5;uint32 contact=0;if(_n.enabled && (!queryBeeBodyActors(_n.body,*this,contact) || !resolveBeeBodyScene(_n.body,*this)))return false;
 s.position=_n.body.actorPosition;s.velocity1170=_n.body.contactNormal;
 // The raster receives world vertices; keep the source body/actor position
 // separate from the model-space sampled skeleton used by body/joint owners.
 for(auto &point:actor.pose){for(uint a=0;a<3;++a)point.getData()[a]*=s.scale.getData()[a];const auto p=point;point=s.position+Math::Vector3d(p.x()*cosf(s.angles.y())+p.z()*sinf(s.angles.y()),p.y(),p.z()*cosf(s.angles.y())-p.x()*sinf(s.angles.y()));}
 for(auto &normal:actor.normalPose){for(uint a=0;a<3;++a)normal.getData()[a]/=s.scale.getData()[a];const auto p=normal;normal=Math::Vector3d(p.x()*cosf(s.angles.y())+p.z()*sinf(s.angles.y()),p.y(),p.z()*cosf(s.angles.y())-p.x()*sinf(s.angles.y()));normal.normalize();}
 _n.ownerStage=6;if(_n.playerCapture.primary1430==5){
  const bool advanced=advanceBeePlayerCapture9(_n.playerCapture,*this);
  // BC reads current-frame edges, including phases that never query BC.
  _n.playerMashPressed=false;if(!advanced)return false;
  if(_n.playerMotion!=0xffff && !advancePlayerModel(units))return false;
 }
 _n.beeCapture.position=s.position;
 if(updateSpecimenGlobals){_e._specimenBeeTransform.position=s.position;_e._specimenBeeTransform.scale=s.scale;_e._specimenBeeVisible=(s.queryFlags&2)!=0;}
 _n.pose=actor.pose;_n.normals=actor.normalPose;return true;
}

bool BeeNativeOwner::advancePlayerModel(float units){
 PlayerScope resource(_playerResource);auto &model=_n.playerModel;auto &refresh=_n.playerRefresh;
 model.units=units;_n.playerController.previousInteger=uint32(_n.playerController.frame);
 if(!maintainMotionController(_n.playerController,&model,this) || !refreshMotionChannels(refresh,model,*this))return false;
 MotionRootState roots[4];MotionChannelSlot slots[4];
 for(uint c=0;c<refresh.channelCount;++c){roots[c]=refresh.channels[c].roots;slots[c]=motionRefreshSlot(refresh,model,c);}
 SceneActorTransform transform;transform.position=_e._playerPosition;transform.rotation=Math::Vector4d(0,sinf(_e._playerYaw/2),0,cosf(_e._playerYaw/2));MotionRootResult result;
 if(!sampleMotionRoots(slots,roots,refresh.channelCount,units,*this,transform,result))return false;
 for(uint c=0;c<refresh.channelCount;++c){refresh.channels[c].roots=roots[c];if(!advanceMotionChannel(motionRefreshSlot(refresh,model,c),units,c,*this))return false;}
 if(!publishMotionControllerFrame(_n.playerController,&model) || !advanceSignals(_n.playerController,model))return false;
 const auto &slot=model.slots[0];_n.playerMotionFrame=slot.frame;_n.playerCapture.frame1018=slot.frame;
 _e._playerPosition=transform.position;_e._specimenPlayerTransform=transform;_e._motionIndex=_n.playerMotion;_e._motionFrame=slot.frame;
 // Gameplay displacement is already owned by sampleMotionRoots above. Bind
 // the presentation sampler at this frame so it cannot apply it a second time.
 if(!bindSceneActorRoot(_e._motions[_n.playerMotion],slot.frame,_e._specimenPlayerRoot) ||
    !poseSceneActor(_e._specimenPlayerModel,_e._motions[_n.playerMotion],slot.frame,_e._specimenPlayerRoot,_e._specimenPlayerTransform,_e._specimenPlayerPose,_e._status,nullptr,&_e._specimenPlayerNormals))return false;
 Common::Array<Math::Vector3d> unused;
 if(!posePlayer(_e._playerMesh,_e._bones,&_e._motions[_n.playerMotion],slot.frame,unused,_e._status,false,&_n.playerBones) || !retainLocalPose(_n.playerRefresh,_e._bones,_n.playerBones))return false;
 _n.playerCapture.model1530&=~3U;if(motionSignalFlags(_n.playerSignals,1))_n.playerCapture.model1530|=1;else if(motionSignalFlags(_n.playerSignals,2))_n.playerCapture.model1530|=2;return true;
}
bool BeeNativeOwner::snapshotRoutes(){
 if(_peers){
  _n.routes.bound=true;
  if(_n.routeBodies.empty())_n.routeBodies.resize(6);
  for(uint i=0;i<6;++i){
   auto &identity=_n.routeIdentities[i];
   const bool present=i<_e._pickups.size() && pickupAvailable(_e._pickups[i],_e._progress);
   if(!present){if(identity && !removeRouteActor(_n.routes,identity))return false;identity=0;continue;}
   auto &body=_n.routeBodies[i];body.position=_e._pickups[i].position;body.extentX=body.extentY=body.extentZ=10;body.shapeFlags=0;
   RouteActorRegistryEntry entry;entry.identity=identity ? identity:((++_e._beeLifetimeSerial<<10)|0xc0);entry.packedCategory=entry.identity;entry.slot=0;entry.stateLow3=2;entry.queryFlags=0x2a3;entry.body=&body;
   if(identity ? !updateRouteActor(_n.routes,entry):!registerRouteActor(_n.routes,entry))return false;identity=entry.identity;
  }
  return true;
 }
 if(!_e._specimen.loaded || _e._specimen.casePose.empty() || _e._events.size()!=17)return false;
 Common::Array<SpecimenObject> objects;specimenObjects(_e._progress,objects);
 bool present[6]={!_e._progress.campaign.get(3,138),false,false,false,true,specimenFileItem(_e._progress)!=0};
 Math::Vector3d position[6];
 if(present[0]){bool found=false;for(const auto &pickup:_e._pickups)if(pickup.item==57){position[0]=pickup.position;found=true;break;}if(!found)return false;}
 position[5]=Math::Vector3d(351.59228515625f,90,-96.45186614990234f);
 for(const auto &object:objects){uint index=object.item==115 ? 1:object.item==116 || object.item==118 ? 2:object.item==117 ? 3:4;present[index]=true;position[index]=object.position;}
 if(_n.scripted && _e._specimenRelease.phase<2){present[1]=true;position[1]=Math::Vector3d(194.90000915527344f,223.60000610351562f,-371.8000183105469f);}
 if(present[5] && _e._specimen.filePose.empty())return false;
 if(_n.routeBodies.empty())_n.routeBodies.resize(6);
 if(_n.routeBodies.size()!=6)return false;
 // Every reached r20a category5/6 owner is now accounted for. All retain
 // the original inherited NONBOX111E=0 body, not a rendering AABB.
 _n.routes.bound=true;
 for(uint i=0;i<6;++i){
  auto &identity=_n.routeIdentities[i];
  if(!present[i]){if(identity && !removeRouteActor(_n.routes,identity))return false;identity=0;continue;}
  auto &body=_n.routeBodies[i];body.position=position[i];body.extentX=body.extentY=body.extentZ=10;body.shapeFlags=0;
  RouteActorRegistryEntry entry;entry.identity=identity ? identity:((++_e._beeLifetimeSerial<<10)|0xc0);entry.packedCategory=entry.identity;entry.slot=0;entry.stateLow3=2;entry.queryFlags=0x2a3;entry.body=&body;
  if(identity ? !updateRouteActor(_n.routes,entry):!registerRouteActor(_n.routes,entry))return false;identity=entry.identity;
 }
 return true;
}
bool ProbeEngine::beginSpecimenBeeNormal(bool scripted){
 if(!_specimen.loaded || _progress.campaign.get(2,262) || (!scripted && !_progress.campaign.get(1,79)))return false;
 _specimenNormal=BeeSceneState();_specimenNormal.generation=++_beeLifetimeSerial;
 _specimenPlayerModel.mesh=_playerMesh;_specimenPlayerModel.bones=_bones;
 BeeNativeOwner owner(*this);if(!owner.setup(scripted)){_specimenNormal.failed=true;_status="Original specimen bee initialization owner refused";return false;}
 return true;
}
bool ProbeEngine::specimenBeeMotion(uint motion,uint start,uint flags,float duration){
 if(!_specimenNormal.initialized)return false;BeeNativeOwner owner(*this);BeeCall request;request.operation=kBeeAssignPrimary;request.a=motion;request.b=start;request.c=flags;request.d=uint(duration);BeeReply reply;return owner.call(_specimenNormal.actor,request,reply);
}
bool ProbeEngine::updateSpecimenBeeNormal(uint32 elapsed){
 if(!_specimenNormal.active || _specimenNormal.failed)return false;
 BeeNativeOwner owner(*this);if(!owner.frame(MIN<uint32>(elapsed,100)*.03f)){_specimenNormal.failed=true;_status="Original specimen bee scene owner refused";warning("HD specimen bee: native owner refused stage%u operation%x primary%u/action%u/phase%u",_specimenNormal.ownerStage,_specimenNormal.lastOperation,_specimenNormal.actor.primary,_specimenNormal.actor.action,_specimenNormal.actor.phase);return false;}
 if(_beeBroadcastPending){if(!_enemies.actors.empty())return false;if((_beeBroadcastPending&0x10) && _specimenNormal.active && _specimenNormal.actor.family==12)_specimenNormal.actor.flags15a8|=1;_beeBroadcastPending=0;}
 return true;
}
bool ProbeEngine::specimenBeeKey(Common::KeyCode key,bool pressed,bool repeat){
 if(!specimenBeeCaptured())return false;
 if(!_paused && !_focusPaused && !_gameMenuOpen && !_inventoryOpen && !_boxOpen && _dialogPages.empty() && _saveMenuMode==kSaveMenuNone && pressed && !repeat &&
    (key==Common::KEYCODE_w || key==Common::KEYCODE_s || key==Common::KEYCODE_a || key==Common::KEYCODE_d))_specimenNormal.playerMashPressed=true;
 return true;
}
bool ProbeEngine::hitSpecimenBee(uint weaponClass){
 auto &n=_specimenNormal;if(!n.active || !n.enabled || n.scripted || n.failed || n.actor.health<=0 || !(n.actor.queryFlags&8) || !weaponClass || weaponClass>16)return false;
 n.actor.w13dc=weaponClass;n.actor.w13d8|=1;n.actor.w13e0=10.f;return true;
}

bool ProbeEngine::specimenBeeTarget(KnifeTarget &target)const{
 const auto &n=_specimenNormal;const auto&s=n.actor;
 if(!n.active || !n.enabled || n.scripted || n.failed || s.health<=0 || !(s.queryFlags&8) || int32(s.flags13b0)<0)return false;
 bool busy=false;if(!beePlayerBusy(s.w13d8,s.w13e0,busy) || busy)return false;
 Math::Vector3d center=s.position;
 if(n.bones.size()!=_specimen.beeModel.bones.size())return false;
 for(uint b=0;b<_specimen.beeModel.bones.size();++b)if(_specimen.beeModel.bones[b].animationId==n.body.bone){
  auto p=n.bones[b].getPosition();for(uint a=0;a<3;++a)p.getData()[a]*=s.scale.getData()[a];
  center=s.position+Math::Vector3d(p.x()*cosf(s.angles.y())+p.z()*sinf(s.angles.y()),p.y(),p.z()*cosf(s.angles.y())-p.x()*sinf(s.angles.y()));break;
 }
 //6AA990 iterates the actual root node10F0. Candidate Y uses mapped
 // bone1 worldY (not movement-body472B50's flattenedY), literal25/20.
 KnifeCapsule capsule;capsule.bottom=center;capsule.radius=25;capsule.height=20;
 target=KnifeTarget();target.actor=_enemies.actors.size();target.position=s.position;target.capsules.push_back(capsule);return true;
}
bool setupResidenceBee(ProbeEngine &e,BeeSceneState &state,const EnemyModel &asset,Common::Array<BeeSceneState> *peers,
  uint32 persistentId,uint32 setting,uint32 seed,const Math::Vector3d &position,float yaw,bool enabled){
 state=BeeSceneState();state.generation=++e._beeLifetimeSerial;
 e._specimenPlayerModel.mesh=e._playerMesh;e._specimenPlayerModel.bones=e._bones;
 BeeNativeOwner owner(e,state,asset,peers);
 if(!owner.setupCustom(persistentId,setting,seed,position,yaw,enabled)){state.failed=true;return false;}
 return true;
}
bool advanceResidenceBeeFrame(ProbeEngine &e,BeeSceneState &state,const EnemyModel &asset,Common::Array<BeeSceneState> *peers,float units){
 if(!state.active || state.failed)return false;
 BeeNativeOwner owner(e,state,asset,peers);
 if(!owner.frame(units,false)){state.failed=true;return false;}
 return true;
}
bool assignResidenceBeeMotion(ProbeEngine &e,BeeSceneState &state,const EnemyModel &asset,Common::Array<BeeSceneState> *peers,
  uint motion,uint start,uint flags,float duration){
 if(!state.initialized)return false;
 BeeNativeOwner owner(e,state,asset,peers);
 BeeCall request;request.operation=kBeeAssignPrimary;request.a=motion;request.b=start;request.c=flags;request.d=uint(duration);BeeReply reply;
 return owner.call(state.actor,request,reply);
}
bool residenceBeeTarget(const BeeSceneState &n,const EnemyModel &asset,uint actorSlot,KnifeTarget &target){
 const auto &s=n.actor;
 if(!n.active || !n.enabled || n.scripted || n.failed || s.health<=0 || !(s.queryFlags&8) || int32(s.flags13b0)<0)return false;
 bool busy=false;if(!beePlayerBusy(s.w13d8,s.w13e0,busy) || busy)return false;
 Math::Vector3d center=s.position;
 if(n.bones.size()!=asset.bones.size())return false;
 for(uint b=0;b<asset.bones.size();++b)if(asset.bones[b].animationId==n.body.bone){
  auto p=n.bones[b].getPosition();for(uint a=0;a<3;++a)p.getData()[a]*=s.scale.getData()[a];
  center=s.position+Math::Vector3d(p.x()*cosf(s.angles.y())+p.z()*sinf(s.angles.y()),p.y(),p.z()*cosf(s.angles.y())-p.x()*sinf(s.angles.y()));break;
 }
 KnifeCapsule capsule;capsule.bottom=center;capsule.radius=25;capsule.height=20;
 target=KnifeTarget();target.actor=actorSlot;target.position=s.position;target.capsules.push_back(capsule);return true;
}
bool hitResidenceBee(BeeSceneState &n,uint weaponClass){
 if(!n.active || !n.enabled || n.scripted || n.failed || n.actor.health<=0 || !(n.actor.queryFlags&8) || !weaponClass || weaponClass>16)return false;
 n.actor.w13dc=weaponClass;n.actor.w13d8|=1;n.actor.w13e0=10.f;return true;
}

} }
