/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_YAWNCONTROL_H
#define REEVENGI_HD_YAWNCONTROL_H
#include "engines/reevengi/hd/yawn.h"
#include "engines/reevengi/hd/crowroute.h"
namespace Reevengi { namespace HD {
// Shared controller fields, kept distinct from the generic zombie controller.
// Source5d7f20 owns these defaults; action handlers own later changes.
struct YawnControlState {
 YawnDamageState damage;
 YawnHit pendingHit;
 YawnFrontState front;
 CrowRouteState routing;
 Math::Vector3d position;
 Math::Vector3d localVelocity;
 Math::Vector3d path;
 Math::Vector3d cachedPosition;
 int32 maximumHealth=3000;
 byte headMotionPhase=2,movementVoiceIndex=0;
 float bodyScale=1,bendLimit=.02454369328916073f;
 float movementVoiceClock=12,headWaitClock=150,headVoiceClock=0;
 float lowHealthClock=450,bodyClock=0;
 bool bodyMarker=false;
 uint32 commonFlags=0;
 float movementClock=0,movementStep=0,turnSpeed=0;
 float actionClock=0,actionEffectClock=0,targetDistanceSquared=0;
 uint bodyMotionA=0,bodyMotionB=0;
 int32 bodyBlend=0;
 byte bodyControllerWeight=0;
 float bodyStartFrame=0,bodyBlendDuration=0,blendSwitchClock=0;
 float leftEffectClock=0,rightEffectClock=0;
 float idleClock=0,movePeriod=0,targetAngle=0;
 float playerAngle=0,playerDistance=0,postVoiceClock=0,captureClock=0;
 byte postHeadPhase=0,postHeadBone=0;
 float swayPhase=0,scriptBarrier=0;
 byte routeIndex=0;
 byte followupCount=0,attackCounter=0;
 YawnJointControl joints[33];
};
// Original5d7f20's scalar health/transform/controller setup, after resources
// and the33 components exist. Model allocation, query profiles, effect assets
// and animation dispatch remain caller-owned. One shared RNG word is consumed.
bool initializeYawnControl(uint room,uint setting,uint difficulty,const Math::Vector3d &position,float yaw,
 CampaignRandom &random,YawnControlState &state);
// Exact shared block5d8992..5d8b47 before action dispatch. A zero time step
// still executes per-update recoil and clears transient joint overrides, just
// as the source does. Owners pause by not calling it. Does not choose attacks,
// publish a campaign defeat, step animation, or run collision queries.
bool advanceYawnSharedTimers(YawnControlState &state,float units);
// Synchronous boundaries of the original reaction and attack handlers.
// Implementations operate on the CURRENT state/pose, in call order. In
// particular, bindHead owns its angle capture, not just damage.headBone;
// advanceMotion both advances the source motion and reports completion.
// No default scene, animation completion, or collision result is supplied.
// Motion uses(a=clip,b=start frame,c=flags,d=blend duration). Original
// controller+18 is the current frame, +48 the blend duration. OwnedEffect is
// source5e0e60, a VISUAL effect request, distinct from VoiceCue5e1530.
// PlayerArea tests the current player's position at radius a. SpecialGate
// executes5d65a0 including any special-scene state changes. Contact executes
//5d2be0 with mode a. MotionWindow487980 is distinct from edge Marker487950.
// Latch571b70 uses(a=capture19,b=0,c=1) and original offset(0,0,174.2,0).
// Impact4ef0a0 receives float bits a and mode b. CaptureDamage474aa0 uses
// current player and(a=0,b=0,c=2); PlayerSound572400 uses(a=0,b=0,c=4).
enum YawnReactionOperation {
 kYawnReactionMotion,kYawnReactionBindHead,kYawnReactionMoveTarget,
 kYawnReactionSteer,kYawnReactionHeadAssign,kYawnReactionFollow,
 kYawnReactionSample,kYawnReactionSolve,kYawnReactionWave,
 kYawnReactionAdvanceMotion,kYawnReactionEffects,kYawnReactionVoiceCue,
 kYawnReactionCanAdvance,kYawnReactionMarker,kYawnReactionDust,
 kYawnOwnedEffect,kYawnReactionHeadFinished,
 kYawnAttackPlayerArea,kYawnAttackSpecialGate,kYawnAttackContact,
 kYawnAttackMotionWindow,kYawnAttackLatch,kYawnAttackImpact,
 kYawnAttackCaptureDamage,kYawnAttackPlayerSound,
 kYawnMovementHeading,kYawnMovementBlend,kYawnMovementOffsetEffect,
 kYawnSetPhysicalHeading,kYawnPlayerAction,kYawnPlayerActionFrame,
 kYawnHiddenPosition,kYawnResetEuler,kYawnQueryFlags,kYawnTargetActorArea,
 kYawnRouteTarget,kYawnPathForward,kYawnPathTurn // Last two are reserved trace IDs; corrections run directly.
};
// Source5d7830: independent head-motion21/22/23 controller, including
// its delayed cue51, forced-completion gates and shared random draws.
// HeadAssign(a=clip,b=0,c=0) and HeadFinished address source motion slot2,
// after the two body slots. VoiceCue(a=cue) preserves sound/RNG ordering.
class YawnReactionHost;
bool advanceYawnHeadMotion(YawnControlState &state,float units,CampaignRandom &random,YawnReactionHost &host);
// Source5d5070: movement cues37..41 and forced cue42, not body contact.
bool advanceYawnMovementVoice(YawnControlState &state,uint kind,uint period,float units,CampaignRandom &random,YawnReactionHost &host);
// Source5d3db0/680ff0/499110. Turns toward path at the prior turnSpeed,
// gated by local forward speed>0.8; height does not affect X/Z heading.
bool steerYawnTowardsPath(YawnControlState &state,float units);
// Complete source5d7410: once-per-update acceleration/decay and lateral sway.
// Modes1/2/3 are decay, window-gated lunge and window-gated boost; all other
// values select ordinary pursuit. ActorArea(a=150) tests CURRENT actor root,
// unlike AttackPlayerArea's player-centered query. No scene result inferred.
bool advanceYawnTargetVelocity(YawnControlState &state,uint mode,float units,CampaignRandom &random,YawnReactionHost &host);
// Complete source5d6940 target decision. RouteTarget(a/b/c=float XYZ bits)
// owns4f09f0 for slot0, writes path and observes temporary head-root position.
// Route resource and actor-profile queries stay caller-owned. A missing graph
// is -1; zero still performs the original head read. Segment uses the actor's
// source11c0 profile; failure is distinct from an unobstructed ray.
class YawnPathQueries {
public:
 virtual ~YawnPathQueries() {}
 virtual int waypointCount()=0;
 virtual bool waypoint(uint index,Math::Vector3d &point)=0;
 virtual bool segment(const Math::Vector3d &from,const Math::Vector3d &to,bool &hit,Math::Vector3d &normal)=0;
 virtual float physicalHeading()=0;
};
// Complete source5d6730/5d71e0, including waypoint order and angle tie rules.
// On query refusal the owned path is restored; issued callbacks cannot undo.
bool correctYawnPathTurn(YawnControlState &state,float requestedHeading,YawnReactionHost &host,YawnPathQueries &queries);
bool correctYawnPathForward(YawnControlState &state,YawnReactionHost &host,YawnPathQueries &queries);
bool selectYawnTarget(YawnControlState &state,CampaignRandom &random,YawnReactionHost &host,YawnPathQueries &queries);
class YawnReactionHost {
public:
 virtual ~YawnReactionHost() {}
 virtual bool playerPresent()=0;
 virtual bool effectsSuppressed()=0;
 // Original bounded relative heading in [-pi,pi], from current transforms.
 virtual float playerHeading(const YawnControlState &state)=0;
 virtual Math::Vector3d bonePoint(uint bone)=0;
 virtual Math::Vector3d playerPoint()=0;
 virtual int32 playerHealth()=0;
 virtual uint invoke(YawnReactionOperation operation,YawnControlState &state,
  CampaignRandom &random,uint a=0,uint b=0,uint32 c=0,uint d=0)=0;
};
// Complete source5d14c0/5d1670/5d1850/5d1b10 reaction dispatch. The host
// supplies the actor/model/scene boundaries above; this does not spawn Yawn
// or implement his other primary states. Invalid input invokes no boundary.
bool advanceYawnReaction(YawnControlState &state,float units,CampaignRandom &random,YawnReactionHost &host);
// Complete primary1 action2..7/10/11 handlers. Other primary1 states refuse
// without inventing an idle/intro implementation. Contact/latch/special-scene
// callbacks remain required actor-owner operations, not successful defaults.
bool advanceYawnAttack(YawnControlState &state,float units,CampaignRandom &random,YawnReactionHost &host);
// Complete source5cef00 primary1/action1. Heading reads the actor's current
// physical yaw into front.heading (78d2b0), not the filtered front heading.
// Blend(a=motionA,b=motionB,c=truncated start frame,d=truncated blend duration) assigns
// source680f60/487190 with fixed fourth argument1 and bodyControllerWeight.
// Its source return is always0; completion does not change locomotion pairs.
// OffsetEffect(a=side0/1) requests5e0e90 index3, bone10, offset(+/-10,-30,11)
// and trailing0/0/0. These are required model/actor/effect owner boundaries.
bool advanceYawnMovement(YawnControlState &state,float units,CampaignRandom &random,YawnReactionHost &host);
// Complete source5ce920 primary1/action0, including reset phases10/11.
// SetPhysicalHeading(a=float bits) calls78df50; PlayerAction and
// PlayerActionFrame read current player+13d8 and float bits at+13e0.
// These are required actor/player boundaries, not inferred capture defaults.
bool advanceYawnIdle(YawnControlState &state,float units,CampaignRandom &random,YawnReactionHost &host);
// Complete source5d0c20 and5d0ca0 hidden/scripted actions8/9. HiddenPosition
// owns6818c0(position=1e6 in XYZ, mode0); ResetEuler owns78d510(zero).
// QueryFlags(a=0,b=AND mask) owns476120, a=1 owns476160(OR mask), including
// the original collision/child notifications. No successful defaults supplied.
bool advanceYawnStaging(YawnControlState &state,float units,CampaignRandom &random,YawnReactionHost &host);
// Dispatch one already-selected primary1 action0..11. Context, decisions and
// post-dispatch ownership are separate; this does not run the full AI update.
bool advanceYawnPrimary1Action(YawnControlState &state,float units,CampaignRandom &random,YawnReactionHost &host);
// Source5e2a40/5d8760 frame orchestration. These owners are synchronous and
// observe the current state. Dispatch receives the selected primary (0 for
// out-of-range states), and must execute its real handler or refuse.
enum YawnFrameOperation {
 // BaseContext is a reserved trace ID: source681b60 now runs directly.
 kYawnFrameBaseActor,kYawnFrameBaseContext,kYawnFrameBaseVirtual,
 kYawnFrameDamage,kYawnFrameBodyFinalize,kYawnFrameBodyPost,
 kYawnFrameEffectsPost,kYawnFramePoisonCapture
};
class YawnFrameHost : public YawnReactionHost {
public:
 virtual bool frame(YawnFrameOperation op,YawnControlState &state,CampaignRandom &random)=0;
 virtual float actorHeading()=0;
 virtual uint room()=0;
 virtual Math::Vector3d playerBonePoint(uint bone)=0;
 virtual uint playerPrimary()=0;
 virtual bool playerFemale()=0;
 // Joint0 -> player joint0, with source mode10 and mask200. This is distinct
 // from the path probe's live actor11c0 profile and the route's copied one.
 virtual bool visibility(const Math::Vector3d &from,const Math::Vector3d &to,bool &hit)=0;
 virtual bool dispatch(uint primary,YawnControlState &state,float units,CampaignRandom &random)=0;
};
// Complete frame ordering around the supplied actor/damage/primary/effect
// owners. Includes base player distance, target/visibility flags, shared
// timers, and captured-entry-primary postprocessing. Failure is not a clear
// query or a completed handler; callbacks already issued cannot be undone.
bool advanceYawnFrame(YawnControlState &state,float units,CampaignRandom &random,YawnFrameHost &host,YawnPathQueries &queries);
// Source5d7a90's incoming13d8 latch. Missing/dead players leave it pending.
// A live player's accepted hit is cleared before feedback or sex queries.
bool consumeYawnHit(YawnControlState &state,CampaignRandom &random,YawnFrameHost &player,YawnDamageEvents &events,YawnDamageResult &result);
} }
#endif
