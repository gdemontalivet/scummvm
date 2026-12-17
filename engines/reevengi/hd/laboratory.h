/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_LABORATORY_H
#define REEVENGI_HD_LABORATORY_H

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

class LaboratoryOwner final {
public:
	enum EnemyKind {
		kLabZombieCoat = 0,
		kLabZombieNaked = 1,
		kLabChimera = 2,
		kLabTyrant1 = 3
	};

	struct LabEnemy {
		EnemyKind kind = kLabZombieCoat;
		uint persistentId = 1024;
		uint health = 0, maxHealth = 0;
		bool active = false;
		bool dying = false;
		bool onCeiling = false;
		bool dropping = false;
		bool dealtAttackHit = false;
		uint phase = 0; // 0: idle/pursuit, 1: slash/bite, 2: rush/drop, 3: recoil, 4: dead
		uint motion = 0;
		float frame = 0.0f;
		float yaw = 0.0f;
		float timer = 0.0f;
		float attackCooldown = 0.0f;
		Math::Vector3d position;
		Math::Vector3d rushDir;
		Common::Array<Math::Vector3d> pose, normals;
	};

	struct CompanionNpc {
		bool active = false;
		uint npcId = 0; // 1: Jill, 0: Chris, 2: Barry, 3: Rebecca, 4: Wesker
		uint health = 0, maxHealth = 0;
		uint motion = 0;
		float frame = 0.0f;
		float yaw = 0.0f;
		float shotCooldown = 0.0f;
		Math::Vector3d position;
		SceneActorModel model;
		Common::Array<MotionClip> motions;
		Common::Array<Math::Vector3d> pose, normals;
	};

private:
	ProbeEngine &_e;
	uint _room = 0;
	uint _lastNonElevatorRoom = 12;
	bool _failed = false;

	// Cached enemy models
	EnemyModel _em16Model;
	EnemyModel _em17Model;
	EnemyModel _em07Model;
	EnemyModel _em0bModel;
	bool _em16Loaded = false;
	bool _em17Loaded = false;
	bool _em07Loaded = false;
	bool _em0bLoaded = false;

	// Optional room props (r504 ido072 sliding panel, r513 file 219 paper)
	SceneActorModel _r504PanelModel;
	Common::Array<Math::Vector3d> _r504PanelPose, _r504PanelNormals;
	bool _r504PanelLoaded = false;
	float _r504PanelOffset = 0.0f;

	SceneActorModel _r513FileModel;
	Common::Array<Math::Vector3d> _r513FilePose, _r513FileNormals;
	bool _r513FileLoaded = false;

	Common::Array<LabEnemy> _enemies;
	CompanionNpc _barryCompanion;
	CompanionNpc _prisonPartner;

	// Pending dialog confirmations
	enum PendingDialog {
		kDialogNone = 0,
		kDialogR504Film,
		kDialogR504Keypad,
		kDialogR508Levers,
		kDialogR509Switch,
		kDialogR509Swap,
		kDialogR511Power,
		kDialogR511SelfDestruct,
		kDialogR50cElevator,
		kDialogR513ElecLock
	};
	PendingDialog _pendingDialog = kDialogNone;

	// r509 X-Ray viewer state: 0=empty, 1=ALEX BECHET, 2=CLARK DAVID, 3=ED FISHER, 4=GAIL HOLLAND
	uint _xraySlots[4] = {1, 0, 3, 0};
	int _xraySelectedSlot = -1;
	int _xrayPendingSwapTarget = -1;
	bool _xrayOverlayOpen = false;

	// r506 Lab PC Terminal overlay state
	bool _pcOpen = false;
	uint _pcPhase = 0; // 1: LOGIN, 2: PASSWORD, 3: FLOOR MENU, 4: B2F PASSCODE
	uint _pcMenuCursor = 0;
	uint _pcVkbCursor = 0;
	Common::String _pcInput;
	Common::String _pcBanner;

	// r504 4-digit passcode keypad (8-4-6-2) & slide viewer overlay
	bool _keypadOpen = false;
	uint _keypadDigits[4] = {0, 0, 0, 0};
	uint _keypadCursor = 0;
	bool _slideViewerOpen = false;
	uint _slidePage = 0;

	// r515 Main Lab Elevator auto-transit timer
	float _elevatorTransitTimer = 0.0f;
	uint _elevatorTargetDoor = 1;

	bool eligible(uint32 elapsed) const;
	bool ensureEnemyModel(EnemyKind kind);
	const EnemyModel *modelFor(EnemyKind kind) const;
	bool spawnLabEnemy(EnemyKind kind, uint persistentId, uint hp, const Math::Vector3d &pos, float yaw, bool ceiling = false);
	void updateLabEnemy(LabEnemy &enemy, float units);
	void poseLabEnemy(LabEnemy &enemy);
	void onTyrant1Defeated();
	void bindMissingPickups(const ProgressState &p);
	void syncXraySlotsFromFlags(const CampaignFlags &flags);
	bool xraysInAlphabeticalOrder() const;
	void submitPcInput();

public:
	explicit LaboratoryOwner(ProbeEngine &e) : _e(e) {}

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

	bool checkVolatileCapsule(bool tookDamage, bool isRunning);

	bool busy() const {
		return _pcOpen || _keypadOpen || _slideViewerOpen || _xrayOverlayOpen || _pendingDialog != kDialogNone;
	}
	bool hasPendingDialog() const { return _pendingDialog != kDialogNone; }
	bool failed() const { return _failed; }

	// Testing & state inspection helpers
	bool pcOpen() const { return _pcOpen; }
	uint pcPhase() const { return _pcPhase; }
	bool keypadOpen() const { return _keypadOpen; }
	bool xrayOverlayOpen() const { return _xrayOverlayOpen; }
	void setKeypadDigitsForVerify(uint d0, uint d1, uint d2, uint d3) {
		_keypadDigits[0] = d0;
		_keypadDigits[1] = d1;
		_keypadDigits[2] = d2;
		_keypadDigits[3] = d3;
	}
	const Common::Array<LabEnemy> &enemies() const { return _enemies; }
	bool tyrantAlive() const;
	bool barryAliveInFight() const { return _barryCompanion.active && _barryCompanion.health > 0; }
};

} // namespace HD
} // namespace Reevengi

#endif
