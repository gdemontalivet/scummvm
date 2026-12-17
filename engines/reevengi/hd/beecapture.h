/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_BEECAPTURE_H
#define REEVENGI_HD_BEECAPTURE_H
#include "common/array.h"
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
struct BeeCaptureIdentity {uint32 low=0,high=0;};
struct BeeCaptureLink {
 uint32 state=0xffffffffU,profile=0;
 Math::Vector3d origin,offset;
 float yaw=0;
 BeeCaptureIdentity capturer,captured;
 uint32 phase44=0,mash54=0,w58=0,flags5C=0,requestFlags60=0;
};
// Caller-owned actual actor snapshot, including the PLAYER's1490 component.
// Source actor1494 is capture.state; source actor14EC is capture.flags5C.
struct BeeCaptureActor {
 BeeCaptureIdentity identity;
 Math::Vector3d position;
 BeeCaptureLink capture;
 uint32 busy13D8=0,primary1430=0,action1434=0,phase1438=0,subphase143C=0,queryFF4=0;
 float timer13E0=0,frame1018=0;
 uint32 captureParameter1500=0,model1530=0,motionSource15EC=0,motionSource15F0=0,motionSource15F4=0;
 uint32 captureProfile1608=0,w18A0=0;
};
struct BeeCaptureManager {
 bool bound=false,present=false;
 // Stable actual1490 owner lifetimes. A source manager has exactly4 slots.
 BeeCaptureLink *slots[4]={nullptr,nullptr,nullptr,nullptr};
};
struct BeeCapturePeer {uint32 queryFlags=0,family=0,setting=0,flags1444=0,primary=0,action=0;};
enum BeeCaptureOperation {
 kBeeCaptureQueryClear=0x476120,kBeeCaptureGameFlagClear=0x4ee110,kBeeCaptureMashInput=0xffff00bc,
 kBeeCaptureMotionTick=0x5722a0,kBeeCaptureCleanup=0x5046f0,kBeeCaptureRecovery=0x4eb1f0
};
struct BeeCaptureCall {BeeCaptureOperation operation;uint32 a=0,b=0,c=0;explicit BeeCaptureCall(BeeCaptureOperation op):operation(op){}};
struct BeeCaptureReply {uint32 a=0;};
class BeeCaptureOwner {
public:
 virtual ~BeeCaptureOwner(){}
 // Actual4EC610 lifetime/generation lookup. Null is confirmed absence;
 // false is unbound/refused. Render IDs/route registry alone are insufficient.
 virtual bool resolve(const BeeCaptureIdentity &identity,BeeCaptureActor *&actor)=0;
 // Actual captured virtualAC acceptance. Use acceptBeePlayerCapture below
 // for5047A0. Refusal is separate from successful gameplay rejection.
 virtual bool accept(BeeCaptureActor &player,bool &accepted)=0;
 // Required actual player motion/input/model/query/cleanup/broadcast owner.
 // MotionTick:a=id,b=flags,c=blend; reply.a completion. MashInput is actual
 // player virtualBC; reply.a boolean. Recovery:a4. GameFlagClear:a5 clears
 // bit5 in the actual global game-manager+2C word (not a model operation).
 virtual bool call(BeeCaptureActor &player,const BeeCaptureCall &call,BeeCaptureReply &reply)=0;
 // Actual4EB680(category4,player source slot,excludeplayer,forward1) loop.
 // Preserve registration/state semantics. Called separately for every loop;
 // never replace unavailable binding with an invented empty peer list.
 virtual bool peers(const BeeCaptureActor &player,Common::Array<BeeCapturePeer> &peers)=0;
};
// Original681350 on CURRENT PLAYER. Busy13D8 bypasses reading timer13E0.
// Source truncates timer to int64, keeps low32, then tests unsigned!=0.
bool beePlayerBusy(uint32 busy13D8,float timer13E0,bool &busy);
// Original5E2510->475B70. Only game selector3 scales; actor type12 (bee)
// uses .5. The source type-specific .75 exceptions are retained generically.
int32 beeCaptureDamage(bool gamePresent,uint32 gameSelector,uint32 actorType,int32 base);
// Literal bee571B70 request: profile9,zerooffset,yaw0,flags7. Flags7 skip
// attacker auto-turn and captured position/yaw anchoring. No proximity/HP
// check is invented here. Gameplay decline retains source request writes.
bool requestBeePlayerCapture(BeeCaptureActor &bee,BeeCaptureActor &player,BeeCaptureManager &manager,
 BeeCaptureOwner &owner,bool &accepted);
// Actual5047A0 player receiver, including real capturer lifetime resolution.
bool acceptBeePlayerCapture(BeeCaptureActor &player,BeeCaptureOwner &owner,bool &accepted);
//4E4CF0->4E4F10. State becomesFFFFFFFF; removes first matching active slot
// and clears flags5C bit1. Missing reached manager binding refuses.
bool releaseBeeCapture(BeeCaptureLink &link,BeeCaptureManager &manager);
// Actual profile9 player handler4FD660. Requires current profile9/flags7;
// generic504BA0 anchoring is intentionally NOT substituted for other flags.
// Parent owns main-controller input/time/motion publication and cleanup.
bool advanceBeePlayerCapture9(BeeCaptureActor &player,BeeCaptureOwner &owner);
} }
#endif
