/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/beemotionverify.h"
#include "engines/reevengi/hd/motionbinding.h"
#include "engines/reevengi/hd/motionassignment.h"
#include "engines/reevengi/hd/motionmodelupdate.h"
#include "math/quat.h"
#include "common/debug.h"
#include <cmath>
namespace Reevengi { namespace HD {
class BeeResourceMotionOwner:public MotionRefreshHost,public MotionBindingHost,public MotionAssignmentHost,public MotionChannelClockHost {
 const EnemyModel &_model;
 struct TrackHandle{uint clip=0,track=0;};
 Common::Array<TrackHandle> _handles;
 Common::Array<Common::Array<MotionBindingTrack> > _tracks;
 byte _mapping[256];
 MotionRefreshState &_refresh;
 bool sampleReader(const MotionRefreshReader&r,float frame,Math::Vector4d &value){
  if(!r.words[0]){value=Math::Vector4d(0,0,0,1);return true;}
  if(r.words[0]>_handles.size())return false;
  const auto &handle=_handles[r.words[0]-1];const auto &track=_model.motions[handle.clip].tracks[handle.track];
  if(r.words[2]!=track.sourceDataOffset)return false;
  value=sampleTrack(track,frame);for(uint i=0;i<4;++i)if(!std::isfinite(value.getData()[i]))return false;return true;
 }
public:
 uint bindings=0,samples=0,cacheSamples=0,ownerReleases=0;
 MotionAssignmentState assignments[4];
 BeeResourceMotionOwner(const EnemyModel&m,MotionRefreshState&s):_model(m),_refresh(s){
  memset(_mapping,255,sizeof(_mapping));for(uint b=0;b<m.bones.size();++b)if(m.bones[b].animationId!=255)_mapping[m.bones[b].animationId]=b;
  for(uint channel=0;channel<4;++channel)assignments[channel].auxiliaryCache.resize(4);
  _tracks.resize(m.motions.size());
  for(uint clip=0;clip<m.motions.size();++clip)for(uint track=0;track<m.motions[clip].tracks.size();++track){
   const auto &source=m.motions[clip].tracks[track];TrackHandle handle;handle.clip=clip;handle.track=track;_handles.push_back(handle);
   MotionBindingTrack bound;bound.bone=source.boneId;bound.service=source.usage;bound.handle=_handles.size();bound.weight=source.sourceWeight;bound.initialDataOffset=source.sourceDataOffset;_tracks[clip].push_back(bound);
  }
 }
 bool bindChannel(MotionRefreshState&s,MotionControllerModel&m,uint channel)override{
  const uint id=motionRefreshSlot(s,m,channel).id;if(id!=0xffff && (id>=_model.motionChannels.size() || !_model.motionChannels[id].bound))return false;
  const MotionChannelResource *resource=id==0xffff ? nullptr:&_model.motionChannels[id];
  const Common::Array<MotionBindingTrack> empty;
  if(!bindOrdinaryMotionChannel(s,m,channel,resource,id==0xffff ? empty:_tracks[id],_mapping,4,*this))return false;
  ++bindings;return true;
 }
 bool resetPose(MotionRefreshState&,MotionControllerModel&)override{return false;}
 bool sampleRoot(MotionRefreshState&s,uint channel,float frame,Math::Vector3d&p,Math::Vector4d&q)override{
  Math::Vector4d position;if(channel>=s.channelCount || !sampleReader(s.channels[channel].positionReader,frame,position) || !sampleReader(s.channels[channel].rotationReader,frame,q))return false;
  p=Math::Vector3d(position.x(),position.y(),position.z());++samples;return true;
 }
 bool sampleAssignedCache(MotionChannelSlot&,MotionAssignmentState&s,uint,float)override{return !s.auxiliaryCount && !s.auxiliaryOffset && s.auxiliaryCache.size()==4;}
 bool transitionCurve(MotionChannelSlot&,uint,float ratio,float&value)override{return evaluateMotionTransitionCurve(0,0,ratio,value);}
 bool releaseBoneOwners(MotionChannelSlot&,uint channel)override{for(auto &bone:_refresh.transitions)if(bone.owner==int(channel))bone.owner=-1;++ownerReleases;return true;}
 bool wrapRoot(MotionChannelSlot&,uint,bool,uint)override{return false;}
 bool sampleCache(MotionChannelSlot&,uint channel,float)override{
  if(channel>=4 || assignments[channel].auxiliaryCount || assignments[channel].auxiliaryOffset || assignments[channel].auxiliaryCache.size()!=4)return false;
  for(auto &record:assignments[channel].auxiliaryCache)record.previous=record.current;
  ++cacheSamples;return true;
 }
};
bool verifyBeeMotionResources(const EnemyModel&model,Common::String&error){
 const auto fail=[&](const char *message){error=message;return false;};
 if(model.name!="em03" || model.motions.size()!=34 || model.motionChannels.size()!=34 || model.bones.empty() || model.bones.size()>255)return fail("Bee motion replay needs actual em03 model/LMT resources");
 uint descriptors=0,records=0,bindings=0,samples=0,captures=0,clockUpdates=0,releases=0,poses=0,changed=0,dataOffsets=0,cacheSamples=0;
 for(uint clip=0;clip<34;++clip){
  const auto &resource=model.motionChannels[clip];const auto &motion=model.motions[clip];
  if(!resource.bound || resource.frames!=motion.frames || resource.loopFrame!=motion.loopFrame || resource.auxiliaryCount || resource.auxiliaryOffset)return fail("Actual bee motion resource exceeds the supported zero-auxiliary profile");
  for(uint lane=0;lane<4;++lane)records+=resource.markerRuns[lane].size();
  for(const auto &track:motion.tracks){if(track.sourceWeight!=1 || track.keys.empty())return fail("Actual bee track binding profile changed");++descriptors;dataOffsets+=track.sourceDataOffset!=0;}
  MotionRefreshState refresh;refresh.resourceBound=true;refresh.channelCount=4;refresh.fourthSlot.status=2;refresh.bones.resize(model.bones.size());refresh.transitions.resize(model.bones.size());
  for(uint b=0;b<model.bones.size();++b){
   auto &bone=refresh.bones[b];bone.position=bone.bindPosition=model.bones[b].localBind.getPosition();bone.rotation=Math::Quaternion(model.bones[b].localBind);bone.scale=Math::Vector3d(1,1,1);
   for(uint channel=0;channel<4;++channel)refresh.channels[channel].bones.resize(model.bones.size());
  }
  MotionControllerModel clocks;for(auto &slot:clocks.slots){slot.weight=1;slot.previousStep=1;}BeeResourceMotionOwner owner(model,refresh);
  for(uint channel=0;channel<3;++channel){
   MotionControllerBinding request;request.channel=channel;request.motion=(clip+channel)%34;request.options=5;request.duration=4;bool resolved=false;
   if(!assignMotionChannel(clocks.slots[channel],owner.assignments[channel],request,&model.motionChannels[request.motion],true,owner,resolved) || !resolved)return fail("Actual bee assignment refused");
   if(channel)clocks.slots[channel].weight=channel==1 ? .25f:.75f;
  }
  if(!refreshMotionChannels(refresh,clocks,owner))return fail("Actual bee four-slot refresh/binding refused");
  if(refresh.fourthSlot.id!=0xffff || refresh.fourthSlot.status || refresh.fourthSlot.weight!=1 || refresh.fourthSlot.previousStep!=1)return fail("Bee retained fourth slot differs from source default ownership");
  for(const auto &transition:refresh.transitions)if(transition.owner>=0){if(transition.owner>2)return fail("Bee transition captured an invalid channel owner");++captures;}
  for(uint channel=0;channel<4;++channel){
   if(motionRefreshSlot(refresh,clocks,channel).status&2 || refresh.channels[channel].auxiliaryCount || refresh.channels[channel].auxiliaryOffset)return fail("Bee source refresh left unresolved channel metadata");
   const auto &data=refresh.channels[channel];for(uint axis=0;axis<3;++axis)if(!std::isfinite(data.loopPosition.getData()[axis]))return fail("Bee source root binding produced a nonfinite loop delta");
  }
  // The real clock follows binding; force source nonloop option4 so the
  // unimplemented generic root-wrap owner is never replaced by a no-op.
  for(uint tick=0;tick<6;++tick)for(uint channel=0;channel<4;++channel){if(!advanceMotionChannel(motionRefreshSlot(refresh,clocks,channel),.5f,channel,owner))return fail("Bee actual nonloop clock/transition owner refused");++clockUpdates;}
  for(uint tick=0;tick<4;++tick)for(uint channel=0;channel<4;++channel){if(!advanceMotionChannel(motionRefreshSlot(refresh,clocks,channel),.5f,channel,owner))return fail("Bee actual transition release refused");++clockUpdates;}
  if(refresh.fourthSlot.id!=0xffff || refresh.fourthSlot.status!=5 || refresh.fourthSlot.frame || refresh.fourthSlot.weight!=1 || refresh.fourthSlot.previousStep!=1)return fail("Actual bee fourth-slot clock owner diverged");
  EnemyActor actor;actor.motion=clip;actor.scale=1;actor.secondaryMotion=(clip+1)%34;actor.tertiaryMotion=(clip+2)%34;actor.secondaryWeight=64;actor.tertiaryWeight=192;
  Common::Array<Math::Vector3d> first;
  for(float fraction:{0.f,.5f,1.f}){
   actor.frame=(model.motions[actor.motion].frames-1)*fraction;actor.secondaryFrame=(model.motions[actor.secondaryMotion].frames-1)*fraction;actor.tertiaryFrame=(model.motions[actor.tertiaryMotion].frames-1)*fraction;
   if(!poseEnemy(model,actor,error) || actor.pose.size()!=model.mesh.vertices.size() || actor.normalPose.size()!=actor.pose.size())return false;
   if(first.empty())first=actor.pose;
   for(uint v=0;v<actor.pose.size();++v){for(uint axis=0;axis<3;++axis)if(!std::isfinite(actor.pose[v].getData()[axis]) || !std::isfinite(actor.normalPose[v].getData()[axis]))return fail("Bee native sampled skin/normal pose is nonfinite");changed+=(actor.pose[v]-first[v]).length()>.001f;}
   ++poses;
  }
  bindings+=owner.bindings;samples+=owner.samples;releases+=owner.ownerReleases;cacheSamples+=owner.cacheSamples;
 }
 if(descriptors!=1494 || records!=136 || !dataOffsets || !captures || !changed || !releases)return fail("Installed bee resource/transition replay identity changed");
 debug("HD bee motion resources: PASS %u actual34-clip descriptors/%u MOT runs, %u four-slot bindings/%u real root-sample requests/%u captured joint owners/%u clock updates/%u owner releases/%u four-record auxiliary shifts, %u finite layered poses/%u changed vertices; nonloop3 active channels plus retained fourth FFFF slot, full special-pose/source sampler equivalence and live bee scene bridge remain separate",descriptors,records,bindings,samples,captures,clockUpdates,releases,cacheSamples,poses,changed);
 error.clear();return true;
}
} }
