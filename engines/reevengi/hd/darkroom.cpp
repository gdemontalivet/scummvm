/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/darkroom.h"
namespace Reevengi { namespace HD {
bool loadDarkRoomScene(Common::SeekableReadStream &file,const ArcIndex &archive,const ProgressState &progress,DarkRoomScene &scene,Common::String &error) {
	DarkRoomScene candidate;
	for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path=="room\\sbc\\st02\\r20f\\r20f3_no"){
		Common::Array<byte> bytes;if(!archive.readEntry(file,i,bytes,error) || !decodeCollisionMesh(bytes,candidate.cupboardBarrier,error))return false;
	}
	if(candidate.cupboardBarrier.triangles.size()!=8){error="Original cupboard auxiliary collision3 is absent";return false;}
	// Source factories38/67 initialize ido057/ido105 through66faf0/672770.
	if(!loadSceneActorModel(file,archive,"model\\ido\\ido057\\ido057",candidate.shelf,error) ||
	   !loadSceneActorModel(file,archive,"model\\ido\\ido105\\ido105",candidate.cupboard,error))return false;
	for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path=="motion\\ido\\ido105" && archive.entries()[i].type==0x76820d81){
		Common::Array<byte> bytes;if(!archive.readEntry(file,i,bytes,error) || !decodeMotions(bytes,candidate.cupboardMotions,error))return false;
	}
	if(candidate.cupboardMotions.empty() || candidate.cupboardMotions[0].frames<2){error="Dark-room cupboard animation is absent";return false;}
	if(!posePlayer(candidate.shelf.mesh,candidate.shelf.bones,nullptr,0,candidate.shelfPose,error) ||
	   !posePlayer(candidate.cupboard.mesh,candidate.cupboard.bones,&candidate.cupboardMotions[0],0,candidate.cupboardPose,error))return false;
	if(progress.campaign.get(1,33))candidate.shelfPosition.z()=-63;
	candidate.shelfLocked=progress.campaign.get(1,33);
	// Initializer schedules event102 once; its camera wait survives later
	// shelf/cupboard flag changes within this visit.
	candidate.alcovePending=!progress.campaign.get(1,33) && !progress.campaign.get(1,39);
	// Native checkpoints made before event103 existed can already be lit.
	// Retain earned items/shelf flags and schedule the missing encounter.
	candidate.cupboardPending=progress.campaign.get(1,32) && !progress.campaign.get(1,39) && !progress.campaign.get(2,134);
	candidate.lighting.lit=progress.campaign.get(1,32);candidate.loaded=true;
	scene=candidate;error.clear();return true;
}
bool buildDarkRoomCollision(const DarkRoomScene &scene,SceneMesh &collision) {
	if(scene.baseCollision.vertices.empty())return false;
	SceneMesh next=scene.baseCollision;
	if(!appendDarkShelfBody(next,scene.shelfPosition))return false;
	if(scene.cupboardCollision){
		const uint first=next.vertices.size();
		for(const Math::Vector3d &p:scene.cupboardBarrier.vertices)next.vertices.push_back(p);
		for(SceneTriangle face:scene.cupboardBarrier.triangles){for(uint i=0;i<3;++i)face.vertex[i]+=first;next.triangles.push_back(face);}
	}
	collision=next;return true;
}
} }
