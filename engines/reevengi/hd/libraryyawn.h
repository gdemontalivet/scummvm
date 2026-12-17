/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_LIBRARYYAWN_H
#define REEVENGI_HD_LIBRARYYAWN_H
#include "common/scummsys.h"
#include "math/vector3d.h"
namespace Reevengi { namespace HD {

typedef void *LibraryYawnActor;
struct LibraryYawnHandle {
 uint32 identity, slot;
 LibraryYawnHandle() : identity(0xffffffffU), slot(0xffffffffU) {}
};
// Mandatory synchronous owners. The comments define raw source arguments;
// unlisted return fields are unused. No operation has a successful default.
enum LibraryYawnOperation {
 kLibraryPauseWords,          // reply.a=global30,b=global34 (6af340).
 kLibraryCurrentCamera,       // reply.a=event103 camera-manager+90; event106 globalE4758 saved cut.
 kLibraryCameraSettled,       // reply.a=completed=true when6af0a0(-1) returns0; actual mapped-camera owner.
 kLibraryCameraNotification,  // a=waiting:4e4390(7,a).
 kLibrarySelectCamera,        // a=cut,b/c=args:4ef360.
 kLibraryCampaignRead,        // a=bank,b=bit;reply.a=4916a0 bool.
 kLibraryCampaignSet,         // a=bank,b=bit:4919a0.
 kLibraryCharacter,           // reply.a=global5110 (0 Chris,1 Jill).
 kLibraryGlobalBit,           // a=word2c/30,b=index,c=set (4ee390/110,3b0/130).
 kLibraryStageBind,           // 4d6ba0(4897d0(room_stage_query),room_stage_query).
 kLibraryRoomVectors,         // p=room3c0,q=room3d0.
 kLibraryFactoryProp,         // a=selector,b=group,p=root,x=yaw:4e6170;reply.actor.
 kLibraryActorCreate,         // actor:681320.
 kLibraryRotateActor,         // actor,p=Euler:78d510.
 kLibraryActorQueryOr,        // actor,a=mask:476160(actor+ff0,a), including notification.
 kLibraryActorPost,           // actor virtual84, real model/root owner.
 kLibraryMotion680fb0,        // actor,a=clip,b=start,c=flags,d=blend.
 kLibraryMotion571e20,        // actor,a=clip,b=start,c=flags,d=blend.
 kLibraryBindItem,            // a=slot,actor (null means CC098c/90 invalid pair).
 kLibraryBindEnemy,           // a=slot,actor (actual lifetime handle from owner).
 kLibraryPickup481e50,        // a=difficulty-mask,b=item,c=quantity,d=collected,e=AEV,f=flags;reply.actor.
 kLibraryDisplay481f10,       // a=item,b=group,p=root,q=Euler;reply.actor.
 kLibraryPickup481c40,        // a=item,b=quantity,c=bank3 collected,d=AEV,e=flags,f=group,p=OFFSET,x=yaw;reply.actor.
 kLibraryRoomValue4d5100,     // a=FSP area,b=value:manager1aa54[a]->word4, actual footstep-area enable.
 kLibraryBindEnemyIdentity,   // a=number,b=identity:4ea330 table bind.
 kLibraryPreloadEnemy,        // a=family:4ea6d0.
 kLibraryAreaEnabled,         // a=AEV,b=bool:47e090 when true,47dda0 false.
 kLibraryRegisterCallback,    // a=kind,b=event,c/d=args:48da70 room+20.
 kLibraryQueueTask,           // a=family,b=event,c/d=args:46bfa0.
 kLibraryCutRemap,            // a=from,b=to:4ef040.
 kLibrarySpawnEnemy,          // a=pattern,b=local:4ea040;reply.actor, null allowed by source.
 kLibraryMusicSelectorWrite,  // a=RAW manager byte offset,b=value; no rebind implied.
 kLibraryMusicStart,          // a=slot byte offset:4e3dc0(manager+a).
 kLibraryMusicStop,           // a=slot,b=arg,c=milliseconds,d=mode:4e2190.
 kLibraryPlayer,              // reply.actor=actual4ec600 lifetime owner, null source conditional.
 kLibraryEnemy,               // a=slot;reply.actor=actual4f2110 lifetime owner.
 kLibraryItem,                // a=slot;reply.actor=actual4f2150 lifetime owner.
 kLibraryActorScalar,         // actor,a=raw source offset;reply.a=32bit field.
 kLibraryRemoveActor,         // actor virtual3c, actual lifetime invalidation.
 kLibrarySuspendPlayer,       // actor:6a4fe0.
 kLibraryResumePlayer,        // actor,a=mode:6a5090.
 kLibraryPlayer6a4c40,         // actor:6a4c40 concrete pose/reset owner.
 kLibrarySuspendBoss,         // actor virtuala4, inherited components and query state.
 kLibraryPose6818c0,          // actor,p=position,x=yaw.
 kLibraryPose681790,          // actor,p/q=the TWO raw source vectors, not yaw-only.
 kLibraryController,          // actor,a=primary,b=action,c=phase,d=parameter:681190.
 kLibraryEffectRequest,       // actor,a=provision index,b=entry,c=retain-handle:4d6e70/4d6e10;reply.handle.
 kLibrarySceneContext,        // reply.actor=event124 actual owner; null allowed by source.
 kLibraryEffectRelease,       // handle:4d6820 validates generations/child classes and invalidates handle.
 kLibraryRoomSound,           // a=bank,b=cue:4e0c40(room39c actual resource owner).
 kLibraryRoomPositionalSound, // a=bank,b=cue,c=arg,p=world:4e0c90; bank2 is actual enemySE, not roomSE.
 kLibraryRandomWord,          // reply.a=actual6bebe0 word, exactly one draw.
 kLibraryRoom4f1bb0,          // a=value, original room HUD/presentation owner.
 kLibraryRoom4f1ab0,          // a=value, original room presentation owner.
 kLibraryRoom668Read,         // reply.a=actual room668 modal word.
 kLibraryRoom668Write,        // a=word.
 kLibraryFadeOut,             // x=units,a=arg:4f9c50.
 kLibraryFadeIn,              // x=units,a=arg:4f9bd0.
 kLibraryRumble,              // a/b/c=4e4740 args; NOT audio.
 kLibraryGlobalE478cWrite,    // a=value.
 kLibraryModalBegin,          // a=room message,b=flags:4f6a90.
 kLibraryModalSettled,        // reply.a=completed=true when4f6290 returns-1 (6af130 returns0); no timed substitute.
 kLibraryJillCompletion,      // a/b=4d1fd0 args, actual owner.
 kLibraryRemoveEvent          // a=event,b=0 virtual3c or1 source event100byte=1; no destruction until return.
};
struct LibraryYawnCall {
 LibraryYawnOperation operation;
 LibraryYawnActor actor;
 uint32 sourceEvent; // 0 initializer, otherwise actual100/102..106 task owner.
 uint32 a,b,c,d,e,f,g,h;
 float x,y;
 Math::Vector3d p,q;
 LibraryYawnHandle handle;
 explicit LibraryYawnCall(LibraryYawnOperation op) : operation(op), actor(nullptr),
  sourceEvent(0),a(0),b(0),c(0),d(0),e(0),f(0),g(0),h(0),x(0),y(0) {}
};
struct LibraryYawnReply {
 LibraryYawnActor actor;
 uint32 a,b;
 float x;
 LibraryYawnHandle handle;
 LibraryYawnReply() : actor(nullptr),a(0),b(0),x(0) {}
};
class LibraryYawnHost {
public:
 virtual ~LibraryYawnHost() {}
 virtual bool call(const LibraryYawnCall &request,LibraryYawnReply &reply)=0;
};
enum LibraryYawnWait { kLibraryNoWait,kLibraryTimerWait,kLibraryCameraWait,kLibraryModalWait };
struct LibraryYawnTask {
 uint32 event,phase,auxiliary;
 float remaining,elapsed;
 LibraryYawnWait wait;
 Math::Vector3d position;
 LibraryYawnHandle effect;
 bool initialized,removed,refused;
 LibraryYawnTask() : event(0),phase(0),auxiliary(0),remaining(0),elapsed(0),
  wait(kLibraryNoWait),initialized(false),removed(false),refused(false) {}
};
struct LibraryYawnRoomState {
 bool initialized,refused;
 LibraryYawnRoomState() : initialized(false),refused(false) {}
};
// Exact4b5da0 ordering; no engine objects are manufactured by the coordinator.
// Refusal is terminal because already completed synchronous writes persist.
bool initializeLibraryYawnRoom(uint32 room,LibraryYawnRoomState &state,LibraryYawnHost *host);
bool initializeLibraryYawnTask(uint32 event,LibraryYawnTask &state);
bool advanceLibraryYawnTask(LibraryYawnTask &state,float sourceDelta,LibraryYawnHost *host);
} }
#endif
