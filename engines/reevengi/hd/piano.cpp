/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/piano.h"
#include "engines/reevengi/hd/collision.h"
namespace Reevengi { namespace HD {
ShelfBody pianoBookcaseBody(){ShelfBody body;body.center=Math::Vector3d(-3,119.41875457763672f,8.27500057220459f);body.halfX=79.75f;body.halfZ=36.125f;body.halfY=119.3687515258789f;return body;}
bool loadPianoScene(Common::SeekableReadStream &file,const ArcIndex &archive,const ProgressState &progress,PianoScene &scene,Common::String &error){
	PianoScene next;next.passageOpen=progress.campaign.get(1,75);next.completionPending=pianoEntry(progress).completion;
	next.gateClosed=next.passageOpen && !pianoEmblem(progress);next.gatePosition.y()=next.gateMotion.height=next.gateClosed ? 0 : 239.5f;
	// Source factories3/4 select model004/005 through66aee0/66aff0.
	if(!loadSceneActorModel(file,archive,"model\\ido\\ido004\\ido004",next.bookcase,error) ||
	   !loadSceneActorModel(file,archive,"model\\ido\\ido005\\ido005",next.gate,error) ||
	   !posePlayer(next.bookcase.mesh,next.bookcase.bones,nullptr,0,next.bookcasePose,error) ||
	   !posePlayer(next.gate.mesh,next.gate.bones,nullptr,0,next.gatePose,error))return false;
	for(uint i=0;i<archive.entries().size();++i){const ArcEntry &entry=archive.entries()[i];
		SceneMesh *mesh=entry.path=="room\\sbc\\st01\\r10f\\r10f4_no" ? &next.passageBarrier : entry.path=="room\\sbc\\st01\\r10f\\r10f8_pl" ? &next.playerBarrier : entry.path=="room\\sbc\\st01\\r10f\\r10f5_no" ? &next.gateBarrier : nullptr;
		if(mesh){Common::Array<byte> data;if(!archive.readEntry(file,i,data,error) || !decodeCollisionMesh(data,*mesh,error))return false;}
	}
	if(next.passageBarrier.triangles.size()!=8 || next.playerBarrier.triangles.size()!=8 || next.gateBarrier.triangles.empty()){error="Original piano auxiliary collision profile differs";return false;}
	next.loaded=true;scene=next;error.clear();return true;
}
static void appendMesh(SceneMesh &scene,const SceneMesh &mesh){const uint first=scene.vertices.size();for(const Math::Vector3d &p:mesh.vertices)scene.vertices.push_back(p);for(SceneTriangle face:mesh.triangles){
	// Player initialization69e830 ->4fbc60 sets category200. The ordinary
	// body wall query473960 adds6000. Keep auxiliary resources intact, but
	// select their faces with the source predicate, not the filename suffix.
	if(!collisionAttributeMatches(0x6200,face.collisionFlags))continue;
	for(uint i=0;i<3;++i)face.vertex[i]+=first;scene.triangles.push_back(face);}}
bool buildPianoCollision(const PianoScene &scene,SceneMesh &collision,const Math::Vector3d *bookcasePosition){
	if(!scene.loaded || scene.baseCollision.vertices.empty())return false;SceneMesh next=scene.baseCollision;
	appendMesh(next,scene.playerBarrier);if(!scene.passageOpen)appendMesh(next,scene.passageBarrier);if(scene.gateClosed)appendMesh(next,scene.gateBarrier);
	const ShelfBody body=pianoBookcaseBody();const uint first=next.vertices.size();
	for(uint high=0;high<2;++high)for(uint corner=0;corner<4;++corner)next.vertices.push_back((bookcasePosition ? *bookcasePosition : scene.bookcasePosition)+body.center+Math::Vector3d(corner==0 || corner==3 ? -body.halfX : body.halfX,high ? body.halfY : -body.halfY,corner<2 ? -body.halfZ : body.halfZ));
	for(uint edge=0;edge<4;++edge){const uint a=edge,b=(edge+1)%4;const Math::Vector3d along=next.vertices[first+b]-next.vertices[first+a];Math::Vector3d normal(along.z(),0,-along.x());normal.normalize();
		for(uint half=0;half<2;++half){SceneTriangle face;face.vertex[0]=first+a;face.vertex[1]=first+(half ? b+4 : b);face.vertex[2]=first+(half ? a+4 : b+4);face.surfaceNormal=normal;face.collisionFlags=0x40008000;next.triangles.push_back(face);}}
	collision=next;return true;
}
} }
