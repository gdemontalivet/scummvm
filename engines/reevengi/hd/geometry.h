/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_GEOMETRY_H
#define REEVENGI_HD_GEOMETRY_H

#include "common/array.h"
#include "common/str.h"
#include "common/ptr.h"
#include "engines/reevengi/hd/modelstream.h"
#include "math/vector3d.h"

namespace Reevengi {
namespace HD {

struct SceneTriangle {
	uint32 vertex[3];
	byte color[3];
	int material = -1;
	uint16 part=0; // Original MOD group; permits authored damaged-part switches.
	uint32 collisionFlags = 0;
	byte collisionEdges[3] = {}; // Original SBC face +0x18..0x1a, AB/BC/CA.
	Math::Vector3d surfaceNormal;
};

struct SceneUV {
	float u = 0, v = 0;
	bool valid = false;
};

struct SkinWeights {
	uint16 bone[8] = {};
	float weight[8] = {};
};

struct SceneMesh {
	Common::SharedPtr<const ModelStreams> streams; // Immutable original GPU inputs; cheap mesh copies.
	Common::Array<Math::Vector3d> vertices;
	Common::Array<Math::Vector3d> normals; // Original packed vertex normals, in model space.
	Common::Array<Math::Vector3d> tangents;
	Common::Array<Math::Vector3d> bakedLight; // Original BC HDR RGB decoded before interpolation; negative means absent.
	Common::Array<float> tangentSigns; // Original UNORM tangent.w remapped to [-1,1]. Zero means absent.
	Common::Array<SceneUV> uv;
	Common::Array<SkinWeights> skin;
	Common::Array<SceneTriangle> triangles;
	Common::Array<Common::String> materialNames;
	Math::Vector3d minimum;
	Math::Vector3d maximum;
};

// MOD v210 bind positions, UVs and skin weights. Null groups selects group 0
// (the player/world-item default); callers may explicitly select enemy parts.
bool decodePlayerMesh(const Common::Array<byte> &data, SceneMesh &mesh, Common::String &error, const Common::Array<uint> *groups = nullptr);
// Select the original MOD draw batches without discarding packed inputs or
// changing vertex indices used by skinning and other rendering passes.
bool selectMeshDrawPass(SceneMesh &mesh, byte lod, uint16 pass, Common::String &error);
// The observed single-object SBC layout. BVH is checked/skipped, not interpreted.
bool decodeCollisionMesh(const Common::Array<byte> &data, SceneMesh &mesh, Common::String &error);

} // namespace HD
} // namespace Reevengi
#endif
