/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_MANSIONRETURN_H
#define REEVENGI_HD_MANSIONRETURN_H

#include "common/events.h"
#include "graphics/surface.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/room.h"
#include "engines/reevengi/hd/enemy.h"
#include "engines/reevengi/hd/enemycombat.h"
#include "engines/reevengi/hd/scene.h"
#include "engines/reevengi/hd/statuer20c.h"

namespace Reevengi {
namespace HD {

class ProbeEngine;
class RoomProjection;
struct ActorFlash;

class MansionReturnOwner final : private StatueR20cHost {
public:
	enum EnemyKind {
		kEnemyAdder = 0,
		kEnemyHunter = 1,
		kEnemyWebSpinner = 2,
		kEnemyForest = 3
	};

	struct CustomEnemy {
		EnemyKind kind = kEnemyAdder;
		uint modelIndex = 0;
		uint persistentId = 1024;
		uint health = 0, maxHealth = 0;
		Math::Vector3d position;
		float yaw = 0.f, scale = 1.f;
		uint motion = 0;
		float frame = 0.f;
		uint state = 0; // 0 idle/patrol, 1 pursuit, 2 attack, 3 leap, 4 recoil, 5 dying, 6 dead, 7 dormant/tree
		float stateTimer = 0.f, attackCooldown = 0.f;
		float dropTargetY = 0.f;
		uint triggerAev = ~0U;
		bool dealtHit = false;
		bool active = false;
		RouteState route;
		Common::Array<Math::Vector3d> pose, normals;
	};

	explicit MansionReturnOwner(ProbeEngine &e);
	~MansionReturnOwner() override;

	static bool handlesRoom(uint stage, uint room);
	static bool combineRedJewelryBox(ProgressState &state, int sourceSlot, int targetSlot);
	static bool combineRedJewelryBox(ProgressState &state);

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

	struct PropActor {
		bool loaded = false;
		bool isPickup = false;
		bool locked = false;
		uint32 type = 0;
		uint32 query = 0x202;
		Math::Vector3d position;
		Math::Vector3d euler;
		SceneActorModel model;
		Common::Array<Math::Vector3d> pose, normals;
	};

private:

	enum PendingDialog {
		kDialogNone = 0,
		kDialogR20cModal,
		kDialogR215LightSwitch,
		kDialogR215YellowGem,
		kDialogR215RedGem,
		kDialogR119LampSwitch,
		kDialogR21aMapConfirm,
		kDialogR21bPowerSwitch,
		kDialogR213ElevatorCall,
		kDialogR302RideLift,
		kDialogR300RideLift,
		kDialogRedJewelryCombine
	};

	ProbeEngine &_e;
	uint _stage = 0, _room = 0;
	const ProgressState *_loading = nullptr;
	bool _loaded = false, _failed = false;
	PendingDialog _pendingDialog = kDialogNone;
	bool _jewelryOverlayOpen = false;

	// Custom enemies (Adders, Hunters, Basement Web Spinners, Forest Speyer)
	Common::Array<EnemyModel> _enemyModels;
	Common::Array<CustomEnemy> _customEnemies;

	// Extra world file/prop models
	PropActor _extraModel;
	SceneMesh _baseCollision;

	// r20c StatueR20cHost state
	StatueR20cRoomState _r20cRoom;
	StatueR20cTask _r20cTasks[8];
	bool _r20cTaskActive[8] = {};
	PropActor _r20cActors[16];
	uint _r20cActorCount = 0;
	PropActor *_r20cSlots[16] = {};
	uint32 _r20cStaticCallbacks[8] = {};
	uint32 _r20cDynamicCallbacks[8] = {};
	uint32 _r20cWord2c = 0, _r20cWord30 = 0;
	uint32 _r20cWord668 = 0, _r20cWord66c = 0, _r20cWord670 = 16, _r20cWord674 = 16;
	bool _r20cSceneFlags[256] = {};
	bool _r20cAuxBound[16] = {};
	uint _r20cCutMap[16] = {};
	bool _r20cPendingMessage = false, _r20cPendingFile = false;
	uint32 _r20cChoiceAnswer = 0;
	bool _r20cCameraWaiting = false, _r20cPlayerSuspended = false;
	float _r20cFade = 1.f;

	// r215 Trophy Room state
	bool _r215LightsOff = false;
	PropActor _r215Eagle;
	PropActor _r215Cabinets[2];
	bool _r215CabinetPositioned[2] = {};
	float _r215EagleSwoop = 0.f;
	Math::Vector3d _r215EagleHome, _r215EagleTarget;

	// r119 Spencer's Study state
	bool _r119LampLit = false;

	// r300 Upper Battery lift prop
	PropActor _r300Platform;

	bool eligible(uint32 elapsed) const;
	int ensureEnemyModel(const char *arcPath, const char *modelPath, const char *motionPath, const Common::Array<uint> &groups);
	bool spawnEnemy(EnemyKind kind, int modelIdx, uint persistentId, const Math::Vector3d &pos, float yaw, float scale, uint hp, bool dormant = false, uint triggerAev = ~0U);
	void updateCustomEnemies(float units, uint32 elapsed);
	void damagePlayer(uint amount, bool tryPoison50 = false, bool tryPoison35 = false);

	bool loadMansionHunters(const ProgressState &p);
	bool loadR20c(const ProgressState &p);
	bool loadR216(const ProgressState &p);
	bool loadR215(const ProgressState &p);
	bool loadR111(const ProgressState &p);
	bool loadR119(const ProgressState &p);
	bool loadR21a(const ProgressState &p);
	bool loadR21b(const ProgressState &p);
	bool loadR213(const ProgressState &p);
	bool loadR219(const ProgressState &p);
	bool loadR212(const ProgressState &p);
	bool loadR300(const ProgressState &p);
	bool loadR301(const ProgressState &p);
	bool loadR302(const ProgressState &p);
	bool loadR304(const ProgressState &p);

	bool startR20cTask(uint32 event, uint32 deathSide = 0);
	void rebuildR20cCollision();
	void updateR20c(float units);
	void updateR215(float units);
	void applyPairedLightingCamera(bool alternate);
	bool call(const StatueR20cCall &request, StatueR20cReply &reply) override;
};

} // namespace HD
} // namespace Reevengi

#endif
