/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/diningstatue.h"
namespace Reevengi { namespace HD {
ShelfBody diningStatueBody(){ShelfBody b;b.center=Math::Vector3d(-.16249999403953552f,124.1937484741211f,0);b.halfX=30.75f;b.halfZ=28;b.halfY=124.1937484741211f;return b;}
bool loadDiningStatue(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,const ProgressState &progress,DiningStatueScene &scene,Common::String &error){
 DiningStatueScene next;
 if(!((stage==2 && room==2) || (stage==1 && room==5))){scene=next;return true;}
 next.upper=stage==2;next.visible=next.upper ? !progress.campaign.get(1,69) && !progress.campaign.get(3,69) : progress.campaign.get(1,69) || progress.campaign.get(3,69);
 next.loaded=true;
 if(next.upper){
  for(uint i=0;i<archive.entries().size();++i){const auto &entry=archive.entries()[i];
   SceneMesh *mesh=entry.path=="room\\sbc\\st02\\r202\\r2020_ob" ? &next.ledgeBarrier : entry.path=="room\\sbc\\st02\\r202\\r2024_no" ? &next.eastBarrier : entry.path=="room\\sbc\\st02\\r202\\r2025_no" ? &next.westBarrier : nullptr;
   if(mesh){Common::Array<byte> bytes;if(!archive.readEntry(file,i,bytes,error) || !decodeCollisionMesh(bytes,*mesh,error))return false;}
  }
  if(next.ledgeBarrier.triangles.size()!=8 || next.eastBarrier.triangles.size()!=8 || next.westBarrier.triangles.size()!=8){error="Original upstairs dining ledge collision is absent";return false;}
 }
 if(!next.visible){scene=next;return true;}
 const Common::String name=next.upper ? "ido019" : "ido003";
 if(!loadSceneActorModel(file,archive,"model\\ido\\"+name+"\\"+name,next.object,error))return false;
 for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].type==0x76820d81 && archive.entries()[i].path=="motion\\ido\\"+name){
  Common::Array<byte> data;if(!archive.readEntry(file,i,data,error) || !decodeMotions(data,next.motions,error))return false;
 }
 if(next.upper && (next.motions.empty() || !next.motions[0].frames)){error="Original statue motion is absent";return false;}
 if(!posePlayerWithNormals(next.object.mesh,next.object.bones,next.upper || next.motions.empty() ? nullptr : &next.motions[0],0,next.pose,next.normals,error))return false;
 if(!next.upper)next.position=Math::Vector3d(-241.0590057373047f,0,300);
 scene=next;return true;
}
bool buildDiningStatueCollision(const DiningStatueScene &scene,SceneMesh &collision,const Math::Vector3d *position){
	if(!scene.loaded || scene.baseCollision.vertices.empty())return false;SceneMesh next=scene.baseCollision;
 if(scene.upper){
  const auto append=[&](const SceneMesh &mesh){const uint first=next.vertices.size();for(const auto &p:mesh.vertices)next.vertices.push_back(p);for(auto face:mesh.triangles){for(uint v=0;v<3;++v)face.vertex[v]+=first;next.triangles.push_back(face);}};
  append(scene.ledgeBarrier);append(scene.eastBarrier);if(scene.westBarrierActive)append(scene.westBarrier);
 }
	if(!scene.upper || !scene.visible || scene.falling){collision=next;return true;}
	const ShelfBody body=diningStatueBody();const uint first=next.vertices.size();
	for(uint high=0;high<2;++high)for(uint corner=0;corner<4;++corner)next.vertices.push_back((position ? *position : scene.position)+body.center+Math::Vector3d(corner==0 || corner==3 ? -body.halfX : body.halfX,high ? body.halfY : -body.halfY,corner<2 ? -body.halfZ : body.halfZ));
	for(uint edge=0;edge<4;++edge){const uint a=edge,b=(edge+1)%4;const Math::Vector3d along=next.vertices[first+b]-next.vertices[first+a];Math::Vector3d normal(along.z(),0,-along.x());normal.normalize();
		for(uint half=0;half<2;++half){SceneTriangle face;face.vertex[0]=first+a;face.vertex[1]=first+(half ? b+4 : b);face.vertex[2]=first+(half ? a+4 : b+4);face.surfaceNormal=normal;face.collisionFlags=0x40008000;next.triangles.push_back(face);}}
	collision=next;return true;
}
} }
