/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_LISAACTOR_H
#define REEVENGI_HD_LISAACTOR_H
#include "engines/reevengi/hd/lisamath.h"
namespace Reevengi { namespace HD {
typedef void *LisaActorHandle;
// Explicit original actor fields. Clock/pose services must publish their real
// current values into this state in call order. Source487290 synchronizes
// wrapper completion/root fields; it NEVER advances a model channel clock.
// Model maintenance/8000E0 clock advancement is a distinct outer owner.
struct LisaActorState {
 uint room=0x314,configuration=0,persistentId=0;
 uint32 main=0,action=0,phase=0,subphase=0;
 int32 health=0;uint32 bodyFlags=5,query=0x2f,commonFlags=0,variant=0,setting=0;
 // Query22(world ctor)|C(enemy ctor)|1(activation). The real model/query
 // owner publishes the draw bit10; frame4760C0(2) mirrors it explicitly.
 uint16 hitBone111C=0;
 uint32 frameFlags=0,actorFlags1578=0,hitFlags=0,hitKind=0;float hitValue=0,hitRangeSquared=0;
 Math::Vector3d hitOrigin,hitPoint;
 byte field1680=0,choice1681=0,field1682=0,field1683=0;
 uint32 flags=0,attackMotion=0,attackDamage=0;
 float elapsed=0,duration=0;uint16 previousCut=0;byte hitWeapon=0,routeChoice=0;
 float stun=0,clock16A8=0,clock16AC=0,clock16B0=0,clock16B4=0,clock16B8=0,clock16BC=0;
 float clock16C0=0,clock16C4=0,clock16C8=0,clock16D4=0,velocity16D8=0,heading16DC=0;
 float accumulated16E0=0,accumulated16E4=0;
 Math::Vector3d position,path,knockbackPoint,knockbackDirection;float yaw=0,units=0;
 LisaActorHandle target=nullptr,secondary=nullptr,geometry=nullptr,chain=nullptr;
 uint32 field1740=0;
 uint motionA=0,motionB=0,motionFlags=0;float motionFrame=0,motionDuration=0,motionSpeed=1;byte blendWeight=0;
 uint16 bodyFlags111E=0;float bodyHeight1104=0,bodyFall1118=0,bodySpeed1108=0;
 bool children[5]={false,false,false,false,false};
 bool initialized=false,refused=false;
};
struct LisaTargetView {
 LisaActorHandle actor=nullptr;Math::Vector3d position,previousPosition;float yaw=0;
 int32 health=0;float damageValue=0;uint32 damageFlags=0,query=0,main=0;uint heightBand=0;
};
// No default callbacks or fake completion/collision values. The concrete host
// must implement real shared engine primitives; unbound operations refuse.
// No operation delegates an entire Lisa action/decision to an unported owner.
enum LisaActorOperation {
 kLisaRandomWord,kLisaGlobalWords,kLisaCurrentCut,
 kLisaPlayer,kLisaResolveTarget,kLisaSetQuery,kLisaSetYaw,
 kLisaMotionAssign,kLisaMotionBlend,kLisaMotionAdvance,kLisaMotionTick,
 kLisaMotionWindow,kLisaMotionMarker,kLisaMotionEdge,kLisaCommonScriptMotion,kLisaChannelMotion,
 kLisaVoice,kLisaEffect,kLisaChildCommand,
 kLisaRouteTarget,kLisaRouteAreaCrossing,kLisaAreaContains,kLisaHeightBand,
 kLisaTypedLine,kLisaApplyCollision,kLisaCollisionRefresh,
 kLisaBoneCurrent,kLisaBonePrevious,kLisaTargetCapsule,kLisaCapsuleSweep,
 kLisaHitAdmission,kLisaPlayerHit,kLisaOtherHit,kLisaHitVisual,kLisaIncomingEffect,
 kLisaGeometryNotice,kLisaBoundSound,kLisaPersistentDeath,kLisaDeathNotify,
 kLisaCurveBegin,kLisaCurveAppend,kLisaCurveSample,kLisaCurveValue,
 kLisaPlayerAction,kLisaPlayerReaction,kLisaHiddenPlayerPoint,kLisaPlayerBone,kLisaFloorHeight,kLisaPlayerEquipment,
 kLisaBaseInitialize,kLisaPartsInitialize,kLisaChildrenInitialize,kLisaChainInitialize,kLisaEffectInitialize,
 kLisaBaseFrame,kLisaBodyPublish,kLisaActorLifetime,kLisaResourcePreflight,
 kLisaSourceFrameTarget315 // distinct complete315 target manager, outside Cabin contract; must refuse if unbound.
};
struct LisaActorCall {
 LisaActorOperation operation;LisaActorHandle actor=nullptr;
 uint32 sourceAddress=0,a=0,b=0,c=0,d=0,e=0,f=0;float x=0,y=0;
 Math::Vector3d p,q,r,s;
 explicit LisaActorCall(LisaActorOperation op):operation(op){}
};
struct LisaActorReply {
 bool value=false;uint32 a=0,b=0;float x=0,y=0;Math::Vector3d p,q,r,s;LisaTargetView target;
};
class LisaActorHost {public:virtual ~LisaActorHost(){};virtual bool call(const LisaActorCall &,LisaActorState &,LisaActorReply &)=0;};
// Complete Cabin314 action/reaction/frame decision kernel. Real actor/model,
// collision, route, pose/bone, curve, capture, sound and effect primitives remain
// required services. Unsupported315/317 arena ownership refuses explicitly.
bool initializeLisaActor(LisaActorState &,uint room,uint configuration,uint setting,uint variant,const Math::Vector3d &,float yaw,LisaActorHost *);
//5B40A0 logic only (vtable90, reached by681410 during actor stage20).
// The skeletal clock is in84's94 tail; distinct24 resource jobs still precede
//5B5890 stage28. Never fold post notifications/queues into this AI call.
bool advanceLisaActor(LisaActorState &,float units,LisaActorHost *);
bool postLisaActor(LisaActorState &,LisaActorHost *); //5B5890, no AI/model clock.
} }
#endif
