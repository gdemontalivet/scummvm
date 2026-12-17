/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_STATUER20C_H
#define REEVENGI_HD_STATUER20C_H
#include "common/scummsys.h"
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
typedef void *StatueR20cActor;
// Each operation requires the real synchronous owner. Returning false refuses
// the controller permanently; returning an absent actor is allowed only where
// the original function explicitly tests its returned pointer.
enum StatueR20cOperation {
 kStatuePauseWords,            // reply.a=global30,b=global34:6af340 pauses when OR has0x20.
 kStatueStageBind,             // 4d6ba0(4897d0(stage),stage).
 kStatueAmbientSpawn,          // a=type,p=world:48db80, six independent spawns.
 kStatuePickup481e80,          // a=mask,b=item,c=quantity,d=bank3 collected,e=AEV,f=flags,p=world,x=vectorW;reply.actor.
 kStatueDisplay481f10,         // a=item,b=group,p=world,q=Euler;reply.actor.
 kStatueFactory,               // a=type,b=group,p=world,x=parameter;reply.actor.
 kStatueActorCreate,           // actor:681320.
 kStatueActorRotate,           // actor,p=Euler:78d510.
 kStatueActorQuery,            // actor,a=mask,b=set(476160)/clear(476120 with~a).
 kStatueActorRawWrite,         // actor,a=offset,b=exact raw32 value.
 kStatueActorPost,             // actor virtual84.
 kStatueBindItem,              // a=slot,actor; original lifetime pair binding.
 kStatueActorLock,             // actor,a=bool:movable_shelf_lock.
 kStatueItem,                  // a=slot;reply.actor=4f2150.
 kStatuePlayer,                // reply.actor=4ec600.
 kStatuePositionRead,          // actor;reply.p=actor40 vector.
 kStatuePositionWrite,         // actor,p=actor40 vector,actor4c cleared0.
 kStatueAuxRestore,            // a=region,b=mode:clock_aux_restore, not camera remapping.
 kStatueAuxRemove,             // a=region:clock_aux_remove.
 kStatueRegisterCallback,      // a=kind,b=event,c/d=arguments:room_register_callback.
 kStatueDynamicCallback,       // a=kind,b=event,c/d=arguments:48da70;reply.a=raw AL0/1, zero-extended by caller.
 kStatueRemoveCallback,        // a=raw room670/674 value:48e080. Preserve source0/1, no invented handle.
 kStatueQueueTask,             // a=family,b=event,c=payloadPresent,d=payloadWord:46bfa0/47dcc0.
 kStatueRoomWordRead,          // a=actual source offset668/66c/670/674;reply.a.
 kStatueRoomWordWrite,         // a=actual source offset,b=value.
 kStatueCampaignRead,          // a=bank,b=bit;reply.a=4916a0.
 kStatueCampaignSet,           // a=bank,b=bit:4919a0.
 kStatueSceneFlagRead,         // a=bit;reply.a=6af060 from actual event124 shared owner; source returns true if null.
 kStatueSceneFlagWrite,        // a=bit,b=set:6af430/6af3c0; source does nothing if event124 is null.
 kStatueSceneContext,          // reply.actor=actual event124 owner, null is source-legal.
 kStatueAevEnabled,            // a=AEV,b=bool:47e090/47dda0.
 kStatueAdrEnabled,            // a=ADR,b=bool:actual cupboard_area_owner_lookup+1b0, nullable owner.
 kStatueProbeStatueAev,        // actor is statue;480030(roomAEV,actor40), updates actual type3 flags.
 kStatueCurrentCamera,         // reply.a=actual camera manager90.
 kStatueCutRemap,              // a=from,b=to:4ef010.
 kStatueSelectCamera,          // a=cut,b/c=args:4ef360.
 kStatueCameraNotification,    // a=value:4e4390(7,a),1 on6af500(-1),0 on6af0a0 completion.
 kStatueCameraSettled,         // reply.a=actual mapped-camera comparison in6af0a0(-1), notification handled separately.
 kStatueGlobalBit,             // a=word2c/30,b=index,c=set:4ee390/110/3b0/130.
 kStatueRoomPresentation,      // a=selector0(4f1ab0)/1(4f1bb0),b=value.
 kStatueRoomMessage,           // a=room message,b=flags:4f6a90.
 kStatueMessageSettled,        // reply.a=completed when6af130 returns0; actual modal owner.
 kStatueChoiceAnswer,          // reply.a=4f66f0 answer (0=yes).
 kStatueFileAcquireBegin,      // a=itemE2,b=500,c=1,d=file2,e=ff,f=11c(2),g=120(1):common kenneth_file_acquire.
 kStatueFileAcquireSettled,    // reply.a=common subroutine returned to caller, not a timer.
 kStatueFade,                  // a=in,b=argument,x=units:4f9bd0/4f9c50.
 kStatuePlayerSuspend,         // actor:6a4fe0.
 kStatuePlayerResume,          // actor,a=mode:6a5090.
 kStatuePlayerWeaponRead,      // actor:4fb600 reads player1580; its return is unused. No pose write.
 kStatueMotion571e20,          // actor,a=clip,b=start,c=flags,d=blend.
 kStatuePlayerMode,            // actor;reply.a=6a55d0.
 kStatueAlignBase,             // actor,p=position,x=yaw:keeper_align_base.
 kStatueAlignPlayer,           // actor,p=position,x=yaw:keeper_player_align.
 kStatueCrushPlayer,           // actor:ceiling_player_crush.
 kStatueCharacter,             // reply.a=global5110(Chris0,Jill1).
 kStatueRandomWord,            // reply.a=one6bebe0 draw; no reseeding/coalescing.
 kStatueRoomSound,             // a=bank1,b=cue:4e0c40 room39c.
 kStatueStopRoomSound,         // a=bank1,b=cue:4e3fa0 room39c.
 kStatueBoundSound,            // actor,a=bank1,b=cue,c=joint(-1),d=arg1,p=offset0:4e0d10.
 kStatueRumbleStart,           // a=profile,b=-1,c=argument:4e4740 rumble owner; historical voice alias is wrong.
 kStatueEffectAttach,          // actor=context,a=effect,b=entry,c=context offset,d=item slot:ceiling_sound_profile.
 kStatueEffectRelease,         // actor=context,a=context offset:4d6820.
 kStatueEffectPosition,        // actor=context,a=effect,b=entry,c=context offset,p=position:4d6f70.
 kStatueRumbleStop,            // 4e4810.
 kStatueRemoveEvent            // actual event virtual3c, removal occurs after callback returns.
};
struct StatueR20cCall {
 StatueR20cOperation operation;
 StatueR20cActor actor;
 uint32 sourceEvent,a,b,c,d,e,f,g;
 float x;
 Math::Vector3d p,q;
 explicit StatueR20cCall(StatueR20cOperation op):operation(op),actor(nullptr),sourceEvent(0),a(0),b(0),c(0),d(0),e(0),f(0),g(0),x(0){}
};
struct StatueR20cReply {
 StatueR20cActor actor;
 uint32 a,b;
 Math::Vector3d p;
 StatueR20cReply():actor(nullptr),a(0),b(0){}
};
class StatueR20cHost {
public:
 virtual ~StatueR20cHost(){}
 virtual bool call(const StatueR20cCall &request,StatueR20cReply &reply)=0;
};
enum StatueR20cWait {kStatueNoWait,kStatueTimerWait,kStatueMessageWait,kStatueCameraWait,kStatueFileWait};
struct StatueR20cTask {
 uint32 event,phase,auxiliary; // source158/160;107 payload becomes160.
 float remaining,elapsed,noiseX,noiseZ,noiseRemaining; // f8,180,184,188,18c.
 StatueR20cWait wait;
 bool initialized,removed,refused;
 StatueR20cTask():event(0),phase(0),auxiliary(0),remaining(0),elapsed(0),noiseX(0),noiseZ(0),noiseRemaining(0),wait(kStatueNoWait),initialized(false),removed(false),refused(false){}
};
struct StatueR20cRoomState {
 bool initialized,refused;
 StatueR20cRoomState():initialized(false),refused(false){}
};
// 4b1d00, including physical lower-level book pickup. No synthetic solve gate.
bool initializeStatueR20cRoom(uint32 room,StatueR20cRoomState &state,StatueR20cHost *host);
bool initializeStatueR20cTask(uint32 event,StatueR20cTask &state,uint32 deathSide=0);
// Delta is original 30Hz game units. Waits discard overshoot like source fc.
bool advanceStatueR20cTask(StatueR20cTask &state,float delta,StatueR20cHost *host);
} }
#endif
