/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_AMBIENCE_H
#define REEVENGI_HD_AMBIENCE_H
#include "engines/reevengi/hd/room.h"
#include "engines/reevengi/hd/material.h"
#include "engines/reevengi/hd/render.h"
#include "common/path.h"
namespace Reevengi { namespace HD {
// Bounded original static type-2 sprite profile; not a general EFL interpreter.
struct FlameSprite {
 bool enabled=false;
 float halfWidth=0,halfHeight=0,particleScale=1,fps=30,speed=1;
 Math::Vector3d emitterOffset;
 uint firstFrame=0,randomFrames=0;
 Common::String texture,animation;
};
bool decodeFlameSprite(const Common::Array<byte> &data,FlameSprite &sprite,Common::String &error);
bool flameSpriteQuad(const RoomFlame &flame,const FlameSprite &sprite,const RoomProjection &projection,ProjectedPoint (&corners)[4]);
uint flameSpriteFrame(const FlameSprite &sprite,float frame,float coefficient,uint phase,uint count);
struct FlameAtlas { SceneTexture texture;Common::Array<Common::Rect> frames;FlameSprite sprite; };
struct RoomFlames { uint stage=0,room=0; Common::Array<RoomFlame> placements;FlameAtlas candle,fire,fireTall;float frame=0; };
bool hallCandleWick(const RoomFlame &flame,uint cut,float &x,float &y);
// Pixel bounds of the existing centered, rotated candle quad. Signed width
// mirrors sampling; it does not change the screen-space footprint.
Common::Rect candleRasterBounds(float x,float y,float width,float height,float angle,uint canvasWidth,uint canvasHeight);
bool roomFlameVisible(uint stage,uint room,int placementCut,uint camera);
bool loadRoomFlames(const Common::Path &game,uint stage,uint room,RoomFlames &flames,Common::String &error);
void drawRoomFlames(Graphics::Surface &image,const RoomProjection &projection,const Common::Array<float> &depth,uint cut,const RoomFlames &flames);
} }
#endif
