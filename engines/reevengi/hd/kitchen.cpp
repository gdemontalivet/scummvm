/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/kitchen.h"
namespace Reevengi { namespace HD {
bool kitchenAmbushContact(const RoomEvent &event,const Math::Vector3d &feet){
 //4F2020 moves ADR0's shape into AEV1/type18, where the native player's
 //20-unit collision circle supplies contact rather than examination input.
 RoomEvent area=event;area.enabled=true;area.areaType=17;Math::Vector3d center;
 for(const auto &v:area.polygon)center+=Math::Vector3d(v.getX()/area.polygon.size(),0,v.getY()/area.polygon.size());
 const auto toward=center-feet;return canReachEvent(area,feet,atan2f(toward.x(),toward.z()),20);
}
bool kitchenEncounterDone(const ProgressState &p){return p.campaign.get(1,40) || p.campaign.get(3,69);}
bool loadKitchenScene(Common::SeekableReadStream &file,const ArcIndex &archive,const ProgressState &p,
 bool fromElevator,KitchenScene &scene,Common::String &error){
 KitchenScene s;
 if(!loadSceneActorModel(file,archive,"model\\ido\\ido132\\ido132",s.elevator,error) ||
  !posePlayerWithNormals(s.elevator.mesh,s.elevator.bones,nullptr,0,s.elevatorPose,s.elevatorNormals,error))return false;
 s.returningElevator=fromElevator;s.elevatorY=fromElevator || p.campaign.get(1,43) ? 0:500;
 s.loaded=true;scene=s;return true;
}
bool beginKitchenLowering(KitchenScene &s,Common::String &error){
 //629D70: source4816D0/4815C0, speed-5, speed+=.15 below80.
 if(!s.loaded || s.busy() || s.elevatorY<=0)return false;
 SourceScalarCurve curve;if(!beginSourceScalarCurve4816D0(curve,s.elevatorY,error))return false;
 float y=s.elevatorY,speed=-5;
 for(uint i=0;i<601;++i){float next=y+speed;if(speed<-.5f && next<80)speed+=.15000000596046448f;int32 key;
  if(!appendSourceScalarCurve4815C0(curve,next<=0 ? -y:next-y,key,error))return false;
  y=next;if(next<=0){s.curve=curve;s.lowering=true;return true;}
 }
 error="Original kitchen elevator curve did not finish";return false;
}
bool advanceKitchenLowering(KitchenScene &s,float units,Common::String &error){
 if(!s.lowering)return false;
 if(!sampleSourceScalarCurve481710(s.curve,units,1,s.elevatorY,error))return false;
 if(s.curve.complete){s.elevatorY=0;s.lowering=false;}return true;
}
} }
