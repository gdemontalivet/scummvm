/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_YAWNSCENE_H
#define REEVENGI_HD_YAWNSCENE_H
#include "common/ptr.h"
#include "engines/reevengi/hd/atticentry.h"
#include "engines/reevengi/hd/atticrouteactors.h"
#include "engines/reevengi/hd/yawnactor.h"
#include "engines/reevengi/hd/yawncontrol.h"
#include "engines/reevengi/hd/yawnsphere.h"
#include "engines/reevengi/hd/yawncapture.h"
#include "engines/reevengi/hd/motionbinding.h"
#include "engines/reevengi/hd/motionassignment.h"
#include "engines/reevengi/hd/motionsignalframe.h"
#include "engines/reevengi/hd/motionsignalinterval.h"
#include "engines/reevengi/hd/playerhitingress.h"
#include "engines/reevengi/hd/playerdirectdamage.h"
#include "engines/reevengi/hd/libraryyawnscene.h"
namespace Reevengi { namespace HD {
struct YawnNativeMotion {
 MotionControllerState controller;
 MotionControllerModel model;
 MotionRefreshState refresh;
 MotionAssignmentState assignments[4];
 MotionSignalState signals;
 MotionSignalFrameState signalFrame;
 MotionSignalIntervals intervals;
 Common::Array<Math::Matrix4> bones;
};
// Noncopyable route registry retains pointers into its real room-owned bodies.
// ProbeEngine retains this owner via SharedPtr when staging a room transition.
enum YawnSceneScenario {kYawnSceneAttic,kYawnSceneLibrary};
struct YawnSceneState {
 YawnSceneScenario scenario=kYawnSceneAttic;
 uint packedRoom=0x210,spawnPattern=15,persistentEnemyId=30;
 bool loaded=false,active=false,initialized=false,failed=false,suspended=false;
 float wavePhase=0,postEffectClock=0;
 uint32 postEffectStamp=0;
 uint32 weatherTicks=0;
 bool weatherBound=false,aftermathMusic=false,aftermathComplete=false,retreatEffectActive=false;
 Common::Array<byte> retreatEffectResource;
 uint32 effectGeneration=0,retreatEffectGeneration=0,effectSpawns=0,effectReleases=0;
 Math::Vector3d cachedContactPoints[256];
 Common::Array<uint> motionAudioCues;
 uint32 motionAudioRequests=0,motionCueRequests[64]{};
 uint32 retreatEffectOwnerLow=0,retreatEffectOwnerHigh=0;
 bool following=true,entryQueued=false,aftermathQueued=false,retreated=false;
 bool playerSuspended=false,playerModelOwned=false,cameraWaiting=false;
 bool playerMovie1540=false,bossMovie1540=false;
 uint32 generation=0,queryFlags=0,global28=0,global2c=0,global30=0,global34=0;
 uint32 motionOwnerStage=0;
 uint32 firstFailureOperation=0xffffffffU,lastOperation=0,ownerStage=0,effectRequests=0,vibrationRequests=0;
 uint32 damageHits=0,contacts=0,queuedContacts=0,queuedDirect=0,frameCount=0,playerWorldBlocks=0;
 float units=0;
 uint requestedCamera=0,savedCamera=0,aftermathPhase=0;
 EnemyModel asset;
 EnemyActor actor;
 YawnControlState control;
 YawnBodyState body;
 YawnActorBaseState base;
 YawnBodyDimensions playerBody;
 YawnSphereFrames sphereFrames;
 // Query facades retain references; these are actual room-lifetime owners.
 YawnSphereManager sphereManager=sourceYawnSphereManager();
 YawnSphereProfile rootSphereProfile=sourceYawnConstructedRootSphereProfile();
 YawnSphereProfile segmentSphereProfile=sourceYawnSegmentSphereProfile();
 CollisionExtendedQuery path;
 AtticRouteActors routes;
 AtticEntry101State entry;
 YawnNativeMotion motion,playerMotion;
 BeeCaptureActor capturer,player;
 YawnPlayerCaptureState playerCapture;
 YawnCaptureNotificationFields captureFields;
 uint32 playerFlags=0,player1580=0;
 uint32 playerState1A40=0;
 PlayerHitIngressState ingress;
 Common::Array<PlayerHitIngressPacket> contactQueue;
 Common::Array<PlayerDirectDamagePacket> directQueue;
 Common::Array<Math::Vector3d> playerPose,playerNormals;
 Math::Vector3d pendingPlayer,playerResidual;
 uint playerClip=0xffff;
 LibraryYawnNative library;
};
class YawnNativeOwner;
bool loadNativeYawnScene(Common::SeekableReadStream &file,const ArcIndex &archive,
 const EnemySpawns &spawns,const ProgressState &progress,Common::SharedPtr<YawnSceneState> &scene,Common::String &error,uint packedRoom=0x210);
} }
#endif
