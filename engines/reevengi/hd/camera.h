/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_CAMERA_H
#define REEVENGI_HD_CAMERA_H

#include "common/array.h"
#include "common/str.h"

namespace Reevengi {
namespace HD {

enum : uint {
	kSceneWidth = 1920,
	kSceneHeight = 1440,
	kScenePitch = kSceneWidth * 4,
	kScenePixels = kSceneWidth * kSceneHeight,
	kWideWidth = 1920,
	kWideHeight = 1080,
	kWidePanRange = kSceneHeight - kWideHeight,
	kWidePanCenter = kWidePanRange / 2,
};

inline uint screenHeight(bool wide) {
	return wide ? kWideHeight : kSceneHeight;
}

struct RoomCamera {
	float position[4];
	float target[4];
	float roll;
	float fovY;
	// Custom photographic intrinsics, in pixels relative to image center.
	// Retail cameras and older room packages retain a centered projection.
	float offsetX = 0, offsetY = 0;
	// Native compatibility depth space. Validated room profiles opt into
	// recovered retail clipping together for scenery, actors and pickups.
	float nearClip = 10.666667f, farClip = 6553.6f;
};

// Version-1 rCutScrParam fields, named by the original reflection table.
struct CutScreenParams {
	uint layers = 1;
	bool playerScroll = true;
	bool mirrorModel = false;
	bool movie = false;
	float offsetY = 90, scrollRange = 0.3f, rangeOffset = 0;
};
bool decodeCutScreenParams(const Common::Array<byte> &data, CutScreenParams &params, Common::String &error);

// Widescreen framing over the native 4:3 room composition (1920x1440 -> 1920x1080).
// It never changes the stored camera projection or navigation cut.
class WidescreenPan {
public:
	WidescreenPan(uint sceneHeight = kSceneHeight, uint wideHeight = kWideHeight)
		: _sceneHeight(sceneHeight), _wideHeight(MIN(sceneHeight, wideHeight)) {}
	void reset() { _ready = false; }
	bool sourceOffset(float sourceY, bool wide);
	bool update(float projectedAnchorY, uint32 elapsed, bool wide, const CutScreenParams &params = CutScreenParams());
	uint top() const { return uint(_top + 0.5f); }
	float offset() const { return _top; }
	uint maxTop() const { return _sceneHeight - _wideHeight; }
private:
	uint _sceneHeight = kSceneHeight, _wideHeight = kWideHeight;
	bool _ready = false;
	float _targetOffset = 0, _top = 0;
};

// Limited to the observed XFS v15 camera-array schema. No arbitrary XFS objects.
bool decodeCameras(const Common::Array<byte> &data, Common::Array<RoomCamera> &cameras, Common::String &error);

} // namespace HD
} // namespace Reevengi
#endif
