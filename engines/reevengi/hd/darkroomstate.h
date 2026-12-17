/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_DARKROOMSTATE_H
#define REEVENGI_HD_DARKROOMSTATE_H
#include "engines/reevengi/hd/room.h"
namespace Reevengi { namespace HD {
struct DarkRoomLighting {
	bool lit=false;
	uint phase=0; // 0 idle, 1 fade out, 2 fade in.
	float frame=0;
	bool busy() const { return phase!=0; }
	float brightness() const;
};
// Original r20f initializer/light event swaps all three cut-resource pairs.
uint darkRoomScreen(uint logical,bool lit);
bool configureDarkRoomEvents(Common::Array<RoomEvent> &events,bool lit,Common::String &error);
bool beginDarkRoomLighting(DarkRoomLighting &state);
// Source event101 waits15 units before swapping views, then10 units to return.
// The caller publishes its event/flag/resource changes at switchViews.
bool advanceDarkRoomLighting(DarkRoomLighting &state,float units,bool &switchViews);
// Source ctor66f9f0/46fc30 unrotated shelf body, adapted to the existing native
// wall-sliding mesh. Does not replace retail dynamic scene-query filtering.
bool appendDarkShelfBody(SceneMesh &mesh,const Math::Vector3d &position);
} }
#endif
