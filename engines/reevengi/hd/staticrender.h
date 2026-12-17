/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_STATICRENDER_H
#define REEVENGI_HD_STATICRENDER_H
#include "engines/reevengi/hd/render.h"
namespace Reevengi { namespace HD {
// Immutable opaque model rasters, kept independently of actors/backdrop depth.
// Callers clear on scene replacement. Poses/transforms/lighting remain keyed.
class StaticRasterCache {
 struct Pixel { uint index;uint32 color;float minDepth;float depth; };
 struct Entry { uint64 key=0;Common::Array<Pixel> pixels; };
 Common::Array<Entry> _entries;
 uint _bytes=0;
public:
 bool enabled=true;
 uint hits=0,misses=0;
 uint bytes() const { return _bytes; }
 void clear(){_entries.clear();_bytes=0;}
 void draw(Graphics::Surface &screen,const SceneMesh &mesh,const RoomProjection &projection,
  const Math::Vector3d &position,float yaw,Common::Array<float> &depth,
  const Common::Array<SceneMaterial> *materials=nullptr,const Common::Array<SceneTexture> *textures=nullptr,
  const Common::Array<Math::Vector3d> *pose=nullptr,const ActorFlash *flash=nullptr,
  const Common::Array<Math::Vector3d> *normals=nullptr,const Common::Array<Math::Vector3d> *vertexLight=nullptr,
  uint64 hidden=0,const RoomDiffuseLighting *fragmentLights=nullptr);
};
} }
#endif
