/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_ROOM_H
#define REEVENGI_HD_ROOM_H

#include "engines/reevengi/hd/geometry.h"
#include "math/vector2d.h"
#include "engines/reevengi/hd/difficulty.h"

namespace Reevengi {
namespace HD {
struct ProgressState;

struct CameraRegion {
	uint cut = 0;
	bool enabled = false;
	uint64 floors = 0, belowFloors = 0;
	Common::Array<Math::Vector2d> polygon;
};

struct RoomDoor {
	bool enabled = false;
	int floor = 0;
	uint height = 0, stage = 0, room = 0, cut = 0, key = 0, page = 0;
	float yaw = 0;
	Math::Vector3d destination;
	Common::Array<Math::Vector2d> polygon;
};

struct RoomEvent {
	bool enabled = false;
	uint areaType = 0, height = 0, type = 0, number = 0, value = 0;
	int floor = 0;
	uint32 work[3] = {};
	Common::Array<Math::Vector2d> polygon;
};

struct RoomPickup {
	uint item = 0, quantity = 0, collectedBit = 0, event = 0;
	bool hasModel = true;
	uint gateBank = ~0U, gateBit = 0;
	uint sourceMask = 0x37;
	uint sourceFlags = 0; // Original item spawn flags:8 enables sparkle,100 selects its alternate.
	int searchCut = -1; // 0x481830: hidden object, revealed by event0x3c in this close-up.
	Math::Vector3d position;
	float yaw = 0, pitch = 0,roll=0,scale=1;
};
// Source order4: qY*qX*qZ; world yaw is applied by drawPlayer.
Math::Vector3d rotatePickupLocal(const RoomPickup &pickup,const Math::Vector3d &point);
struct RoomFlame {
	int cut=-1;
	uint32 effect=0,color=0xffffffff;
	Math::Vector3d position,scale,angle;
	float speed=1,alpha=1;
	uint loop=0,blend=0;
	bool flipX=false,flipY=false;
};
bool decodeRoomFlames(const Common::Array<byte> &data,Common::Array<RoomFlame> &flames,Common::String &error,bool study=false);
bool pickupAvailable(const RoomPickup &pickup, const ProgressState &progress);
bool bindOutsidePickups(uint stage, uint room, const Common::Array<RoomEvent> &events,
 Common::Array<RoomPickup> &pickups, Common::String &error, uint difficulty);
bool decodeOutsideCameraRegions(const Common::Array<byte> &data,uint stage,uint room,uint cameras,
 Common::Array<CameraRegion> &regions,Common::String &error);

// Event resource type 0x001ad794. Cut numbers belong to the event timeline;
// they are not assumed to be direct LCM camera indices. Keep source ordering,
// signed frame/message fields and force flags without executing their meaning.
struct EventMessageCue {
	int32 frame=0,message=0;
	uint32 cut=0;
	bool force=false;
};
bool decodeEventMessageCues(const Common::Array<byte> &data,
	Common::Array<EventMessageCue> &cues, Common::String &error);
struct EventMessageClock {
	float timer=0;
	uint32 focus=0,previousCut=0xffffffff,cutChanges=0xffffffff;
	bool execute=false;
};
struct EventMessageAction {
	bool consumed=false,requested=false;
	int32 message=0;
};
// The nonempty, successfully loaded path of original 0x480940. Resource
// acquisition/release belongs to the caller. Empty input preserves the clock.
bool beginEventMessages(const Common::Array<EventMessageCue> &cues, EventMessageClock &clock);
// Original 0x480830 for validated, compact cue resources. eventCut is the
// original event controller's cut token, not a camera slot or cue cut number.
// frameStep is supplied in original timer units, not inferred milliseconds.
// At most one cue is consumed per call; muted/blocked requests still consume.
// Zero step is a real update; callers implement pause by not calling this.
// Exhausted resources retain source execute/focus/timer state. Invalid input
// preserves both clock and action; no message API or campaign flag is invoked.
bool advanceEventMessages(const Common::Array<EventMessageCue> &cues, uint32 eventCut,
	float frameStep, uint32 messageMode, EventMessageClock &clock, EventMessageAction &action);

struct RoutePoint {
	uint flags=0, firstLine=0, lineCount=0;
	int floor=0;
	Math::Vector3d position;
	float radiusSquared=0;
};
struct RouteLine { uint flags=0, start=0, end=0; float distance=0; };
struct RouteGraph {
	Common::Array<RoutePoint> points;
	Common::Array<RouteLine> lines;
	Common::Array<int8> next;
};
struct RouteState { int current=-1, destination=-1; bool active=false; };
bool decodeRouteGraph(const Common::Array<byte> &data, RouteGraph &graph, Common::String &error);
// Original stored next hops and endpoint ordering, with the existing native
// room collision approximation used for reachability queries.
bool routeWaypoint(const RouteGraph &graph, const SceneMesh &collision, const Math::Vector3d &position,
	const Math::Vector3d &target, RouteState &state, Math::Vector3d &waypoint);
// Explicit, statically recovered room-initializer bindings. Operation 4 alone
// does not identify an item; its runtime fields are filled by cItemSet.
bool appendInkRibbonPickups(uint stage,uint room,const Common::Array<RoomEvent> &events,uint difficulty,Common::Array<RoomPickup> &pickups,Common::String &error);
bool bindRoomPickups(uint stage, uint room, const Common::Array<RoomEvent> &events,
	Common::Array<RoomPickup> &pickups, Common::String &error, uint difficulty = kSupplyEasy, uint character = 0);

bool decodeRoomEvents(const Common::Array<byte> &data, Common::Array<RoomEvent> &events, Common::String &error);
bool canReachEvent(const RoomEvent &event, const Math::Vector3d &position, float yaw, float reach = 40);
// Automatic area-type-zero event: actor position, without an interaction probe.
bool insideAutomaticEvent(const RoomEvent &event, const Math::Vector3d &position);
bool decodeCameraRegions(const Common::Array<byte> &data, uint cameras, Common::Array<CameraRegion> &regions, Common::String &error);
bool decodeDoors(const Common::Array<byte> &data, Common::Array<RoomDoor> &doors, Common::String &error);
bool insidePolygon(const Common::Array<Math::Vector2d> &polygon, float x, float z);
int selectCamera(const Common::Array<CameraRegion> &regions, const Math::Vector3d &position, int fallback);
int nearbyDoor(const Common::Array<RoomDoor> &doors, const Math::Vector3d &position);
// The original door handler probes 55 world units in front of the actor.
int facingDoor(const Common::Array<RoomDoor> &doors, const Math::Vector3d &position, float yaw);

// Research capsule approximation over the original SBC triangles. Heights,
// radius and step limits are explicit prototype parameters, not recovered rules.
bool floorHeight(const SceneMesh &mesh, float x, float z, float reference, float maxStep, float maxDrop, float &height);
bool moveInRoom(const SceneMesh &mesh, Math::Vector3d &position, const Math::Vector3d &delta, float radius = 20);
bool roomSegmentClear(const SceneMesh &mesh, const Math::Vector3d &from, const Math::Vector3d &to);

} // namespace HD
} // namespace Reevengi
#endif
