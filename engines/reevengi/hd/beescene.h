/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_BEESCENE_H
#define REEVENGI_HD_BEESCENE_H
#include "engines/reevengi/hd/bee.h"
#include "engines/reevengi/hd/beebody.h"
#include "engines/reevengi/hd/beecapture.h"
#include "engines/reevengi/hd/motionbinding.h"
#include "engines/reevengi/hd/motionassignment.h"
#include "engines/reevengi/hd/motionframeevent.h"
#include "engines/reevengi/hd/motionsignalframe.h"
#include "engines/reevengi/hd/motionsignalinterval.h"
#include "engines/reevengi/hd/enemycooldowns.h"
#include "engines/reevengi/hd/yawnactor.h"
#include "engines/reevengi/hd/yawnsphere.h"
#include "engines/reevengi/hd/playerdirectdamage.h"
#include "engines/reevengi/hd/routeactorregistry.h"
#include "engines/reevengi/hd/routeactorbox.h"
namespace Reevengi { namespace HD {
// Room-local gameplay ownership, retained between normal actor ticks. Loaded
// EnemyModel/RoomCollisionScene resources remain owned by ProbeEngine.
struct BeeSceneState {
 bool initialized=false,active=false,enabled=false,scripted=false,defeated=false,failed=false;
 uint32 generation=1,counter=0,kills=0,effectRequests=0,vibrationRequests=0;
 uint32 sequenceClip=0xffff,sequenceStart=0;
 uint64 peerCursor=0;
 uint32 lastOperation=0,ownerStage=0;
 uint32 routeIdentities[6]={};
 BeeState actor;
 BeeBodyState body;
 YawnActorBaseState base;
 YawnSphereFrames sphereFrames;
 MotionControllerState controller;
 MotionSignalState signals,playerSignals;
 MotionSignalIntervals intervals,playerIntervals;
 MotionSignalFrameState signalFrame,playerSignalFrame;
 uint32 externalPlayerMotion=0xffff;
 MotionControllerModel model;
 MotionControllerModel playerModel;
 MotionControllerState playerController;
 MotionAssignmentState playerAssignments[4];
 MotionRefreshState playerRefresh;
 MotionRootState playerRoot;
 Math::Vector3d playerLoopDelta;
 MotionRefreshState refresh;
 MotionAssignmentState assignments[4];

 BeeCaptureActor beeCapture,playerCapture;
 uint32 playerGameFlags=0,playerMash=0,player1580=0,playerGameFlagClears=0;
 float playerMotionFrame=0;
 uint playerMotion=0xffff;
 bool playerMashPressed=false;
 Common::Array<PlayerDirectDamagePacket> damageQueue;
 Common::Array<Math::Matrix4> bones,playerBones;
 Common::Array<Math::Vector3d> pose,normals;
 CollisionExtendedQuery path;
 RouteActorRegistry routes;
 Common::Array<RouteActorBox> routeBodies;
 BeeSceneState(){refresh.channelCount=playerRefresh.channelCount=4;}
};
class ProbeEngine;
class BeeNativeOwner;
bool setupResidenceBee(ProbeEngine &e,BeeSceneState &state,const EnemyModel &asset,Common::Array<BeeSceneState> *peers,
 uint32 persistentId,uint32 setting,uint32 seed,const Math::Vector3d &position,float yaw,bool enabled=true);
bool advanceResidenceBeeFrame(ProbeEngine &e,BeeSceneState &state,const EnemyModel &asset,Common::Array<BeeSceneState> *peers,float units);
bool assignResidenceBeeMotion(ProbeEngine &e,BeeSceneState &state,const EnemyModel &asset,Common::Array<BeeSceneState> *peers,
 uint motion,uint start,uint flags,float duration);
bool residenceBeeTarget(const BeeSceneState &state,const EnemyModel &asset,uint actorSlot,KnifeTarget &target);
bool hitResidenceBee(BeeSceneState &state,uint weaponClass);
} }
#endif
