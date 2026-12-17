/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/roomgeometry.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/room.h"
namespace Reevengi { namespace HD {
void configureDoorCameraDepth(uint stage,uint room,const ProgressState &progress,Common::Array<RoomCamera> &cameras){
 Common::Array<RoomDoorGeometryProfile> profiles;roomDoorGeometryProfiles(stage,room,&progress,profiles);
 if(profiles.empty())return;
 // Adopt recovered scene-camera clipping as a complete room profile, so
 // every world pass shares one depth space. Other native room/item adapters
 // still need auditing before their legacy projection can be replaced.
 for(auto &camera:cameras){camera.nearClip=10;camera.farClip=10000;}
}
uint corridorDoorView(uint cut,bool replacement){
 // Original4eefd0 copies view3 from11 on intact-door entry; the
 // replacement branch4ef010 instead maps view11 to18. The result
 // owns both the actual camera and its screen/light resources.
 return !replacement && cut==3 ? 11 : replacement && cut==11 ? 18 : cut;
}
void recordCorridorDoorEntry(uint previousStage,uint previousRoom,ProgressState &progress){
 // Original r103 entry/reentry 4a1c50/4a1fd0. A self-room passage
 // changes corridor section even though the archive number stays r103.
 if(previousStage==1 && previousRoom==3)progress.campaign.set(1,1,!progress.campaign.get(1,1));
 else progress.campaign.set(1,1,previousStage==1 && (previousRoom==0 || previousRoom==1 || previousRoom==12 || previousRoom==13 || previousRoom==14));
}
bool configureCorridorDoors(uint stage,uint room,const ProgressState &progress,Common::Array<RoomDoor> &doors,Common::String &error){
 if(stage!=1 || room!=3)return true;
 if(doors.size()<3 || doors[1].stage!=1 || doors[1].room!=3 || doors[1].key!=22 || doors[2].stage!=1 || doors[2].room!=3 || doors[2].key!=21){error="Original r103 internal door pair is absent";return false;}
 // The +1b0 ADR receiver, not the separate +3a0 AEV receiver:
 // special entry4a2247 disables ADR1; normal4a297d disables ADR2.
 // Replacement entry4a2929/4a294e disables both.
 const bool replaced=progress.campaign.get(1,16),side=progress.campaign.get(1,1);
 doors[1].enabled=doors[1].enabled && !replaced && !side;
 doors[2].enabled=doors[2].enabled && !replaced && side;
 return true;
}
void restoreCorridorDoorSide(ProgressState &progress){
 // Earlier native saves did not record the section owner. On the upper
 // landing its position unambiguously reconstructs that source flag.
 // Ground-floor saves retain their entry flag until the internal crossing.
 if(progress.stage==1 && progress.room==3 && progress.position.y()>350 && !progress.campaign.get(1,16))
  progress.campaign.set(1,1,progress.position.z()<113.5f);
}
void roomDoorGeometryProfiles(uint stage,uint room,const ProgressState *progress,Common::Array<RoomDoorGeometryProfile> &profiles){
 Common::Array<RoomDoorGeometryProfile> next;RoomDoorGeometryProfile p;
 // Source4a1290/4a1860: unconditional factory64, cb89e0/f0.
 if(stage==1 && room==1){p.model=102;p.position=Math::Vector3d(50.5f,400,687.9000244140625f);next.push_back(p);}
 // Source4a6b70: unconditional factory63, cb94a0/b0.
 if(stage==1 && room==10){p.model=101;p.position=Math::Vector3d(150.3000030517578f,-2.700000047683716f,-94);next.push_back(p);}
 // Source 0x4a5c90: factory 0x4e -> ido080 at c28830, zero angles,
 // motion speed zero. The later collected-item branch has a separate
 // transform/controller; do not bake the initial closed pose over it.
 if(stage==1 && room==9 && (!progress || !progress->campaign.get(3,69))){
  p.model=80;p.position=Math::Vector3d(262.3000183105469f,-1.8760000467300415f,195.10000610351562f);next.push_back(p);
 }
 // Source4b0410 shared entry/reentry: factory65, cbb030/40.
 if(stage==2 && room==7){p.model=103;p.position=Math::Vector3d(456.1000061035156f,351.3000183105469f,-216.60000610351562f);next.push_back(p);}
 // Source4a2650/4a2200: factory4f -> ido081; removed by the later
 // corridor replacement flag. Other conditional objects are not inferred.
 if(stage==1 && room==3 && (!progress || !progress->campaign.get(1,16))){
  p.model=81;p.position=Math::Vector3d(-174.10000610351562f,399.1000061035156f,113.5f);next.push_back(p);
 }
 // Source4aeb80 creates both leaves on every r204 entry. Factory50/66,
 // model initializers6715c0/672650; transforms cbad80/90 and cbada0/b0.
 if(stage==2 && room==4){
  p.model=82;p.position=Math::Vector3d(109.5999984741211f,0,-480.5f);next.push_back(p);
  p.model=104;p.position=Math::Vector3d(200.1999969482422f,3.9000000953674316f,627.7000122070312f);next.push_back(p);
 }
 profiles=next;
}
static bool doorResource(Common::SeekableReadStream &file,const ArcIndex &archive,const Common::String &name,uint32 type,Common::Array<byte> &data,Common::String &error){
 uint found=archive.entries().size();for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path==name && archive.entries()[i].type==type){if(found!=archive.entries().size()){error="Duplicate original room door resource";return false;}found=i;}
 if(found==archive.entries().size()){error="Original room door resource absent: "+name;return false;}return archive.readEntry(file,found,data,error);
}
static bool poseDoorObject(RoomGeometryObject &object,uint motion,float frame,bool dynamic,Common::String &error){
 if(!object.doorSource || !(frame>=0 && frame<100000)){error="Invalid original door pose request";return false;}
 const MotionClip *clip=nullptr;
 if(!object.doorMotions.empty()){if(motion>=object.doorMotions.size() || !object.doorMotions[motion].frames || frame>object.doorMotions[motion].frames-1){error="Original door motion/frame is absent";return false;}clip=&object.doorMotions[motion];}
 Common::SharedPtr<SceneActorModel> model(new SceneActorModel(*object.doorSource));
  Common::Array<Math::Vector3d> pose,normals,discarded;Common::Array<Math::Matrix4> bones;
  if(!posePlayerWithNormals(model->mesh,model->bones,clip,frame,pose,normals,error) || !posePlayer(model->mesh,model->bones,clip,frame,discarded,error,false,&bones))return false;
  SceneMesh tangentMesh=model->mesh;tangentMesh.normals=model->mesh.tangents;Common::Array<Math::Vector3d> tangents;
  for(uint i=0;i<tangentMesh.normals.size();++i)if(!model->mesh.tangentSigns[i])tangentMesh.normals[i]=model->mesh.normals[i];
  if(!poseNormals(tangentMesh,model->bones,bones,tangents)){error="Original door tangent pose is invalid";return false;}
  const float s=sinf(object.door.yaw),c=cosf(object.door.yaw);const auto rotate=[&](const Math::Vector3d &p){return Math::Vector3d(p.x()*c+p.z()*s,p.y(),p.z()*c-p.x()*s);};
  for(uint i=0;i<pose.size();++i){model->mesh.vertices[i]=rotate(pose[i])+object.door.position;model->mesh.normals[i]=rotate(normals[i]);model->mesh.tangents[i]=model->mesh.tangentSigns[i] ? rotate(tangents[i]) : Math::Vector3d();}
  model->bones.clear();for(auto &view:object.views)view.model=model;object.doorMotion=motion;object.doorFrame=frame;object.dynamicDoor=dynamic;return true;

}
bool appendRoomDoorGeometry(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,uint cuts,const ProgressState *progress,RoomGeometryScene &scene,Common::String &error){
 Common::Array<RoomDoorGeometryProfile> profiles;roomDoorGeometryProfiles(stage,room,progress,profiles);if(profiles.empty())return true;
 if(!cuts || cuts>256){error="Invalid original room door camera count";return false;}
 RoomGeometryScene next=scene;
 for(const auto &profile:profiles){
  const Common::String stem=Common::String::format("ido%03u",profile.model),name="model\\ido\\"+stem+"\\"+stem;Common::Array<byte> bytes;
  Common::SharedPtr<SceneActorModel> model(new SceneActorModel());model->resource=name;
  if(!doorResource(file,archive,name,0x58a15856,bytes,error) || !decodePlayerMesh(bytes,model->mesh,error) || !decodeSkeleton(bytes,model->bones,error))return false;
  // Source 7be825/7be833 selects Common mask1; 7ef596 gates each
  // batch by that mask. The interleaved 0x1020 bridge batches belong
  // to other passes and otherwise draw a false cover around the leaf.
  if(!selectMeshDrawPass(model->mesh,1,1,error))return false;
  RoomGeometryObject object;object.unit=0x10000+next.objects.size();
  if(!loadModelMaterials(file,archive,name,model->mesh.materialNames,object.materials,object.textures,error,true))return false;
  // Model/motion binding initializes the first original pose; some door
  // bind meshes are authored ajar. ido101 has no motion list.
  Common::Array<MotionClip> motions;
  if(profile.model!=101){if(!doorResource(file,archive,"motion\\ido\\"+stem,0x76820d81,bytes,error) || !decodeMotions(bytes,motions,error) || motions.empty() || !motions[0].frames){error="Original door initial motion is absent";return false;}}
  object.door=profile;object.doorSource=model;object.doorMotions=motions;
  RoomGeometryView view;view.lightGroup=0x13;
  for(uint cut=0;cut<cuts;++cut)object.views.push_back(view);if(!poseDoorObject(object,0,0,false,error))return false;next.objects.push_back(object);
 }
 next.loaded=true;next.bakedObjects=true;scene=next;error.clear();return true;
}
bool poseRoomDoorGeometry(RoomGeometryScene &scene,uint model,uint motion,float frame,bool dynamic,Common::String &error){
 for(auto &object:scene.objects)if(object.doorSource && object.door.model==model)return poseDoorObject(object,motion,frame,dynamic,error);
 error="Original scripted door object is absent";return false;
}
uint32 roomGeometryBackdropKey(const RoomGeometryScene &scene){
 uint32 hash=2166136261U;bool doors=false;
 for(const auto &object:scene.objects)if(object.doorSource){doors=true;hash=(hash^object.door.model)*16777619U;hash=(hash^uint(object.dynamicDoor))*16777619U;
  if(!object.dynamicDoor){uint32 frame;memcpy(&frame,&object.doorFrame,4);hash=(hash^object.doorMotion)*16777619U;hash=(hash^frame)*16777619U;}
 }
 return doors ? hash:0;
}
bool compositeRoomGeometryBackdrop(const RoomGeometryScene &scene,uint cut,const RoomCamera &camera,Graphics::Surface &image,Common::Array<float> &depth,Common::String &error,const ActorFlash *flash){
 if(!scene.bakedObjects)return true;
 if(!image.getPixels() || image.format.bytesPerPixel!=4 || depth.size()!=uint(image.w*image.h)){error="Cannot prepare original door composition";return false;}
 Graphics::Surface composed;composed.copyFrom(image);Common::Array<float> composedDepth=depth;
 RoomProjection projection(camera,composed.w,composed.h);projection.setLinearSampling(true);
 if(!renderRoomGeometry(scene,cut,false,composed,projection,composedDepth,error,flash)){composed.free();return false;}
 image.copyFrom(composed);composed.free();depth=composedDepth;return true;
}
} }
