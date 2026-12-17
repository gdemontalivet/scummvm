/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_PUSH_H
#define REEVENGI_HD_PUSH_H
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
struct PushMotionSample {
	uint direction=0,playerPhase=0,frames=40,sex=0,stage=2,room=15;
	float frame=0,units=0; // Source reader's current frame; index truncates(frame-1).
	bool playerPresent=true,externallyMoved=false;
};
// Original68d6e0 movement prefix. The actor collision/hand-contact queries and
// player state transitions belong to the caller; this does not invent them.
bool shelfMotionDelta(const PushMotionSample &sample,Math::Vector3d &delta);
// Original68d500 hold counter. No player preserves it; ineligible player
// state resets it. Reaching15 only permits the subsequent contact queries.
bool advanceShelfDwell(float &clock,float units,bool playerPresent,bool eligible,bool &ready);
struct ShelfBody {
	Math::Vector3d center=Math::Vector3d(27.625f,119.069000244140625f,0.20000000298023224f);
	float halfX=25.424999237060547f,halfZ=77.4250030517578125f,halfY=118.7310028076171875f;
};
struct ShelfPushState {
	uint phase=0,direction=0,motion=0;
	float dwell=0,frame=0;
	bool reverse=false;
	bool active() const { return phase!=0; }
};
// Native contact adapter around the source unrotated r20f box and recovered
// 68dfa0 yaw/side tests. Retail contact identities/filter traversal remain pending.
uint darkShelfContact(const Math::Vector3d &shelf,const Math::Vector3d &feet,float yaw);
// Source player phases and clips3/4/5, before world collision/hand anchoring.
bool advanceShelfPush(ShelfPushState &state,float units,bool held,uint contact,bool locked,Math::Vector3d &delta);
} }
#endif
