/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CORPSEFIRE_H
#define REEVENGI_HD_CORPSEFIRE_H
#include "engines/reevengi/hd/enemy.h"
#include "engines/reevengi/hd/render.h"
#include "common/path.h"
#include "common/rect.h"

namespace Reevengi { namespace HD {
struct CorpseFireAtlas {
	SceneTexture texture;
	Common::Array<Common::Array<Common::Rect> > banks;
};
struct CorpseFireGroup {
	int bone = -1; // Original EFL attachment ID; resolve through animationId.
	Math::Vector3d offset;
	bool mirrorX=false; // The fourth group's authored half-turn about Y.
};
struct CorpseFireLayer {
	uint group=0, atlas=0, bank=0, first=0, randomFrames=0, width=0, height=0;
	float speed=0, scale=0, randomScale=0, growth=0, randomGrowth=0;
	float angle=0, randomAngle=0, angularSpeed=0, randomAngularSpeed=0;
	uint32 color=0;
};
struct CorpseFireAssets {
	bool loaded=false;
	Common::String model;
	CorpseFireAtlas smoke, fire;
	Common::Array<CorpseFireGroup> groups;
	Common::Array<CorpseFireLayer> layers;
};
// Exact installed l_em10_ds01_0000 profile only. The eighth, light emitter is
// retained by the source resource, but this bounded presentation draws its
// seven type-0 atlas layers; it is not a general EFL executor.
bool decodeCorpseFireEffect(const Common::Array<byte> &data,CorpseFireAssets &assets,Common::String &error);
bool loadCorpseFire(const Common::Path &game,const Common::String &modelName,CorpseFireAssets &assets,Common::String &error);
struct CorpseFireParticle {
	bool active=false;
	Math::Vector3d position;
	float age=0, scale=0, growth=0, angle=0, angularSpeed=0, actorScale=1;
	uint first=0;
	bool mirrorX=false;
};
struct CorpseFire {
	// This generator belongs exclusively to presentation. Never seed or advance
	// CampaignRandom here, including when an original EAN start is randomized.
	uint32 random=0x31ce59a7;
	float remainder=0;
	Common::Array<CorpseFireParticle> particles;
};
// Root owns the source ignition/charge/death/fade lifetime and passes emitting.
// One finite atlas particle per authored layer is a deliberate approximation:
// original emission scheduling, velocity/shape curves and light are unported.
// Stopping emission lets the already active original atlas sequences finish.
bool updateCorpseFire(const CorpseFireAssets &assets,CorpseFire &fire,const EnemyActor &actor,
	const EnemyModel &model,uint32 elapsed,bool emitting,Common::String &error);
void drawCorpseFire(const CorpseFireAssets &assets,const CorpseFire &fire,Graphics::Surface &image,
	const RoomProjection &projection,const Common::Array<float> &depth);
} }
#endif
