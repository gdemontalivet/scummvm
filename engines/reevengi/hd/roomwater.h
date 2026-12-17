/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_ROOMWATER_H
#define REEVENGI_HD_ROOMWATER_H
#include "engines/reevengi/hd/arc.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/render.h"
#include "common/fs.h"
namespace Reevengi { namespace HD {
struct RoomWater {
 SceneMesh mesh;
 SceneMesh cut5Mesh;
 SceneMesh cut7Mesh;
 SceneTexture normal;
 float clock=0;
 bool loaded=false;
};
//Original world-space MOD/UV and water_NM, not a screen-space rectangle.
bool roomWaterDrained(uint stage,uint room,const CampaignFlags &flags);
bool loadResidenceWater(Common::SeekableReadStream &,const ArcIndex &,uint stage,uint room,bool drained,RoomWater &,Common::String &,const Common::Path *gameRoot=nullptr);
const SceneMesh *activeRoomWaterMesh(uint stage,uint room,uint camera,const CampaignFlags &flags,const RoomWater &water);
//Native refraction approximation; original reflection/material passes remain
//separate. Caller supplies current opaque scene depth and the one room clock.
void drawRoomWater(Graphics::Surface &,const RoomProjection &,Common::Array<float> &,
 const SceneMesh &,const SceneTexture &,float clock);
} }
#endif
