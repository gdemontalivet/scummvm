/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_LIGHTING_H
#define REEVENGI_HD_LIGHTING_H
#include "common/array.h"
#include "common/str.h"
#include "math/vector3d.h"
#include "graphics/surface.h"
#include "engines/reevengi/hd/timeline.h"

namespace Reevengi {
namespace HD {

struct SceneLightBinding {
	uint unit=0;
	Common::Array<uint> properties,unsupported;
};
struct SceneLightProperty {
	bool assigned=false,boolean=false;
	uint32 integer=0;
	float scalar=0;
	Math::Vector4d vector;
};
struct SceneLightValues { Common::Array<SceneLightProperty> properties; };
// Original ambient/point/infinite/hemisphere unit classes. Retains authored
// primitive property outputs, before reflected setters/GPU preparation. Missing
// assignments do not manufacture unit defaults. Other controls remain listed.
bool sceneLightBindings(const SceneTimeline &scene,Common::Array<SceneLightBinding> &bindings);
bool applySceneLightProperties(const SceneTimeline &scene,const Common::Array<SceneLightBinding> &bindings,
	const SceneTimelineEvaluation &evaluation,Common::Array<SceneLightValues> &values,Common::String &error);

// Point/spot shadow units have their own controller properties; the similarly
// named ShadowLight is an ordinary infinite light, not a shadow-map unit.
struct SceneShadowBinding {
	uint unit=0;
	Common::Array<uint> properties,unsupported;
};
struct SceneShadowValues { Common::Array<SceneLightProperty> properties; };
// Retain authored values and unit references, without manufacturing constructor
// defaults or treating a game-specific mMapSize assignment as an allocated map.
// uBhd*Shadow's map-size setter is gated by its quality/frame lifecycle.
bool sceneShadowBindings(const SceneTimeline &scene,Common::Array<SceneShadowBinding> &bindings);
bool applySceneShadowProperties(const SceneTimeline &scene,const Common::Array<SceneShadowBinding> &bindings,
	const SceneTimelineEvaluation &evaluation,Common::Array<SceneShadowValues> &values,Common::String &error);

struct LightKey {
	uint32 frame = 0;
	Math::Vector3d value;
};
struct ThunderLight {
	bool enabled = false;
	Math::Vector3d color;
	Common::Array<LightKey> directions;
	Common::Array<LightKey> colors;
	Common::Array<uint32> cameraFrames;
	// Source7caeb0 selects the base-track key by camera ordinal.
	Math::Vector3d direction(uint cut) const;
	Math::Vector3d colorAt(uint cut) const;
};
// Focused readers; no general scheduler/event execution is implied.
bool decodeThunderLight(const Common::Array<byte> &data, ThunderLight &light, Common::String &error);

// Provisional double-flash envelope/cadence, independent of actor animation.
class LightningClock {
public:
	byte level() const;
	bool advance(uint32 elapsed, bool paused);
	void trigger() { _phase = 0; ++_strikes; }
	uint32 strikes() const { return _strikes; }
	uint32 strikeAgeMs() const { return _phase; }
private:
	uint32 _phase = 6000;
	uint32 _strikes=0;
};

// Original thunder cues30..32 are present in these connected room banks.
bool roomHasThunder(uint stage,uint room);
int roomLightningLayer(uint stage,uint room,uint layers);
bool roomLightningLightsActors(uint stage,uint room,uint cut);
// Consume delayed cue boundaries on the flash's own clock. Bits1/2 request
// primary/secondary thunder, once each; inactive state is handledMs=-1.
byte lightningThunderCues(const LightningClock &clock,uint32 &serial,int32 &handledMs);

struct RoomGeometryScene;
struct ActorFlash {
	// Optional live room context. Inventory/examine/cinematic renderers retain
	// their own lighting instead of inheriting the last visited room.
	const RoomGeometryScene *roomLights=nullptr;
	uint roomCut=0;
	uint32 lightGroup=0x13;
	Math::Vector3d direction, color;
	Math::Vector3d baseColor = Math::Vector3d(1,1,1);
	float strength = 0;
};
Math::Vector3d flashContribution(const Math::Vector3d &normal, const ActorFlash &flash);
// Both images use the same four-byte pixel format. Does not touch depth or UI.
bool blendLightning(Graphics::Surface &screen, const Graphics::Surface &base,
	const Common::Array<byte> &flash, byte level);

} // namespace HD
} // namespace Reevengi
#endif
