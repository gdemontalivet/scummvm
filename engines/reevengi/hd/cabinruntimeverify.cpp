/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinruntimeverify.h"
#include "cabinmotion.h"
#include "cabinmirrorassets.h"
#include "cabinplayermotion.h"
#include "cabinplayercontrol.h"
#include "cabinmslaudio.h"
#include "sourceeuler_cabin.h"
#include "cabinsourcebounds.h"
#include "common/file.h"
#include "common/fs.h"
#include "common/debug.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
bool require(bool ok,Common::String &e,const char *message) {
 if(!ok && e.empty())e=message;
 return ok;
}
bool local(const SceneActorTransform &a,SourceActorWorldState &w,Common::String &e,
 const SourceWorldParent *parent=nullptr,int selector=-1) {
 SourceActorWorldState n;
 for(uint k=0;k<3;++k){n.position[k]=a.position.getData()[k];n.scale[k]=a.scale.getData()[k];}
 for(uint k=0;k<4;++k)n.quaternion[k]=a.rotation.getData()[k];
 n.parentToken=parent?parent->token:0;n.parentSelector=selector;
 if(!sourceLocalMatrix78DFE0(n,e))return false;
 w=n;return true;
}
bool world(const SceneActorTransform &a,uint64 epoch,SourceActorWorldState &w,
 Common::String &e,const SourceModelBounds &bounds,const SourceWorldParent *parent=nullptr,int selector=-1) {
 return local(a,w,e,parent,selector)&&sourceModelWorld7F41D0(w,parent,epoch,&bounds,e);
}
bool initialize(const CabinAssets &a,const CabinMirrorAssets &m,int child,
 const SceneActorTransform &actor,CabinMotionRuntime &s,Common::String &e,const SourceModelBounds &bounds) {
 SourceActorWorldState w;
 if(!world(actor,0,w,e,bounds)||!initializeCabinMotionRuntimeWithSourceWorld(a,child,actor,w,0,s,e)||
    !bindCabinMotionMirrorModel(a,s,child<0?m.main:m.child,e))return false;
 if(child<0){for(uint id:{1U,8U,13U,26U})if(!appendCabinMotionPartSelector(s,id,e))return false;}
 else for(uint id=0;id<16;++id)if(!appendCabinMotionPartSelector(s,id,e))return false;
 return true;
}
bool modelStep(const CabinAssets &a,CabinMotionRuntime &s,float units,Common::String &e,const SourceModelBounds &bounds,
 const SourceWorldParent *parent=nullptr,int selector=-1) {
 SourceActorWorldState w;
 return beginCabinMotionFrame(s,units,e)&&maintainCabinMotionFrame(a,s,e)&&
  snapshotCabinMotionPrevious(s,e)&&sampleCabinMotionModel(a,s,e)&&
  advanceCabinMotionClock(a,s,e)&&local(s.actor,w,e,parent,selector)&&
  blendCabinMotionTransitions(a,s,e)&&sourceModelWorld7F41D0(w,parent,s.updateEpoch,&bounds,e)&&
  publishCabinMotionSourceWorld(s,w,s.updateEpoch,e)&&publishCabinMotionControllerFrame(s,e);
}
bool playerStep(const CabinPlayerAssets &a,CabinPlayerMotionRuntime &s,Common::String &e,const SourceModelBounds &bounds) {
 SourceActorWorldState w;
 return beginCabinPlayerMotionFrame(s,1,e)&&maintainCabinPlayerMotionFrame(a,s,e)&&
  snapshotCabinPlayerMotionPrevious(s,e)&&sampleCabinPlayerMotionModel(a,s,e)&&
  advanceCabinPlayerMotionClock(a,s,e)&&local(s.actor,w,e)&&
  blendCabinPlayerMotionTransitions(a,s,e)&&sourceModelWorld7F41D0(w,nullptr,s.updateEpoch,&bounds,e)&&
  publishCabinPlayerMotionSourceWorld(s,w,s.updateEpoch,e)&&publishCabinPlayerMotionControllerFrame(s,e);
}
// Recording sink for command/coordinate validation only. The separate native
// SoundSystem check verifies real em0a PCM/mixer ownership; spatial room queries
// and an encounter's audio lifecycle are not supplied by this diagnostic sink.
struct AudioCommands:LisaMslAudioBackend {
 Common::Array<uint> cues;Common::Array<Math::Vector3d> points;
 bool bound()const override{return true;}
 void queueCue(uint cue,const Math::Vector3d &p)override{cues.push_back(cue);points.push_back(p);}
 float roomScale(const Math::Vector3d &)override{return 1;}
 void queueScale(uint,float)override{}
 void queueReverbGain(uint,float)override{}
};
bool notices(const CabinAssets &a,const CabinMirrorAssets &m,const SceneActorTransform &actor,
 CabinPipelineReport &report,Common::String &e,const SourceModelBounds &bounds) {
 LisaMslAudioProfile profile;profile.commonFlags=1U<<27;profile.globalOffset=Math::Vector3d(7,11,-13);
 for(uint clip=0;clip<a.lisaSignals.size();++clip){
  if(clip>=a.lisaMotions.clips.size()||!a.lisaMotions.clips[clip].frames)continue;
  const auto &commands=a.lisaSignals[clip];
  for(uint n=0;n<commands.size();++n){
   const uint frame=commands[n].frame;
   if((n&&frame==commands[n-1].frame)||frame>=a.lisaMotions.clips[clip].frames)continue;
   Common::Array<uint16> fifo;
   for(const auto &cmd:commands)if(cmd.frame==frame){
    if(fifo.size()==3)fifo.remove_at(0);
    fifo.push_back(uint16(cmd.flags)|(uint16(cmd.sound)<<8));
   }
   Common::Array<uint> expected;
   for(uint16 raw:fifo){raw&=0x3fff;if(raw>>8)expected.push_back((raw>>8)-1);}
   if(expected.empty())continue;
   CabinMotionRuntime s;AudioCommands output;
   if(!initialize(a,m,-1,actor,s,e,bounds)||!assignCabinMotion(a,s,clip,frame,0x11,0,e))return false;
   Math::Matrix4 before;bool fallback=false;
   if(!cabinMotionWorldJoint(s,false,0,0,before,fallback,e))return false;
   const auto point=before.getPosition()+profile.globalOffset;
   // Actual post84 consumes the FIFO against the cached pose BEFORE the
   // next model pass. A changed actor transform must not rebase that cache.
   s.actor.position+=Math::Vector3d(1000,2000,3000);
   if(!dispatchCabinLisaMslAudio(s,profile,output,e)||
      !require(output.cues==expected,e,"Cabin source MSL FIFO differs from original commands"))return false;
   for(const auto &p:output.points)if(!require(p==point,e,"Cabin MSL read a rebased or unposed joint"))return false;
   const uint count=output.cues.size();
   if(!dispatchCabinLisaMslAudio(s,profile,output,e)||
      !require(output.cues.size()==count,e,"Cabin MSL notice was emitted twice"))return false;
   report.mslNotices+=count;++report.mslFrames;
  }
 }
 return require(report.mslNotices!=0,e,"Original Cabin motion notices were never dispatched");
}
bool attachments(const CabinAssets &a,const CabinMirrorAssets &mirrors,CabinPipelineReport &r,Common::String &e,const CabinSourceBounds &bounds) {
 // Explicit nonuniform parent/child publication fixture. Child stochastic
 // scaling, decision/RNG, IK and chain are separate real scene dependencies.
 SceneActorTransform actor;actor.position=Math::Vector3d(50,125,-90);
 actor.rotation=Math::Vector4d(.2f,.3f,-.1f,sqrtf(.86f));actor.scale=Math::Vector3d(.8f,1.2f,1.1f);
 CabinMotionRuntime main,children[5];CabinChildPresentation presentation[5];
 Math::Vector3d first[5];uint changed[5]={};
 if(!initialize(a,mirrors,-1,actor,main,e,bounds.main)||!assignCabinMotion(a,main,3,0,0x11,0,e))return false;
 for(uint tick=0;tick<13;++tick){
  if(tick&&!modelStep(a,main,1,e,bounds.main))return false;
  CabinParentPoseFrame frame;if(!cabinMotionParentFrame(main,tick,frame,e))return false;
  CabinPoseWorldMatrixOwner lookup(frame,tick);SourceWorldParent parent;
  parent.token=7;parent.flags0c=1;parent.worldAndHierarchyComplete=true;parent.epoch=tick;
  parent.root=frame.root;parent.matrixOwner=&lookup;
  for(uint i=0;i<5;++i){
   auto &p=presentation[i];p.index=i;p.motionOwnerMode=0;p.scaleY=1;p.local.eulerOrder=0x30004;
   CabinPackedEulerHost euler(kSourceModernPacked);
   if(!publishCabinChildLocal(p,euler)){e=euler.error;return false;}
   SceneActorTransform child;
   for(uint k=0;k<3;++k){child.position.getData()[k]=p.local.position[k];child.scale.getData()[k]=p.local.scale[k];}
   for(uint k=0;k<4;++k)child.rotation.getData()[k]=p.local.quaternion[k];
   const int selector=cabinChildAttachmentProfile(i).animationId;
   auto &s=children[i];
   if(!tick){
    SourceActorWorldState w;
    if(!world(child,0,w,e,bounds.child,&parent,selector)||!initializeCabinMotionRuntimeWithSourceWorld(a,i,child,w,0,s,e)||
       !bindCabinMotionMirrorModel(a,s,mirrors.child,e)||!assignCabinMotion(a,s,0,0,0x11,0,e))return false;
    for(uint id=0;id<16;++id)if(!appendCabinMotionPartSelector(s,id,e))return false;
    first[i]=s.published->actorWorld.getPosition();
   }else{
    s.actor=child;if(!modelStep(a,s,1,e,bounds.child,&parent,selector))return false;
    if((s.published->actorWorld.getPosition()-first[i]).length()>.0001f)++changed[i];
    if(!require(s.previous->epoch+1==s.published->epoch&&s.clockSteps==tick,e,"Cabin child pose epochs differ"))return false;
    ++r.childFrames;
   }
  }
 }
 for(uint i=0;i<5;++i)if(!require(changed[i]!=0,e,"Cabin child did not follow its animated parent joint"))return false;
 return true;
}
} // namespace
bool verifyCabinRuntimePipeline(const Common::Path &game,CabinPipelineReport &report,Common::String &e) {
 e.clear();CabinPipelineReport r;Common::File file;ArcIndex arc;CabinAssets a;CabinMirrorAssets mirrors;
 if(!file.open(Common::FSNode(game.join("nativePC/arc/room/st03/r314.arc")))||!arc.load(file,e)||
    !loadCabinAssets(file,arc,game,a,e)||!loadCabinMirrorAssets(game,mirrors,e))return false;
 CabinSourceBounds bounds;if(!loadCabinSourceBounds(game,bounds,e))return false;
 SceneActorTransform actor;actor.position=Math::Vector3d(14.3f,0,-561);
 if(!sourceEuler78D510(kSourceActorConstructorOrder38,Math::Vector3d(0,-1.6231563091278076f,0),kSourceModernPacked,actor.rotation,e))return false;
 for(uint clip=0;clip<a.lisaMotions.clips.size();++clip){
  if(!a.lisaMotions.clips[clip].frames)continue;
  for(uint32 flags:{0x11U,0x111U}){
   CabinMotionRuntime s;
   if(!initialize(a,mirrors,-1,actor,s,e,bounds.main)||!assignCabinMotion(a,s,clip,0,flags,0,e))return false;
   for(uint n=0;n<3;++n){
    if(!modelStep(a,s,1,e,bounds.main))return false;
    const uint64 clocks=s.clockSteps;uint result=0;
    if(!queryCabinMotionCompletion(s,result,e)||!queryCabinMotionCompletion(s,result,e)||
       !require(clocks==s.clockSteps&&s.previous->epoch+1==s.published->epoch,e,"Cabin model completion advanced time"))return false;
    ++r.modelFrames;
   }
   ++r.modelProfiles;
  }
 }
 if(!notices(a,mirrors,actor,r,e,bounds.main)||!attachments(a,mirrors,r,e,bounds))return false;
 for(uint character=0;character<2;++character)for(uint weapon=1;weapon<=4;++weapon){
  CabinPlayerAssets player;
  SourceModelBounds playerBounds;
  if(!loadCabinPlayerAssets(game,character,weapon,player,e)||!decodeSourceModelBounds210(player.sourceMod,playerBounds,e))return false;
  for(uint motion:{0x51U,0x24U,0x42U,0x206U,0U}){
   SourceActorWorldState w;CabinPlayerMotionRuntime s;CabinPlayerScriptFields fields;
   // No spatial object exists in this component fixture. Its explicitly
   // known-unbound query owner is distinct from a missing live owner.
   fields.querySpatialBindingKnown=true;fields.querySpatialBound=false;
   const uint flags=motion==0x206?0x11U:motion?0x10U:0U;
   if(!world(actor,0,w,e,playerBounds)||!initializeCabinPlayerMotionRuntimeWithSourceWorld(player,actor,w,0,s,e)||
      !bindCabinPlayerMotionMirrorModel(player,s,player.rawBind,e)||!beginCabinPlayerScript6A4FE0(fields,e)||
      !scriptCabinPlayerMotion571E20(player,s,fields,motion,0,flags,3,e))return false;
   for(uint n=0;n<3;++n){
    if(!playerStep(player,s,e,playerBounds))return false;
    Math::Matrix4 joint;bool fallback=true;uint result=0;const uint64 clocks=s.clockSteps;
    if(!cabinPlayerMotionWorldJoint(s,false,14,s.worldEpoch,joint,fallback,e)||
       !queryCabinPlayerMotionCompletion(s,result,e)||!queryCabinPlayerMotionCompletion(s,result,e)||
       !require(!fallback&&s.clockSteps==clocks&&s.previous->epoch+1==s.published->epoch,e,"Cabin player joint/clock publication differs"))return false;
    ++r.playerFrames;
   }
   ++r.playerProfiles;
   if(weapon==2&&motion==0){
    // Handgun CLASS2's actual factories select0/12/30; the loaded preview
    // starts at0/10/30. This is an explicit part-publication fixture, not
    // a fabricated armed startup or equipment1C9C transition.
    const auto joints=s.published->worldJoints;
    const auto *cache=s.currentWorldCache.get();
    const uint64 clocks=s.clockSteps,epoch=s.published->epoch;
    for(uint group:{12U,10U}){
     uint32 words[2]={1,0};
     if(!cabinPlayerPartPrimary4FB3B0(words,group)||!cabinPlayerPartSecondary4FB340(words,30)||
        !publishCabinPlayerPartView64(player,s,words,e))return false;
     if(!require(s.clockSteps==clocks&&s.published->epoch==epoch&&s.currentWorldCache.get()==cache&&
        s.published->worldJoints.size()==joints.size()&&s.published->modelVertices.size()==player.body.mesh.vertices.size()&&
        player.weaponResource==weapon,e,"Cabin body-part publication changed motion/cache/resource ownership"))return false;
     for(uint b=0;b<joints.size();++b)for(uint y=0;y<4;++y)for(uint x=0;x<4;++x)
      if(!require(s.published->worldJoints[b](y,x)==joints[b](y,x),e,"Cabin body-part publication reset the posed bones"))return false;
     SourceModelBounds after;
     if(!decodeSourceModelBounds210(player.sourceMod,after,e)||
        !require(memcmp(&after,&playerBounds,sizeof(after))==0,e,"Selected geometry replaced full-resource model bounds"))return false;
     ++r.partViews;
    }
   }
  }
 }
 if(!require(r.modelProfiles==96&&r.childFrames==60&&r.playerProfiles==40&&r.partViews==4,e,"Original Cabin component coverage changed"))return false;
 report=r;e.clear();
 debug("HD Cabin runtime pipeline: PASS %u main normal/mirror profiles/%u model frames, %u child parent-world updates, %u Chris/Jill weapon-motion profiles/%u player frames, %u original notice frames/%u cues against cached joint0, %u actual selected-part republications without model clocks/cache mutation; original MOD/F0 bounds for main, child, chain and both player resources. Component model phases only: no live Cabin actor, mandatory leg IK, chain/effects, spatial audio backend or gameplay route claimed",r.modelProfiles,r.modelFrames,r.childFrames,r.playerProfiles,r.playerFrames,r.mslFrames,r.mslNotices,r.partViews);
 return true;
}
} }
