/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_HELIPORTENDING_H
#define REEVENGI_HD_HELIPORTENDING_H

#include "engines/reevengi/hd/enemy.h"
#include "engines/reevengi/hd/enemycombat.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/room.h"
#include "engines/reevengi/hd/scene.h"
#include "common/events.h"
#include "graphics/surface.h"

namespace Reevengi {
namespace HD {

class ProbeEngine;
class RoomProjection;
struct ActorFlash;

class HeliportEndingOwner final {
public:
	struct SuperTyrantState {
		bool active = false;
		bool dying = false;
		bool dealtHit = false;
		uint health = 0, maxHealth = 3000;
		uint phase = 0; // 0: stalk/rush, 1: claw slash, 2: dash uppercut, 3: stagger, 4: obliterated
		uint motion = 1;
		float frame = 0.0f;
		float yaw = 0.0f;
		float timer = 0.0f;
		float attackCooldown = 0.0f;
		Math::Vector3d position;
		Math::Vector3d dashDir;
		Common::Array<Math::Vector3d> pose, normals;
	};

	struct HeliportNpc {
		bool active = false;
		uint plIndex = 0;
		uint health = 0, maxHealth = 0;
		float yaw = 0.0f;
		float shotCooldown = 0.0f;
		Math::Vector3d position;
		SceneActorModel model;
		Common::Array<MotionClip> motions;
		Common::Array<Math::Vector3d> pose, normals;
	};

	// Persistent session state across r501 -> r50d -> r303
	float countdownTicks = 5400.0f;
	bool countdownActive = false;
	bool campaignCompleted = false;
	uint endingIndex = 0;

private:
	ProbeEngine &_e;
	uint _stage = 0, _room = 0;
	bool _failed = false;
	bool _pendingElevatorSwitch = false;
	float _r50dTransitTimer = 0.0f;

	// r303 Super Tyrant, Rocket Launcher & flare state
	EnemyModel _em09Model;
	bool _em09Loaded = false;
	SuperTyrantState _superTyrant;
	HeliportNpc _sidekickNpc;
	HeliportNpc _rescuedPartnerNpc;

	bool _flareLaunched = false;
	float _flareTimer = 0.0f;
	uint _normalDamageDealt = 0;
	float _dropBonusTicks = 0.0f;
	bool _rocketDropped = false;

	// Rocket Launcher 3D world pickup & equipped weapon model
	SceneActorModel _rocketPickupModel;
	Common::Array<Math::Vector3d> _rocketPickupPose, _rocketPickupNormals;
	bool _rocketPickupModelLoaded = false;

	SceneActorModel _equippedRocketModel;
	uint _equippedRocketChar = ~0U;
	bool _rocketMotionsPatched = false;

	// Ending, Credits & Result screen state
	uint _endingPhase = 0; // 0: inactive, 1: epilogue & credits, 2: RE HD Result Screen
	float _endingTimer = 0.0f;
	bool _endingSelfDestruct = false;
	bool _endingPartnerRescued = false;
	bool _endingSidekickAlive = false;
	uint _endingDispatchedCount = 0;
	Graphics::Surface _resultPortrait;
	bool _resultPortraitLoaded = false;
	uint _resultPortraitKey = ~0U;

	bool countdownPaused() const;
	bool ensureSuperTyrantModel();
	bool spawnSuperTyrant();
	void poseSuperTyrant();
	void updateSuperTyrant(float units);
	void maybeDropRocketLauncher();
	void ensureRocketLauncherWeaponReady();
	void beginEndingSequence();
	void tryPlayCachedEndingMovie(const char *movieStem);
	void loadResultPortrait(uint character, uint portraitSlot);

public:
	explicit HeliportEndingOwner(ProbeEngine &e) : _e(e) {}
	~HeliportEndingOwner();

	void resetSession();
	bool load(const ProgressState &p);
	bool update(uint32 elapsed);
	bool interact();
	bool dialog(bool accept);
	bool useItem(uint item);
	bool handleKey(Common::KeyCode key, bool pressed, bool repeat);
	void draw(Graphics::Surface &surface, const RoomProjection &projection, Common::Array<float> &depth, const ActorFlash &flash);
	void drawOverlay(Graphics::Surface &screen) const;
	void collectTargets(Common::Array<KnifeTarget> &targets, uint baseActor) const;
	uint targetCount() const;
	bool hitTarget(uint relativeIndex, uint weaponClass);

	bool busy() const { return _pendingElevatorSwitch || _endingPhase != 0; }
	bool hasPendingDialog() const { return _pendingElevatorSwitch; }
	bool failed() const { return _failed; }

	// Inspection helpers for verification tests
	bool superTyrantAlive() const { return _superTyrant.active && !_superTyrant.dying && _superTyrant.health > 0; }
	uint superTyrantHealth() const { return _superTyrant.health; }
	uint normalDamageDealt() const { return _normalDamageDealt; }
	bool rocketDropped() const { return _rocketDropped; }
	uint endingPhase() const { return _endingPhase; }
	const char *endingCode() const;
};

} // namespace HD
} // namespace Reevengi

#endif
