/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/customroom.h"
#include "engines/reevengi/hd/room.h"
#include "common/endian.h"
namespace Reevengi {
namespace HD {
static bool finiteBound(float v, float bound) { return v == v && fabsf(v) <= bound; }

uint selectCustomCamera(const CustomRoom &room, const Math::Vector3d &position, uint current) {
	if (room.alternateRgba.empty()) return 0;
	const float coordinate = room.cameraSwitchAxis == 0 ? position.x() : position.z();
	if (room.cameraSwitchAbove) {
		// The connected doorway belongs to the primary shot even where the
		// right-side threshold overlaps its approach rectangle.
		if (position.x() >= room.portal.minX && position.x() <= room.portal.maxX &&
		    position.z() >= room.portal.minZ && position.z() <= room.portal.maxZ) return 0;
		if (current == 0) return coordinate > room.cameraSwitchZ ? 1 : 0;
		return coordinate < room.cameraSwitchZ-room.cameraHysteresis ? 0 : 1;
	}
	if (current == 0) return coordinate < room.cameraSwitchZ ? 1 : 0;
	// The foreground belongs to the reverse shot across the whole room,
	// including the desk passage. Door activation has its own narrow bounds.
	return coordinate > room.cameraSwitchZ+room.cameraHysteresis ? 0 : 1;
}

static bool canUsePortal(const CustomPortal &p, const CustomRoom &room, const Math::Vector3d &position, float yaw) {
	return !p.file.empty() && finiteBound(yaw,100000) && fabsf(position.y()-room.spawn.y()) < 40 &&
		position.x() >= p.minX && position.x() <= p.maxX && position.z() >= p.minZ && position.z() <= p.maxZ &&
		cosf(yaw-p.facingYaw) > 0.5f;
}

const CustomPortal *usableCustomPortal(const CustomRoom &room, const Math::Vector3d &position, float yaw) {
	if (canUsePortal(room.portal,room,position,yaw)) return &room.portal;
	for (uint i = 0; i < room.extraPortals.size(); ++i)
		if (canUsePortal(room.extraPortals[i],room,position,yaw)) return &room.extraPortals[i];
	return nullptr;
}

bool canUseCustomPortal(const CustomRoom &room, const Math::Vector3d &position, float yaw) {
	return usableCustomPortal(room,position,yaw) != nullptr;
}

static bool readPortal(const byte *file, const byte *values, CustomPortal &portal) {
	if (!memchr(file,0,64) || !file[0]) return false;
	portal.file = (const char *)file;
	if (!portal.file.hasSuffix(".orcr") || portal.file.size() < 6) return false;
	for (uint i = 0; i < portal.file.size()-5; ++i) {
		const char c = file[i];
		if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_')) return false;
	}
	float p[9];
	for (uint i = 0; i < 9; ++i) { p[i] = READ_LE_FLOAT32(values+i*4); if (!finiteBound(p[i],100000)) return false; }
	portal.minX = p[0]; portal.maxX = p[1]; portal.minZ = p[2]; portal.maxZ = p[3]; portal.facingYaw = p[4];
	portal.arrival = Math::Vector3d(p[5],p[6],p[7]); portal.arrivalYaw = p[8];
	return portal.minX < portal.maxX && portal.minZ < portal.maxZ;
}

bool decodeCustomRoom(const Common::Array<byte> &data, CustomRoom &room, Common::String &error) {
	room = CustomRoom();
	error = "Invalid ORCR custom room";
	if (data.size() < 120 || data.size() > 16*1024*1024 || memcmp(data.data(),"ORCR",4) ||
	    READ_LE_UINT32(data.data()+8) != 800 || READ_LE_UINT32(data.data()+12) != 600) return false;
	const uint version = READ_LE_UINT32(data.data()+4);
	uint header = version >= 5 ? 360 : (version == 4 ? 344 : (version == 3 ? 336 : (version == 2 ? 288 : 120)));
	if (version < 1 || version > 6 || data.size() < header) return false;
	uint extraPortals = 0;
	if (version == 6) {
		if (data.size() < 364) return false;
		extraPortals = READ_LE_UINT32(data.data()+360);
		if (extraPortals > 7) return false;
		header = 364+extraPortals*164;
		if (data.size() < header) return false;
	}
	const uint vertices = READ_LE_UINT32(data.data()+16), triangles = READ_LE_UINT32(data.data()+20);
	if (vertices < 3 || vertices > 4096 || !triangles || triangles > 8192 ||
	    uint64(header)+vertices*12+triangles*12+800*600*8*(version >= 3 ? 2 : 1) != data.size()) return false;
	CustomRoom parsed;
	if (version >= 2) {
		const char *name = (const char *)data.data()+120, *file = (const char *)data.data()+188;
		if (!memchr(name,0,64) || !name[0] || !memchr(file,0,64) || !file[0]) return false;
		parsed.name = name; parsed.id = READ_LE_UINT32(data.data()+184);
		if (!parsed.id || parsed.id > 254) return false;
		for (uint i = 0; i < parsed.name.size(); ++i) if (byte(name[i]) < 32 || byte(name[i]) > 126) return false;
		// Connections are confined to sibling packages, never paths from input.
		if (!readPortal((const byte *)file,data.data()+252,parsed.portal)) return false;
	}
	for (uint i = 0; i < extraPortals; ++i) {
		const byte *record = data.data()+364+i*164;
		CustomPortal portal;
		if (!readPortal(record,record+64,portal) || !memchr(record+100,0,64) || !record[100]) return false;
		portal.prompt = (const char *)record+100;
		for (uint j = 0; j < portal.prompt.size(); ++j) if (byte(portal.prompt[j]) < 32 || byte(portal.prompt[j]) > 126) return false;
		parsed.extraPortals.push_back(portal);
	}
	float values[24];
	for (uint i = 0; i < 24; ++i) {
		values[i] = READ_LE_FLOAT32(data.data()+24+i*4);
		if (!finiteBound(values[i],100000)) return false;
	}
	memcpy(parsed.camera.position,values,16); memcpy(parsed.camera.target,values+4,16);
	parsed.camera.roll = values[8]; parsed.camera.fovY = values[9];
	if (fabsf(values[8]) > 180 || values[9] < 10 || values[9] > 120) return false;
	const Math::Vector3d forward = Math::Vector3d(parsed.camera.target)-Math::Vector3d(parsed.camera.position);
	if (forward.length() < 0.01f || Math::Vector3d::crossProduct(forward,Math::Vector3d(0,1,0)).length() < 0.01f) return false;
	parsed.spawn = Math::Vector3d(values[10],values[11],values[12]); parsed.yaw = values[13];
	parsed.ambient = Math::Vector3d(values[14],values[15],values[16]);
	parsed.lampPosition = Math::Vector3d(values[17],values[18],values[19]);
	parsed.lampColor = Math::Vector3d(values[20],values[21],values[22]); parsed.lampRadius = values[23];
	for (uint i = 14; i <= 22; ++i)
		if ((i < 17 || i > 19) && (values[i] < 0 || values[i] > 2)) return false;
	if (parsed.lampRadius < 1 || parsed.lampRadius > 10000) return false;
	if (version >= 3) {
		float camera[12];
		for (uint i = 0; i < 12; ++i) { camera[i] = READ_LE_FLOAT32(data.data()+288+i*4); if (!finiteBound(camera[i],100000)) return false; }
		memcpy(parsed.alternateCamera.position,camera,16); memcpy(parsed.alternateCamera.target,camera+4,16);
		parsed.alternateCamera.roll = camera[8]; parsed.alternateCamera.fovY = camera[9];
		const Math::Vector3d direction = Math::Vector3d(camera+4)-Math::Vector3d(camera);
		if (fabsf(camera[8]) > 180 || camera[9] < 10 || camera[9] > 120 || direction.length() < 0.01f ||
		    Math::Vector3d::crossProduct(direction,Math::Vector3d(0,1,0)).length() < 0.01f || camera[11] < 1 || camera[11] > 100) return false;
		parsed.cameraSwitchZ = camera[10]; parsed.cameraHysteresis = camera[11];
		if (version >= 4) {
			const uint axis = READ_LE_UINT32(data.data()+336), above = READ_LE_UINT32(data.data()+340);
			if ((axis != 0 && axis != 2) || above > 1) return false;
			parsed.cameraSwitchAxis = axis; parsed.cameraSwitchAbove = above != 0;
		}
		if (version >= 5) {
			float offsets[4];
			for (uint i = 0; i < 4; ++i) {
				offsets[i] = READ_LE_FLOAT32(data.data()+344+i*4);
				if (!finiteBound(offsets[i],i%2 ? 600 : 800)) return false;
			}
			parsed.camera.offsetX = offsets[0]; parsed.camera.offsetY = offsets[1];
			parsed.alternateCamera.offsetX = offsets[2]; parsed.alternateCamera.offsetY = offsets[3];
		}
	}
	uint at = header;
	for (uint i = 0; i < vertices; ++i,at += 12) {
		float xyz[3];
		for (uint c = 0; c < 3; ++c) {
			xyz[c] = READ_LE_FLOAT32(data.data()+at+c*4);
			if (!finiteBound(xyz[c],100000)) return false;
		}
		parsed.collision.vertices.push_back(Math::Vector3d(xyz[0],xyz[1],xyz[2]));
	}
	for (uint i = 0; i < triangles; ++i,at += 12) {
		SceneTriangle t;
		for (uint c = 0; c < 3; ++c) {
			t.vertex[c] = READ_LE_UINT32(data.data()+at+c*4); t.color[c] = c == 1 ? 200 : 70;
			if (t.vertex[c] >= vertices) return false;
		}
		const Math::Vector3d normal = Math::Vector3d::crossProduct(parsed.collision.vertices[t.vertex[1]]-parsed.collision.vertices[t.vertex[0]],
			parsed.collision.vertices[t.vertex[2]]-parsed.collision.vertices[t.vertex[0]]);
		if (normal.length() < 0.001f) return false;
		parsed.collision.triangles.push_back(t);
	}
	float ground;
	if (!floorHeight(parsed.collision,parsed.spawn.x(),parsed.spawn.z(),parsed.spawn.y(),1,1,ground) || fabsf(ground-parsed.spawn.y()) > 0.01f) return false;
	parsed.rgba.resize(800*600*4); memcpy(parsed.rgba.data(),data.data()+at,parsed.rgba.size()); at += parsed.rgba.size();
	parsed.depth.resize(800*600);
	for (uint i = 0; i < parsed.depth.size(); ++i) {
		const float depth = READ_LE_FLOAT32(data.data()+at+i*4);
		if (!(depth > 0 && depth <= 1)) return false;
		parsed.depth[i] = depth;
	}
	if (version >= 3) {
		at += parsed.depth.size()*4;
		parsed.alternateRgba.resize(800*600*4); memcpy(parsed.alternateRgba.data(),data.data()+at,parsed.alternateRgba.size()); at += parsed.alternateRgba.size();
		parsed.alternateDepth.resize(800*600);
		for (uint i = 0; i < parsed.alternateDepth.size(); ++i) {
			const float depth = READ_LE_FLOAT32(data.data()+at+i*4);
			if (!(depth > 0 && depth <= 1)) return false;
			parsed.alternateDepth[i] = depth;
		}
	}
	room = parsed; error.clear(); return true;
}
} // namespace HD
} // namespace Reevengi
