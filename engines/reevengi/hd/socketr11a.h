/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_SOCKETR11A_H
#define REEVENGI_HD_SOCKETR11A_H
#include "common/scummsys.h"
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
typedef void *SocketR11aActor;
// All requests require synchronous real owners. Unsupported requests return
// false; nullable actor replies are legal exactly where the original tests them.
enum SocketR11aOperation {
 kSocketPauseWords, // reply.a/b=campaign30/34; source6af340 bit0x20.
 kSocketCharacter, // reply.a=0 Chris,1 Jill.
 kSocketPreviousRoom, // reply.a=(campaignE4720<<16)|campaignE4724;4897f0/4897e0.
 kSocketCampaignRead, kSocketCampaignWrite, // a=bank,b=bit,c=set.
 kSocketMailboxRead, kSocketMailboxWrite, // campaign50f0; reply.a / a=value.
 kSocketDisplay, // a=item53,b=group19,p=position,q=Euler;reply.actor=481f10.
 kSocketBindItem, // a=slot,actor:4f3280 lifetime binding.
 kSocketItem, // a=slot;reply.actor=4f2150.
 kSocketActorQuery, // actor,a=mask,b=set; query ff0 flags, not translucency.
 kSocketActorPose, // actor,p=position (clear4c),q=Euler:78d510.
 kSocketPickupFixed, // a=item,b=qty,c=collected,d=AEV,e=flags,f=group;481c80 fixed-region helper.
 kSocketAevEnabled, // a=index,b=enabled:47e090/47dda0.
 kSocketAdrEnabled, // a=index,b=enabled, actual nullable ADR owner.
 kSocketIdentityBind, // a=persistent ID,b=count.
 kSocketEnemyPreload, // a=family:4ea6d0 initializer9.
 kSocketEnemyRevisit, // a=pattern1:4e9fa0.
 kSocketRegisterCallback, // a=kind,b=event,c/d=payload:room register.
 kSocketQueueTask, // a=family,b=event,c/d=payload:46bfa0/47dcc0.
 kSocketAmbientSpawn, // a=type,p=source vec4 XYZ,x=W:48db80.
 kSocketRandomWord, // reply.a=one6bebe0 draw.
 kSocketCurrentCamera, // reply.a=campaign requested cut e4758.
 kSocketSelectCamera, // a=cut,b/c=0:4ef360.
 kSocketCameraNotification, // a=1 wait begin/0 completion:4e4390(7,a).
 kSocketCameraSettled, // reply.a=mapped requested cut == camera manager90,6af0a0(-1).
 kSocketGlobalBit, // a=word30,b=bit,c=set:4ee3b0/4ee130.
 kSocketRoomPresentation, // a=selector0(4f1ab0)/1(4f1bb0),b=value.
 kSocketPlayer, // reply.actor=4ec600.
 kSocketPlayerControllerReset, // actor:6a4c40. NEVER restores HP.
 kSocketRoomMessage, // a=RoomMes index,b=flags0:4f6a90.
 kSocketMessageSettled, // reply.a=4f6290()==-1:6af130; no timer/choice shortcut.
 kSocketAevMode480360, // a=AEV4,b=mode0; exact area owner, not activation.
 kSocketPickupBegin, // a=type2,b/c=0/AEV4,d/e/f=0/0/1:art_special_item.
 kSocketPickupSettled, // reply.a=(4f8d00()==0); accepted indicated separately by bank3/320.
 kSocketFadeIn, // x=units,b=arg0:4f9bd0.
 kSocketRoomSound, // a=bank,b=cue:4e0c40 current room39c.
 kSocketPositionSound, // a=bank,b=cue,c=arg1,p=position:4e0c90.
 kSocketEnemySpawn, // a=pattern1,b=local0;reply.actor=4ea040 initial spawn.
 kSocketBindEnemy, // a=slot0,actor:4f3140.
 kSocketEnemyBits, // actor,a=offset1444,b=ORmask8000.
 kSocketEnemySound, // actor,a=bank2,b=cue0b,c=joint(-1),d=1,p=offset.
 kSocketScenePrepare, // 6af1f0 gameplay handoff preparation.
 kSocketSceneRequest, // a=slot0,b=flags0,c=current cut,d=8,p=zero:6af460.
 kSocketSceneSettled, // a=slot0,b=state2;reply.a=scene_status.
 kSocketPlayerResume, // actor,a=mode0:6a5090.
 kSocketRemoveEvent // virtual3c; deferred owner destruction.
};
struct SocketR11aCall {
 SocketR11aOperation operation;SocketR11aActor actor;
 uint32 sourceEvent,a,b,c,d,e,f;float x;Math::Vector3d p,q;
 explicit SocketR11aCall(SocketR11aOperation op):operation(op),actor(nullptr),sourceEvent(0),a(0),b(0),c(0),d(0),e(0),f(0),x(0){}
};
struct SocketR11aReply {SocketR11aActor actor;uint32 a,b;SocketR11aReply():actor(nullptr),a(0),b(0){}};
class SocketR11aHost {public:virtual ~SocketR11aHost(){};virtual bool call(const SocketR11aCall &,SocketR11aReply &)=0;};
enum SocketR11aWait {kSocketNoWait,kSocketTimerWait,kSocketCameraWait,kSocketMessageWait};
struct SocketR11aRoomState {bool initialized,refused;SocketR11aRoomState():initialized(false),refused(false){}};
struct SocketR11aTask {
 uint32 event,callback,phase,savedCamera,depth,returnCallback[4],returnPhase[4];
 float remaining,elapsed;SocketR11aWait wait;bool initialized,removed,refused;
 SocketR11aTask():event(0),callback(0),phase(0),savedCamera(0),depth(0),remaining(0),elapsed(0),wait(kSocketNoWait),initialized(false),removed(false),refused(false){for(int i=0;i<4;++i){returnCallback[i]=0;returnPhase[i]=0;}}
};
// Full4ad140 + Chris4ad120/Jill4ad4e0. Only packed room0x11a admitted.
bool initializeSocketR11aRoom(uint32 room,SocketR11aRoomState &,SocketR11aHost *);
// Numeric binder612420 recognizes100..103,105..110.104 is NOT a handler.
bool initializeSocketR11aTask(uint32 event,SocketR11aTask &);
// Original30Hz units. Generic waits discard overshoot; placement checks elapsed
// BEFORE increment and preserves phase1->2->3,5->6 and nested return fallthrough.
bool advanceSocketR11aTask(SocketR11aTask &,float delta,SocketR11aHost *);
} }
#endif
