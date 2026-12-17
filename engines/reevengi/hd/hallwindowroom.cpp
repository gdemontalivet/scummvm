/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/hallwindowroom.h"
namespace Reevengi { namespace HD {
bool buildHallWindowCollision(const HallWindowRoom &room,SceneMesh &collision){
	if(!room.loaded || room.baseCollision.vertices.empty())return false;
	SceneMesh next=room.baseCollision;
	for(uint n=0;n<5;++n)if(room.auxiliaryMask&(1U<<n)){
		const uint first=next.vertices.size();for(const auto &p:room.auxiliary[n].vertices)next.vertices.push_back(p);
		for(auto face:room.auxiliary[n].triangles){for(uint k=0;k<3;++k)face.vertex[k]+=first;next.triangles.push_back(face);}
	}
	collision=next;return true;
}
bool loadHallWindowRoom(Common::SeekableReadStream &file,const ArcIndex &archive,const CampaignFlags &flags,
	const SceneMesh &base,RoomGeometryScene &geometry,HallWindowRoom &room,Common::String &error){
	HallWindowRoom next;next.baseCollision=base;const char *names[]={"r204a","r204b","r204c","r204f","r204g"};
	for(uint n=0;n<5;++n){bool found=false;
		for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path==Common::String("room\\sbc\\st02\\r204\\")+names[n]){
			Common::Array<byte> bytes;if(found || archive.entries()[i].type!=0x51fc779f || !archive.readEntry(file,i,bytes,error) || !decodeCollisionMesh(bytes,next.auxiliary[n],error))return false;found=true;
		}
		if(!found){error="Original hallway entry collision is absent";return false;}
	}
	// Validate every motion needed by the event before its saved flags can
	// change. The static scene remains the original initial frame on entry.
	RoomGeometryScene posed=geometry;
	for(uint model:{82U,104U}){
		const RoomGeometryObject *object=nullptr;for(const auto &o:geometry.objects)if(o.doorSource && o.door.model==model)object=&o;
		if(!object || object->doorMotions.size()<4){error="Original hallway door motions are absent";return false;}
		for(uint motion=0;motion<4;++motion)for(float frame:{0.f,float(object->doorMotions[motion].frames-1)})if(!poseRoomDoorGeometry(posed,model,motion,frame,true,error))return false;
	}
	const uint tasks=hallWindowTasks(flags);next.gateEnabled[0]=tasks&1;next.gateEnabled[1]=tasks&2;next.gates[1].event=103;
	next.loaded=true;room=next;return true;
}
} }
