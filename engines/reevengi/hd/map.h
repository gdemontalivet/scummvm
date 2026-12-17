/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_MAP_H
#define REEVENGI_HD_MAP_H
#include "engines/reevengi/hd/gameplay.h"
#include "common/rect.h"
#include "math/vector2d.h"
namespace Reevengi { namespace HD {
struct MapRoom {
 uint stage=0,room=0,flag=0,region=5,floor=0,atlas=0;
 uint32 acquisitionMask=0;
 int x=0,y=0,originX=0,originY=0;
 float scaleX=0,scaleY=0;
 Common::Rect source;
 bool drawable() const { return region<5 && !source.isEmpty(); }
 Common::Rect bounds() const;
 Math::Vector2d position(const Math::Vector3d &world) const;
};
// One physical-pixel scale for both map axes; shared by tiles and marker.
struct MapViewTransform {
 float scale=1,offsetX=0,offsetY=0;
 Math::Vector2d point(const Math::Vector2d &p) const {return Math::Vector2d(offsetX+p.getX()*scale,offsetY+p.getY()*scale);}
 Common::Rect rectangle(const Common::Rect &r) const;
};
// Transient native owner of the source map manager's current20/24 room.
// Physical entry is tracked separately so ordinary per-frame height updates
// do not reapply the context-dependent room-entry aliases every frame.
struct MapRoomContext {
 uint stage=0,room=0,physicalStage=0,physicalRoom=0;bool bound=false;
};
bool fitMapView(const Common::Rect &bounds,const Common::Rect &viewport,MapViewTransform &transform);
struct MapData {
 struct HeightRoom {uint room=0,target=0;float minimum=0;};
 struct PairAlias {uint from=0,to=0;};
 struct ContextAlias {uint from=0,context=0,to=0;};
 struct JoinedAlias {uint first=0,second=0,to=0;};
 Common::Array<MapRoom> rooms;
 Common::Array<HeightRoom> heightRooms;
 Common::Array<PairAlias> pairAliases;
 Common::Array<ContextAlias> contextAliases;
 Common::Array<JoinedAlias> joinedAliases;
 bool aliasesBound=false;
 uint stages[35]={};
 uint stageFor(uint region,uint floor) const {return region<5 && floor<7 ? stages[region*7+floor] : 0;}
 const MapRoom *get(uint stage,uint room) const;
 uint32 aliasRoom(uint32 code,bool logical,const CampaignFlags&,const MapRoomContext&,bool playerPresent,float height)const;
 const MapRoom *locate(uint stage,uint room,float height,const CampaignFlags &flags,const MapRoomContext *context=nullptr) const;
 void visit(CampaignFlags &flags,uint stage,uint room,float height=0,MapRoomContext *context=nullptr,bool entering=false) const;
 // Original4F54E0: two literal bank5 clear/set pairs and current map20/24.
 // A bound table with no matching pair is a valid unchanged result. Bank7
 // and all campaign/inventory/puzzle state outside bank5 remain untouched.
 bool refreshRoomLayout(CampaignFlags&,uint physicalStage,uint physicalRoom,MapRoomContext&,bool &changed)const;
 bool visible(const CampaignFlags &flags,const MapRoom &room) const;
 bool explored(const CampaignFlags &flags,const MapRoom &room) const;
 bool revealMansionSecondFloor(CampaignFlags &flags) const;
 bool revealMansionFirstFloor(CampaignFlags &flags) const;
 bool revealCourtyard(CampaignFlags &flags) const;
 bool revealMapItem(uint item, CampaignFlags &flags) const;
};
// Static tables 0xcc8e00/0xc30560; caller fingerprints the owned executable.
// Parse into a temporary result: malformed files never replace working data.
bool decodeMapData(const Common::Array<byte> &image,MapData &data,Common::String &error);
const char *mapRegionName(uint region);
const char *mapFloorName(uint floor);
} }
#endif
