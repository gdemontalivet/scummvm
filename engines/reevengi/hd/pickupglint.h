/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_PICKUPGLINT_H
#define REEVENGI_HD_PICKUPGLINT_H
#include "engines/reevengi/hd/ambience.h"
namespace Reevengi { namespace HD {
struct PickupGlintLayer {
 uint bank=0,firstFrame=0;
 float width=0,height=0,scale=0,randomScale=0,scaleStep=0,alpha=0,angle=0,randomAngle=0;
};
struct PickupGlintProfile {
 Common::Array<PickupGlintLayer> layers;
 float groupScale=1;
 uint activeFrames=0,restFrames=0;
};
struct PickupGlints {
 SceneTexture texture;
 Common::Array<Common::Rect> glow,streak;
 PickupGlintProfile profiles[2];
 uint32 timeMs=0;
 void advance(uint32 elapsed) { timeMs=(timeMs+MIN<uint32>(elapsed,100))%3000; }
};
// Common EAN has a bank table; unlike the candle EAN it is not one flat sequence.
bool decodePickupGlintFrames(const Common::Array<byte> &data,uint width,uint height,
 Common::Array<Common::Rect> &glow,Common::Array<Common::Rect> &streak,Common::String &error);
bool decodePickupGlintProfile(const Common::Array<byte> &data,PickupGlintProfile &profile,Common::String &error);
bool loadPickupGlints(const Common::Path &game,PickupGlints &glints,Common::String &error);
int pickupGlintVariant(const RoomPickup &pickup,const ProgressState &progress);
// Bounded30-frame burst/60-frame rest; not a general EFL graph interpreter.
float pickupGlintStrength(uint32 timeMs);
uint drawPickupGlint(Graphics::Surface &image,const Common::Array<float> &depth,
 const ProjectedPoint &center,float pixelsPerUnit,float nearDepth,const PickupGlints &glints,int variant,uint phase=0);
} }
#endif
