/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_DOORTRANSITION_H
#define REEVENGI_HD_DOORTRANSITION_H
#include "engines/reevengi/hd/render.h"

namespace Reevengi {
namespace HD {
// One unpaused wall clock for original transition motion and sound markers.
// Long render frames advance the full interval; no discarded 100 ms slices.
class DoorPlaybackClock {
public:
	bool start(uint frames);
	bool advance(uint32 elapsed,bool paused);
	float frame() const { return MIN(_lastFrame,float(_elapsed)*.03f); }
	bool finished() const { return _elapsed>=_duration; }
	uint32 elapsedMs() const { return _elapsed; }
private:
	float _lastFrame=0;
	uint32 _elapsed=0,_duration=0;
};
struct DoorPlaybackReport {
	Common::Array<uint> cues;
	Common::Array<float> cueFrames;
	uint32 elapsed=0,wall=0;
	uint presented=0;
	bool skipped=false;
};
struct DoorTransitionFrame {
	bool doorView = false;
	float brightness = 1, rightAngle = 0, approach = 0;
};

class DoorTransition {
public:
	enum { kLatchTime = 360, kSwingStart = 680, kSwingEnd = 2080,
	       kApproachStart = 2200, kApproachEnd = 3600, kFadeStart = 3480,
	       kCommitTime = 3780, kDuration = 4180 };
	bool start();
	bool advance(uint32 elapsed, bool paused);
	void commit() { _committed = true; if (_time >= kDuration) _active = false; }
	void cancel() { _active = false; }
	void skip() { if (_active && _time < kCommitTime) _time = kCommitTime; }
	bool active() const { return _active; }
	bool needsCommit() const { return _active && !_committed && _time >= kCommitTime; }
	uint32 timeMs() const { return _time; }
	uint32 elapsedMs() const { return _time; }
	static DoorTransitionFrame frame(uint32 time);
private:
	uint32 _time = 0;
	bool _active = false, _committed = false;
};

// Two isolated textured door leaves on black, without the architectural frame.
// Only the right leaf is transformed, about its outer/right-hand hinge.
class DoorTransitionArt {
public:
	bool initialize(const Graphics::Surface &hall, const Common::Rect &leaf = Common::Rect(480,144,568,465));
	bool ready() const { return !_textures.empty(); }
	bool draw(Graphics::Surface &screen, const DoorTransitionFrame &frame) const;
private:
	SceneMesh _left, _right;
	Common::Array<SceneTexture> _textures;
	Common::Array<SceneMaterial> _materials;
};

void fadeDoorSurface(Graphics::Surface &surface, float brightness);
} // namespace HD
} // namespace Reevengi
#endif
