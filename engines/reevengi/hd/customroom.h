/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_CUSTOMROOM_H
#define REEVENGI_HD_CUSTOMROOM_H
#include "engines/reevengi/hd/camera.h"
#include "engines/reevengi/hd/geometry.h"

namespace Reevengi {
namespace HD {
// ORCR v1-v6 are authored rooms, not original-game resources or save files.
struct CustomPortal {
	Common::String file, prompt;
	float minX = 0, maxX = 0, minZ = 0, maxZ = 0, facingYaw = 0, arrivalYaw = 0;
	Math::Vector3d arrival;
};
struct CustomRoom {
	Common::String name = "Chateau entrance hall";
	uint id = 1;
	CustomPortal portal;
	Common::Array<CustomPortal> extraPortals; // Version 6; primary connection stays backward compatible.
	RoomCamera camera = {};
	Math::Vector3d spawn, ambient, lampPosition, lampColor;
	float yaw = 0, lampRadius = 1;
	SceneMesh collision;
	Common::Array<byte> rgba;
	Common::Array<float> depth;
	// Version 3: two views of one shared collision/actor coordinate system.
	RoomCamera alternateCamera = {};
	Common::Array<byte> alternateRgba;
	Common::Array<float> alternateDepth;
	float cameraSwitchZ = 0, cameraHysteresis = 0;
	uint cameraSwitchAxis = 2; // Version 4: 0 = X, 2 = Z.
	bool cameraSwitchAbove = false;
};
bool decodeCustomRoom(const Common::Array<byte> &data, CustomRoom &room, Common::String &error);
bool canUseCustomPortal(const CustomRoom &room, const Math::Vector3d &position, float yaw);
const CustomPortal *usableCustomPortal(const CustomRoom &room, const Math::Vector3d &position, float yaw);
uint selectCustomCamera(const CustomRoom &room, const Math::Vector3d &position, uint current);
} // namespace HD
} // namespace Reevengi
#endif
