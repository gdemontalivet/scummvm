/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_HALLWINDOWROOM_H
#define REEVENGI_HD_HALLWINDOWROOM_H
#include "engines/reevengi/hd/hallwindow.h"
#include "engines/reevengi/hd/cupboard.h"
#include "engines/reevengi/hd/roomgeometry.h"
namespace Reevengi { namespace HD {
struct HallWindowRoom {
	bool loaded=false,gateEnabled[2]={},emerging[2]={},moving[2]={};
	HallWindowGate gates[2];
	Common::Array<HallWindowEvent> tasks,pending;
	CupboardState entry[2];
	SceneMesh baseCollision,auxiliary[5];
	uint auxiliaryMask=9,modes=0,spawned=0,cues=0;
	float taskClock=0;
};
bool loadHallWindowRoom(Common::SeekableReadStream &file,const ArcIndex &archive,
	const CampaignFlags &flags,const SceneMesh &base,RoomGeometryScene &geometry,HallWindowRoom &room,Common::String &error);
bool buildHallWindowCollision(const HallWindowRoom &room,SceneMesh &collision);
} }
#endif
