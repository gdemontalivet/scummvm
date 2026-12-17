/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_RESIDENCEAQUA_H
#define REEVENGI_HD_RESIDENCEAQUA_H

#include "graphics/surface.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/room.h"
#include "engines/reevengi/hd/enemy.h"
#include "engines/reevengi/hd/enemycombat.h"
#include "engines/reevengi/hd/scene.h"
#include "common/events.h"

namespace Reevengi {
namespace HD {

class ProbeEngine;
class RoomProjection;
struct ActorFlash;

class ResidenceAquaOwner final {
public:
	explicit ResidenceAquaOwner(ProbeEngine &e);

	bool load(const ProgressState &p);
	bool update(uint32 elapsed);
	bool interact();
	bool dialog(bool accept);
	bool handleKey(Common::KeyCode key, bool pressed, bool repeat);
	void draw(Graphics::Surface &surface, const RoomProjection &projection, Common::Array<float> &depth, const ActorFlash &flash);
	void drawOverlay(Graphics::Surface &screen) const;
	void collectTargets(Common::Array<KnifeTarget> &targets, uint baseActor) const;
	uint targetCount() const;
	bool hitTarget(uint relativeIndex, uint weaponClass);
	uint mapCamera(uint cut) const;
	bool busy() const;
	bool choicePending() const;
	bool failed() const { return _failed; }

	uint targetValve() const { return _targetValve; }
	void setTargetValveForVerify(uint valve);
	uint puzzleState() const { return _puzzleState; }
	uint emergencyStage() const { return _emergencyStage; }
	bool valveMenuOpen() const { return _valveMenuOpen; }

private:
	enum ActorKind {
		kActorZombie = 0,
		kActorSharkSwim = 1,
		kActorSharkBeached = 2,
		kActorNeptune = 3
	};

	enum PendingPrompt {
		kPromptNone = 0,
		kPromptAquaMap = 1,
		kPromptDrainStart = 2,
		kPromptDrainFinish = 3,
		kPromptSafety1 = 4,
		kPromptSafety2 = 5,
		kPromptShelterJam = 6,
		kPromptShelterClose = 7,
		kPromptValveOpenMenu = 8,
		kPromptR412RestoreCut = 9,
		kPromptR412LeverDown = 10,
		kPromptR412LeverUp = 11
	};

	struct PropActor {
		bool loaded = false;
		bool visible = false;
		SceneActorModel model;
		Common::Array<MotionClip> motions;
		uint motion = 0;
		float frame = 0.0f;
		Math::Vector3d position;
		float yaw = 0.0f;
		Common::Array<Math::Vector3d> pose;
		Common::Array<Math::Vector3d> normals;
	};

	struct OwnedEnemy {
		bool present = false;
		bool visible = false;
		bool targetable = false;
		ActorKind kind = kActorZombie;
		uint modelSlot = 0; // 0: zombie em15, 1: shark em40, 2: neptune em41
		uint setting = 0;
		uint waypoint = 0;
		float actionTimer = 0.0f;
		float recoilTimer = 0.0f;
		float attackCooldown = 0.0f;
		EnemyActor actor;
	};

	ProbeEngine &_e;
	uint _room = 0;
	bool _drained = false;
	bool _failed = false;

	EnemyModel _zombieModel;
	bool _zombieModelLoaded = false;
	EnemyModel _sharkModel;
	bool _sharkModelLoaded = false;
	EnemyModel _neptuneModel;
	bool _neptuneModelLoaded = false;

	Common::Array<OwnedEnemy> _actors;
	PendingPrompt _pendingPrompt = kPromptNone;

	// r407 bathroom stall ambush state
	PropActor _stallDoor;
	bool _r407Aux4Bound = false;
	bool _r407Aux3Bound = false;
	uint _stallPhase = 0; // 0: armed, 1: waiting 100 ticks, 2..4: active door burst (~30 ticks), 5: live pursuit
	float _stallTimer = 0.0f;

	// r411 control room state
	PropActor _shutterProp;
	RoomPickup _firstAidPickup;
	RoomPickup _aquaMapPickup;
	uint _puzzleState = 0;
	uint _targetValve = 0;
	bool _emergencyActive = false;
	uint _emergencyStage = 0;
	float _emergencyTicks = 0.0f;
	float _alarmPulse = 0.0f;
	bool _valveMenuOpen = false;
	uint _valveCursor = 0;
	uint _savedCut = 0;

	// r412 Neptune tank & electrical puzzle state
	PropActor _r412Props[3]; // ido136, ido137, ido138
	RoomPickup _assaultShotgunPickup;
	RoomPickup _galleryKeyPickup;
	bool _r412Aux3Bound = false;
	bool _r412Aux6Bound = false;
	float _pitDangerTicks = 0.0f;
	float _pushBoxTicks = 0.0f;
	float _electrocuteFlashTimer = 0.0f;

	void resetState();
	bool eligible(uint32 elapsed) const;
	const EnemyModel *modelForSlot(uint slot) const;
	bool ensureZombieModel();
	bool ensureSharkModel();
	bool ensureNeptuneModel();
	bool loadProp(PropActor &prop, const char *modelPath, const char *motionPath, const Math::Vector3d &pos, float yaw, const Common::Array<uint> *groups = nullptr);
	bool poseProp(PropActor &prop);
	bool poseOwnedEnemy(OwnedEnemy &oe);
	bool showRoomMessage(uint id, bool choice);
	bool showCombinedRoomMessages(uint idFirst, uint idSecond);
	void remapRoomCameraRegions();
	void restoreInspectCamera();

	bool load407(const ProgressState &p);
	bool load40e(const ProgressState &p);
	bool load410(const ProgressState &p);
	bool load411(const ProgressState &p);
	bool load412(const ProgressState &p);

	bool update407(float units);
	bool update40e(float units);
	bool update410(float units);
	bool update411(float units);
	bool update412(float units);

	bool interact407();
	bool interact411();
	bool interact412();
	bool triggerR412PushBox();
};

} // namespace HD
} // namespace Reevengi

#endif
