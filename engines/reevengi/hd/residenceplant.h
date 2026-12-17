/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_RESIDENCEPLANT_H
#define REEVENGI_HD_RESIDENCEPLANT_H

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

class ResidencePlantOwner final {
public:
	struct SpiderActor {
		bool present = false;
		bool dropping = false;
		uint persistentBit = 0;
		uint health = 0;
		uint maxHealth = 0;
		uint motion = 0;
		float frame = 0.0f;
		float yaw = 0.0f;
		float actionTimer = 0.0f;
		float attackCooldown = 0.0f;
		float spitCooldown = 0.0f;
		uint actionKind = 0; // 0: pursue/idle, 1: drop, 2: bite, 3: spit, 4: flinch, 5: dying
		bool dealtDamage = false;
		Math::Vector3d position;
		bool spitActive = false;
		Math::Vector3d spitPosition;
		Math::Vector3d spitVelocity;
		float spitLife = 0.0f;
		Common::Array<Math::Vector3d> pose;
		Common::Array<Math::Vector3d> normals;
	};

private:
	struct StaticBookModel {
		SceneActorModel model;
		Common::Array<Math::Vector3d> pose;
		Common::Array<Math::Vector3d> normals;
		bool loaded = false;
	};

	struct RootStrand {
		bool present = false;
		uint motion = 0;
		float frame = 0.0f;
		float yaw = 0.0f;
		Math::Vector3d position;
		Common::Array<Math::Vector3d> pose;
		Common::Array<Math::Vector3d> normals;
	};

	struct BossPartInstance {
		bool present = false;
		uint modelKind = 0; // 0: core em08a, 1: vine em08b, 2: vine em08c, 3: petal em08e
		uint motion = 0;
		float frame = 0.0f;
		float yaw = 0.0f;
		float pitch = 0.0f;
		Math::Vector3d position;
		Common::Array<Math::Vector3d> pose;
		Common::Array<Math::Vector3d> normals;
	};

	ProbeEngine &_e;
	uint _room = 0;
	bool _failed = false;

	// Shared camera restore / dialog states
	uint _savedCut = 0;
	bool _pendingCutRestore = false;

	// r401 state
	RoomPickup _suicideNotePickup;
	SceneActorModel _hangingManModel;
	Common::Array<MotionClip> _hangingManMotions;
	Common::Array<Math::Vector3d> _hangingManPose;
	Common::Array<Math::Vector3d> _hangingManNormals;
	Math::Vector3d _hangingManPosition;
	float _hangingManYaw = 0.0f;
	float _hangingFrame = 0.0f;
	float _hangingSoundTimer = 0.0f;
	uint _hangingSoundPhase = 0;
	bool _hangingManLoaded = false;
	bool _hangingManPresent = false;

	// r404 state
	RoomPickup _redBookPickup;
	RoomPickup _firstAidBoxPickup;
	EnemyModel _spiderModel;
	bool _spiderModelLoaded = false;
	Common::Array<SpiderActor> _spiders;

	// r40b state
	RoomPickup _daggerPickup;
	bool _pendingBathPlug = false;

	// r40a state
	StaticBookModel _shelfBooks[7];
	StaticBookModel _whiteBookModel;
	uint _books[7];
	uint _bookCursor = 0;
	int _bookSelected = -1;
	bool _bookPuzzleOpen = false;
	bool _pendingWhiteBook = false;
	bool _pendingBookReorder = false;
	bool _bookcaseSliding = false;

	// r409 state
	RoomPickup _bottlePickups[4];
	uint _pendingDispenserItem = 0;
	uint _rebeccaHealUses = 0;

	// r40f state
	EnemyModel _rootModel;
	bool _rootModelLoaded = false;
	RootStrand _roots[4];
	bool _rootsVisible = false;
	uint _rootWitherPhase = 0;
	float _rootWitherTimer = 0.0f;
	bool _pendingThrowBottle = false;
	int _vjoltBottleSlot = -1;

	// r40c state
	RoomPickup _helmetKeyPickup;
	EnemyModel _bossModels[4]; // 0: em08a, 1: em08b, 2: em08c, 3: em08e
	bool _bossModelsLoaded = false;
	Common::Array<BossPartInstance> _bossParts;
	bool _bossActive = false;
	bool _bossDying = false;
	uint _bossHealth = 0;
	uint _bossMaxHealth = 0;
	bool _petalsOpen = false;
	float _petalTimer = 0.0f;
	float _bossAttackTimer = 0.0f;
	float _bossDeathTimer = 0.0f;

	bool eligible(uint32 elapsed) const;
	bool showRoomMes(uint id, bool choice);

	bool load401(const ProgressState &p);
	bool load404(const ProgressState &p);
	bool load409(const ProgressState &p);
	bool load40a(const ProgressState &p);
	bool load40b(const ProgressState &p);
	bool load40c(const ProgressState &p);
	bool load40f(const ProgressState &p);

	bool loadHangingManAsset();
	bool poseHangingMan();

	bool loadSpiderAsset();
	bool poseSpider(SpiderActor &s);
	void updateSpiders(float units);

	bool loadRootAsset();
	bool poseRootStrand(RootStrand &r);
	void updateRoots(float units);

	bool loadBossAssets();
	bool poseBossPart(BossPartInstance &part);
	void updateBoss(float units);
	void spawnHelmetKey();
	void completeBookPuzzle();

public:
	explicit ResidencePlantOwner(ProbeEngine &e);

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

	bool busy() const {
		return _bookPuzzleOpen || _bookcaseSliding || _rootWitherPhase != 0 || _bossDying ||
		       _pendingBathPlug || _pendingWhiteBook || _pendingBookReorder || _pendingDispenserItem != 0;
	}
	bool choicePending() const {
		return _pendingBathPlug || _pendingWhiteBook || _pendingBookReorder || _pendingDispenserItem != 0 || _pendingThrowBottle;
	}
	bool failed() const { return _failed; }

	bool hangingManPresent() const { return _hangingManPresent; }
	float hangingFrame() const { return _hangingFrame; }
	const Common::Array<Math::Vector3d> &hangingManPose() const { return _hangingManPose; }

	bool bookPuzzleOpen() const { return _bookPuzzleOpen; }
	void solveBooksForVerify();
	uint activeSpiderCount() const;
	const Common::Array<SpiderActor> &spiders() const { return _spiders; }
	bool bossActive() const { return _bossActive; }
	uint bossHealth() const { return _bossHealth; }
	bool petalsOpen() const { return _petalsOpen; }
	void setPetalsOpenForVerify(bool open) { _petalsOpen = open; }
};

} // namespace HD
} // namespace Reevengi

#endif
