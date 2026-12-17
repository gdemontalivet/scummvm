/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/fuelsupplymodel.h"
#include "common/file.h"
#include "common/fs.h"
namespace Reevengi { namespace HD {
bool fuelSupplyPlacement(uint stage,uint room,Math::Vector3d &position,float &yaw){
 struct Placement{uint stage,room;float x,y,z,yaw;};
 // 481f10(136,pos,Euler,19), then item factory4e77f0 ->67cf60/67d010.
 // Room initializers4a19b0,4aab00,4ac7e0,4bfe10,4c7d90 respectively.
 // All source pitch/roll words are zero; r503 alone has authored Y=40deg.
 static const Placement places[]={
  {1,2,2.299999952316284f,0,30.5f,0},
  {1,20,-319.6000061035156f,0,-136.10000610351562f,0},
  {1,24,-46.70000076293945f,0,-180.90000915527344f,0},
  {4,3,-303.3000183105469f,-1.5f,529.7999877929688f,0},
  {5,3,1010.7999877929688f,500,-24.5f,.6981317400932312f}
 };
 for(const auto &p:places)if(stage==p.stage && room==p.room){position=Math::Vector3d(p.x,p.y,p.z);yaw=p.yaw;return true;}
 return false;
}
bool loadFuelSupply(const Common::Path &game,uint stage,uint room,FuelSupplyScene &scene,Common::String &error){
 FuelSupplyScene next;
 if(!fuelSupplyPlacement(stage,room,next.position,next.yaw)){scene=next;error.clear();return true;}
 Common::File file;ArcIndex archive;
 if(!file.open(Common::FSNode(game.join("nativePC/arc/model/item/i134p.arc")))){error="Original kerosene supply model archive is missing";return false;}
 if(!archive.load(file,error) || !loadSceneActorModel(file,archive,"model\\item\\i134\\i134p",next.model,error) ||
  !posePlayerWithNormals(next.model.mesh,next.model.bones,nullptr,0,next.pose,next.normals,error))return false;
 next.loaded=true;scene=next;error.clear();return true;
}
} }
