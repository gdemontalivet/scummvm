/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/windgate.h"
#include "engines/reevengi/hd/roomgeometry.h"
namespace Reevengi { namespace HD {
Math::Vector3d windGateOrigin(uint slot){
 const Math::Vector3d points[]={Math::Vector3d(148.40000915527344f,386.1000061035156f,-631.5f),Math::Vector3d(41,743.7000122070312f,104.30000305175781f),Math::Vector3d(612,0,-1406.300048828125f),Math::Vector3d(612,0,-1040.7000732421875f)};
 return slot<4 ? points[slot]:Math::Vector3d();
}
bool prepareWindGateLighting(const RoomGeometryScene&scene,uint cut,uint slot,RoomDiffuseLighting&light,Common::String&error){
 if(!prepareRoomDiffuseLighting(scene,cut,slot<2 ? 0x14:0x13,light,error))return false;
 // Keep the coloured timing targets readable against the dark moving
 // forest in gameplay views. The original closeup and statue lighting stays
 // unchanged. This is a native readability fill, not an authored extra lamp.
 if(slot<2 && cut<9)for(uint channel=0;channel<3;++channel)light.ambient.channel[channel][0]+=.12f/.2820948f;
 return true;
}
bool loadWindGate(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,const ProgressState &p,WindGateScene &scene,Common::String &error){
 WindGateScene next;if(stage!=3 || room!=0x11){scene=next;return true;}
 for(uint slot=0;slot<4;++slot){
  const uint models[]={40,39,38,37};
  const auto name=Common::String::format("ido%03u",models[slot]);
  if(!loadSceneActorModel(file,archive,"model\\ido\\"+name+"\\"+name,next.models[slot],error) || !posePlayerWithNormals(next.models[slot].mesh,next.models[slot].bones,nullptr,0,next.pose[slot],next.normals[slot],error))return false;
 }
 if(p.campaign.get(1,76)){next.stopped[0]=next.stopped[1]=true;next.direction[1]=90;next.yaw[1]=float(M_PI/2);next.yaw[2]=float(M_PI);next.yaw[3]=0;}
 next.weather.reset(new ForestWeather());if(!loadForestWeather(file,archive,*next.weather,error))return false;
 next.loaded=true;scene=next;return true;
}
} }
