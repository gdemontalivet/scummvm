/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_WEAPON_H
#define REEVENGI_HD_WEAPON_H
#include "engines/reevengi/hd/animation.h"
namespace Reevengi {
namespace HD {

struct KnifeInput {
	bool ready = false, attack = false;
	uint height = 1; // Original high/middle/low selector, 0/1/2.
	int walk = 0;
};
struct KnifeState {
	enum Phase { kLowered, kDraw, kReady, kSwing, kStow };
	Phase phase = kLowered;
	uint motion = 0, height = 1, heightDelay = 0;
	float frame = 0, cooldown = 0;
	uint clock = 0;
	bool hitChecked = false;
	bool actionEntry = false; // Source player detection state 5, before swing initialization.
};
struct KnifeStep {
	Math::Vector3d translation;
	float yaw = 0;
	bool hitCheck = false;
	uint hitMotion = 0;
	Math::Vector3d hitTranslation;
	float hitYaw = 0;
};
// Original pl00_2w01 slots occupy motion bank 0x200. Simulation runs in
// 30-Hz controller units, independently of rendering/update chunk sizes.
bool advanceKnife(KnifeState &state, const Common::Array<MotionClip> &motions,
	uint32 elapsed, const KnifeInput &input, KnifeStep &step);
// Compose authored rotating strides across loop boundaries.
bool loopedPlanarRoot(const MotionClip &clip, float from, float advance,
	Math::Vector3d &translation, float &yaw, float &frame);
// The original weapon-owner binding passes animation ID 9 (0x6ac1ab).
bool attachKnife(const SceneMesh &mesh, const Common::Array<PlayerBone> &bones,
	const Common::Array<Math::Matrix4> &pose, Common::Array<Math::Vector3d> &vertices);

} // namespace HD
} // namespace Reevengi
#endif
