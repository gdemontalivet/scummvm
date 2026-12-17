/* SPDX-License-Identifier: GPL-3.0-or-later */
// Original r301 room/tasks. Native scene services remain explicit mandatory owners.
#ifndef REEVENGI_HD_POOLR301_H
#define REEVENGI_HD_POOLR301_H
#include "common/scummsys.h"
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
// Original room3C0..3F0 vectors, indexed by AEV mNo (not array order).
bool poolR301LadderVector(uint number,Math::Vector3d &out);
typedef void *PoolR301Actor;
enum PoolR301Operation {
 kPoolSharedDispatch,kPoolPauseWords,kPoolGlobalRead,kPoolGlobalBit,
 kPoolCampaignRead,kPoolCampaignSet,kPoolCampaignClear,kPoolTaskContext,
 kPoolRandomWord,kPoolAmbientSpawn,kPoolQueueTask,kPoolRoomVector,
 kPoolFactory,kPoolActorCreate,kPoolActorRotate,kPoolActorQueryRead,
 kPoolActorQueryWrite,kPoolBindItem,kPoolActorPost,kPoolItem,kPoolPlayer,
 kPoolPositionRead,kPoolPositionWrite,kPoolYawRead,kPoolPlayerAlign,
 kPoolPlayerResume,kPoolPlayerSuspend,kPoolPlayerVirtual44,
 kPoolPlayerCrankRequest,kPoolPlayerCrankFinish,
 kPoolAevEnabled,kPoolRegisterCallback,kPoolDynamicCallback,
 kPoolCollisionNamed,kPoolCollisionArea,kPoolCollisionRemove,
 kPoolEnemyIds,kPoolEnemyPreload,kPoolEnemyPattern,
 kPoolFloorProbe,kPoolAdrEnabled,kPoolScenarioStart,
 kPoolRoomSound,kPoolAmbientPlaying,kPoolAmbientVolume,kPoolSoundWord,
 kPoolRumbleStart,kPoolRumbleStop,kPoolFade,kPoolCutSwap,
 kPoolSelectCamera,kPoolCameraNotification,kPoolCameraSettled,
 kPoolRoomMessage,kPoolMessageSettled,kPoolInventoryReturn,
 kPoolMovieRequest,kPoolRemoveEvent
};
struct PoolR301Call {
 PoolR301Operation operation;PoolR301Actor actor=nullptr;
 uint32 sourceEvent=0,a=0,b=0,c=0,d=0,e=0,f=0;float x=0;
 Math::Vector3d p,q;
 explicit PoolR301Call(PoolR301Operation o):operation(o){}
};
struct PoolR301Reply {PoolR301Actor actor=nullptr;uint32 a=0,b=0,c=0;float x=0;Math::Vector3d p;};
class PoolR301Host {public:virtual ~PoolR301Host(){};virtual bool call(const PoolR301Call &,PoolR301Reply &)=0;};
// All host calls bind real source owners. False means mandatory owner refusal,
// not an original false answer. Nullable actor replies only where source tests.
// GlobalRead uses literal offsets50F0/E4758/2C. TaskContext replya=124present,
// replyb=E4720,replyc=E4724. EnemyIds is exactCD4590 IDs153..162,count10.
// CollisionNamed binds r301e at slot(a),group(b); CollisionArea(a=9,b=2)
// is48DEB0, CollisionRemove removes actual SBC slot, never a callback.
// CutSwap is source4EF040: swap both current mapping entries, not4EF010 assignment.
// ActorQueryWrite b=1 means source476160 OR; b=0 means476080 fullwrite.
// PlayerCrankRequest:60,3,drained,flags0,CD4530,pi/2 ->6A53F0/action17;
// actual motion3B/controller6A37A0 must run, not a timer/animation substitute.
// FloorProbe is original792220 line:7FFFFFFF/3FFFFFFF,0,0,10,0,1,1,0,1;
// scene_filter_masks(group1,maskC000,1,1);replya=hit,replyx=actualhitY.
// SoundWord writes actual D5971C offsets5C860/5C868, not model visibility.
// AdrEnabled and ScenarioStart bind original nullable ADR owner and real room
// transit; never implement them as a source-state flag or forced loadRoom.
struct PoolR301Curve {float base=0,clock=0,values[86]{};bool complete=false;};
enum PoolR301Mode {kPoolEntry100,kPoolMonitor100,kPoolWatch106,kPoolOperate107,kPoolFinish,kPoolPlatformUpper,kPoolPlatformLower,kPoolOther,kPoolLiftReturned};
enum PoolR301Wait {kPoolNoWait,kPoolTimerWait,kPoolCameraWait,kPoolMessageWait};
struct PoolR301Task {
 uint32 room=0x301,event=0,phase=0,arg160=0,arg164=0,arg168=0,arg16c=0;
 PoolR301Mode mode=kPoolOther,returnMode=kPoolOther;uint32 returnPhase=0;
 PoolR301Wait wait=kPoolNoWait;float remaining=0,platformOffset=0;
 PoolR301Curve curve;bool soundMarker=false,initialized=false,removed=false,refused=false;
};
struct PoolR301Room {bool initialized=false,refused=false;};
bool initializePoolR301Room(PoolR301Room &,PoolR301Host *);
bool initializePoolR301Task(uint32,PoolR301Task &,PoolR301Host *);
// Source30Hz units, no implicit source clock conversion or pause catch-up.
// Uses exact room bodies incl shared6683B0/668960 r301 branches. External
// model/curve-floor/camera/movie/ADR/player owners remain mandatory.
bool advancePoolR301Task(PoolR301Task &,float,PoolR301Host *);
// Exact bounded86-key source4816D0/4815C0/481710 curve used by the platform.
void beginPoolR301Curve(PoolR301Curve &,float base,bool upper,uint profile=0);
// Original r302106/108 callers of the SAME6683B0/668960 controller.
bool initializePoolR302LiftTask(uint event,PoolR301Task &,PoolR301Host *);
// Source r301100 has already admitted its item and arrival context; execute
// only its shared upper call, returning to the caller (not removing event100).
bool initializePoolR301ArrivalLift(PoolR301Task &,PoolR301Host *);
float samplePoolR301Curve(PoolR301Curve &,float delta);
} }
#endif
