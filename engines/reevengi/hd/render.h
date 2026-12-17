/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_RENDER_H
#define REEVENGI_HD_RENDER_H

#include "engines/reevengi/hd/camera.h"
#include "engines/reevengi/hd/geometry.h"
#include "engines/reevengi/hd/material.h"
#include "engines/reevengi/hd/lighting.h"
#include "graphics/surface.h"

namespace Reevengi {
namespace HD {
struct RoomDiffuseLighting;

struct ProjectedPoint {
	float x, y, z;
};
class RoomProjection {
public:
	RoomProjection(const RoomCamera &camera, uint width, uint height);
	RoomProjection(const RoomCamera &camera, uint width, uint height, float nearPlane, float farPlane);
	bool project(const Math::Vector3d &point, ProjectedPoint &output, bool clipDepth = true) const;
	// Translate a presentation landmark in the camera plane, retaining its
	// camera depth. Coordinates use this projection's full render target.
	bool alignScreenPoint(const Math::Vector3d &point,float x,float y,Math::Vector3d &offset) const;
	float depth(float cameraZ) const;
	// Camera-facing effect geometry uses camera up, not foreshortened world Y.
	bool projectBillboard(const Math::Vector3d &center,const Math::Vector3d &offset,ProjectedPoint &out) const { return project(center+_right*offset.x()+_up*offset.y()-_forward*offset.z(),out); }
	uint64 rasterKey() const;
	float nearPlane() const { return _near; }
	float farPlane() const { return _far; }
	const Math::Vector3d &cameraPosition()const{return _position;}
	void setLinearSampling(bool enabled) { _linearSampling=enabled; }
	bool linearSampling() const { return _linearSampling; }
	bool setReflection(const Math::Vector3d &point,const Math::Vector3d &normal);

private:
	Math::Vector3d _position, _forward, _right, _up;
	float _focal, _near, _far, _offsetX, _offsetY;
	uint _width, _height;
	bool _valid;
	bool _linearSampling = false;
	bool _reflected=false;
	Math::Vector3d _mirrorPoint,_mirrorNormal;
};

// Repeating UVs, with texel-center bilinear filtering for live actors.
uint32 sampleSceneTexture(const SceneTexture &texture, float u, float v, bool linear);
uint32 sampleSceneCubeTexture(const Common::Array<SceneTexture> &textures,uint base,const Math::Vector3d &direction);
// Original AG normal-map decode: channels A/G, 127/255 center, reconstructed Z.
Math::Vector3d sceneNormalMapNormal(uint32 texel,const Math::Vector3d &normal,
	const Math::Vector3d &tangent,const Math::Vector3d &bitangent);
// Seed a 2x world render with exact backdrop/depth replication. Resolving an
// untouched pixel returns the original backdrop, including baked lighting.
bool beginWorldSupersampling(const Graphics::Surface &scene, const Common::Array<float> &roomDepth,
	Graphics::Surface &world, Common::Array<float> &depth, bool occlusion);
bool resolveWorldSupersampling(const Graphics::Surface &world, Graphics::Surface &scene);
// Resolve generated scenery depth using the nearest real sample, never a
// blended plane across an edge. Baked depth maps keep their own sampling path.
bool resolveSceneryDepth(const Common::Array<float> &high, uint width, uint height, Common::Array<float> &depth);

// Research renderer: albedo textures or diagnostic colors, with an optional pose.
void drawPlayer(Graphics::Surface &screen, const SceneMesh &mesh, const RoomProjection &projection,
	const Math::Vector3d &position, float yaw, Common::Array<float> &depthBuffer,
	const Common::Array<SceneMaterial> *materials = nullptr, const Common::Array<SceneTexture> *textures = nullptr,
	const Common::Array<Math::Vector3d> *pose = nullptr, const ActorFlash *flash = nullptr,
	const Common::Array<Math::Vector3d> *normalPose = nullptr,
	const Common::Array<Math::Vector3d> *linearVertexLight = nullptr,uint64 hiddenParts=0,
	const RoomDiffuseLighting *fragmentLights=nullptr,const Common::Array<Math::Vector3d> *tangentPose=nullptr,
	uint firstRow=0,uint endRow=~0U,uint rowStride=1,Common::Array<float> *minDepthBuffer=nullptr);
// Crop the completed scene once so every scene layer shares the same pan.
bool cropScene(const Graphics::Surface &scene, Graphics::Surface &screen, uint top);
void drawCollision(Graphics::Surface &screen, const SceneMesh &mesh, const RoomProjection &projection);

} // namespace HD
} // namespace Reevengi
#endif
