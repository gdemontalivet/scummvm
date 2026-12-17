/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_BEE_H
#define REEVENGI_HD_BEE_H
#include "common/scummsys.h"
#include "common/str.h"
#include "math/vector3d.h"
#include "engines/reevengi/hd/crowroute.h"
namespace Reevengi { namespace HD {
// Native fields mirror uEm03 source offsets. Work-field names deliberately
// retain offsets where a broader meaning has not yet been established.
struct BeeState {
 float frameStep=0; //1c, original 30-Hz units
 Math::Vector3d position,angles,scale=Math::Vector3d(1,1,1); //40,Euler owner,60
 Math::Vector3d velocity1170;uint32 currentMotion1004=0,w142c=0;float primaryFrame1018=0,secondaryFrame1048=0;byte blendWeight100c=0;
 uint32 queryFlags=0,flags13b0=0;
 int32 health=0,maxHealth=0; //13bc,13c0
 uint32 w13d8=0,w13dc=0;float w13e0=0; // source hit clock13e0
 uint32 primary=0,action=0,phase=0,subphase=0; //1430..143c
 uint32 flags1444=0,setting=0,family=12,w1464=0,w1494=0;
 byte seed1568=0;uint32 persistentId=0,flags1580=0,flags15a8=0;
 CrowRouteState route; //1578..157d, real route owner mutates this retained state
 byte flags1680=0,b1681=0,seed1682=0,b1683=0;
 float timer1684=0,timer1688=0;uint32 w168c=0;uint16 w1690=0;
 float verticalPrevious=0,forwardPrevious=0,verticalVelocity=0,forwardVelocity=0; //1694..16a0
 float previousTurnRate=0,turnRate=0,speedScale=0,f16b0=0,heightOffset=0; //16a4..16b4
 Math::Vector3d targetOffset,target,initialPosition; //16c0,16d0,16e0
 uint32 w16cc=0,w16dc=0,w16ec=0;byte b16f0=0;uint32 w16f4=0;
};
// Typed source owner operations. Arguments remain in original order. Actor
// relative pointers are represented by the named query/position fields below,
// never raw addresses or reinterpret_casts into an emulated byte buffer.
enum BeeOperation:uint32 {
 kBeeBaseConstruct=0x5dffb0,kBeeCommonFrame=0x5e2a40,
 kBeePlayer=0x5e2590,kBeeRandomByte=0x5e1520,kBeeHealth=0x5e12b0,
 kBeeMotionId=0x5725c0,kBeePrimaryFinished=0x487290,kBeeSecondaryFinished=0x487340,
 kBeeAssignAuxiliary=0x4875f0,kBeeAssignPrimary=0x680fb0,kBeeAssignBlend=0x680f60,kBeeDirectMotion=0x571e20,
 kBeeReadAngles=0x78d2b0,kBeeSetYaw=0x78df50,kBeeSetAngles=0x78d510,
 kBeeQuerySet=0x476160,kBeeQueryClear=0x476120,
 kBeeSound=0x5e1530,kBeeModelLoad=0x5356f0,kBeeMotionLoad=0x535730,
 kBeeSequenceBind=0x487b60,kBeeSequenceResource=0x492fd0,kBeeParts=0x5e2670,
 kBeeBodyInitialize=0x46fab0,kBeePartDefinitions=0x5e13c0,kBeeEffectResource=0x47e2d0,
 kBeeAngleBetween=0x4990d0,kBeeBoundedHeading=0x680ff0,kBeeDistanceSquared=0x5e0e20,kBeeSinCos=0xc00920,
 kBeeModelMarker=0x487770,kBeeCaptureActive=0x681350,kBeeLatch=0x571b70,kBeeReleaseEffect=0x4e4cf0,
 kBeeCaptureDamage=0x5e2510,kBeeApplyPlayerDamage=0x474aa0,kBeeKnockback=0x475380,
 kBeeSoundTimer=0x5e0dc0,kBeeChanceSound=0x5e0df0,kBeeCombatVoice=0x5723c0,
 kBeeRandomGlobal=0x6bebe0,kBeeIdentityRead=0x4ec530,kBeePeerStart=0x4eb680,kBeePeerNext=0x4ebde0,kBeePeerFlags=0x4760b0,kBeeRoomIdentity=0x47eee0,
 kBeeMotionTick=0x5722a0,kBeePlayerVoice=0xffff00b4,
 kBeePrimary4=0x4fb250,kBeeDamageSubtract=0x572250,kBeePlayerSex=0x4fb600,
 kBeeFeedback=0x5e0ec0,kBeeNotify=0x5e1880,kBeeRandomSigned=0x5e2b60,kBeeEnsureMotion=0x5722a0,
 kBeeStageRoom=0x5e25e0,kBeeRoom=kBeeStageRoom,kBeeMarkDefeat=0x4919a0,kBeeArea=0x46f5b0,kBeeNearPlayer=0x4fbc90,kBeeEffect=0x5e0e90,kBeeQueryTest=0x4760c0,
 // Owner-specific virtual/model state requests have distinct typed IDs.
 kBeePlayerJoint=0xffff0050,kBeeBlendWeight=0xffff100c,
 kBeeRouteCached=0x4f09f0,kBeePrediction=0x4f0110,kBeeSegment=0x4d4c20,kBeeHeightArea=0x46f5b0
};
struct BeeCall {
 BeeOperation operation=kBeePlayer;
 uint32 a=0,b=0,c=0,d=0,e=0,f=0;
 float x=0,y=0,z=0;
 Math::Vector3d p,q,r;
 Common::String text;
};
struct BeeReply {
 bool present=false,hit=false;
 uint32 a=0,b=0,c=0,d=0;
 float x=0,y=0,z=0;
 Math::Vector3d p,q,r;
};
class BeeOwner {
 public:
 virtual ~BeeOwner() {}
 // False means unsupported/failed owner, not a successful source miss.
 // Some source calls mutate the actor; preserve those mutations in state.
 virtual bool call(BeeState &state,const BeeCall &call,BeeReply &reply)=0;
};
// Shared request/action helpers do not replace any model/scene operation.
bool beeCall(BeeState &state,BeeOwner &owner,BeeOperation operation,
 uint32 a=0,uint32 b=0,uint32 c=0,uint32 d=0,uint32 e=0,uint32 f=0);
void setBeeAction(BeeState &state,uint32 primary,uint32 action,uint32 phase,uint32 subphase);
bool beeReadAngles(BeeState &state,BeeOwner &owner,Math::Vector3d &angles);
bool beeSetYaw(BeeState &state,BeeOwner &owner,float yaw);
bool beeSteer(BeeState &state,BeeOwner &owner,float angle,float acceleration,float maximum);
bool beeHeight(BeeState &state,float target,float acceleration,float maximum);
bool beeFlightMotion(BeeState &state,BeeOwner &owner);
bool beeIntegrateFlight(BeeState &state,BeeOwner &owner);
bool beeContactNotification(BeeState &state,BeeOwner &owner);
bool constructBee(BeeState &state,BeeOwner &owner);
bool initializeBee(BeeState &state,BeeOwner &owner);
bool advanceBeeIdle(BeeState &state,BeeOwner &owner);
bool advanceBee(BeeState &state,BeeOwner &owner);
// Other exact controller files provide these dispatches.
bool advanceBeeAction(BeeState &state,BeeOwner &owner);
bool consumeBeeHit(BeeState &state,BeeOwner &owner);
bool advanceBeeDamage(BeeState &state,BeeOwner &owner);
bool advanceBeeDeath(BeeState &state,BeeOwner &owner);
} }
#endif
