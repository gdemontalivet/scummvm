/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/specimenmodel.h"
#include "engines/reevengi/hd/room.h"
#include "common/file.h"
#include "common/fs.h"
namespace Reevengi { namespace HD {
namespace {
void addObject(Common::Array<SpecimenObject> &out,uint item,uint orientation,float x,float y,float z){
 SpecimenObject object;object.item=item;object.orientation=orientation;object.position=Math::Vector3d(x,y,z);out.push_back(object);
}
Math::Vector3d oriented(const Math::Vector3d &v,uint orientation){
 if(!orientation)return v;
 RoomPickup p;const float turn=orientation==1 ? -3.1415927410125732f:1.5707963705062866f;
 p.pitch=turn;p.roll=orientation==1 ? 3.1415927410125732f:turn;
 const auto local=rotatePickupLocal(p,v);return Math::Vector3d(local.x()*cosf(turn)+local.z()*sinf(turn),local.y(),local.z()*cosf(turn)-local.x()*sinf(turn));
}
}
void specimenObjects(const ProgressState &p,Common::Array<SpecimenObject> &out){
 Common::Array<SpecimenObject> next;
 const bool open=p.campaign.get(1,70);
 addObject(next,0,0,192.9949951171875f,open ? 224.21499633789062f:191.81500244140625f,-369.2439880371094f);
 if(!open){
  if(!p.campaign.get(3,139)){
   if(p.campaign.get(1,73))addObject(next,115,1,194.90000915527344f,191.1999969482422f,-371.f);
   else addObject(next,115,2,9.f,170.f,-92.0999984741211f);
  }
  if(!p.campaign.get(3,140)){
   const uint item=p.campaign.get(1,72) ? 118:116;
   if(p.campaign.get(1,74))addObject(next,item,2,9.f,170.60000610351562f,-92.0999984741211f);
   else addObject(next,item,1,194.90000915527344f,191.1999969482422f,-371.f);
  }
  if(!p.campaign.get(3,141))addObject(next,117,0,418.20001220703125f,175.6999969482422f,-168.10000610351562f);
 }else{
  if(!p.campaign.get(1,79))addObject(next,115,1,194.90000915527344f,223.60000610351562f,-371.8000183105469f);
  addObject(next,118,2,9.f,170.f,-92.0999984741211f);
 }
 out=next;
}
bool loadSpecimen(Common::SeekableReadStream &roomFile,const ArcIndex &roomArchive,const Common::Path &game,uint stage,uint room,SpecimenScene &scene,Common::String &error){
 SpecimenScene next;
 if(stage!=2 || room!=10){scene=next;error.clear();return true;}
 if(!loadSceneActorModel(roomFile,roomArchive,"model\\ido\\ido031\\ido031",next.caseModel,error) ||
  !posePlayerWithNormals(next.caseModel.mesh,next.caseModel.bones,nullptr,0,next.casePose,next.caseNormals,error))return false;
 Common::File file;ArcIndex archive;
 if(!file.open(Common::FSNode(game.join("nativePC/arc/model/item/f03.arc"))) || !archive.load(file,error) ||
  !loadSceneActorModel(file,archive,"model\\item\\f03\\f03",next.fileModel,error) ||
  !posePlayerWithNormals(next.fileModel.mesh,next.fileModel.bones,nullptr,0,next.filePose,next.fileNormals,error))return false;
 for(uint item=115;item<=118;++item){
  Common::File file;ArcIndex arc;SpecimenModel model;model.item=item;
  const Common::String path=Common::String::format("nativePC/arc/model/item/i%03up.arc",item);
  const Common::String resource=Common::String::format("model\\item\\i%03u\\i%03up",item,item);
  if(!file.open(Common::FSNode(game.join(path)))){error="Original specimen world-model archive is missing: "+path;return false;}
  if(!arc.load(file,error) || !loadSceneActorModel(file,arc,resource,model.model,error))return false;
  Common::Array<Math::Vector3d> pose,normals;
  if(!posePlayerWithNormals(model.model.mesh,model.model.bones,nullptr,0,pose,normals,error))return false;
  for(uint orientation=0;orientation<3;++orientation){
   for(auto v:pose)model.pose[orientation].push_back(oriented(v,orientation));
   for(auto n:normals)model.normals[orientation].push_back(oriented(n,orientation));
  }
  next.models.push_back(model);
 }
 Common::File beeFile;ArcIndex beeArchive;
 if(!beeFile.open(Common::FSNode(game.join("nativePC/arc/em/em03.arc"))) || !beeArchive.load(beeFile,error) ||
  !loadEnemyModel(beeFile,beeArchive,"em03",next.beeModel,error))return false;
 next.loaded=true;scene=next;error.clear();return true;
}
} }
