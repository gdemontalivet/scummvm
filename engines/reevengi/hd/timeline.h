/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_TIMELINE_H
#define REEVENGI_HD_TIMELINE_H
#include "common/array.h"
#include "common/str.h"
#include "math/vector4d.h"

namespace Reevengi {
namespace HD {
struct SceneTimelineKey {
	uint32 frame=0;
	byte mode=0;
	Common::Array<byte> value;
	uint32 resourceType=0;
	Common::String resource;
};
struct SceneTimelineTrack {
	byte kind=0,propertyType=0;
	uint32 parentOrSlot=0,hashOrIndex=0;
	uint64 unitGroup=0;
	Common::String name;
	Common::Array<SceneTimelineKey> keys;
};
struct SceneTimeline {
	uint32 checksum=0,frames=0,baseTrack=0;
	byte frameMode=0;
	Common::Array<SceneTimelineTrack> tracks;
};
// Bounded SDL v22 descriptors and typed key bytes. Retains every supported
// record, mode, reference and resource binding without executing callbacks.
bool decodeSceneTimeline(const Common::Array<byte> &data,SceneTimeline &scene,Common::String &error);
// Original 0x7caa20 key-index selection: truncated frame, inclusive boundaries,
// last duplicate and source unsigned comparison (including negative frames).
bool sceneTimelineKey(const SceneTimelineTrack &track,float frame,uint &index);
// Only explicit mode-zero integer controls; other interpolation modes refuse
// without changing value. This is not the generic scene-property interpreter.
bool sceneTimelineUInt(const SceneTimelineTrack &track,float frame,uint32 &value);
// Original ScrManager property mEventCutNo, including single-cut scenes whose
// header has no designated base track. Returns its authored track index.
bool eventCutTrack(const SceneTimeline &scene,uint &index);
struct SceneTimelineClock {
	float frame=0,previous=-1,speed=1;
	bool bound=false,paused=true,loop=false;
};
struct SceneTimelineEvaluation {
	float frame=0,previous=0;
	bool apply=false,quantized=false;
};
// Original bind/pause/tick phases. Tick evaluates the current frame BEFORE
// advancing it; caller supplies the source update step, not milliseconds.
bool beginSceneTimeline(const SceneTimeline &scene,SceneTimelineClock &clock);
bool pauseSceneTimeline(SceneTimelineClock &clock,bool paused);
bool advanceSceneTimeline(const SceneTimeline &scene,float step,SceneTimelineClock &clock,SceneTimelineEvaluation &evaluation);
// Original kind-9 scalar sampler, including elapsed-frame modes, linear and
// cubic interpolation and mode-2 crossing gates. A valid future/gated key
// returns true with applied=false and retains value. No property setter runs.
bool sceneTimelineFloat(const SceneTimelineTrack &track,float frame,float previous,float &value,bool &applied);
// Original kind-8 four-component sampler. Vector cubic interpolation uses
// Hermite basis weights and its own operation order, unlike the scalar path.
bool sceneTimelineVector(const SceneTimelineTrack &track,float frame,float previous,Math::Vector4d &value,bool &applied);
bool sceneTimelineBool(const SceneTimelineTrack &track,float frame,float previous,bool &value,bool &applied);
// Only held/crossing-gated integer assignments, for reflected light controls.
// Does not replace the separate mode-zero-only sceneTimelineUInt contract.
bool sceneTimelineGatedUInt(const SceneTimelineTrack &track,float frame,float previous,uint32 &value,bool &applied);
} // namespace HD
} // namespace Reevengi
#endif
