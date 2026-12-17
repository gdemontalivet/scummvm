/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/artroom.h"
#include "engines/reevengi/hd/room.h"
#include "common/file.h"
#include "common/fs.h"
#include "common/config-manager.h"
namespace Reevengi { namespace HD {
ShelfBody artLadderBody(){
 // 4a4750 ->68cb80, rotated by the original yaw -pi/2.
 ShelfBody b;b.center=Math::Vector3d(-32.87813186645508f,44.007808685302734f,-.8500000238418579f);
 b.halfX=44.0109977722168f;b.halfY=47.43400192260742f;b.halfZ=62.81599807739258f;return b;
}
uint artLadderContact(const Math::Vector3d &ladder,const Math::Vector3d &feet,float yaw){
 if(!(fabsf(yaw)<1e7f) || fabsf(feet.y()-ladder.y())>10)return 0;
 const auto b=artLadderBody();const auto p=feet-ladder-b.center;const float sx=sinf(yaw),sz=cosf(yaw);
 if(fabsf(p.z())<=b.halfZ && fabsf(p.x())>=b.halfX && fabsf(p.x())<=b.halfX+32){
  if(p.x()>0 && sx<-.707f)return 1;if(p.x()<0 && sx>.707f)return 3;
 }
 if(fabsf(p.x())<=b.halfX && fabsf(p.z())>=b.halfZ && fabsf(p.z())<=b.halfZ+32){
  if(p.z()>0 && sz<-.707f)return 2;if(p.z()<0 && sz>.707f)return 4;
 }return 0;
}
bool buildArtRoomCollision(const ArtRoomScene &scene,SceneMesh &mesh,const Math::Vector3d *position){
 if(!scene.loaded || scene.baseCollision.vertices.empty())return false;
 auto next=scene.baseCollision;const auto b=artLadderBody();const auto p=(position ? *position : scene.position)+b.center;const uint first=next.vertices.size();
 for(uint y=0;y<2;++y)for(uint i=0;i<4;++i)next.vertices.push_back(p+Math::Vector3d(i==0 || i==3 ? -b.halfX : b.halfX,y ? b.halfY : -b.halfY,i<2 ? -b.halfZ : b.halfZ));
 for(uint edge=0;edge<4;++edge)for(uint half=0;half<2;++half){const uint a=edge,c=(edge+1)%4;SceneTriangle face;
  face.vertex[0]=first+a;face.vertex[1]=first+(half ? c+4 : c);face.vertex[2]=first+(half ? a+4 : c+4);
  auto v=next.vertices[first+c]-next.vertices[first+a];face.surfaceNormal=Math::Vector3d(v.z(),0,-v.x());face.surfaceNormal.normalize();face.collisionFlags=0x40008000;next.triangles.push_back(face);
 }
 for(uint half=0;half<2;++half){SceneTriangle face;face.vertex[0]=first+4;face.vertex[1]=first+(half ? 6 : 5);face.vertex[2]=first+(half ? 7 : 6);face.surfaceNormal=Math::Vector3d(0,1,0);face.collisionFlags=0x40008000;next.triangles.push_back(face);}
 mesh=next;return true;
}
bool loadArtRoom(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,ArtRoomScene &scene,Common::String &error){
 ArtRoomScene next;if(stage!=1 || room!=7){scene=next;return true;}
 if(!loadSceneActorModel(file,archive,"model\\ido\\ido015\\ido015",next.ladder,error) ||
    !posePlayerWithNormals(next.ladder.mesh,next.ladder.bones,nullptr,0,next.pose,next.normals,error))return false;
 Common::File mapFile;ArcIndex mapArchive;
 if(!mapFile.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/model/item/m01.arc"))) || !mapArchive.load(mapFile,error) ||
    !loadSceneActorModel(mapFile,mapArchive,"model\\item\\m01\\m01",next.map,error) ||
    !posePlayerWithNormals(next.map.mesh,next.map.bones,nullptr,0,next.mapPose,next.mapNormals,error))return false;
 // Full original order4 Y*X*Z transform for the statue's map300.
 RoomPickup map;map.pitch=.2617993950843811f;map.roll=2.5307273864746094f;
 for(auto &v:next.mapPose)v=rotatePickupLocal(map,v);for(auto &n:next.mapNormals)n=rotatePickupLocal(map,n);
 next.loaded=true;scene=next;return true;
}
} }
