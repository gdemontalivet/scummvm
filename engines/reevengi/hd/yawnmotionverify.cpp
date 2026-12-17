/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/yawnmotionverify.h"
#include "engines/reevengi/hd/motionresources.h"
#include "engines/reevengi/hd/motioncontroller.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
// This boundary corpus deliberately requests nonloop playback. Loop-root and
// transition-curve owners refuse if reached, rather than becoming no-ops.
// All four auxiliary cache records exist even for clips with zero aux tracks.
class YawnResourceClock : public MotionChannelClockHost {
 const MotionChannelResource &_resource;
 uint32 _cache[4][3]={};
public:
 uint samples=0;
 YawnResourceClock(const MotionChannelResource &resource):_resource(resource){}
 bool transitionCurve(MotionChannelSlot &,uint,float,float &)override{return false;}
 bool releaseBoneOwners(MotionChannelSlot &,uint)override{return false;}
 bool wrapRoot(MotionChannelSlot &,uint,bool,uint)override{return false;}
 bool sampleCache(MotionChannelSlot &,uint,float)override{
  if(_resource.auxiliaryCount || _resource.auxiliaryOffset)return false;
  for(auto &record:_cache)record[2]=record[1]; //80010f0; actual7fa900 has no source data here.
  ++samples;return true;
 }
};
bool verifyYawnMotionResources(const EnemyModel &model,Common::String &error){
 const auto &resources=model.motionChannels;
 if(model.name!="em30" || resources.empty() || resources.size()!=model.motions.size())return false;
 const auto fail=[&](const char *message){error=message;return false;};
 uint channels=0,clockUpdates=0,completionQueries=0,poses=0,changed=0,cacheSamples=0,runRecords=0,predictiveClips=0;
 for(uint clip=0;clip<resources.size();++clip){const auto &resource=resources[clip];const auto &motion=model.motions[clip];
  if(!resource.bound || resource.frames!=motion.frames || resource.loopFrame!=motion.loopFrame || resource.auxiliaryCount || resource.auxiliaryOffset)return fail("Actual Yawn motion resources differ from the supported channel owner");
  for(uint lane=0;lane<4;++lane){
   if(resource.markerRuns[lane].size()!=1 || resource.markerRuns[lane][0].value || resource.markerRuns[lane][0].duration!=int(resource.frames))return fail("Actual Yawn MOT run stream differs; MSL signals cannot replace it");
   ++runRecords;
  }
  MotionControllerState controller;MotionControllerModel clocks;auto &slot=clocks.slots[0];slot.id=clip;slot.options=motionModelOptions(0);slot.status=2;slot.weight=1;
  if(!bindMotionChannelResource(resource,slot))return false;
  YawnResourceClock owner(resource);uint result=9;
  for(uint read=0;read<8;++read){if(!queryMotionCompletion(controller,&clocks,result) || result || slot.frame)return fail("Completion query advanced an installed Yawn clip");++completionQueries;}
  EnemyActor actor;actor.scale=1;actor.motion=clip;actor.frame=0;
  if(!poseEnemy(model,actor,error))return false;const auto before=actor.pose;++poses;
  bool predicted=false;uint ticks=0;
  do{
   const float units[]={.5f,1.f,1.5f,2.f};clocks.units=units[ticks%4];
   if(!advanceMotionChannel(slot,clocks.units,0,owner) || !publishMotionControllerFrame(controller,&clocks))return fail("Original installed-motion channel clock refused");
   const float retained=slot.frame;
   for(uint read=0;read<3;++read){if(!queryMotionCompletion(controller,&clocks,result) || slot.frame!=retained)return fail("Repeated completion query changed the model clock");++completionQueries;}
   if(result && slot.frame<slot.end)predicted=true;
   ++ticks;++clockUpdates;
  }while(slot.frame<slot.end && ticks<20000);
  if(ticks>=20000 || slot.frame!=float(motion.frames-1) || !(slot.status&4) || !result)return fail("Installed Yawn clip failed original boundary completion");
  // Larger steps can pass the predictive boundary in one update; its source
  // status is tested separately from a guessed frame >= final-frame rule.
  if(predicted)++predictiveClips;
  for(float frame:{slot.end*.5f,slot.end}){
   actor.frame=frame;if(!poseEnemy(model,actor,error) || actor.normalPose.size()!=actor.pose.size())return false;++poses;
   for(uint vertex=0;vertex<actor.pose.size();++vertex)changed+=(actor.pose[vertex]-before[vertex]).length()>.001f;
  }
  slot.frame=slot.previous=slot.end;slot.speed=-1;slot.status=2;slot.previousStatus=0;controller.frame=controller.publishedFrame=slot.end;controller.speed=controller.publishedSpeed=-1;
  ticks=0;
  do{
   clocks.units=1.5f;if(!advanceMotionChannel(slot,clocks.units,0,owner) || !publishMotionControllerFrame(controller,&clocks))return false;
   ++clockUpdates;++ticks;
  }while(!(slot.status&4) && ticks<20000);
  if(ticks>=20000 || slot.frame || !(slot.status&4))return fail("Installed Yawn reverse clip failed source boundary");
  cacheSamples+=owner.samples;++channels;
 }
 if(resources.size()!=38 || resources[24].frames!=210 || !changed || !predictiveClips)return fail("Original Yawn resource/intro clock identity changed");
 MotionChannelSlot intro;intro.id=24;intro.options=motionModelOptions(0);intro.status=2;
 if(!bindMotionChannelResource(resources[24],intro))return false;YawnResourceClock introOwner(resources[24]);
 for(uint tick=0;tick<207;++tick)if(!advanceMotionChannel(intro,1,0,introOwner))return false;
 if(intro.frame!=207 || (intro.status&5))return fail("Original207-unit intro wait does not align with motion24");
 for(uint tick=0;tick<2;++tick)if(!advanceMotionChannel(intro,1,0,introOwner))return false;
 if(intro.frame!=209 || !(intro.status&4))return fail("Original two-unit intro handoff lost final frame");
 debug("HD Yawn motion resources: PASS %u actual LMT channels/%u original MOT run records, %u variable-step forward/reverse clock updates/%u non-advancing completion queries, %u sampled poses/%u changed vertices/%u four-record cache shifts; clip24 actual210frames matches207+2 units; nonloop corpus, model binding/root-wrap/transition-pose owners remain separate",channels,runRecords,clockUpdates,completionQueries,poses,changed,cacheSamples);
 return true;
}
} }
