/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_EFFECTSPRITE_H
#define REEVENGI_HD_EFFECTSPRITE_H
#include "engines/reevengi/hd/scene.h"
#include "engines/reevengi/hd/render.h"
namespace Reevengi { namespace HD {
struct RoomEffectAtlas {SceneTexture texture;Common::Array<Common::Array<Common::Rect> > banks;};
struct RoomEffectSprite {
 uint type=0,atlas=0,bank=0,first=0,randomFrames=0,plane=4;bool billboard=false;
 Math::Vector3d position;Math::Vector4d rotation;
 float width=0,height=0,scale=1,growth=0,speed=1,opacity=1;uint32 color=0xffffffff;
};
bool loadRoomEffectAtlas(Common::SeekableReadStream &,const ArcIndex &,const Common::String &,RoomEffectAtlas &,Common::String &);
void drawRoomEffectSprite(const RoomEffectSprite &,const RoomEffectAtlas &,float width,float height,float frame,float opacity,
 Graphics::Surface &,const RoomProjection &,const Common::Array<float> &);
} }
#endif
