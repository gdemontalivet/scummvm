/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_UNDERGROUNDCAVES_H
#define REEVENGI_HD_UNDERGROUNDCAVES_H

#include "common/events.h"
#include "graphics/surface.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/room.h"
#include "engines/reevengi/hd/enemy.h"
#include "engines/reevengi/hd/enemycombat.h"
#include "engines/reevengi/hd/scene.h"

namespace Reevengi {
namespace HD {

class ProbeEngine;
class RoomProjection;
struct ActorFlash;

class UndergroundCavesOwner final {
public:
	enum EnemyKind {
		kCaveEnemyAdder = 0,
		kCaveEnemyHunter = 1,
		kCaveEnemyWebSpinner = 2,
		kCaveEnemyBlackTiger = 3,
		kCaveEnemyLisa = 4
	};

	struct CustomEnemy {
		EnemyKind kind = kCaveEnemyAdder;
		uint modelIndex = 0;
		uint persistentId = 1024;
		uint health = 0, maxHealth = 0;
		uint staggerAccum = 0;
		Math::Vector3d position;
		float yaw = 0.f, scale = 1.f;
		uint motion = 0;
		float frame = 0.f;
		uint state = 0; // 0 idle, 1 pursuit, 2 attack, 3 leap, 4 recoil/stun, 5 dying, 6 dead
		float stateTimer = 0.f, attackCooldown = 0.f;
		bool dealtHit = false;
		bool invulnerable = false;
		bool active = false;
		RouteState route;
		Common::Array<Math::Vector3d> pose, normals;
	};

	struct PropActor {
		bool loaded = false;
		bool visible = true;
		Math::Vector3d position;
		Math::Vector3d euler;
		SceneActorModel model;
		Common::Array<Math::Vector3d> pose, normals;
	};

	explicit UndergroundCavesOwner(ProbeEngine &e);
	~UndergroundCavesOwner();

	static bool handlesRoom(uint stage, uint room);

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
	bool busy() const;
	bool failed() const { return _failed; }
	bool dialogChoice() const;
	uint mapCamera(uint cut) const;

private:
	enum PendingDialog {
		kDialogNone = 0,
		kDialogR309TakeShaft,
		kDialogR309OpenPanel,
		kDialogR309RideElevator,
		kDialogR30aTakeHexCrank,
		kDialogR30bTakeFlamethrower,
		kDialogR30bReturnFlamethrower,
		kDialogR30dMapConfirm,
		kDialogR318ConveyorSwitch,
		kDialogR316CompactorSwitch,
		kDialogR316RideElevator,
		kDialogR317PullLever,
		kDialogR319OpenHatch,
		kDialogR315BarryGunChoice,
		kDialogR305RideLabElevator
	};

	ProbeEngine &_e;
	uint _stage = 0, _room = 0;
	const ProgressState *_loading = nullptr;
	bool _loaded = false, _failed = false;
	PendingDialog _pendingDialog = kDialogNone;

	Common::Array<EnemyModel> _enemyModels;
	Common::Array<CustomEnemy> _customEnemies;
	SceneMesh _baseCollision;

	// Shared per-room props
	PropActor _props[6];
	uint _propCount = 0;

	// r309 4-button Roman numeral sequence overlay (4 - 2 - 3 - 1 -> IV - II - III - I)
	bool _r309KeypadOpen = false;
	uint _r309Cursor = 0; // 0..3 selects button I..IV
	uint _r309Entered[4] = {};
	uint _r309EnteredCount = 0;

	// r30b & r30f rolling boulders
	bool _boulderRolling = false;
	bool _boulderHitPlayer = false;
	Math::Vector3d _boulderStart, _boulderEnd;
	float _boulderProgress = 0.f;

	// r30c webbed door state
	uint _r30cWebHits = 0;
	Math::Vector3d _r30cWebCenter;

	// r306 Goddess Statue puzzle state
	bool _r306WallExtended = false;
	bool _r306StatueTurned = false;
	Math::Vector3d _r306TurntablePos, _r306AlcovePos;

	// r318 & r316 crate puzzle state
	bool _cratePositioned = false;
	Math::Vector3d _crateTargetPos;

	// r317 45-second timed hook lever (1350 units @ 30Hz)
	float _r317LeverTimer = 0.f;

	// r315 4 altar corner stone pillars
	Math::Vector3d _r315PillarStart[4];
	Math::Vector3d _r315PillarEdge[4];

	bool eligible(uint32 elapsed) const;
	int ensureEnemyModel(const char *arcPath, const char *modelPath, const char *motionPath, const Common::Array<uint> &groups);
	bool spawnEnemy(EnemyKind kind, int modelIdx, uint persistentId, const Math::Vector3d &pos, float yaw, float scale, uint hp, bool invulnerable = false);
	void updateCustomEnemies(float units, uint32 elapsed);
	void damagePlayer(uint amount, bool tryPoison50 = false, bool tryPoison35 = false);
	bool consumeInventoryItem(uint item);
	void rebuildAuxCollision(const char *auxSbcPath, bool includeAux);
	void setDoorEnabledToRoom(uint dstStage, uint dstRoom, bool enabled);
	int findDoorToRoom(uint dstStage, uint dstRoom) const;

	bool loadCaveHunters(const ProgressState &p, uint basePid);
	bool loadCaveAdders(const ProgressState &p, uint basePid, uint maxCount);

	bool loadR106(const ProgressState &p);
	bool loadR305(const ProgressState &p);
	bool loadR306(const ProgressState &p);
	bool loadR307(const ProgressState &p);
	bool loadR308(const ProgressState &p);
	bool loadR309(const ProgressState &p);
	bool loadR30a(const ProgressState &p);
	bool loadR30b(const ProgressState &p);
	bool loadR30c(const ProgressState &p);
	bool loadR30d(const ProgressState &p);
	bool loadR30f(const ProgressState &p);
	bool loadR315(const ProgressState &p);
	bool loadR316(const ProgressState &p);
	bool loadR317(const ProgressState &p);
	bool loadR318(const ProgressState &p);
	bool loadR319(const ProgressState &p);
	bool loadR31a(const ProgressState &p);

	void clearR30cWebs();
	void checkR315PillarsComplete();
	void updateR305FountainState();
};

} // namespace HD
} // namespace Reevengi

#endif
