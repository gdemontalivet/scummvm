/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/darkroomstate.h"
#include "engines/reevengi/hd/push.h"
#include "common/util.h"
#include <cmath>
namespace Reevengi { namespace HD {
uint darkRoomScreen(uint logical,bool lit) {
	return !lit && logical<6 ? (logical+3)%6 : logical;
}
bool configureDarkRoomEvents(Common::Array<RoomEvent> &events,bool lit,Common::String &error) {
	// Check the immutable parts, allowing the already-applied lit rewrite.
	if(events.size()!=11 || events[0].type!=11 || events[0].number!=77 || events[0].areaType!=16 ||
	   events[9].type!=10 || events[9].number!=2 || events[9].areaType!=17 ||
	   events[1].type!=4 || events[1].number!=65 || events[4].type!=4 || events[4].number!=84 ||
	   events[5].type!=10 || events[7].type!=10 || events[5].number>1 || events[7].number>1) {
		error="Original dark-room interaction profile differs from its initializer";return false;
	}
	Common::Array<RoomEvent> next=events;
	next[0].enabled=!lit;next[9].enabled=!lit;next[1].enabled=lit;next[4].enabled=lit;
	// The source disables this automatic area and observes the shelf separately.
	next[10].enabled=false;
	next[5].number=lit ? 0 : 1;next[7].number=lit ? 0 : 1;
	events=next;error.clear();return true;
}
bool beginDarkRoomLighting(DarkRoomLighting &state) {
	if(state.lit || state.busy())return false;
	state.phase=1;state.frame=0;return true;
}
float DarkRoomLighting::brightness() const {
	return phase==1 ? CLIP(1-frame/15,0.0f,1.0f) : phase==2 ? CLIP(frame/10,0.0f,1.0f) : 1;
}
bool advanceDarkRoomLighting(DarkRoomLighting &state,float units,bool &switchViews) {
	if(!std::isfinite(units) || units<0 || state.phase>2 || !std::isfinite(state.frame) || state.frame<0)return false;
	switchViews=false;
	if(!state.busy() || units==0)return true;
	state.frame+=units;
	if(state.phase==1 && state.frame>=15){state.phase=2;state.frame=0;state.lit=true;switchViews=true;}
	else if(state.phase==2 && state.frame>=10){state.phase=0;state.frame=0;}
	return true;
}
bool appendDarkShelfBody(SceneMesh &mesh,const Math::Vector3d &position) {
	if(!(fabsf(position.x())<100000 && fabsf(position.y())<100000 && fabsf(position.z())<100000))return false;
	const ShelfBody body;const uint first=mesh.vertices.size();
	for(uint high=0;high<2;++high)for(uint corner=0;corner<4;++corner)
		mesh.vertices.push_back(position+body.center+Math::Vector3d(corner==0 || corner==3 ? -body.halfX : body.halfX,
			high ? body.halfY : -body.halfY,corner<2 ? -body.halfZ : body.halfZ));
	for(uint edge=0;edge<4;++edge){
		const uint a=edge,b=(edge+1)%4;const Math::Vector3d along=mesh.vertices[first+b]-mesh.vertices[first+a];
		Math::Vector3d normal(along.z(),0,-along.x());normal.normalize();
		for(uint half=0;half<2;++half){SceneTriangle triangle;triangle.vertex[0]=first+a;
			triangle.vertex[1]=first+(half ? b+4 : b);triangle.vertex[2]=first+(half ? a+4 : b+4);
			triangle.surfaceNormal=normal;triangle.collisionFlags=0x40008000;mesh.triangles.push_back(triangle);
		}
	}
	return true;
}
} }
