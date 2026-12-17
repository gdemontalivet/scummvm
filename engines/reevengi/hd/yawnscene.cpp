/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "playerclassification.h"
#include "engines/reevengi/hd/yawnscenequery.h"
#include "engines/reevengi/hd/yawnseparation.h"
#include "engines/reevengi/hd/yawnclearance.h"
#include "engines/reevengi/hd/yawncontact.h"
#include "engines/reevengi/hd/yawnheadbind.h"
#include "engines/reevengi/hd/routeactorquery.h"
#include "engines/reevengi/hd/yawnweaponframe.h"
#include "engines/reevengi/hd/playercontact.h"
#include "engines/reevengi/hd/weaponvisibility.h"
#include "engines/reevengi/hd/motionrootsample.h"
#include "engines/reevengi/hd/motionmodelupdate.h"
#include "engines/reevengi/hd/motionframeevent.h"
#include "engines/reevengi/hd/render.h"
#include "common/debug.h"
#include "common/algorithm.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "common/system.h"
#include "math/quat.h"
#include <cmath>
namespace Reevengi { namespace HD {
namespace {
float yawnHeading(float angle){volatile float scaled=angle*.15915493667125701904f;volatile float product=float(int32(scaled))*6.2831854820251465f;float result=angle-product;if(angle<0)result+=6.2831854820251465f;if(result>3.1415927410125732f)result-=6.2831854820251465f;return result;}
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
class LibraryPropMotion final:public MotionControllerHost,public MotionAssignmentHost {
 LibraryYawnProp &_prop;
public:
 explicit LibraryPropMotion(LibraryYawnProp &p):_prop(p){}
 bool bind(MotionControllerModel &m,const MotionControllerBinding &r)override{
  if(r.channel>=3)return false;bool resolved=false;
  return assignMotionChannel(m.slots[r.channel],_prop.assignments[r.channel],r,nullptr,false,*this,resolved) && !resolved;
 }
 bool sampleAssignedCache(MotionChannelSlot&,MotionAssignmentState&,uint,float)override{return false;}
 bool assignSignals(MotionControllerState&,uint32,uint32)override{return false;}
 bool refreshSignal(MotionControllerState&,uint)override{return false;}
 bool signalWindow(MotionControllerState&,byte,uint,bool&)override{return false;}
};
bool poseLibraryProp(LibraryYawnNative &scene,LibraryYawnProp &prop,Common::String &error){
 if(prop.model>=4 || scene.models[prop.model].mesh.vertices.empty())return false;
 const auto &model=scene.models[prop.model];
 SceneActorTransform actor;actor.position=prop.position;
 const auto &e=prop.euler;const float sx=sinf(e.x()),cx=cosf(e.x()),sy=sinf(e.y()),cy=cosf(e.y()),sz=sinf(e.z()),cz=cosf(e.z());
 Math::Matrix4 rotation;rotation.setToIdentity();
 rotation(0,0)=cy*cz+sy*sx*sz;rotation(0,1)=-cy*sz+sy*sx*cz;rotation(0,2)=sy*cx;
 rotation(1,0)=cx*sz;rotation(1,1)=cx*cz;rotation(1,2)=-sx;
 rotation(2,0)=-sy*cz+cy*sx*sz;rotation(2,1)=sy*sz+cy*sx*cz;rotation(2,2)=cy*cx;
 const Math::Quaternion q(rotation);actor.rotation=Math::Vector4d(q.x(),q.y(),q.z(),q.w());
 SceneActorRoot root;MotionClip absent;
 return poseSceneActor(model,absent,0,root,actor,prop.pose,error,nullptr,&prop.normals);
}
bool libraryAutomaticContains(const RoomEvent &area,const Math::Vector3d &p){
 if(!area.enabled || area.areaType || area.polygon.size()!=4)return false;
 if(area.height){volatile float scaled=p.y()*.019999999552965164f;const int floor=int(scaled+.125f);if(floor<area.floor || floor>=area.floor+int(area.height))return false;}
 for(uint i=0;i<4;++i){const auto &a=area.polygon[i],&b=area.polygon[(i+1)&3];
  volatile float first=(p.z()-a.getY())*(b.getX()-a.getX());volatile float second=(p.x()-a.getX())*(b.getY()-a.getY());if(first-second>0)return false;}
 return true;
}


}
bool loadNativeYawnScene(Common::SeekableReadStream &file,const ArcIndex &archive,const EnemySpawns &spawns,
 const ProgressState &progress,Common::SharedPtr<YawnSceneState> &scene,Common::String &error,uint packedRoom){
 if((packedRoom!=0x210 && packedRoom!=0x216) || progress.character>1 || (packedRoom==0x210 && progress.character))return false;
 Common::SharedPtr<YawnSceneState> next(new YawnSceneState());
 next->packedRoom=packedRoom;next->scenario=packedRoom==0x216 ? kYawnSceneLibrary:kYawnSceneAttic;
 next->spawnPattern=packedRoom==0x216 ? 0:15;next->persistentEnemyId=packedRoom==0x216 ? 584:30;
 Common::File enemyFile;ArcIndex enemyArchive;
 if(!enemyFile.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/em/em30.arc"))) || !enemyArchive.load(enemyFile,error) ||
    !loadYawnModel(enemyFile,enemyArchive,spawns,packedRoom,next->spawnPattern,next->asset,error))return false;
 if(next->asset.name!="em30" || next->asset.bones.size()!=49 || next->asset.motionChannels.size()!=38 || next->asset.signals.size()!=256){error="Original attic Yawn resources are incomplete";return false;}
 for(const auto &resource:next->asset.motionChannels)if(!resource.bound || resource.auxiliaryCount || resource.auxiliaryOffset){error="Original Yawn auxiliary motion owner is unsupported";return false;}
 if(next->scenario==kYawnSceneAttic)for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path=="effect\\efl\\gm\\l_gm210_02"){
  if(!archive.readEntry(file,i,next->retreatEffectResource,error))return false;break;
 }
 if(next->scenario==kYawnSceneAttic && next->retreatEffectResource.size()!=3344){error="Original r210 retreat EFL provision is absent";return false;}
 if(next->scenario==kYawnSceneLibrary){
  const char *resources[]={"model\\ido\\ido084\\ido084","model\\ido\\ido157\\ido157","model\\item\\i092\\i092p","model\\item\\i034\\i034p"};
  const char *paths[]={nullptr,nullptr,"nativePC/arc/model/item/i092p.arc","nativePC/arc/model/item/i034p.arc"};
  for(uint m=0;m<4;++m){Common::File source;ArcIndex sourceArchive;
   if(m<2){if(!loadSceneActorModel(file,archive,resources[m],next->library.models[m],error)){error="Original r216 web resource "+Common::String(resources[m])+": "+error;return false;}}
   else{
    if(!source.open(Common::FSNode(ConfMan.getPath("path").join(paths[m])))){error="Cannot open original library world-item archive: "+Common::String(paths[m]);return false;}
    if(!sourceArchive.load(source,error) || !loadSceneActorModel(source,sourceArchive,resources[m],next->library.models[m],error))return false;
   }
   // Installed ido084/157 both author BSBlendAlpha; their depth states
   // differ (DSZTest / DSZTestWrite). Keep this opt-in local to these panes.
   if(m<2){
    auto &materials=next->library.models[m].materials;
    if(materials.size()!=1 || (materials[0].definition.blendState>>12)!=0x23baf ||
       (materials[0].definition.depthStencilState>>12)!=(m ? 0xb8139U:0x7d2f6U)){
     error="Original library pane material profile differs";return false;
    }
    materials[0].sourceAlphaBlend=true;
    materials[0].sourceAlphaDepth=m ? kSourceAlphaDepthWrite:kSourceAlphaDepthNoWrite;
   }
   // These exact constructors load static MODs; no MOT/MSL data owner is
   // present. Refuse unexpected animation assets instead of suppressing them.
   const char *motionPrefixes[]={"motion\\ido\\ido084","motion\\ido\\ido157","motion\\item\\i092","motion\\item\\i034"};
   const auto &ownerArchive=m<2 ? archive:sourceArchive;
   for(const auto &entry:ownerArchive.entries())if(entry.path.hasPrefix(motionPrefixes[m])){error="Unexpected library prop animation resource: "+entry.path;return false;}
  }
  for(uint p:{0U,1U,3U}){const auto path=Common::String::format("effect\\efl\\gm\\l_gm216_%02u",p);bool present=false;
   for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path==path){if(!archive.readEntry(file,i,next->library.effectResources[p],error))return false;present=true;break;}
   if(!present || next->library.effectResources[p].size()!=(p==3 ? 16448U:3344U)){error="Original library EFL provision is absent";return false;}
  }
 }
 for(const auto &clip:next->asset.signals)for(const auto &command:clip){const uint notice=command.sound&0x3f;if(!notice)continue;bool found=false;for(uint cue:next->motionAudioCues)found|=cue==notice-1;if(!found)next->motionAudioCues.push_back(notice-1);}
 next->loaded=true;scene=next;return true;
}
class YawnNativeOwner final:public YawnFrameHost,public YawnPathQueries,public YawnDamageEvents,
 public YawnSeparationHost,public YawnActorBaseHost,public YawnContactHost,public PlayerContactEvents,
 public YawnHeadBindHost,public YawnCaptureHost,
 public PlayerContactCollision,public PlayerDirectDamageEvents,public AtticEntry101Host,
 public MotionControllerHost,public MotionAssignmentHost,public MotionRefreshHost,public MotionBindingHost,
 public MotionRootSampleHost,public MotionChannelClockHost,public MotionSignalFrameHost,public MotionSignalIntervalHost,
 public LibraryYawnHost,public PlayerClimbHost {
 BeeCaptureManager _manager;
 ProbeEngine &_e;YawnSceneState &_n;const EnemyModel &_asset;
 CollisionLineSceneNotification _notification;
 bool _playerResource=false;
 MotionControllerModel _boundSignalModel;bool _boundSignalModelPresent=false,_boundSignalPlayer=false;
 LibraryYawnTask *_executingLibraryTask=nullptr;
 struct PlayerScope{bool &mode;explicit PlayerScope(bool &v):mode(v){mode=true;}~PlayerScope(){mode=false;}};
 YawnNativeMotion &anim(){return _playerResource ? _n.playerMotion:_n.motion;}
 const Common::Array<MotionClip>&clips()const{return _playerResource ? _e._motions:_asset.motions;}
 const Common::Array<PlayerBone>&skeleton()const{return _playerResource ? _e._bones:_asset.bones;}
 const Common::Array<MotionChannelResource>&resources()const{return _playerResource ? _e._playerMotionChannels:_asset.motionChannels;}
 MotionRefreshState &refresh(){return anim().refresh;}
 MotionAssignmentState &assignment(uint channel){return anim().assignments[channel];}
 bool refuse(uint operation){if(!_n.failed)_n.firstFailureOperation=operation;_n.lastOperation=operation;_n.failed=true;return false;}
 const MotionTrack *track(uint32 handle)const{
  if(!handle)return nullptr;const uint clip=handle>>16,index=(handle&65535)-1;
  return clip<clips().size() && index<clips()[clip].tracks.size() ? &clips()[clip].tracks[index]:nullptr;
 }
 bool rootReader(const MotionRefreshReader &reader,float frame,Math::Vector4d &sample)const{
  if(!reader.words[0]){sample=Math::Vector4d(0,0,0,1);return true;}
  const auto *source=track(reader.words[0]);if(!source)return false;sample=sampleTrack(*source,frame);
  for(uint i=0;i<4;++i)if(!std::isfinite(sample.getData()[i]))return false;return true;
 }
 MotionSignalState &signalState(){return _playerResource ? _n.playerMotion.signals:_n.motion.signals;}
 MotionSignalIntervals &intervalState(){return _playerResource ? _n.playerMotion.intervals:_n.motion.intervals;}
 MotionSignalFrameState &signalFrame(){return _playerResource ? _n.playerMotion.signalFrame:_n.motion.signalFrame;}
 const Common::Array<Common::Array<EnemyModel::Signal> > *signalBank(uint bank)const{
  if(!_playerResource)return bank==0 ? &_asset.signals:nullptr;
  if(!bank)return &_e._playerCommonSignals;
  if(bank==1)return &_e._playerOffsetSignals;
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
  _n.motionOwnerStage=30;
  const auto *resource=signalBank(bank);if(!resource || resource->empty())return false;
  if(clip>=resource->size())return true;
  for(const auto &command:(*resource)[clip])if(int32(command.frame)==frame){
   enqueueMotionSignal(signalState(),command.flags,command.sound);
   //487AF0 publishes a command word; actual5E2E00 audio consumption is later.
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

public:
 bool bind(MotionControllerModel &model,const MotionControllerBinding&r)override{
  _n.motionOwnerStage=10;
  const MotionChannelResource *resource=r.motion<resources().size() ? &resources()[r.motion]:nullptr;
  if(r.channel>=3)return false;bool resolved=false;
  if(!assignMotionChannel(model.slots[r.channel],assignment(r.channel),r,resource,true,*this,resolved))return false;
  _n.motionOwnerStage=13;
  _boundSignalModel=model;_boundSignalModelPresent=true;_boundSignalPlayer=_playerResource;return true;
 }
 bool sampleAssignedCache(MotionChannelSlot&,MotionAssignmentState&s,uint,float)override{return !s.auxiliaryCount && !s.auxiliaryOffset && s.auxiliaryCache.size()==4;}
 bool assignSignals(MotionControllerState&s,uint32 clip,uint32 start)override{
  _n.motionOwnerStage=20;
  const auto *resource=signalBank((clip>>8)&15);if(!resource || resource->empty())return false;
  if(!_boundSignalModelPresent || _boundSignalPlayer!=_playerResource)return false;auto &model=_boundSignalModel;
  _n.motionOwnerStage=21;
  if(!syncSignalSlots(model) || !resetMotionSignals(signalState(),s.frame) || !resetMotionSignalInterval(intervalState(),0))return false;
  intervalState().channels[0].motion=clip;_n.motionOwnerStage=22;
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
  return bindOrdinaryMotionChannel(s,m,channel,id==0xffff ? nullptr:&resources()[id],tracks,mapping,refresh().channelCount,*this);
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

 explicit YawnNativeOwner(ProbeEngine &e):_e(e),_n(*e._yawnScene),_asset(_n.asset){_notification.bound=true;_manager.bound=_manager.present=true;if(_n.capturer.capture.flags5C&1)_manager.slots[0]=&_n.capturer.capture;}
 bool headBindNode(byte id,YawnHeadBindNode &node,bool &present)override{
  if(!worldBone(false,id,node.world,present))return false;if(!present)return true;
  node.parentPresent=false;for(uint b=0;b<_asset.bones.size();++b)if(_asset.bones[b].animationId==id){const uint parent=_asset.bones[b].parent;if(parent!=255){if(parent>=_asset.bones.size())return false;return worldBone(false,_asset.bones[parent].animationId,node.parentWorld,node.parentPresent);}break;}return true;
 }
 bool headBindPhysicalHeading(float&heading)override{heading=_n.actor.yaw;return true;}
 bool resolve(const BeeCaptureIdentity&id,BeeCaptureActor*&actor)override{actor=nullptr;if(id.low==_n.player.identity.low && id.high==_n.player.identity.high)actor=&_n.player;else if(_n.active && id.low==_n.capturer.identity.low && id.high==_n.capturer.identity.high)actor=&_n.capturer;return true;}
 bool accept(BeeCaptureActor&p,bool&accepted)override{return acceptBeePlayerCapture(p,*this,accepted);}
 bool call(BeeCaptureActor&,const BeeCaptureCall&,BeeCaptureReply&)override;
 bool peers(const BeeCaptureActor&,Common::Array<BeeCapturePeer>&out)override{BeeCapturePeer peer;peer.queryFlags=_n.queryFlags;peer.family=26;peer.setting=_n.control.damage.setting;peer.primary=_n.control.damage.primary;peer.action=_n.control.damage.substate;peer.flags1444=_n.control.commonFlags;out.push_back(peer);return _e._enemies.actors.empty();}
 bool anchor(BeeCaptureActor&,const BeeCaptureActor&)override;
 bool captureCall(BeeCaptureActor&,const YawnCaptureCall&,YawnCaptureReply&)override;
 bool wave();
 bool setupMotion(bool player);
 bool assign(bool player,uint clip,uint start,uint flags,float blend);
 bool advanceModel(bool player);
 bool refreshModel(bool player);
 bool poseBoss(bool solve);
 bool consumeMotionAudio();
 bool spawn(uint pattern=0xffffffffU);
 bool tick(float units);
 bool commitPlayerDisplacement();
 bool movePlayerDisplacement(const Math::Vector3d&);
 bool playerRoomBody()const{return _n.scenario==kYawnSceneAttic&&(_n.player.primary1430==1||_n.player.primary1430==2)&&(_n.player.queryFF4&4);}
 bool advancePlayer();
 bool resetPlayerControl();
 bool aftermath();
 bool libraryTick();
 bool movieMotion(bool player,uint clip,uint start,uint flags,uint blend);
 bool resumeNativePlayer(uint mode);
 bool climbCall(PlayerClimbState&,const PlayerClimbRequest&)override;
 bool climbMarker(uint frame,bool &crossed)override;
 bool climbModelStatus(uint16 &status)override;
 bool call(const LibraryYawnCall&,LibraryYawnReply&)override;
 LibraryYawnProp *libraryProp(LibraryYawnActor actor);
 bool libraryCreateProp(uint model,uint selector,uint item,const Math::Vector3d &position,const Math::Vector3d &euler,LibraryYawnActor &out,bool activate);
 bool libraryUpdateProp(LibraryYawnProp &prop);
 const RouteActorRegistry &routeRegistry()const{return _n.scenario==kYawnSceneLibrary ? _n.library.routes:_n.routes.registry();}
 bool drainDamage();
 bool worldBone(bool player,uint id,Math::Matrix4 &world,bool &present)const;
 bool fail()const{return _n.failed;}
 YawnSceneLineQueries lines()const{return YawnSceneLineQueries(_e._roomCollision->lineScene,_n.path,_notification,sourceCollisionLineConfig());}
 YawnSceneSphere sphere(bool body)const{return YawnSceneSphere(*_e._roomCollision,_n.sphereManager,body ? _n.segmentSphereProfile:_n.rootSphereProfile,_n.sphereFrames);}
 bool actorBaseBone(byte id,Math::Vector3d &point,bool &present)override{Math::Matrix4 world;if(!worldBone(false,id,world,present))return false;if(present)point=world.getPosition();return true;}
 bool playerPresent()override{return true;}
 bool effectsSuppressed()override{return (_n.global28&16)!=0;}
 Math::Vector3d playerPoint()override{return _e._playerPosition;}
 int32 playerHealth()override{return _e._progress.health;}
 float playerHeading(const YawnControlState &s)override{return yawnHeading(atan2f(_e._playerPosition.x()-s.position.x(),_e._playerPosition.z()-s.position.z())-_n.actor.yaw);}
 Math::Vector3d bonePoint(uint bone)override{Math::Matrix4 world;bool present=false;if(!worldBone(false,bone,world,present)){refuse(0x501);return Math::Vector3d();}return present ? world.getPosition():_n.control.position;}
 Math::Vector3d playerBonePoint(uint bone)override{Math::Matrix4 world;bool present=false;if(!worldBone(true,bone,world,present)){refuse(0x502);return Math::Vector3d();}return present ? world.getPosition():_e._playerPosition;}
 float actorHeading()override{return _n.actor.yaw;}
 uint room()override{return _n.packedRoom;}
 uint playerPrimary()override{return _n.player.primary1430;}
 bool playerFemale()override{return _e._progress.character!=0;}
 int waypointCount()override{return int(_e._roomRoutes.points.size());}
 bool waypoint(uint i,Math::Vector3d &p)override{if(i>=_e._roomRoutes.points.size())return false;p=_e._roomRoutes.points[i].position;return true;}
 bool segment(const Math::Vector3d&a,const Math::Vector3d&b,bool&hit,Math::Vector3d&normal)override{return lines().path(a,b,hit,normal);}
 float physicalHeading()override{return _n.actor.yaw;}
 bool visibility(const Math::Vector3d&a,const Math::Vector3d&b,bool&hit)override{return lines().visibility(a,b,hit);}
 bool frame(YawnFrameOperation,YawnControlState&,CampaignRandom&)override;
 bool dispatch(uint primary,YawnControlState&s,float units,CampaignRandom&rng)override;
 uint invoke(YawnReactionOperation,YawnControlState&,CampaignRandom&,uint,uint,uint32,uint)override;
 bool blood(YawnDamageState&,const YawnHit&,CampaignRandom&)override;
 bool defeated(YawnDamageState&,CampaignRandom&)override{++_n.effectRequests;return true;} // Achievement output, never a campaign grant.
 bool counter(YawnDamageState&,CampaignRandom&)override{return _e._progress.campaign.set(2,_n.persistentEnemyId);}
 bool voice(YawnDamageState&,const YawnSoundRequest&r,CampaignRandom&)override{return _e._sound && _e._sound->yawnCue(r.cue,(_n.control.position-_e._playerPosition).length());}
 // Source471120 player-separation owner, distinct from the weapon capsule list.
 uint playerAction()override{return _n.player.busy13D8;}
 Math::Vector3d playerPendingDisplacement()override{return _n.pendingPlayer;}
 float playerRadius()override{return _n.playerBody.radius;}
 float playerFootOffset()override{return _n.playerBody.offset;}
 bool shiftPlayer(const Math::Vector3d&p)override{_n.pendingPlayer+=p;return true;}
 bool bodyOwnedByPlayer()override{return false;}
 bool shiftPlayerImmediately(const Math::Vector3d&p)override{if(_n.scenario==kYawnSceneAttic)return movePlayerDisplacement(p);_e._playerPosition+=p;return true;}
 bool separate(const Common::Array<YawnContactCircle>&circles)override{return resolveYawnPlayerCircles(circles,*this);}
 bool bodyPair(uint id,Math::Vector3d&p,Math::Vector3d&parent,bool&present)override;
 bool contactPlayer(YawnContactPlayer &p)override{p.present=true;p.position=_e._playerPosition;p.heading=_e._playerYaw;p.health=_e._progress.health;p.action=_n.player.busy13D8;p.actionFrame=_n.player.timer13E0;return true;}
 bool contactBone(byte id,Math::Vector3d&p,bool&present)override{return actorBaseBone(id,p,present);}
 bool previousContactPoint(byte id,Math::Vector3d&p)override{p=_n.cachedContactPoints[id];return true;}
 bool contactActorPoint(uint id,Math::Vector3d&p)override{p=bonePoint(id);return !_n.failed;}
 bool queryPlayer(const PlayerContactProfile&,const Math::Vector3d&,const Math::Vector3d&,uint,uint32,CampaignRandom&,uint&)override;
 bool reaction(const PlayerContactReaction&r,CampaignRandom&)override{PlayerHitIngressPacket p;p.hit=r;p.attackerLow=_n.capturer.identity.low;p.attackerHigh=_n.capturer.identity.high;_n.contactQueue.push_back(p);++_n.queuedContacts;return true;}
 bool contactPlayerReaction(uint reactionId,uint32 flags,float duration,float secondary,const Math::Vector3d &offset,uint damage)override{PlayerContactReaction r;r.reaction=reactionId;r.flags=flags;r.parameter=duration;r.secondary=secondary;r.vector=offset;r.damage=damage;return reaction(r,_e._campaignRandom);}
 bool obstructed(const Math::Vector3d &a,const Math::Vector3d &b,bool&blocked)const override;
 bool contactEffect(const YawnContactEffect&)override{++_n.effectRequests;return true;}
 bool contactCombatVoice(uint)override{++_n.vibrationRequests;return true;} // Native rumble capability declined; no substitute sound.
 bool contactHeadSound(uint cue,int)override{return _e._sound && _e._sound->yawnCue(cue,(_n.control.position-_e._playerPosition).length());}
 bool queueDirectDamage(const PlayerDirectDamagePacket&p,CampaignRandom&)override{_n.directQueue.push_back(p);++_n.queuedDirect;return true;}
 // Original event101 ownership.
 bool globalPauseWords(uint32&a,uint32&b)override{a=_n.global30;b=_n.global34;return true;}
 bool currentCamera(uint32 &camera)override{camera=_e._cameraIndex;return true;}
 bool cameraSettled(bool&settled)override{settled=_e._cameraIndex==_n.requestedCamera && _e._background.getPixels()!=nullptr;return true;}
 bool cameraWaitNotification(bool waiting)override{_n.cameraWaiting=waiting;return true;}
 bool selectCamera(uint camera,uint a,uint b)override{if(a || b || !_e.loadBackground(camera))return false;_n.requestedCamera=camera;return true;}
 bool globalBit(AtticEntryGlobalWord word,uint32 bit,bool set)override{auto &value=word==kAtticEntryGlobal2c ? _n.global2c:_n.global30;if(set)value|=1U<<bit;else value&=~(1U<<bit);return true;}
 bool campaignBit(uint32 bank,uint32 bit)override{return _e._progress.campaign.set(bank,bit);}
 bool music(AtticEntryMusicOperation operation)override{return _e._sound && _e._sound->atticEntryMusic(operation,_e._progress.character,_e._status);}
 bool player(AtticEntryActor &actor)override{actor=&_n.player;return true;}
 bool boundEnemy(uint32 slot,AtticEntryActor &actor)override{if(slot)return false;actor=_n.active ? &_n.capturer:nullptr;return true;}
 bool spawnEnemy(uint32 pattern,uint32 local,AtticEntryActor &actor)override{if(pattern!=15 || local || !spawn())return false;actor=&_n.capturer;return true;}
 bool bindEnemy(uint32 slot,AtticEntryActor actor)override{return !slot && actor==&_n.capturer;}
 bool suspendPlayer(AtticEntryActor actor)override{if(actor!=&_n.player)return false;memset(_e._keys,0,sizeof(_e._keys));_e._knifeInput=KnifeInput();_e._handgunReload=false;_e._running=false;_n.playerSuspended=true;_n.player.captureParameter1500=0;_n.player.busy13D8=0;_n.player.timer13E0=0;return true;}
 bool resumePlayer(AtticEntryActor actor,uint32 mode)override{if(actor!=&_n.player || mode)return false;_n.playerSuspended=false;memset(_e._keys,0,sizeof(_e._keys));return resetPlayerControl();}
 bool playerUsesActorPose(bool&uses)override{uses=false;return true;}
 bool pose(AtticEntryActor actor,AtticEntryPoseMethod,const Math::Vector3d &p,float yaw)override;
 bool query(AtticEntryActor actor,AtticEntryQueryOperation operation,uint32 mask)override{if(actor==&_n.player){if(operation==kAtticEntryQueryOr)_n.player.queryFF4|=mask;else _n.player.queryFF4&=mask;return true;}if(actor!=&_n.capturer)return false;if(operation==kAtticEntryQueryOr)_n.queryFlags|=mask;else _n.queryFlags&=mask;return true;}
 bool motion(AtticEntryActor actor,uint32 clip,uint32 a,uint32 b,uint32 c)override{return assign(actor==&_n.player,clip,a,b,float(c));}
 bool suspendBoss(AtticEntryActor actor)override;
 bool resumeBoss(AtticEntryActor actor)override;
 bool bindActorScene(uint32 kind,uint32 slot,AtticEntryActor actor)override{return kind==1 && !slot && actor==&_n.capturer;}
 bool controller(AtticEntryActor actor,uint32 primary,uint32 action,uint32 phase,uint32 parameter)override{if(actor!=&_n.capturer)return false;auto&d=_n.control.damage;d.primary=primary;d.substate=action;d.phase=phase;d.parameter=parameter;return true;}
 bool commonFlagsOr(AtticEntryActor actor,uint32 mask)override{if(actor!=&_n.capturer)return false;_n.control.commonFlags|=mask;return true;}
 bool roomSound(uint32 bank,uint32 cue)override{return bank==1 && _e._sound && _e._sound->roomCue(cue);}
 bool queueTask(uint32 family,uint32 event,uint32 a,uint32 b)override{if(a || b)return false;if(family==15 && event==52)return _e.activateYawnWeather();if(family==3 && event==104){_n.aftermathQueued=true;return true;}return false;}
 bool removeEvent()override{_n.entryQueued=false;return true;}
};
LibraryYawnProp *YawnNativeOwner::libraryProp(LibraryYawnActor actor){
 for(const auto &p:_n.library.props)if(p.get()==actor && !p->removed)return p.get();return nullptr;
}
bool YawnNativeOwner::libraryUpdateProp(LibraryYawnProp &p){
 p.body.position=p.position;p.body.yaw=p.euler.y();
 if(!poseLibraryProp(_n.library,p,_e._status))return false;
 if(p.registered){RouteActorRegistryEntry entry;entry.identity=p.identity;entry.packedCategory=6U<<5;entry.slot=0;entry.stateLow3=1;entry.queryFlags=p.queryFlags;entry.body=&p.body;
  return updateRouteActor(_n.library.routes,entry);
 }return true;
}
bool YawnNativeOwner::libraryCreateProp(uint model,uint selector,uint item,const Math::Vector3d &position,const Math::Vector3d &euler,LibraryYawnActor &out,bool activate){
 if(model>=4 || _n.library.props.size()>=32)return false;
 Common::SharedPtr<LibraryYawnProp> prop(new LibraryYawnProp());prop->model=model;prop->selector=selector;prop->item=item;prop->position=position;prop->euler=euler;
 prop->identity=(++_e._beeLifetimeSerial<<10)|(6U<<5);prop->body.extentX=prop->body.extentY=prop->body.extentZ=10;
 for(auto &slot:prop->modelOwner.slots){slot.weight=slot.previousStep=1;slot.status=2;}
 for(auto &owner:prop->assignments)owner.auxiliaryCache.resize(4);
 if(!libraryUpdateProp(*prop))return false;_n.library.props.push_back(prop);out=prop.get();++_n.library.propCreates;
 if(activate){LibraryYawnCall create(kLibraryActorCreate);create.actor=out;LibraryYawnReply reply;return call(create,reply);}return true;
}
bool YawnNativeOwner::movieMotion(bool player,uint clip,uint start,uint flags,uint blend){
 _playerResource=player;auto &motion=anim();
 if(motion.model.slots[1].id!=0xffff){MotionControllerBinding request;request.channel=1;request.motion=0xffff;
  if(!bind(motion.model,request)){_playerResource=false;return false;}}
 _playerResource=false;if(!assign(player,clip,start,flags,float(blend)))return false;
 if(player){_n.player.queryFF4|=0x40;_n.playerMovie1540=true;_n.player.primary1430=4;_n.player.action1434=_n.player.phase1438=_n.player.subphase143C=0;}
 else{_n.queryFlags|=0x40;_n.bossMovie1540=true;auto &d=_n.control.damage;d.primary=4;d.substate=d.phase=d.parameter=0;}
 return true;
}
bool YawnNativeOwner::resumeNativePlayer(uint mode){
 if(mode!=0 && mode!=5)return false;
 auto &p=_n.player;p.busy13D8=0;p.timer13E0=0;p.queryFF4|=12;
 const bool good=_e._progress.health>=_e._progress.maxHealth/2 && !(_e._progress.poisonFlags&5);
 const uint clip=good ? (p.subphase143C==0 ? 0x200:0):0x27;
 if(!assign(true,clip,0,0x11,float(mode)))return false;
 const bool held=p.motionSource15EC==1;p.motionSource15EC=held ? 2:0;p.motionSource15F0=held ? 4:0;p.motionSource15F4=0;
 p.queryFF4&=~0x40U;p.primary1430=1;p.action1434=0;p.phase1438=1;p.subphase143C=0;
 _n.playerSuspended=false;_n.playerModelOwned=false;_n.playerClip=0xffff;_n.playerPose.clear();
 _e._motionIndex=clip;_e._motionFrame=0;memset(_e._keys,0,sizeof(_e._keys));_e._knifeInput=KnifeInput();_e._handgunReload=false;
 return _e.updatePose();
}
bool YawnNativeOwner::call(const LibraryYawnCall &r,LibraryYawnReply &reply){
 auto &l=_n.library;_n.lastOperation=0x1000+r.operation;
 const bool player=r.actor==&_n.player,boss=r.actor==&_n.capturer;
 auto *prop=libraryProp(r.actor);
 bool ok=true;
 switch(r.operation){
 case kLibraryPauseWords:reply.a=_n.global30;reply.b=_n.global34;break;
 case kLibraryCurrentCamera:reply.a=_e._cameraIndex;break;
 case kLibraryCameraSettled:{bool settled=false;ok=cameraSettled(settled);reply.a=settled;break;}
 case kLibraryCameraNotification:_n.cameraWaiting=r.a!=0;break;
 case kLibrarySelectCamera:ok=selectCamera(r.a,r.b,r.c);break;
 case kLibraryCampaignRead:reply.a=_e._progress.campaign.get(r.a,r.b);break;
 case kLibraryCampaignSet:ok=_e._progress.campaign.set(r.a,r.b);break;
 case kLibraryCharacter:reply.a=_e._progress.character;break;
 case kLibraryGlobalBit:{if(r.b>=32 || (r.a!=0x2c && r.a!=0x30)){ok=false;break;}auto &word=r.a==0x2c ? _n.global2c:_n.global30;if(r.c)word|=1U<<r.b;else word&=~(1U<<r.b);break;}
 case kLibraryStageBind:ok=_n.packedRoom==0x216 && _e._roomCollision.get()!=nullptr && _e._enemies.actors.empty();if(ok){l.stageBound=true;l.routes.bound=true;}break;
 case kLibraryRoomVectors:l.room3c0=r.p;l.room3d0=r.q;break;
 case kLibraryFactoryProp:ok=r.b==19 && (r.a==82 || r.a==153) && libraryCreateProp(r.a==82 ? 0:1,r.a,0,r.p,Math::Vector3d(0,r.x,0),reply.actor,false);break;
 case kLibraryActorCreate:{
  if(!prop || prop->registered){ok=false;break;}prop->queryFlags|=1;
  RouteActorRegistryEntry entry;entry.identity=prop->identity;entry.packedCategory=6U<<5;entry.slot=0;entry.stateLow3=1;entry.queryFlags=prop->queryFlags;entry.body=&prop->body;
  ok=registerRouteActor(l.routes,entry);if(ok)prop->registered=true;break;
 }
 case kLibraryRotateActor:
  if(prop){prop->euler=r.p;ok=libraryUpdateProp(*prop);
   if(prop->event!=~0U)for(auto &pickup:_e._pickups)if(pickup.event==prop->event){pickup.pitch=r.p.x();pickup.yaw=r.p.y();pickup.roll=r.p.z();}}
  else if(boss && r.p.x()==0 && r.p.z()==0)_n.actor.yaw=r.p.y();else ok=false;break;
 case kLibraryActorQueryOr:if(prop){prop->queryFlags|=r.a;ok=libraryUpdateProp(*prop);}else ok=false;break;
 case kLibraryActorPost:ok=prop && libraryUpdateProp(*prop);break;
 case kLibraryMotion680fb0:
  if(prop){LibraryPropMotion owner(*prop);ok=assignControllerMotion(prop->controller,&prop->modelOwner,r.a,r.b,r.c,float(r.d),Math::Vector3d(),&owner);}
  else if(player || boss)ok=assign(player,r.a,r.b,r.c,float(r.d));else ok=false;break;
 case kLibraryMotion571e20:ok=(player || boss) && movieMotion(player,r.a,r.b,r.c,r.d);break;
 case kLibraryBindItem:if(r.a>=8 || (r.actor && !prop))ok=false;else{l.items[r.a]=r.actor;if(prop)prop->slot=r.a;}break;
 case kLibraryBindEnemy:ok=!r.a && (!r.actor || (boss && _n.active));break;
 case kLibraryPickup481e50:
 case kLibraryPickup481c40:{
  const bool herb=r.operation==kLibraryPickup481e50;RoomPickup pickup;
  pickup.item=herb ? r.b:r.a;pickup.quantity=herb ? r.c:r.b;pickup.collectedBit=herb ? r.d:r.c;pickup.event=herb ? r.e:r.d;
  pickup.sourceMask=herb ? r.a:0x37;pickup.sourceFlags=herb ? r.f:r.e;
  if(pickup.event>=_e._events.size() || _e._events[pickup.event].polygon.size()!=4){ok=false;break;}
  if(!pickupAvailable(pickup,_e._progress)){reply.actor=nullptr;break;}
  const auto &area=_e._events[pickup.event];for(const auto &p:area.polygon){pickup.position.x()+=p.getX()*.25f;pickup.position.z()+=p.getY()*.25f;}
  pickup.position.y()=float(area.floor)*50;
  if(!herb)pickup.position+=r.p;pickup.yaw=r.x;
  if(!_e.publishLibraryYawnPickup(pickup,_e._status)){ok=false;break;}
  if(!libraryCreateProp(herb ? 3:2,0,pickup.item,pickup.position,Math::Vector3d(0,pickup.yaw,0),reply.actor,true)){ok=false;break;}
  prop=libraryProp(reply.actor);prop->collected=pickup.collectedBit;prop->event=pickup.event;
  if(!herb)++l.rewardCreates;break;
 }
 case kLibraryDisplay481f10:ok=r.a==92 && r.b==19 && libraryCreateProp(2,0,92,r.p,r.q,reply.actor,true);break;
 case kLibraryRoomValue4d5100:ok=_e._sound && _e._sound->setFootRegionEnabled(r.a,r.b!=0,_e._status);break;
 case kLibraryBindEnemyIdentity:ok=!r.a && r.b==584 && _n.persistentEnemyId==584;break;
 case kLibraryPreloadEnemy:ok=r.a==26 && _asset.name=="em30" && _asset.bones.size()==49;break;
 case kLibraryAreaEnabled:if(r.a>=_e._events.size())ok=false;else _e._events[r.a].enabled=r.b!=0;break;
 case kLibraryRegisterCallback:if(r.c || r.d)ok=false;else if(r.a==1 && r.b==105)l.callback105=true;else if(r.a==2 && r.b==106)l.callback106=true;else ok=false;break;
 case kLibraryQueueTask:
  if(r.a!=15 || r.b<100 || r.b>106 || r.b==101 || r.c || r.d){ok=false;break;}
  if(l.taskActive[r.b-100]){
   if(r.b!=105 || l.extraTasks.size()>=8){ok=false;break;}
   Common::SharedPtr<LibraryYawnQueuedTask> task(new LibraryYawnQueuedTask());ok=initializeLibraryYawnTask(r.b,task->state);if(ok){task->birth=_n.frameCount;l.extraTasks.push_back(task);}break;
  }
  ok=initializeLibraryYawnTask(r.b,l.tasks[r.b-100]);if(ok){l.taskActive[r.b-100]=true;l.taskBirth[r.b-100]=_n.frameCount;}break;
 case kLibraryCutRemap:if(r.a>=19 || r.b>=19)ok=false;else l.cutMap[r.a]=r.b;break;
 case kLibrarySpawnEnemy:ok=!r.b && spawn(r.a);if(ok)reply.actor=&_n.capturer;break;
 case kLibraryMusicSelectorWrite:ok=_e._sound && _e._sound->libraryMusicSelectorWrite(r.a,r.b,_e._status);break;
 case kLibraryMusicStart:ok=r.a==0x5c71c && _e._sound && _e._sound->libraryMusicPlaySlot0(_e._status);break;
 case kLibraryMusicStop:ok=!r.a && !r.b && r.c==3000 && r.d==1 && _e._sound && _e._sound->libraryMusicStopSlot0(r.c,_e._status);break;
 case kLibraryPlayer:reply.actor=&_n.player;break;
 case kLibraryEnemy:if(r.a)ok=false;else reply.actor=_n.active ? &_n.capturer:nullptr;break;
 case kLibraryItem:if(r.a>=8)ok=false;else reply.actor=libraryProp(l.items[r.a]);break;
 case kLibraryActorScalar:
  if(player && r.a==0x1044)reply.a=_n.playerMotion.controller.result;
  else if(boss && r.a==0x1044)reply.a=_n.motion.controller.result;
  else if(boss && r.a==0x13bc)reply.a=uint32(_n.control.damage.health);
  else if(boss && r.a==0x1444)reply.a=_n.control.commonFlags;
  else if(player && r.a==0x1a40)reply.a=_n.playerState1A40; //69D990 reads only;69E3BB publishes after the player update.
  else ok=false;break;
 case kLibraryRemoveActor:
  if(!prop || !prop->registered)ok=false;else{ok=removeRouteActor(l.routes,prop->identity);if(ok){prop->registered=false;prop->removed=true;++l.propRemovals;}}break;
 case kLibrarySuspendPlayer:
  ok=player && suspendPlayer(r.actor);if(ok){_n.player.motionSource15EC=3;_n.player.motionSource15F0=_n.player.motionSource15F4=0;_n.player.queryFF4|=0x40;_n.player.primary1430=6;_n.player.action1434=_n.player.phase1438=_n.player.subphase143C=0;}break;
 case kLibraryResumePlayer:ok=player && resumeNativePlayer(r.a);break;
 case kLibraryPlayer6a4c40:ok=player && resetPlayerControl();break;
 case kLibrarySuspendBoss:ok=boss && suspendBoss(r.actor);break;
 case kLibraryPose6818c0:ok=(player || boss) && pose(r.actor,kAtticEntryActorPose6818c0,r.p,r.x);break;
 case kLibraryPose681790:
  // All reached library681790 vectors contain full yaw-only Euler. Retain
  // literal yaw7 radians, and refuse unsupported physical pitch/roll.
  ok=(player || boss) && r.q.x()==0 && r.q.z()==0 && pose(r.actor,kAtticEntryActorPose6818c0,r.p,r.q.y());
  if(ok && player)_n.pendingPlayer=_n.playerResidual=Math::Vector3d();break;
 case kLibraryController:ok=boss && controller(r.actor,r.a,r.b,r.c,r.d);break;
 case kLibraryEffectRequest:{
  if(!boss || ! _n.active || r.b || r.a>=4 || l.effectResources[r.a].empty() || (r.c && r.a!=3)){ok=false;break;}
  LibraryYawnEffect effect;effect.handle.identity=++l.effectSerial;effect.handle.slot=uint(l.effects.size());effect.provision=r.a;effect.ownerIdentity=_n.capturer.identity.low;effect.ownerSlot=_n.capturer.identity.high;effect.active=true;effect.retained=r.c!=0;
  l.effects.push_back(effect);++_n.effectSpawns;reply.handle=effect.handle;if(r.c)l.retainedEffect=effect.handle;break;
 }
 case kLibrarySceneContext:reply.actor=l.stageBound ? &l:nullptr;ok=l.stageBound;break;
 case kLibraryEffectRelease:{
  if(r.handle.identity!=l.retainedEffect.identity || r.handle.slot!=l.retainedEffect.slot || r.handle.slot>=l.effects.size()){ok=false;break;}
  auto &effect=l.effects[r.handle.slot];ok=effect.active && effect.retained && effect.handle.identity==r.handle.identity;
  if(ok){effect.active=false;l.retainedEffect=LibraryYawnHandle();reply.handle=l.retainedEffect;++_n.effectReleases;}break;
 }
 case kLibraryRoomSound:ok=r.a==1 && _e._sound && _e._sound->roomCue(r.b);break;
 case kLibraryRoomPositionalSound:ok=r.a==2 && r.c==1 && _e._sound && _e._sound->libraryCeilingCue(r.b,r.p,_e._playerPosition);if(ok)++l.ceilingSounds;break;
 case kLibraryRandomWord:reply.a=_e._campaignRandom.next();break;
 case kLibraryRoom4f1bb0:l.hud=r.a!=0;if(r.a)_n.player.queryFF4|=0x12;else _n.player.queryFF4&=~0x12U;break;
 case kLibraryRoom4f1ab0:l.presentation=r.a!=0;break;
 case kLibraryRoom668Read:reply.a=l.room668;break;
 case kLibraryRoom668Write:l.room668=r.a;break;
 case kLibraryFadeOut:case kLibraryFadeIn:
  ok=r.x>0 && std::isfinite(r.x) && !r.a;if(ok){l.fadeFrom=l.fadeLevel;l.fadeTarget=r.operation==kLibraryFadeIn ? 1:0;l.fadeDuration=r.x;l.fadeElapsed=0;}break;
 case kLibraryRumble:++_n.vibrationRequests;break; //Explicit absent native haptics output, not substitute audio.
 case kLibraryGlobalE478cWrite:l.globalE478c=r.a;break;
 case kLibraryModalBegin:{const auto *message=findMessageById(_e._roomMessages,r.a);ok=!r.b && message && _e.showMessage(message->text);break;}
 case kLibraryModalSettled:reply.a=_e._dialogPages.empty();break;
 case kLibraryJillCompletion:ok=_e.completeLibraryYawn(r.a,r.b);break;
 case kLibraryRemoveEvent:ok=_executingLibraryTask && _executingLibraryTask->event==r.a && r.b<=1;break;
 default:ok=false;break;
 }
 if(!ok){if(_e._status.empty())_e._status=Common::String::format("Library event%u operation%u refused",r.sourceEvent,r.operation);return refuse(0x1000+r.operation);}return true;
}
bool YawnNativeOwner::worldBone(bool player,uint id,Math::Matrix4 &world,bool &present)const{
 const auto &skeleton=player ? _e._bones:_asset.bones;
 const auto &pose=player ? (_n.playerModelOwned ? _n.playerMotion.bones:_e._playerBonePose):_n.actor.bonePose;
 present=false;if(pose.size()!=skeleton.size())return false;
 for(uint b=0;b<skeleton.size();++b)if(skeleton[b].animationId==byte(id)){
  const float yaw=player ? _e._playerYaw:_n.actor.yaw;
  Math::Matrix4 root;root.setToIdentity();root(0,0)=root(2,2)=cosf(yaw);root(0,2)=sinf(yaw);root(2,0)=-sinf(yaw);root.setPosition(player ? _e._playerPosition:_n.control.position);
  world=root*pose[b];present=true;break;
 }return true;
}
bool YawnNativeOwner::setupMotion(bool player){
 _playerResource=player;auto &a=anim();a=YawnNativeMotion();a.refresh.resourceBound=true;a.refresh.channelCount=player ? 2:3;a.refresh.fourthSlot.status=2;
 a.refresh.bones.resize(skeleton().size());a.refresh.transitions.resize(skeleton().size());
 for(uint b=0;b<skeleton().size();++b){auto &out=a.refresh.bones[b];out.position=out.bindPosition=skeleton()[b].localBind.getPosition();out.rotation=Math::Quaternion(skeleton()[b].localBind);out.scale=Math::Vector3d(1,1,1);}
 for(uint c=0;c<4;++c){a.refresh.channels[c].bones.resize(skeleton().size());a.assignments[c].auxiliaryCache.resize(4);}
 for(auto &slot:a.model.slots){slot.weight=1;slot.previousStep=1;slot.status=2;}
 a.controller.signalsBound=true;_playerResource=false;return true;
}
bool YawnNativeOwner::assign(bool player,uint clip,uint start,uint flags,float blend){
 _playerResource=player;auto &a=anim();_n.motionOwnerStage=1;
 const bool valid=clip<clips().size() && clip<resources().size() && clips()[clip].frames;
 const bool ok=valid && assignControllerMotion(a.controller,&a.model,clip,start,flags,blend,Math::Vector3d(),this);
 if(ok)for(uint i=0;i<3;++i)a.signals.markers[i]=a.controller.markers[i];
 if(ok && player){_n.playerClip=clip;_n.playerModelOwned=true;Common::Array<Math::Vector3d> unused;if(!posePlayer(_e._playerMesh,_e._bones,&_e._motions[clip],float(start),unused,_e._status,false,&_n.playerMotion.bones)){_playerResource=false;return false;}}
 if(!ok){_e._status=Common::String::format("Yawn assign refused player%u clip%u start%u flags%x blend%.9g ownerstage%u ctrl(id%u frame%.9g speed%.9g) slots(id%u/%.9g/%.9g,id%u/%.9g/%.9g,id%u/%.9g/%.9g): %s",player,clip,start,flags,blend,_n.motionOwnerStage,a.controller.motion,a.controller.frame,a.controller.speed,a.model.slots[0].id,a.model.slots[0].frame,a.model.slots[0].weight,a.model.slots[1].id,a.model.slots[1].frame,a.model.slots[1].weight,a.model.slots[2].id,a.model.slots[2].frame,a.model.slots[2].weight,_e._status.c_str());warning("HD native Yawn assign: %s",_e._status.c_str());}
 _playerResource=false;return ok;
}
bool YawnNativeOwner::refreshModel(bool player){
 _playerResource=player;auto &a=anim();a.model.units=_n.units;a.controller.previousInteger=uint32(a.controller.frame);
 if(!maintainMotionController(a.controller,&a.model,this) || !advanceSignals(a.controller,a.model) || !refreshMotionChannels(a.refresh,a.model,*this)){_playerResource=false;return false;}
 MotionRootState roots[4];MotionChannelSlot slots[4];for(uint c=0;c<a.refresh.channelCount;++c){roots[c]=a.refresh.channels[c].roots;slots[c]=motionRefreshSlot(a.refresh,a.model,c);}
 SceneActorTransform transform;transform.position=player ? _e._playerPosition:_n.control.position;
 const float yaw=player ? _e._playerYaw:_n.actor.yaw;transform.rotation=Math::Vector4d(0,sinf(yaw/2),0,cosf(yaw/2));MotionRootResult result;
 if(!sampleMotionRoots(slots,roots,a.refresh.channelCount,_n.units,*this,transform,result)){_playerResource=false;return false;}
 for(uint c=0;c<a.refresh.channelCount;++c)a.refresh.channels[c].roots=roots[c];
 // Current native actor transforms expose yaw. Refuse a genuinely reached
 // pitch/roll gameplay root rather than silently discarding authored motion.
 if(fabsf(transform.rotation.x())>1e-6f || fabsf(transform.rotation.z())>1e-6f){_playerResource=false;return false;}
 const float physicalYaw=atan2f(2*transform.rotation.w()*transform.rotation.y(),1-2*transform.rotation.y()*transform.rotation.y());
 if(player){
  // Ordinary/damage roots still belong to the current player's room body.
  // Authored movies, capture anchoring and the library climb retain their
  // distinct placement owners rather than being flattened onto a floor.
  const bool roomBody=playerRoomBody();
  if(roomBody){if(!movePlayerDisplacement(transform.position-_e._playerPosition)){_playerResource=false;return false;}}
  else _e._playerPosition=transform.position;
  _e._playerYaw=physicalYaw;
 }else{_n.control.position=_n.actor.position=transform.position;_n.actor.yaw=physicalYaw;}
 _playerResource=false;return true;
}
bool YawnNativeOwner::advanceModel(bool player){
 _playerResource=player;auto &a=anim();
 for(uint c=0;c<a.refresh.channelCount;++c)if(!advanceMotionChannel(motionRefreshSlot(a.refresh,a.model,c),_n.units,c,*this)){_playerResource=false;return false;}
 const bool ok=publishMotionControllerFrame(a.controller,&a.model);
 if(player)_n.player.frame1018=a.controller.frame;
 _playerResource=false;return ok;
}
bool YawnNativeOwner::spawn(uint selected){
 if(selected==0xffffffffU)selected=_n.spawnPattern;
 if(_n.active || selected>=_e._enemySpawns.patterns.size() ||
    (_n.scenario==kYawnSceneAttic ? selected!=15:selected>1))return false;
 const auto &pattern=_e._enemySpawns.patterns[selected];if(pattern.count!=1 || pattern.first>=_e._enemySpawns.spawns.size() || pattern.resources[0]!=26)return false;
 const auto &spawn=_e._enemySpawns.spawns[pattern.first];
 _n.capturer=BeeCaptureActor();_n.actor=EnemyActor();_n.body=YawnBodyState();_n.base=YawnActorBaseState();
 for(auto &point:_n.cachedContactPoints)point=Math::Vector3d();_n.wavePhase=_n.postEffectClock=0;_n.postEffectStamp=0;_n.following=true;
 if(!initializeYawnControl(_n.packedRoom,spawn.setting,_e._progress.supplyDifficulty,spawn.position,spawn.angles.y(),_e._campaignRandom,_n.control) || !setupMotion(false))return false;
 _n.spawnPattern=selected;
 _n.generation=++_e._beeLifetimeSerial;_n.capturer.identity.low=(_n.generation<<10)|0x80;_n.capturer.identity.high=(1U<<16)|2;
 _n.capturer.position=_n.control.position;
 _n.actor.source=pattern.first;_n.actor.persistentId=_n.persistentEnemyId;
 _n.actor.position=_n.control.position;_n.actor.yaw=_n.control.front.heading;_n.actor.scale=1;_n.actor.health=_n.control.damage.health;_n.actor.maxHealth=_n.control.maximumHealth;
 _n.queryFlags=0x2f;_n.path=sourceYawnPathLineProfile();_n.active=true;
 if(!assign(false,0,0,0,10) || !poseEnemy(_asset,_n.actor,_e._status))return false;
 _n.motion.bones=_n.actor.bonePose;_n.initialized=true;return true;
}
bool YawnNativeOwner::pose(AtticEntryActor actor,AtticEntryPoseMethod,const Math::Vector3d &p,float yaw){
 if(actor==&_n.player){_e._playerPosition=p;_e._playerYaw=yaw;_n.player.position=p;return true;}
 if(actor!=&_n.capturer)return false;_n.control.position=_n.actor.position=p;_n.actor.yaw=yaw;_n.control.front.heading=yaw;_n.capturer.position=p;return true;
}
bool YawnNativeOwner::suspendBoss(AtticEntryActor actor){
 if(actor!=&_n.capturer)return false;
 _n.capturer.captureParameter1500=0;_n.queryFlags|=0x40;_n.control.damage.primary=4;_n.suspended=true;_n.bossMovie1540=false;
 for(auto &joint:_n.control.joints)joint.enabled=false;
 return assignControllerHead(_n.motion.controller,&_n.motion.model,0xffff,0,0,this);
}
bool YawnNativeOwner::resumeBoss(AtticEntryActor actor){
 if(actor!=&_n.capturer)return false;
 _n.capturer.captureParameter1500=0;_n.queryFlags&=~0x40U;_n.suspended=false;
 for(auto &joint:_n.control.joints)joint.enabled=true;
 return assignControllerHead(_n.motion.controller,&_n.motion.model,21,0x11,0,this);
}
bool YawnNativeOwner::bodyPair(uint id,Math::Vector3d &p,Math::Vector3d &parent,bool &present){
 present=false;for(uint b=0;b<_asset.bones.size();++b)if(_asset.bones[b].animationId==id){
  const uint index=_asset.bones[b].parent;if(index==255)return true;if(index>=_asset.bones.size())return false;
  p=bonePoint(id);parent=bonePoint(_asset.bones[index].animationId);present=!_n.failed;return present;
 }return true;
}
bool YawnNativeOwner::obstructed(const Math::Vector3d&a,const Math::Vector3d&b,bool &blocked)const{
 CollisionSceneSegmentResult result;CollisionExtendedQuery profile;
 profile.filter.options=15;profile.filter.groupMask=profile.filter.bucketMask=1;profile.filter.triangleMask=0x100;
 if(!queryCollisionSceneSegment(_e._roomCollision->lineScene,profile,_notification,sourceCollisionLineConfig(),a,b,nullptr,nullptr,result))return false;
 blocked=result.classification!=0;return true;
}
bool YawnNativeOwner::queryPlayer(const PlayerContactProfile &profile,const Math::Vector3d&a,const Math::Vector3d&b,uint parameter,uint32 flags,CampaignRandom&rng,uint&status){
 PlayerContactState player;player.present=true;player.health=_e._progress.health;player.latch=_n.player.busy13D8;player.invulnerability=_n.player.timer13E0;
 player.primary=_e._progress.character;player.radius=40;player.height=170;player.feet=_e._playerPosition;player.root=playerBonePoint(0);
 player.rotation=Math::Vector4d(0,sinf(_e._playerYaw/2),0,cosf(_e._playerYaw/2));PlayerContactResult result;
 if(_n.failed || !applyPlayerContact(player,profile,a,b,parameter,flags,_e._progress.supplyDifficulty==3,rng,*this,*this,result))return false;
 status=result.status;if(status)++_n.contacts;return true;
}
bool YawnNativeOwner::drainDamage(){
 _n.ingress.health=_e._progress.health;_n.ingress.latch=_n.player.busy13D8;_n.ingress.invulnerability=_n.player.timer13E0;_n.ingress.heading=_e._playerYaw;
 _n.ingress.primary=_n.player.primary1430;_n.ingress.action=_n.player.action1434;_n.ingress.phase=_n.player.phase1438;_n.ingress.parameter=_n.player.subphase143C;
 _n.ingress.modelFlags=_n.player.model1530;_n.ingress.statusFlags=_e._progress.poisonFlags;
 for(const auto &packet:_n.contactQueue){bool accepted=false;if(!receivePlayerHit(_e._progress,_n.ingress,packet,_e._campaignRandom,accepted))return false;}
 _n.contactQueue.clear();auto &p=_n.player;const auto&i=_n.ingress;
 p.busy13D8=i.latch;p.timer13E0=i.invulnerability;p.primary1430=i.primary;p.action1434=i.action;p.phase1438=i.phase;p.subphase143C=i.parameter;_e._playerYaw=i.heading;
 for(const auto &packet:_n.directQueue){PlayerDirectDamageState victim;victim.bound=victim.present=true;victim.identityLow=p.identity.low;victim.identityHigh=p.identity.high;victim.health=_e._progress.health;bool accepted=false;if(!receivePlayerDirectDamage(_e._progress,victim,packet,_e._campaignRandom,accepted))return false;}
 _n.directQueue.clear();return true;
}
bool YawnNativeOwner::blood(YawnDamageState&,const YawnHit&,CampaignRandom &rng){
 //5D3E80 owns one direct shared draw; the EFL presentation requests are
 // retained separately from health/controller state.
 rng.next();++_n.effectRequests;return true;
}
bool YawnNativeOwner::consumeMotionAudio(){
 //5E2E00 follows Yawn's actual emptyDC callback, consumes each queued
 // canonical highbyte minusONE, clears it, then572BC0 owns the model update.
 for(uint i=0;i<3;++i){const byte notice=byte(_n.motion.controller.markers[i]>>8);if(!notice)continue;
  if(!_e._sound || !_e._sound->yawnMotionCue(notice-1,(_n.control.position-_e._playerPosition).length())){_e._status=Common::String::format("Original Yawn queued MSL cue%u refused",notice-1);return false;}
  ++_n.motionAudioRequests;++_n.motionCueRequests[notice-1];
  _n.motion.controller.markers[i]&=0xff;_n.motion.signals.markers[i]&=0xff;
 }return true;
}
bool YawnNativeOwner::poseBoss(bool solve){
 if(!consumeMotionAudio())return false;
 //5E2E60 snapshots the five E0-created anchors before7FDEF0 changes pose.
 // These are distinct from the33 tail-solver points and render geometry.
 for(uint bone:{2U,0U,18U,22U,26U}){Math::Matrix4 world;bool present=false;if(!worldBone(false,bone,world,present))return false;if(present)_n.cachedContactPoints[bone]=world.getPosition();}
 if(!refreshModel(false))return false;
 auto &actor=_n.actor;const auto &model=_n.motion.model;
 actor.motion=_n.motion.controller.motion;actor.frame=model.slots[0].frame;
 actor.secondaryMotion=model.slots[1].id;actor.secondaryFrame=model.slots[1].frame;actor.secondaryWeight=actor.secondaryMotion==0xffff ? 0:_n.motion.controller.weight;
 actor.tertiaryMotion=model.slots[2].id;actor.tertiaryFrame=model.slots[2].frame;actor.tertiaryWeight=actor.tertiaryMotion==0xffff ? 0:uint(CLIP(model.slots[2].weight,0.f,1.f)*255);
 actor.position=_n.control.position;
 if(solve){
  const auto segmentSphere=sphere(true),rootSphere=sphere(false);
  class Body final:public YawnBodyCollision{const YawnSceneSphere &_s;public:Body(const YawnSceneSphere&s):_s(s){}bool sweep(const Math::Vector3d&a,const Math::Vector3d&b,float radius,Math::Vector3d&out,bool&hit)const override{return _s.sweep(a,b,radius,out,hit);}}body(segmentSphere);
  class Root final:public YawnMotionCollision{const YawnSceneSphere &_s;public:Root(const YawnSceneSphere&s):_s(s){}bool sweep(const Math::Vector3d&a,const Math::Vector3d&b,float radius,Math::Vector3d&out,bool&hit)const override{return _s.sweep(a,b,radius,out,hit);}}root(rootSphere);
  YawnMovementInput input;input.player=_e._playerPosition;input.path=_n.control.path;input.velocity=_n.control.localVelocity;
  if(_n.following){if(!poseYawnMovement(_asset,actor,_n.body,_n.control.damage,_n.control.front,_n.control.commonFlags,_n.units,input,_e._campaignRandom,_e._status,&body,&root)){
    _e._status=Common::String::format("%s; pos(%.9g,%.9g,%.9g), vel(%.9g,%.9g,%.9g), path(%.9g,%.9g,%.9g), yaw%.9g heading%.9g turn%.9g head%u units%.9g motions%u/%u/%u weights%u/%u",_e._status.c_str(),actor.position.x(),actor.position.y(),actor.position.z(),input.velocity.x(),input.velocity.y(),input.velocity.z(),input.path.x(),input.path.y(),input.path.z(),actor.yaw,_n.control.front.heading,_n.control.front.turn,_n.control.damage.headBone,_n.units,actor.motion,actor.secondaryMotion,actor.tertiaryMotion,actor.secondaryWeight,actor.tertiaryWeight);return false;
   }}
  else if(!poseYawnBody(_asset,actor,_n.body,_n.control.damage,_n.control.commonFlags,_n.units,_e._campaignRandom,_e._status,&body))return false;
 }else if(!poseEnemy(_asset,actor,_e._status))return false;
 _n.control.position=actor.position;_n.capturer.position=actor.position;_n.motion.bones=actor.bonePose;
 if(!retainLocalPose(_n.motion.refresh,_asset.bones,actor.bonePose))return false;
 return advanceModel(false);
}
bool YawnNativeOwner::frame(YawnFrameOperation operation,YawnControlState &s,CampaignRandom &rng){
 if(_n.failed)return false;
 _n.lastOperation=0x100+operation;
 switch(operation){
 case kYawnFrameBaseActor:return advanceYawnActorBase(_n.base,*this);
 case kYawnFrameBaseVirtual:return true; // Actual Yawn vtableCC=462C70 empty.
 case kYawnFrameDamage:{YawnDamageResult result;const auto before=s.damage.health;if(!consumeYawnHit(s,rng,*this,*this,result))return false;if(result.consumed){++_n.damageHits;_n.actor.health=MAX<int32>(0,s.damage.health);debug("HD native Yawn hit: %d -> %d, bone%u",before,s.damage.health,s.pendingHit.bone);}return true;}
 case kYawnFrameBodyFinalize:return advanceYawnBodyDimensions(_n.base.body);
 case kYawnFrameBodyPost:return advanceYawnPlayerSeparation(s,_n.units,*this);
 case kYawnFrameEffectsPost:{
  _n.postEffectClock+=_n.units;
  if((_n.queryFlags&2) && s.movementStep>=_n.units*.5f){const uint32 stamp=uint32(int64(_n.postEffectClock));if(_n.postEffectStamp!=stamp){_n.postEffectStamp=stamp;const uint first=(_n.global28&16) ? 28:44,last=(_n.global28&16) ? 32:49;for(uint bone=first;bone<last;++bone)if((stamp&7)==(bone&3)*2){const auto point=bonePoint(bone);(void)point;++_n.effectRequests;}}}
  return true;
 }
 case kYawnFramePoisonCapture:return contactPlayerReaction(35,1,10,0,Math::Vector3d(),0);
 default:return false;
 }
}
bool YawnNativeOwner::dispatch(uint primary,YawnControlState &s,float units,CampaignRandom&rng){
 if(primary==1)return advanceYawnPrimary1Action(s,units,rng,*this);
 if(primary==2)return advanceYawnReaction(s,units,rng,*this);
 if(primary==3)return true; // Actual462C70 empty primary3.
 if(primary==4){if(_n.bossMovie1540){uint result=0;if(!queryMotionCompletion(_n.motion.controller,&_n.motion.model,result))return false;}return poseBoss(false);}
 return false;
}
uint YawnNativeOwner::invoke(YawnReactionOperation operation,YawnControlState &s,CampaignRandom&rng,uint a,uint b,uint32 c,uint d){
 if(_n.failed)return 0;
 _n.lastOperation=operation;
 bool ok=true;uint result=0;
 switch(operation){
 case kYawnReactionMotion:ok=assign(false,a,b,c,float(d));break;
 case kYawnReactionBindHead:ok=bindYawnHead(s.damage,s.front,a,*this);break;
 case kYawnReactionHeadAssign:ok=assignControllerHead(_n.motion.controller,&_n.motion.model,a,b,c,this);break;
 case kYawnReactionHeadFinished:{bool finished=false;ok=queryHeadMotionCompletion(&_n.motion.model,finished);result=finished;break;}
 case kYawnReactionFollow:_n.following=true;break;
 case kYawnReactionSample:_n.following=false;if(s.damage.substate==8 || s.damage.substate==9)ok=poseBoss(false);break;
 case kYawnReactionSolve:ok=poseBoss(true);break;
 case kYawnReactionAdvanceMotion:ok=queryMotionCompletion(_n.motion.controller,&_n.motion.model,result);break;
 case kYawnReactionMarker:result=motionSignalFlags(_n.motion.signals,byte(a));break;
 case kYawnAttackMotionWindow:result=cachedMotionSignalFlags(_n.motion.signals,a);break;
 case kYawnReactionVoiceCue:ok=_e._sound && _e._sound->yawnCue(a,(s.position-_e._playerPosition).length());break;
 case kYawnReactionCanAdvance:{bool clear=false;const auto backend=sphere(false);const auto head=bonePoint(s.damage.headBone);ok=queryYawnReactionClearance(s.front.heading,s.front.turn,head,backend,lines(),clear);
  if(!ok)_e._status=Common::String::format("Yawn clearance owner refused: head%u (%.9g,%.9g,%.9g), heading%.9g turn%.9g frames%u/%u",s.damage.headBone,head.x(),head.y(),head.z(),s.front.heading,s.front.turn,_n.sphereFrames.slotA,_n.sphereFrames.slotB);
  result=clear;break;}
 case kYawnAttackPlayerArea:case kYawnTargetActorArea:{bool clear=false;const auto backend=sphere(false);ok=backend.clearArea(operation==kYawnTargetActorArea ? s.position:_e._playerPosition,float(a),clear);result=clear;break;}
 case kYawnAttackSpecialGate:{bool triggered=false;ok=checkYawnContactSpecial(s,*this,triggered);result=triggered;break;}
 case kYawnAttackContact:{bool accepted=false;ok=attackYawnContact(s,a,rng,*this,accepted);result=accepted;break;}
 case kYawnAttackLatch:{bool accepted=false;_n.capturer.position=s.position;ok=requestYawnPlayerCapture(_n.capturer,_n.player,_manager,*this,accepted);result=accepted;break;}
 case kYawnAttackCaptureDamage:{PlayerDirectDamageState player;player.bound=player.present=true;player.identityLow=_n.player.identity.low;player.identityHigh=_n.player.identity.high;player.health=_e._progress.health;PlayerDirectDamageOwner sender;sender.bound=true;sender.attackerLow=_n.capturer.identity.low;sender.attackerHigh=_n.capturer.identity.high;bool lethal=false;ok=requestPlayerDirectDamage(player,int32(a),b,c,sender,rng,*this,lethal);result=lethal;break;}
 case kYawnAttackPlayerSound:ok=_e._sound && _e._sound->playerCombatCue(playerPainCue(rng));break;
 case kYawnAttackImpact:++_n.vibrationRequests;break;
 case kYawnMovementHeading:s.front.heading=_n.actor.yaw;break;
 case kYawnMovementBlend:ok=assignControllerBlend(_n.motion.controller,&_n.motion.model,a,b,c,1,float(d),s.bodyControllerWeight,Math::Vector3d(),this);if(ok)for(uint i=0;i<3;++i)_n.motion.signals.markers[i]=_n.motion.controller.markers[i];break;
 case kYawnSetPhysicalHeading:{float heading;memcpy(&heading,&a,4);_n.actor.yaw=heading;break;}
 case kYawnPlayerAction:result=_n.player.busy13D8;break;
 case kYawnPlayerActionFrame:memcpy(&result,&_n.player.timer13E0,4);break;
 case kYawnHiddenPosition:s.position=_n.actor.position=Math::Vector3d(1000000,1000000,1000000);break;
 case kYawnResetEuler:_n.actor.yaw=0;break;
 case kYawnQueryFlags:if(a)_n.queryFlags|=b;else _n.queryFlags&=b;break;
 case kYawnRouteTarget:{float x,y,z;memcpy(&x,&a,4);memcpy(&y,&b,4);memcpy(&z,&c,4);
  class Route final:public CrowRouteObstructionQueries{YawnNativeOwner &_owner;public:Route(YawnNativeOwner&owner):CrowRouteObstructionQueries(owner._n.packedRoom,CrowRouteFilter()),_owner(owner){}
   bool actors(const Math::Vector3d&a,const Math::Vector3d&b,bool&blocked)override{RouteActorQueryResult out;if(!queryRouteActors(_owner.routeRegistry(),a,b,out))return false;blocked=out.hit;return true;}
   bool segment(const Math::Vector3d&a,const Math::Vector3d&b,bool&hit,Math::Vector3d&point)override{return _owner.lines().route(a,b,hit,point);}
  }route(*this);
  ok=selectCachedActorRoute(&_e._roomRoutes,_n.packedRoom,s.position,Math::Vector3d(x,y,z),route,s.routing,s.path);break;
 }
 case kYawnReactionWave:ok=wave();break;
 case kYawnReactionEffects:case kYawnReactionDust:case kYawnOwnedEffect:case kYawnMovementOffsetEffect:++_n.effectRequests;break;
 default:ok=false;break;
 }
 if(!ok)refuse(operation);return result;
}
bool YawnNativeOwner::wave(){
 if(_n.actor.bonePose.size()!=49)return false;
 _n.wavePhase=yawnHeading(_n.wavePhase-_n.control.bendLimit*_n.units);float phase=_n.wavePhase;
 const float coefficients[32]={.03f,.06f,.09f,.12f,.15f,.15f,.15f,.15f,.15f,.15f,.15f,.15f,.15f,.15f,.15f,.15f,.15f,.15f,.15f,.15f,.15f,.15f,.15f,.15f,.15f,.15f,.12f,.09f,.06f,.03f,.015f,0};
 for(uint b=17;b<49;++b){float value=sinf(phase);if(value<0)value*=.5f;const float amplitude=coefficients[b-17]*_n.control.bodyScale*(value+1);
  auto &bone=_n.actor.bonePose[b];for(uint row=0;row<3;++row){bone(row,0)*=1+amplitude*.5f;bone(row,1)*=1+amplitude;}
  phase=yawnHeading(phase+.19634954631328583f);
 }
 Common::Array<Math::Matrix4> skin;for(uint b=0;b<49;++b)skin.push_back(_n.actor.bonePose[b]*_asset.bones[b].inverseBind);
 _n.actor.pose.resize(_asset.mesh.vertices.size());
 for(uint v=0;v<_asset.mesh.vertices.size();++v){Math::Vector3d point;for(uint w=0;w<8;++w){const float weight=_asset.mesh.skin[v].weight[w];if(!weight)continue;const uint b=_asset.mesh.skin[v].bone[w];if(b>=skin.size())return false;auto part=_asset.mesh.vertices[v];skin[b].transform(&part,true);point+=part*weight;}_n.actor.pose[v]=point;}
 if(!poseNormals(_asset.mesh,_asset.bones,_n.actor.bonePose,_n.actor.normalPose))return false;
 _n.motion.bones=_n.actor.bonePose;return retainLocalPose(_n.motion.refresh,_asset.bones,_n.actor.bonePose);
}
bool YawnNativeOwner::call(BeeCaptureActor&p,const BeeCaptureCall&c,BeeCaptureReply&){
 if(&p!=&_n.player)return false;
 if(c.operation==kBeeCaptureQueryClear){p.queryFF4&=c.a;return true;}
 if(c.operation==kBeeCaptureGameFlagClear){if(c.a!=5)return false;_n.global2c&=~(1U<<5);return true;}
 if(c.operation==kBeeCaptureCleanup){
  if(_n.playerFlags&0x400)return true;
  p.captureParameter1500=0;p.busy13D8=0;p.timer13E0=0;p.primary1430=1;p.action1434=p.phase1438=0;p.subphase143C=1;p.queryFF4|=12;
  const bool held=p.motionSource15EC==1;p.motionSource15EC=held ? 2:0;p.motionSource15F0=held ? 4:0;p.motionSource15F4=0;
  _n.playerBody.radius=_n.playerBody.offset=10;_n.playerBody.targetRadius=30;_n.playerBody.targetOffset=20;_n.playerBody.updates=10;
  _n.playerClip=0xffff;_n.playerModelOwned=false;_n.playerPose.clear();_e._motionIndex=0;_e._motionFrame=0;return _e.updatePose();
 }
 return false;
}
bool YawnNativeOwner::anchor(BeeCaptureActor&p,const BeeCaptureActor&capturer){
 if(&p!=&_n.player || &capturer!=&_n.capturer)return false;
 Math::Vector3d boneEuler;const Math::Vector3d *bone=nullptr;
 if(p.capture.requestFlags60&0x10){Math::Matrix4 world;bool present=false;float heading=0;if(!worldBone(false,0,world,present) || !present || !sourceYawnHeadMatrixYaw(world,heading))return false;boneEuler=Math::Vector3d(0,heading,0);bone=&boneEuler;}
 YawnCaptureAnchorResult result;if(!yawnCaptureAnchor(p.capture,Math::Vector3d(0,_n.actor.yaw,0),bone,_e._playerPosition,_e._playerYaw,result))return false;
 if(result.positionChanged)_e._playerPosition=p.position=result.position;
 if(result.headingChanged){_e._playerYaw=result.rawHeading;_e._playerYaw=result.heading;}
 return true;
}
bool YawnNativeOwner::captureCall(BeeCaptureActor&p,const YawnCaptureCall&c,YawnCaptureReply&r){
 if(&p!=&_n.player)return false;
 switch(c.operation){
 case kYawnCaptureAssignMotion:return assign(true,c.a,c.b,c.c,float(c.d));
 case kYawnCaptureMotionFinished:return queryMotionCompletion(_n.playerMotion.controller,&_n.playerMotion.model,r.value);
 case kYawnCaptureRumble:++_n.vibrationRequests;return true;
 default:return false;
 }
}
bool YawnNativeOwner::climbCall(PlayerClimbState &s,const PlayerClimbRequest &r){
 auto &p=_n.player;_e._playerPosition=p.position=s.position;_e._playerYaw=s.yaw;
 p.primary1430=s.primary1430;p.action1434=s.action1434;p.phase1438=s.phase1438;p.subphase143C=s.parameter143C;p.busy13D8=s.busy13D8;p.queryFF4=s.queryFF4;
 switch(r.operation){
 case kPlayerClimbMotion:return assign(true,r.a,r.b,r.c,float(r.d));
 case kPlayerClimbMotionFlags:_n.playerMotion.controller.flags=r.a;return true; //Literal source104C write;487290/maintain synchronizes model options.
 case kPlayerClimbQueryAnd:p.queryFF4&=r.a;return true;
 case kPlayerClimbQueryOr:p.queryFF4|=r.a;return true;
 case kPlayerClimbController:p.primary1430=r.a;p.action1434=r.b;p.phase1438=r.c;p.subphase143C=r.d;return true;
 case kPlayerClimbGameFlagClear:if(r.a>=32)return false;_n.global2c&=~(1U<<r.a);return true;
 case kPlayerClimbBodyShape:_n.playerBody.targetRadius=float(r.a);_n.playerBody.targetOffset=float(r.b);_n.playerBody.updates=int32(r.c);if(!r.c){_n.playerBody.radius=float(r.a);_n.playerBody.offset=float(r.b);}return true;
 case kPlayerClimbSound:{Math::Matrix4 world;bool present=false;return worldBone(true,r.b,world,present) && present && _e._sound && _e._sound->libraryClimbCue(r.a,world.getPosition(),_e._playerPosition);}
 default:return false;
 }
}
bool YawnNativeOwner::climbMarker(uint frame,bool &crossed){
 return crossedControllerMotionFrame(_n.playerMotion.controller,&_n.playerMotion.model,frame,crossed);
}
bool YawnNativeOwner::climbModelStatus(uint16 &status){uint result=0;if(!queryMotionCompletion(_n.playerMotion.controller,&_n.playerMotion.model,result))return false;status=_n.playerMotion.model.slots[0].status;return true;}
bool YawnNativeOwner::advancePlayer(){
 auto &player=_n.player;
 bool finishedClimb=false;
 if(_n.scenario==kYawnSceneLibrary && _n.library.climbing){
  auto &s=_n.library.climb;s.position=_e._playerPosition;s.yaw=_e._playerYaw;s.busy13D8=player.busy13D8;s.queryFF4=player.queryFF4;
  const uint previousAction=s.action1434;
  if(!advancePlayerClimb(s,_n.packedRoom,_n.units,*this))return false;++_n.library.climbTicks;
  _e._playerPosition=player.position=s.position;_e._playerYaw=s.yaw;player.primary1430=s.primary1430;player.action1434=s.action1434;player.phase1438=s.phase1438;player.subphase143C=s.parameter143C;player.busy13D8=s.busy13D8;player.queryFF4=s.queryFF4;
  if(s.action1434==0){finishedClimb=true;_n.library.climbing=false;if(previousAction==13)++_n.library.descents;else ++_n.library.ascents;}
 }else if(player.primary1430==5){
  _n.playerCapture.health13BC=_e._progress.health;
  if(!advanceYawnPlayerCapture(player,_n.playerCapture,*this))return false;
  _e._progress.health=MAX<int32>(0,_n.playerCapture.health13BC);
 }else if(player.primary1430==2){
  const uint action=player.action1434;
  if(action>=31 && action<=34){
   player.timer13E0=2;
   if(!player.phase1438){
    _n.playerResidual=Math::Vector3d(-232.1999969482422f,400,-686.9000244140625f)-_e._playerPosition;
    player.busy13D8=1;player.queryFF4&=~4U;player.queryFF4|=0x40;
    if(!assign(true,action==31 ? 346:action==32 ? 347:348,0,action==34 ? 0x110:0x10,5))return false;
    player.motionSource15EC=1;player.motionSource15F0=player.motionSource15F4=0;
    if(!_e._sound || !_e._sound->playerCombatCue(playerPainCue(_e._campaignRandom)))return false;
    ++player.phase1438;
   }else if(player.phase1438==1){
    player.busy13D8=0;
    const auto delta=(_n.playerResidual*.1f)*_n.units;_e._playerPosition+=delta;_n.playerResidual-=delta;
    const float target=action==31 ? 1.5700000524520874f:action==32 ? -1.5700000524520874f:action==33 ? 3.1415927410125732f:0;
    const float bound=_n.units*.39269909262657166f;_e._playerYaw=yawnHeading(_e._playerYaw+CLIP(yawnHeading(target-_e._playerYaw),-bound,bound));
    uint complete=0;if(!queryMotionCompletion(_n.playerMotion.controller,&_n.playerMotion.model,complete))return false;
    if(complete){if(!_e._sound || !_e._sound->roomCue(0x17))return false;++player.phase1438;}
   }else{uint complete=0;if(!queryMotionCompletion(_n.playerMotion.controller,&_n.playerMotion.model,complete))return false;}
  }else if(action==35){
   player.timer13E0=2;
   if(!player.phase1438){
    player.busy13D8=0;player.queryFF4|=4;player.queryFF4|=0x40;
    if(!assign(true,21,0,0x10,0))return false;
    const bool held=player.motionSource15EC==1;player.motionSource15EC=held ? 2:0;player.motionSource15F0=held ? 4:0;player.motionSource15F4=0;
    ++player.phase1438;_e._playerPosition=Math::Vector3d(-23.600000381469727f,0,-658.2999877929688f);
   }else{uint complete=0;if(!queryMotionCompletion(_n.playerMotion.controller,&_n.playerMotion.model,complete))return false;if(complete){player.queryFF4&=~0x40U;BeeCaptureCall call(kBeeCaptureCleanup);BeeCaptureReply reply;if(!this->call(player,call,reply))return false;}}
  }else if(action==36 || action==37){
   if(!player.phase1438){
    player.busy13D8=1;if(!assign(true,action==36 ? 16:17,0,0x10,5))return false;
    if(!_e._sound || !_e._sound->playerCombatCue(playerPainCue(_e._campaignRandom)))return false;
    player.motionSource15EC=1;player.motionSource15F0=player.motionSource15F4=0;
    applySpecialPoison(_e._progress);++player.phase1438;
   }else{uint complete=0;if(!queryMotionCompletion(_n.playerMotion.controller,&_n.playerMotion.model,complete))return false;if(complete){player.busy13D8=0;BeeCaptureCall call(kBeeCaptureCleanup);BeeCaptureReply reply;if(!this->call(player,call,reply))return false;}}
  }else if(action<=6){
   // Reuse the recovered ordinary player-reaction controller and its actual
   // motion/root displacement path; the queue already applied damage/poison.
   const bool starting=player.phase1438==0;
   if(starting){_e._playerDamage.reaction=action;_e._playerDamage.frame=0;_e._playerDamage.invulnerability=player.timer13E0;++player.phase1438;}
   if(!_e.updatePlayerDamage(uint32(_n.units/0.03f)))return false;
   if(starting && action<6){
    //4FC1D0's ordinary first-pose entry calls46FEC0(30,20,5),
    // virtualB4(0),4FBBD0(2), then rumble7.5051E0 chooses one pain
    // with a FULL generator word (playerPainCue), never a byte draw.
    // Publish after the actual native pose succeeds; death6 retains its
    // existing separate consolidated death cue in updatePlayerDamage.
    _n.playerBody.targetRadius=30;_n.playerBody.targetOffset=20;_n.playerBody.updates=5;
    if(!_e._sound || !_e._sound->playerCombatCue(playerPainCue(_e._campaignRandom)))return false;
    player.motionSource15EC=1;player.motionSource15F0=player.motionSource15F4=0;
    ++_n.vibrationRequests;
   }
   player.timer13E0=_e._playerDamage.invulnerability;
   if(_e._playerDamage.reaction<0){player.busy13D8=0;player.primary1430=1;player.action1434=player.phase1438=0;_n.playerModelOwned=false;_n.playerClip=0xffff;}
   _n.playerState1A40=sourcePlayerState1a40(_e._progress.health,player.primary1430,player.action1434,player.phase1438,player.subphase143C);
   return true;
  }else return false;
 }
 if(player.primary1430==4 && _n.playerMovie1540){uint result=0;const bool wasComplete=_n.playerMotion.controller.result!=0;if(!queryMotionCompletion(_n.playerMotion.controller,&_n.playerMotion.model,result))return false;if(result && !wasComplete)++_n.library.movieCompletions;}
 if(_n.playerModelOwned){
  if(_n.playerClip>=_e._motions.size() || !refreshModel(true))return false;
  const float frame=_n.playerMotion.model.slots[0].frame;
  if(!posePlayer(_e._playerMesh,_e._bones,&_e._motions[_n.playerClip],frame,_n.playerPose,_e._status,false,&_n.playerMotion.bones) ||
     !poseNormals(_e._playerMesh,_e._bones,_n.playerMotion.bones,_n.playerNormals) ||
     !retainLocalPose(_n.playerMotion.refresh,_e._bones,_n.playerMotion.bones) || !advanceModel(true))return false;
  _e._motionIndex=_n.playerClip;_e._motionFrame=frame;_e._playerBonePose=_n.playerMotion.bones;_e._pose=_n.playerPose;
 }
 if(finishedClimb){_n.playerModelOwned=false;_n.playerClip=0xffff;_n.playerPose.clear();}
 player.position=_e._playerPosition;
 _n.playerState1A40=sourcePlayerState1a40(_e._progress.health,player.primary1430,player.action1434,player.phase1438,player.subphase143C);
 return true;
}
bool YawnNativeOwner::libraryTick(){
 auto &l=_n.library;if(!l.room.initialized || !l.routes.bound || !l.stageBound)return false;
 // Source4F2CE0 does not dispatch another area or run the room's update
 // while its negative manual area request waits on actual4F6290 completion.
 // The native dialog owns completion: a timer or a queued task is not enough.
 if(l.room68c==10){
  if(_e._dialogPages.empty()){
   l.roomModalNotification=false;_n.global2c|=1U<<5;l.room68c=0;++l.manualModalCompletions;
  }
  return true;
 }
 if(l.room68c)return false;
 // Automatic operation0 callbacks105 return0, so they do not acquire68C.
 if(!l.room68c && l.callback105 && !((_n.global30|_n.global34)&0x40) && !(_n.global2c&0x10))for(uint area:{2U,3U}){
  if(area>=_e._events.size())return false;auto &event=_e._events[area];
  if(event.type==0 && event.number==1 && libraryAutomaticContains(event,_e._playerPosition)){
   LibraryYawnCall request(kLibraryQueueTask);request.a=15;request.b=105;LibraryYawnReply reply;
   if(!call(request,reply))return false;_n.global2c&=~(1U<<5);event.enabled=false;
  }
 }
 for(const auto &prop:l.props)if(!prop->removed && prop->collected!=~0U && _e._progress.campaign.get(3,prop->collected)){
  if(!prop->registered || !removeRouteActor(l.routes,prop->identity))return false;prop->registered=false;prop->removed=true;++l.propRemovals;
 }
 if(!((_n.global30|_n.global34)&0x20)){
  if(l.fadeDuration>0){l.fadeElapsed=MIN(l.fadeDuration,l.fadeElapsed+_n.units);l.fadeLevel=l.fadeFrom+(l.fadeTarget-l.fadeFrom)*(l.fadeElapsed/l.fadeDuration);}
  for(uint t=0;t<7;++t)if(l.taskActive[t] && l.taskBirth[t]<_n.frameCount){
   _executingLibraryTask=&l.tasks[t];++l.taskTicks;if(!advanceLibraryYawnTask(l.tasks[t],_n.units,this))return false;_executingLibraryTask=nullptr;
   if(l.tasks[t].removed)l.taskActive[t]=false;
  }
  for(const auto &task:l.extraTasks)if(!task->state.removed && task->birth<_n.frameCount){_executingLibraryTask=&task->state;++l.taskTicks;if(!advanceLibraryYawnTask(task->state,_n.units,this))return false;_executingLibraryTask=nullptr;}
 }
 return true;
}
bool YawnNativeOwner::movePlayerDisplacement(const Math::Vector3d&delta){
 if(!_e._roomCollision||!std::isfinite(delta.x())||!std::isfinite(delta.y())||!std::isfinite(delta.z())||delta.length()>10000)return false;
 if(delta.length()>.0001f){
  const auto desired=_e._playerPosition+delta;auto resolved=_e._playerPosition;
  // Consume6811C0 through the same room collision/floor driver as normal
  // player motion. Blocked movement is a valid result, not a scene failure.
  moveInRoom(_e._collisionMesh,resolved,delta);
  const auto difference=resolved-desired;if(difference.x()*difference.x()+difference.z()*difference.z()>.0001f)++_n.playerWorldBlocks;
  _e._playerPosition=resolved;
 }
 _n.player.position=_e._playerPosition;return true;
}
bool YawnNativeOwner::commitPlayerDisplacement(){
 // The later library has its own multilevel climb/fall placement owner.
 // This repair concerns the first encounter's grounded player body only.
 if(_n.scenario!=kYawnSceneAttic){if(_n.pendingPlayer!=Math::Vector3d())_e._playerPosition+=_n.pendingPlayer;return true;}
 if(playerRoomBody()){if(!movePlayerDisplacement(_n.pendingPlayer))return false;}
 else{_e._playerPosition+=_n.pendingPlayer;_n.player.position=_e._playerPosition;}
 _n.pendingPlayer=Math::Vector3d();return true;
}
bool YawnNativeOwner::tick(float units){
 _n.units=units;++_n.frameCount;_n.ownerStage=1;
 if(!drainDamage() || !advanceYawnBodyDimensions(_n.playerBody))return false;
 if(_n.player.timer13E0>0 && _n.player.timer13E0<18000)_n.player.timer13E0=MAX(0.f,_n.player.timer13E0-units);
 if(_n.scenario==kYawnSceneAttic){ProgressState current=_e._progress;current.stage=2;current.room=0x10;if(!_n.routes.synchronize(_e._pickups,current))return false;
  if(_n.entryQueued && !advanceAtticEntry101(_n.entry,units,this))return false;
 }else if(!libraryTick())return false;
 _n.ownerStage=2;_n.pendingPlayer=Math::Vector3d();
 if(_n.active && !advanceYawnFrame(_n.control,units,_e._campaignRandom,*this,*this))return false;
 if(_n.failed)return false;
 if(!commitPlayerDisplacement())return false;
 _n.ownerStage=3;
 if(_n.active && !((_n.global30|_n.global34)&2) && (_n.queryFlags&0x20)){
  if(!publishYawnCaptureLink(_n.capturer,_n.captureFields,_n.player,_n.playerCapture,*this))return false;

 }
 if(!advancePlayer())return false;
 if(_n.active){_n.actor.health=MAX<int32>(0,_n.control.damage.health);_n.capturer.position=_n.control.position;}
 _n.ownerStage=4;if(_n.scenario==kYawnSceneAttic && _n.aftermathQueued && !aftermath())return false;
 return !_n.failed;
}
bool ProbeEngine::beginYawnRoom(){
 if(!_yawnScene || !_yawnScene->loaded || _stage!=2 || (_room!=0x10 && _room!=0x16) || (_room==0x10 && _progress.character))return false;
 auto &n=*_yawnScene;n.player.identity.low=(_nativePlayerSerial<<10)|0x60;n.player.identity.high=1;
 n.player.primary1430=1;n.player.queryFF4=0x403f;n.player.model1530=4;n.player.position=_playerPosition;n.player1580=_progress.character;
 n.playerBody.radius=n.playerBody.targetRadius=30;n.playerBody.offset=n.playerBody.targetOffset=20;n.playerBody.updates=0;
 YawnNativeOwner owner(*this);if(!owner.setupMotion(true) || !_sound || !_sound->prepareYawnMotionAudio(n.motionAudioCues,_status))return false;
 if(n.scenario==kYawnSceneLibrary){
  if(!_sound->enterLibraryMusic(_progress.character,_progress.campaign.get(1,179),_progress.campaign.get(2,584),_status) || !_sound->prepareLibraryAudio(_status) ||
     !initializeLibraryYawnRoom(0x216,n.library.room,&owner))return false;
  return true;
 }
 if(!_sound->enterAtticMusic(_progress.character,_progress.campaign.get(1,9),_progress.campaign.get(2,30),_status))return false;
 if(!_progress.campaign.get(1,9)){n.entryQueued=true;if(!initializeAtticEntry101(0x210,_progress.character,n.entry))return false;}
 else{if(!activateYawnWeather())return false;if(!_progress.campaign.get(2,30)){if(!owner.spawn())return false;n.aftermathQueued=true;}}
 return true;
}
bool ProbeEngine::yawnBusy()const{
 if(!_yawnScene || _yawnScene->failed)return false;const auto &n=*_yawnScene;
 if(n.scenario==kYawnSceneLibrary)return n.library.room68c || n.playerSuspended || yawnPlayerOwned() || n.library.climbing || (n.global30&((1U<<0)|(1U<<3)|(1U<<8))) || (n.global2c&(1U<<17));
 return (n.entryQueued && n.entry.phase>0) || n.playerSuspended || yawnPlayerOwned() || n.aftermathPhase>0;
}
bool ProbeEngine::yawnPlayerOwned()const{return _yawnScene && (_yawnScene->playerModelOwned || _yawnScene->player.primary1430==2 || _yawnScene->player.primary1430==5);}
uint ProbeEngine::yawnSourceCut(uint logical)const{
 if(!_yawnScene || _yawnScene->scenario!=kYawnSceneLibrary || !_yawnScene->library.room.initialized || logical>=19)return logical;
 return _yawnScene->library.cutMap[logical];
}
float ProbeEngine::yawnFadeLevel()const{return _yawnScene && _yawnScene->scenario==kYawnSceneLibrary ? _yawnScene->library.fadeLevel:1.f;}
bool ProbeEngine::interactYawnLibrary(uint aev){
 if(!_yawnScene || _yawnScene->scenario!=kYawnSceneLibrary || !_yawnScene->library.room.initialized || aev>=_events.size() || !_events[aev].enabled)return false;
 auto &n=*_yawnScene;auto &l=n.library;
 if(n.failed || yawnBusy() || n.player.busy13D8 || !_progress.health || (n.global2c&(1U<<12)))return true;
 if(l.room68c || ((n.global30|n.global34)&0x40) || (n.global2c&(0x10|(1U<<25))))return true;
 YawnNativeOwner owner(*this);bool ok=false;
 if(aev<2 && _events[aev].type==7 && _events[aev].number==aev && _events[aev].value==(aev ? 3U:1U)){
  auto &s=l.climb;s=PlayerClimbState();s.position=_playerPosition;s.yaw=_playerYaw;s.primary1430=n.player.primary1430;s.queryFF4=n.player.queryFF4;s.character1580=_progress.character;
  const auto &vector=aev ? l.room3d0:l.room3c0;
  const Math::Vector3d request(vector.x(),aev ? 4.7123889923095703125f:1.570796370506286621f,vector.z());
  const int32 height=int8(int32(vector.y()*.009999999776482582f));
  ok=requestPlayerClimb(s,request,height,owner);if(ok){l.climbing=true;memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();_handgunReload=false;_running=false;}
 }else if(_events[aev].type==10 && !(_events[aev].number&0x8000)){
  const auto *message=findMessageById(_roomMessages,_events[aev].number);
  if(!message || !showMessage(message->text))return true;
  //46B420 returns-1 ->47FE80 returns2 ->4F2CE0 publishes68C10.
  n.global2c&=~(1U<<5);l.roomModalNotification=true;l.room68c=10;++l.manualInspections;
  return true;
 }else if(aev==5 && l.callback106 && _events[aev].type==0 && _events[aev].number==2){
  const uint event=106;
  if(l.taskActive[event-100])return true;
  LibraryYawnCall r(kLibraryQueueTask);r.a=15;r.b=event;LibraryYawnReply reply;ok=owner.call(r,reply);
  if(ok){_events[aev].enabled=false;n.global2c&=~(1U<<5);}
 }else return false;
 if(!ok){n.failed=true;_notice="Original library interaction refused: "+_status;_noticeUntil=_system->getMillis()+5000;}
 return true;
}
bool ProbeEngine::updateYawn(uint32 elapsed){
 if(!_yawnScene || !_yawnScene->loaded || _yawnScene->failed || !elapsed || _gameMenuOpen || _gameOver.active || _paused || _focusPaused || !_roomMode || _doorTransition.active() || _boxOpen || _inventoryOpen || _examineOpen || _filesOpen || _saveMenuMode!=kSaveMenuNone || !_dialogPages.empty())return false;
 YawnNativeOwner owner(*this);if(!owner.tick(MIN<uint32>(elapsed,100)*.03f)){
  _yawnScene->failed=true;_status=Common::String::format("Original Yawn owner refused at stage%u firstop%x lastop%x: %s",_yawnScene->ownerStage,_yawnScene->firstFailureOperation,_yawnScene->lastOperation,_status.c_str());warning("HD native Yawn: %s",_status.c_str());return false;
 }return true;
}
void ProbeEngine::drawYawn(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash){
 if(!_yawnScene || !_yawnScene->loaded)return;
 const auto &n=*_yawnScene;
 if(n.scenario==kYawnSceneLibrary)for(const auto &prop:n.library.props)if(prop->model>=2 && !prop->removed && (prop->queryFlags&2) && prop->collected==~0U && !prop->pose.empty()){
  const auto &model=n.library.models[prop->model];drawPlayer(screen,model.mesh,projection,Math::Vector3d(),0,depth,&model.materials,&model.textures,&prop->pose,&flash,&prop->normals);
 }
 if(n.active && (n.queryFlags&2) && !n.actor.pose.empty())drawPlayer(screen,n.asset.mesh,projection,n.control.position,n.actor.yaw,depth,&n.asset.materials,&n.asset.textures,&n.actor.pose,&flash,&n.actor.normalPose);
 if(yawnPlayerOwned() && (n.player.queryFF4&2)){
  const auto &pose=n.playerModelOwned ? n.playerPose:_pose;
  Common::Array<Math::Vector3d> normals;if(!n.playerModelOwned)poseNormals(_playerMesh,_bones,_playerBonePose,normals);
  if(!pose.empty())drawPlayer(screen,_playerMesh,projection,_playerPosition,_playerYaw,depth,&_playerMaterials,&_playerTextures,&pose,&flash,n.playerModelOwned ? &n.playerNormals:&normals);
 }
}
void ProbeEngine::drawYawnLibraryPanes(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash){
 if(!_yawnScene || !_yawnScene->loaded || _yawnScene->scenario!=kYawnSceneLibrary)return;
 const auto &scene=_yawnScene->library;
 struct Face {SceneTriangle triangle;const LibraryYawnProp *prop;float z;uint order;};
 Common::Array<Face> faces;
 for(const auto &prop:scene.props)if(prop->model<2 && !prop->removed && (prop->queryFlags&2) && prop->collected==~0U && !prop->pose.empty()){
  const auto &model=scene.models[prop->model];
  for(const auto &triangle:model.mesh.triangles){
   Math::Vector3d center;for(uint v:triangle.vertex)center+=prop->pose[v];center/=3;
   ProjectedPoint point={};projection.project(center,point,false);
   Face face;face.triangle=triangle;face.prop=prop.get();face.z=point.z;face.order=faces.size();faces.push_back(face);
  }
 }
 Common::sort(faces.begin(),faces.end(),[](const Face &a,const Face &b){return a.z==b.z ? a.order<b.order:a.z>b.z;});
 // Pose arrays already contain the source world transforms. Blend after all
 // opaque content/actors, retaining the shared background/actor depth test.
 const LibraryYawnProp *current=nullptr;SceneMesh batch;
 const auto flush=[&](){if(current && !batch.triangles.empty()){
  const auto &model=scene.models[current->model];
  drawPlayer(screen,batch,projection,Math::Vector3d(),0,depth,&model.materials,&model.textures,&current->pose,&flash,&current->normals);
 }};
 for(const auto &face:faces){
  if(face.prop!=current){flush();current=face.prop;batch=scene.models[current->model].mesh;batch.triangles.clear();}
  batch.triangles.push_back(face.triangle);
 }
 flush();
}
bool ProbeEngine::yawnWeaponTarget(KnifeTarget &target)const{
 if(!_yawnScene || !_yawnScene->active || _yawnScene->failed || _yawnScene->suspended || _yawnScene->control.damage.health<=0 || !(_yawnScene->queryFlags&8))return false;
 const auto &n=*_yawnScene;bool busy=false;if(!beePlayerBusy(n.control.pendingHit.flags,n.control.damage.damageScale,busy) || busy)return false;
 YawnModelWeaponPose pose(n.asset,n.actor);Math::Matrix4 root;if(!pose.root(root) || !buildYawnWeaponTarget(n.control.position,root,pose,target))return false;
 target.actor=_enemies.actors.size()+1;return true;
}
bool ProbeEngine::hitYawn(uint weaponClass,uint height,const Math::Vector3d &feet,float yaw,const Common::Array<Math::Matrix4>&bones){
 KnifeTarget target;if(!yawnWeaponTarget(target) || bones.size()!=_bones.size())return false;
 Math::Matrix4 playerRoot;playerRoot.setToIdentity();playerRoot(0,0)=playerRoot(2,2)=cosf(yaw);playerRoot(0,2)=sinf(yaw);playerRoot(2,0)=-sinf(yaw);playerRoot.setPosition(feet);
 Math::Vector3d bone2;bool present=false;for(uint b=0;b<_bones.size();++b)if(_bones[b].animationId==2){bone2=(playerRoot*bones[b]).getPosition();present=true;break;}if(!present)return false;
 Math::Matrix4 inverse;if(!prepareYawnWeaponFrame(height,yaw,bone2,inverse))return false;
 auto &n=*_yawnScene;YawnModelWeaponPose pose(n.asset,n.actor);Common::Array<YawnWeaponMidpoint> midpoints;uint bone=0;
 if(!sampleYawnWeaponMidpoints(playerRoot,pose,midpoints) || !rankYawnWeaponBones(midpoints,inverse,yawnWeaponBoneRange(weaponClass),bone))return false;
 YawnWeaponHitPacket packet;packet.bone=bone;packet.weapon=weaponClass;packet.flags=1;packet.hitClock=10;
 return latchYawnWeaponHit(n.control,packet);
}
bool YawnNativeOwner::resetPlayerControl(){
 if(_n.scenario==kYawnSceneLibrary){
  auto &p=_n.player;
  //6A4C40 tail6A4A00. Keep the movie1540 latch and1500 parameter;
  // source reset does not clear either. No saved weapon restoration is
  // silently accepted if a later owner actually publishes1530 bit10.
  if(p.model1530&0x10){_e._status="Library player saved-weapon restoration is unbound";return false;}
  p.busy13D8=0;p.timer13E0=0;p.queryFF4|=4;p.queryFF4|=8;p.queryFF4&=~0x40U;
  p.primary1430=1;p.action1434=0;p.phase1438=10;p.subphase143C=0;
  _n.pendingPlayer=_n.playerResidual=Math::Vector3d();
  const bool good=_e._progress.health>=_e._progress.maxHealth/2 && !(_e._progress.poisonFlags&5);
  const uint clip=good ? 0x200:0x27;
  if(!assign(true,clip,0,0x11,0))return false;
  _n.playerBody.targetRadius=30;_n.playerBody.targetOffset=20;_n.playerBody.updates=10;
  _n.library.climb.floorReady1884=1;_n.library.climb.speed15B0=0;
  if(p.motionSource15EC==1){p.motionSource15EC=2;p.motionSource15F0=4;p.motionSource15F4=0;}
  // Execute the connected model/cache/root/clock owners at this synchronous
  // reset boundary. The ordinary controller resumes after publication.
  if(!refreshModel(true) || !posePlayer(_e._playerMesh,_e._bones,&_e._motions[clip],_n.playerMotion.model.slots[0].frame,_n.playerPose,_e._status,false,&_n.playerMotion.bones) ||
     !poseNormals(_e._playerMesh,_e._bones,_n.playerMotion.bones,_n.playerNormals) ||
     !retainLocalPose(_n.playerMotion.refresh,_e._bones,_n.playerMotion.bones) || !advanceModel(true))return false;
  _e._motionIndex=clip;_e._motionFrame=_n.playerMotion.controller.frame;_e._playerBonePose=_n.playerMotion.bones;_e._pose=_n.playerPose;
  _e._playerDamage.reaction=-1;_e._playerDamage.invulnerability=0;
  _n.playerModelOwned=false;_n.playerClip=0xffff;_n.playerSuspended=false;
  p.primary1430=1;p.action1434=0;p.phase1438=10;p.subphase143C=0;
  return true;
 }
 auto&p=_n.player;p.busy13D8=0;p.timer13E0=0;p.queryFF4=(p.queryFF4|12)&~0x40U;
 p.captureParameter1500=0;p.primary1430=1;p.action1434=0;p.phase1438=10;p.subphase143C=0;
 _n.pendingPlayer=Math::Vector3d();
 if(!setupMotion(true) || !assign(true,0,0,0,0))return false;
 _e._motionIndex=0;_e._motionFrame=0;
 if(!_e.updatePose())return false;
 _n.playerClip=0xffff;_n.playerModelOwned=false;_n.playerPose.clear();return true;
}
bool YawnNativeOwner::aftermath(){
 if(_e._progress.campaign.get(2,30) && !_n.aftermathMusic){
  if(!_e._sound || !_e._sound->atticDefeatMusic(_e._progress.character,_e._status))return false;
  _n.aftermathMusic=true;
 }
 switch(_n.aftermathPhase){
 case 0:
  if(_n.active && !(_n.control.commonFlags&1))return true;
  _n.retreated=true;_n.savedCamera=_e._cameraIndex;
  _n.global2c|=(1U<<18)|(1U<<17);_n.global30|=(1U<<8)|(1U<<3)|1;
  _n.playerSuspended=true;memset(_e._keys,0,sizeof(_e._keys));_e._knifeInput=KnifeInput();_e._handgunReload=false;
  if(!selectCamera(10,0,0))return false;_n.cameraWaiting=true;_n.aftermathPhase=1;return true;
 case 1:{
  bool ready=false;if(!cameraSettled(ready))return false;if(!ready)return true;
  _n.cameraWaiting=false;
  if(_n.active && (!suspendBoss(&_n.capturer) || !assign(false,25,0,0,0) || !pose(&_n.capturer,kAtticEntryActorPose6818c0,Math::Vector3d(),0)))return false;
  if(!roomSound(1,0x1b))return false;
  _n.player.queryFF4&=~0x12U;
  if(!resetPlayerControl() || !_n.active || _n.retreatEffectResource.size()!=3344)return false;
  // Actual r210 provision2 is an ordinary attached uBhdEffect presentation
  // request. Retain resource, complete actor identity and generation until
  // explicit4D6820 release. Native EFL child rendering remains approximate;
  // this request does not mutate health/defeat/collision or complete motion.
  _n.retreatEffectActive=true;_n.retreatEffectGeneration=++_n.effectGeneration;
  _n.retreatEffectOwnerLow=_n.capturer.identity.low;_n.retreatEffectOwnerHigh=_n.capturer.identity.high;++_n.effectSpawns;
  _n.aftermathPhase=2;
 } // Source falls through into the real boss completion query.
 case 2:{uint finished=0;if(!_n.active)return true;if(!queryMotionCompletion(_n.motion.controller,&_n.motion.model,finished))return false;if(!finished)return true;_n.aftermathPhase=3;}
 case 3:
  _n.global30&=~(1U<<3);if(!selectCamera(_n.savedCamera,0,0))return false;
  _n.cameraWaiting=true;_n.aftermathPhase=4;return true;
 case 4:{
  bool ready=false;if(!cameraSettled(ready))return false;if(!ready)return true;
  _n.cameraWaiting=false;
  if(!_n.retreatEffectActive || _n.retreatEffectGeneration!=_n.effectGeneration || _n.retreatEffectOwnerLow!=_n.capturer.identity.low || _n.retreatEffectOwnerHigh!=_n.capturer.identity.high)return false;
  _n.retreatEffectActive=false;++_n.effectReleases;
  if(!pose(&_n.capturer,kAtticEntryActorPose6818c0,Math::Vector3d(9999.900390625f,9999.900390625f,9999.900390625f),0))return false;
  _n.player.queryFF4|=0x12;
  if(!resetPlayerControl())return false;
  _n.global2c&=~((1U<<18)|(1U<<17));_n.global30&=~((1U<<8)|(1U<<3)|1);
  _n.playerSuspended=false;_n.aftermathQueued=false;_n.aftermathComplete=true;_n.aftermathPhase=0;return true;
 }
 default:return false;
 }
}
bool ProbeEngine::activateYawnWeather(){
 if(!_yawnScene || _stage!=2 || _room!=0x10 || !roomHasThunder(_stage,_room) || !_thunder.enabled)return false;
 if(_yawnScene->weatherBound)return true;
 // The actual queued52 instance owns its own fresh timeline. This binds the
 // existing native weather renderer/cue owner; its provisional cadence is
 // still explicit and is not claimed as the full66A470 random scheduler.
 _lightningClock=LightningClock();_thunderSerial=_lightningClock.strikes();_thunderSoundMs=-1;
 _yawnScene->weatherBound=true;return true;
}
bool ProbeEngine::yawnWeatherActive()const{return !_yawnScene || _yawnScene->weatherBound;}
bool ProbeEngine::yawnWeatherSuppressed()const{
 return _yawnScene && ((_yawnScene->global2c&(1U<<15)) || ((_yawnScene->global30|_yawnScene->global34)&(1U<<9)));
}
bool ProbeEngine::updateNativeWeather(uint32 elapsed){
 const bool paused=_searchedPickup>=0 || _focusPaused || !_roomMode || _boxOpen || _inventoryOpen || _saveMenuMode!=kSaveMenuNone || !_dialogPages.empty() || !yawnWeatherActive() || yawnWeatherSuppressed();
 if(_yawnScene && elapsed && !paused)++_yawnScene->weatherTicks;
 return _lightningClock.advance(elapsed,paused);
}
bool ProbeEngine::verifyYawnWallTrap(){
 const auto fail=[&](const char*message){warning("HD wall trap detail: %s",_status.c_str());_status=message;return false;};
 _progress.startChris();_progress.campaign.set(1,9);_progress.health=576;_progress.poisonFlags=4;
 const Math::Vector3d start(-23.6f,0,-658.3f);
 if(!loadRoom(2,0x10,&start)||!_yawnScene)return fail("Actual first Yawn room/collision owner could not load");
 auto&n=*_yawnScene;YawnNativeOwner owner(*this);
 Math::Vector3d witness,away;bool found=false;
 for(const auto&face:_collisionMesh.triangles){
  if(found)break;const auto a=_collisionMesh.vertices[face.vertex[0]],b=_collisionMesh.vertices[face.vertex[1]],c=_collisionMesh.vertices[face.vertex[2]];
  auto normal=Math::Vector3d::crossProduct(b-a,c-a);if(normal.length()<.01f)continue;normal.normalize();if(fabsf(normal.y())>.1f)continue;const auto center=(a+b+c)/3.f;
  for(float side:{1.f,-1.f}){auto p=center+normal*(25.f*side);float y;if(!floorHeight(_collisionMesh,p.x(),p.z(),0,35,40,y))continue;p.y()=y;auto supported=p;moveInRoom(_collisionMesh,supported,Math::Vector3d());if((supported-p).length()>.1f)continue;
   const auto direction=normal*(-side);if(roomSegmentClear(_collisionMesh,p+Math::Vector3d(0,50,0),p+direction*30+Math::Vector3d(0,50,0)))continue;
   witness=p;away=normal*side;found=true;break;
  }
 }
 if(!found)return fail("No actual attic wall separation witness was found");
 _playerPosition=witness;n.player.position=witness;n.playerBody.radius=30;n.pendingPlayer=Math::Vector3d();
 Common::Array<YawnContactCircle> circles;YawnContactCircle circle;circle.position=witness+away*60;circle.radius=100;circles.push_back(circle);
 const auto before=_progress;
 if(!owner.separate(circles)||n.pendingPlayer.length()<29)return fail("Actual Yawn body separation did not queue its source displacement");
 const auto unsafe=witness+n.pendingPlayer;
 debug("HD wall trap witness: r210 player %.5f %.5f %.5f pending %.5f %.5f %.5f original raw destination %.5f %.5f %.5f",witness.x(),witness.y(),witness.z(),n.pendingPlayer.x(),n.pendingPlayer.y(),n.pendingPlayer.z(),unsafe.x(),unsafe.y(),unsafe.z());
 if(roomSegmentClear(_collisionMesh,witness+Math::Vector3d(0,50,0),unsafe+Math::Vector3d(0,50,0)))return fail("Witness did not reproduce the original unchecked wall crossing");
 if(!owner.commitPlayerDisplacement()||!n.playerWorldBlocks||n.pendingPlayer!=Math::Vector3d()||!roomSegmentClear(_collisionMesh,witness+Math::Vector3d(0,50,0),_playerPosition+Math::Vector3d(0,50,0)))return fail("Yawn body separation pushed Chris through an actual attic wall");
 float y;if(!floorHeight(_collisionMesh,_playerPosition.x(),_playerPosition.z(),witness.y(),35,40,y)||fabsf(y-_playerPosition.y())>.1f)return fail("Resolved Yawn push lost the actual room floor");
 if(_progress.health!=before.health||_progress.poisonFlags!=before.poisonFlags||memcmp(before.inventory.slots,_progress.inventory.slots,sizeof(before.inventory.slots))||memcmp(before.campaign.words,_progress.campaign.words,sizeof(before.campaign.words)))return fail("Physics correction changed health/poison/inventory/story");
 const auto safe=_playerPosition;_playerYaw=atan2f(away.x(),away.z());_keys[0]=true;for(uint frame=0;frame<10;++frame)updatePlayer(33);_keys[0]=false;
 if((_playerPosition-safe).length()<1||!roomSegmentClear(_collisionMesh,safe+Math::Vector3d(0,50,0),_playerPosition+Math::Vector3d(0,50,0)))return fail("Normal movement did not remain usable after the blocked boss push");
 // Special poisoned recoil uses the real source motion/root owner too.
 // It must not become a second way to bypass the same room body.
 for(uint action:{36U,37U}){
  _playerPosition=witness;n.player.position=witness;n.player.primary1430=2;n.player.action1434=action;n.player.phase1438=0;n.player.queryFF4|=4;n.units=1;
  for(uint frame=0;frame<400&&n.player.primary1430==2;++frame){const auto previous=_playerPosition;if(!owner.advancePlayer())return fail("Real Yawn poison-recovery model refused");if(!roomSegmentClear(_collisionMesh,previous+Math::Vector3d(0,50,0),_playerPosition+Math::Vector3d(0,50,0)))return fail("Poisoned recoil bypassed the attic wall body");}
  if(n.player.primary1430!=1||n.playerModelOwned)return fail("Poisoned recovery did not finish and release actual normal control");
 }
 debug("HD wall trap: corrected player %.5f %.5f %.5f; blocked world displacements%u",_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),n.playerWorldBlocks);
 // Exact static-room sphere query from the later fight's refusal.
 const Math::Vector3d librarySpawn(537.29f,400,359.53f);
 if(!loadRoom(2,0x16,&librarySpawn,0,0)||!_roomCollision)return fail("Library sphere regression room did not load");
 {auto manager=sourceYawnSphereManager();auto profile=sourceYawnSegmentSphereProfile();YawnSphereFrames frames;YawnSceneSphere regression(*_roomCollision,manager,profile,frames);
  Math::Vector3d resolved;bool hit=false;
  if(!regression.sweep(Math::Vector3d(333.759399f,61.6852264f,-390.216553f),Math::Vector3d(338.184814f,61.6852264f,-383.629883f),50,resolved,hit))return fail("Library actual-room sphere regression refused");
 }
 debug("HD wall trap: PASS actual r210 body-separation queue versus attic wall and floor, poison recoil and r216 near-parallel sphere regression; original unsafe displacement reproduced without user save writes");_status.clear();return true;
}
} }
