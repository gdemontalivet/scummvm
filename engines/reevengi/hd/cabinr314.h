/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINR314_H
#define REEVENGI_HD_CABINR314_H
#include "common/scummsys.h"
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
typedef void *CabinR314Actor;
// Every request is a synchronous real owner. Refusal stops the controller;
// missing cinematic, motion, enemy, sound or pickup owners cannot fake success.
enum CabinR314Operation {
 kCabinPauseWords, // reply.a/b=campaign30/34;6af340 pause bit20.
 kCabinCharacter, // campaign5110:0Chris/1Jill.
 kCabinCampaignRead,kCabinCampaignWrite, // a=bank,b=bit,c=set.
 kCabinRandomWord, // ONE original6bebe0 draw, reply.a.
 kCabinAmbientSpawn, //48db80:a=type2/3,p=XYZ,x=W.
 kCabinQueueTask,kCabinRegisterCallback, //48d9c0/48da70:a=family/kind,b=event,c/d=payload.
 kCabinPickup481c40, //a=item,b=qty,c=collected,d=AEV,e=flags,f=group,p=offset,x=yaw;nullable actor.
 kCabinBindItem, //a=room slot,actor:4f3280.
 kCabinIdentityBind, //a=persistent410,b=count1:4ea330;not an enemy spawn.
 kCabinEnemyPreload, //a=family19:4ea6d0;not an enemy spawn.
 kCabinFactory, //a=factory0xb,b=group19,p=position,x=0;nullable actor:ido012.
 kCabinActorCreate,kCabinActorPost, //681320 / virtual84 respectively.
 kCabinActorEuler, //actor,q=Euler.
 kCabinActorQuery, //actor,a=mask,b=set;FF0 source flags.
 kCabinActorPose, //actor,p=position,q=Euler;681790.
 kCabinActorPositionRead,kCabinActorPositionWrite, //actor,p=XYZ,clearW.
 kCabinActorBits, //actor,a=offset1444,b=mask,c=set.
 kCabinAevEnabled,kCabinAdrEnabled, //a=index,b=enabled;ADR owner nullable.
 kCabinAevNumber,kCabinAevType, //4802b0 writes index+32 word /480330 writes+30 byte;NOT bit operations.
 kCabinCameraRegionEnabled, //source ADR owner+78,region a,b=enable;nullable owner.
 kCabinVariantMapRefresh, //4f54e0 onCF3068;must perform actual variant/map bookkeeping.
 kCabinCutRemap, //4ef040:a=from,b=to.
 kCabinPlayer,kCabinEnemy, //4ec600 /4f2110 room slot a;nullable actor.
 kCabinEnemySpawn,kCabinBindEnemy, //4ea040:a=pattern,b=local;4f3140:a=room slot.
 kCabinGlobalBit, //a=word2c/30,b=bit,c=set.
 kCabinContextRead,kCabinContextWrite, //6af060/6af430:a=bit. ReadTRUE if source124 context is NULL; write no-op if NULL. Shared original context owner,not campaign persistence.
 kCabinCurrentCamera,kCabinSelectCamera,kCabinCameraNotification,kCabinCameraSettled,
 kCabinPlayerBegin, //6a4fe0:cancel capture/scripted main6,query40. No HP change.
 kCabinPlayerWeaponMode, //6a4c50:a=0/1 equipment presentation;NOT an invulnerability or HP setter.
 kCabinActorMotion, //571e20:actor,a=motion,b=frame,c=flags,d=blend. Real MSL/LMT owner.
 kCabinPlayerStance, //6a55d0:reply.a=(mainstate1430==4||6).
 kCabinPlayerAlign, //6a4c10:actor,p=position,x=yaw (vs raw full Euler pose).
 kCabinPlayerControllerReset, //6a4c40:actor,NEVER heal.
 kCabinPlayerResume, //6a5090:actor,a=mode0/3.
 kCabinPlayerVoice, //player_voice_bank:a=cue2c,b=jointFFFFFFFF,c=0.
 kCabinBoundSound, //4e0d10:actor,a=bank,b=cue,c=jointFFFFFFFF,d=1,p=offset.
 kCabinStreamPause, //4e2190: a/b=0/0,c=3000,d=1.
 kCabinFade, //4f9b50:x=units,a=fromRGBA,b=toRGBA,c=0.
 kCabinRoomPresentation, //a=0 AB0(other categories3..4)/1 BB0(player),b=visible.
 kCabinRoomSound,kCabinPositionSound, //4e0c40:a=bank,b=cue;4e0c90:c=1,p=position.
 kCabinMusicRequest, //a=source manager offset5c71c or5c730;4e3dc0 source request owner.
 kCabinMusicSelect, //4e3960 +4e3920: a=stage3,b=room14,c=variant0/1.
 kCabinRoomMessage,kCabinMessageSettled,kCabinChoiceAnswer,
 kCabinScenarioStart, //4f21d0:a=1 sets room680=2;NOT a guessed destination grant.
 kCabinRemoveEvent //virtual3c;source deferred lifecycle only.
};
struct CabinR314Call {
 CabinR314Operation operation;CabinR314Actor actor;uint32 sourceEvent,a,b,c,d,e,f;float x;Math::Vector3d p,q;
 explicit CabinR314Call(CabinR314Operation op):operation(op),actor(nullptr),sourceEvent(0),a(0),b(0),c(0),d(0),e(0),f(0),x(0){}
};
struct CabinR314Reply {CabinR314Actor actor;uint32 a,b;Math::Vector3d p;CabinR314Reply():actor(nullptr),a(0),b(0){}};
class CabinR314Host {public:virtual ~CabinR314Host(){};virtual bool call(const CabinR314Call &,CabinR314Reply &)=0;};
enum CabinR314Wait {kCabinNoWait,kCabinTimerWait,kCabinCameraWait,kCabinMessageWait};
struct CabinR314RoomState {bool initialized,refused;CabinR314RoomState():initialized(false),refused(false){}};
struct CabinR314Task {
 uint32 event,callback,phase;float remaining;CabinR314Wait wait;bool initialized,removed,refused,cancelRequested;
 CabinR314Task():event(0),callback(0),phase(0),remaining(0),wait(kCabinNoWait),initialized(false),removed(false),refused(false),cancelRequested(false){}
};
// Full installed4bd390;both character virtual initializers4bd380 are aliases.
bool initializeCabinR314Room(uint32 room,CabinR314RoomState &,CabinR314Host *);
//63f770 recognizes100,101,103..108.102 is explicitly NOT a handler.
bool initializeCabinR314Task(uint32 event,CabinR314Task &);
// Original30Hz units. Wait overshoot is discarded; no guessed movie completion.
bool advanceCabinR314Task(CabinR314Task &,float delta,CabinR314Host *);
} }
#endif
