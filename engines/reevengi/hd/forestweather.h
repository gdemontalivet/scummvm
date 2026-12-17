/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_FORESTWEATHER_H
#define REEVENGI_HD_FORESTWEATHER_H
#include "engines/reevengi/hd/effectsprite.h"
namespace Reevengi { namespace HD {
struct ForestWeather {
 Common::Array<RoomEffectAtlas> atlases;
 Common::Array<RoomEffectSprite> splashes[15];
 struct Flow {SceneActorModel model;Math::Vector3d position;Math::Vector4d rotation;Common::Array<Math::Vector3d> pose,normals;Common::Array<uint> frames;};
 Flow flows[2];
};
bool loadForestWeather(Common::SeekableReadStream &,const ArcIndex &,ForestWeather &,Common::String &);
void drawForestWeather(const ForestWeather &,uint cut,float frame,const RoomCamera &,Graphics::Surface &,const RoomProjection &,Common::Array<float> &depth,uint parts=7);
} }
#endif
