/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/crow.h"
namespace Reevengi { namespace HD {
bool stairHallCrowsAvailable(uint stage,uint room,const ProgressState &progress){
 // cRoom1124aa740: taking the Book of Curses changes the room's EMS
 // binding from the earlier floor zombie to crow records0..6, IDs576..582.
 return stage==1 && room==0x12 && progress.campaign.get(3,106);
}
bool crowPlacementProfile(uint stage,uint room,const ProgressState &progress,CrowPlacementProfile &profile){
 CrowPlacementProfile p;
 if(stairHallCrowsAvailable(stage,room,progress)){p.count=7;p.identityBase=576;p.raised=true;p.height=264.600006103515625f;}
 else if(stage==1 && room==0x17){p.count=6;p.identityBase=512;p.raised=true;p.height=307.5f;}
 else if(stage==3 && room==2 && !progress.campaign.get(3,69)){p.pattern=1;p.first=2;p.count=5;p.identityBase=402;}
 else if(stage==3 && room==0x12 && !progress.campaign.get(3,69)){p.first=1;p.count=6;p.identityBase=167;p.relocated=true;}
 else return false;
 profile=p;return true;
}
Math::Vector3d crowPerchPosition(const CrowPlacementProfile &profile,uint slot,const EnemySpawn &spawn){
 Math::Vector3d position=spawn.position;
 if(profile.raised)position.y()=profile.height;
 if(profile.relocated && slot<6){
  // cRoom3124bc2a0 applies these source placements after actor creation.
  static const float perches[6][3]={{146.8000030517578f,86.30000305175781f,-755.1000366210938f},
   {-244.6999969482422f,306.8000183105469f,-482.5f},{-196.1999969482422f,82.80000305175781f,-706.1000366210938f},
   {126,111.5999984741211f,-568.2999877929688f},{-359,63.900001525878906f,-723.2000122070312f},
   {-421.3999938964844f,130.5f,-568.2000122070312f}};
  position=Math::Vector3d(perches[slot]);
 }
 return position;
}
bool initializeCrowIdle(uint token,CampaignRandom &random,CrowIdle &state,CrowFlight *flight){
 if(!token || token>7)return false;
 CampaignRandom rng=random;
 // 581900's fifth byte initializes +1690 (flap timer), not +1684
 // (the perched choice). The latter retains the constructor's zero.
 byte samples[5];for(byte &sample:samples)sample=rng.nextByte();
 CrowFlight prepared;if(!initializeCrowFlight(token,samples,prepared))return false;
 CrowIdle next;next.token=token;state=next;if(flight)*flight=prepared;random=rng;return true;
}
bool advanceCrowIdle(CrowIdle &state,const Common::Array<MotionClip> &motions,
 const Common::Array<Common::Array<EnemyModel::Signal>> &signals,float units,CampaignRandom &random,bool &call){
 if(!state.token || state.token>7 || state.choice>255 || state.motion>3 || motions.size()<4 || signals.size()<4 || !(units>=0 && units<=3) || !(state.frame>=0 && state.frame<10000))return false;
 for(uint i=0;i<4;++i)if(!motions[i].frames || motions[i].frames>10000)return false;
 if(state.frame>motions[state.motion].frames-1)return false;
 if(!units){call=false;return true;}
 CrowIdle next=state;CampaignRandom rng=random;bool request=false;
 if(next.choose){
  // 5809f2..580a50: byte(choice + (random & 1)), then token+choice &3.
  next.choice=(next.choice+(rng.nextByte()&1))&255;next.motion=(next.token+next.choice)&3;next.frame=0;next.choose=false;
 }
 const float previous=next.frame,end=MIN(float(motions[next.motion].frames-1),previous+units*crowMotionPlayback(0x18));
 for(const auto &marker:signals[next.motion])if((marker.flags&2) && marker.frame>=previous && marker.frame<end)request=true;
 next.frame=end;if(end>=motions[next.motion].frames-1)next.choose=true;
 state=next;random=rng;call=request;return true;
}
bool advanceCrowLiftPresentation(CrowBird &bird,const EnemyModel &model,float units,CampaignRandom &random,bool &flap,bool &started){
 if(bird.lift.phase>4 || !(units>=0 && units<=3) || !bird.idle.token || bird.idle.token>7 || model.motions.size()!=17 || bird.actor.motion>=17 || (bird.part!=1 && bird.part!=2) || !(bird.playback>0 && bird.playback<10))return false;
 for(uint i:{bird.actor.motion,5U,16U})if(model.motions[i].frames<2)return false;
 if(!(bird.actor.frame>=0 && bird.actor.frame<=model.motions[bird.actor.motion].frames-1))return false;
 if(!units || bird.lift.phase==4){flap=started=false;return true;}
 CrowBird next=bird;CampaignRandom rng=random;
 bool complete=false;
 if(next.lift.phase<2)next.actor.frame=MIN(float(model.motions[next.actor.motion].frames-1),next.actor.frame+units*next.playback);
 else {
  const uint motion=next.lift.phase==2 ? 5:16;
  if(next.actor.motion!=motion){next.actor.motion=motion;next.actor.frame=0;next.playback=crowMotionPlayback(0x10);next.blendFrames=3;}
  else{next.actor.frame=MIN(float(model.motions[motion].frames-1),next.actor.frame+units*next.playback);complete=next.actor.frame>=model.motions[motion].frames-1;}
 }
 const byte timer=rng.nextByte(),velocity=next.lift.phase==3 && complete ? rng.nextByte():0;CrowLiftStep step;
 if(!advanceCrowLift(next.lift,next.flight,next.idle.token,units,complete,timer,velocity,step))return false;
 if(step.part)next.part=step.part;
 bird=next;random=rng;flap=step.requestFlap;started=step.startedFlight;return true;
}
bool advanceCrowGalleryPresentation(CrowBird &bird,const EnemyModel &model,const Math::Vector3d &target,float pitch,const Math::Vector3d &collision,float units){
 if(bird.lift.phase!=4 || model.motions.size()!=17 || !model.motions[4].frames || !(units>=0 && units<=3) || bird.actor.motion>=17)return false;
 if(!model.motions[bird.actor.motion].frames || !(bird.actor.frame>=0 && bird.actor.frame<model.motions[bird.actor.motion].frames))return false;
 if(!units)return true;
 CrowBird next=bird;CrowFlightStep step;
 if(!advanceCrowGalleryFlight(next.flightControl,next.flight,next.actor.position,next.actor.yaw,target,pitch,collision,units,step))return false;
 next.part=1;next.playback=step.playback;
 if(next.actor.motion!=step.motion){next.actor.motion=step.motion;next.actor.frame=0;next.playback=crowMotionPlayback(step.flags);next.blendFrames=step.blendFrames;}
 else next.actor.frame=playbackFrame(model.motions[step.motion],next.actor.frame+units*next.playback);
 bird=next;return true;
}
bool advanceCrowTargetPresentation(CrowBird &bird,const EnemyModel &model,uint room,bool opened,const Math::Vector3d &route,const Math::Vector3d &feet,const Math::Vector3d &joint,float floor,float pitch,const Math::Vector3d &collision,float units){
 if(!(units>=0 && units<=3))return false;if(!units)return true;
 auto next=bird;Math::Vector3d target;
 if(!resolveCrowFlightTarget(next.height,room,next.actor.position,opened,route,feet,joint,next.flight.targetOffset,floor,target) || !advanceCrowGalleryPresentation(next,model,target,pitch,collision,units))return false;
 bird=next;return true;
}
bool advanceCrowRoutedPresentation(CrowBird &bird,const EnemyModel &model,const RouteGraph &graph,CrowRouteQueries &queries,const CrowRouteFilter &filter,uint room,bool opened,const Math::Vector3d &feet,const Math::Vector3d &joint,float floor,float pitch,const Math::Vector3d &collision,float units){
 if(!(units>=0 && units<=3))return false;if(!units)return true;
 auto next=bird;Math::Vector3d route;
 if(!selectCrowRoute(graph,room,next.actor.position,feet,filter,queries,next.routing,route) || !advanceCrowTargetPresentation(next,model,room,opened,route,feet,joint,floor,pitch,collision,units))return false;
 bird=next;return true;
}
} }
