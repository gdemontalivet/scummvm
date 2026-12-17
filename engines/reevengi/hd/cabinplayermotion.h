/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OPENRE_STAGED_CABINPLAYERMOTION_H
#define OPENRE_STAGED_CABINPLAYERMOTION_H
#include "cabinplayerassets.h"
#include "cabinchildpresentation.h"
#include "cabintransition.h"
#include "cabinordinarypose.h"
#include "cabinmirror.h"
#include "engines/reevengi/hd/motionassignment.h"
#include "engines/reevengi/hd/motionbinding.h"
#include "engines/reevengi/hd/motionsignalframe.h"
#include "engines/reevengi/hd/motionsignalinterval.h"
#include "common/ptr.h"
#include "engines/reevengi/hd/sourceworld.h"
namespace Reevengi { namespace HD {
struct CabinPlayerMotionPose {
 uint64 epoch=0;
 Math::Matrix4 actorWorld;
 Common::Array<Math::Matrix4> modelJoints,worldJoints;
 Common::Array<Math::Vector3d> modelVertices,modelNormals,worldVertices,worldNormals;
};
struct CabinPlayerMotionRuntime {
 bool bound=false,frameOpen=false;
 uint character=0,weaponResource=0; //Actual immutable player/current-bank identity.
 uint modelChannelCount=2,auxiliaryLanesPerChannel=4;
 MotionControllerState controller;
 MotionControllerModel model; //Capacity3; ONLY first2 are active.
 MotionRefreshState refresh;
 MotionAssignmentState assignment[2];
 MotionSignalState signals;
 MotionSignalFrameState signalFrame;
 MotionSignalIntervals intervals;
 SceneActorTransform actor;
 Common::SharedPtr<CabinParentPoseFrame> currentWorldCache;
 Common::SharedPtr<CabinMirrorModel> mirrorModel; //Raw original MOD inverse binds, immutable.
 MotionRootResult rootResult;
 byte animationMap[256];
 Common::Array<byte> jointFlags90; //Loader7F89E4 initializes0; real joint events retain overrides.
 uint64 updateEpoch=0,maintenanceEpoch=0,snapshotEpoch=0,sampledEpoch=0,transitionEpoch=0,worldEpoch=0,clockEpoch=0;
 uint64 clockSteps=0;
 //Immutable after publication; copying runtime state does not copy mesh data.
 Common::SharedPtr<CabinPlayerMotionPose> published,previous,pendingModel;
 CabinPlayerMotionRuntime(){memset(animationMap,255,sizeof(animationMap));}
};
struct CabinPlayerMotionWorldPlacement {
 bool sourceWorldBound=false;
 uint64 sampledEpoch=0;
 Math::Matrix4 world;
};
// Convenience for isolated unparented resource previews only; requires near
// unit quaternion and invertible scale. Native actor/child placement instead
// MUST use sourceLocalMatrix78DFE0/sourceModelWorld7F41D0 and the exact full
// affine overload below. This helper never composes or normalizes a parent.
bool cabinPlayerActorWorldMatrix(const SceneActorTransform &,Math::Matrix4 &,Common::String &error);
bool initializeCabinPlayerMotionRuntime(const CabinPlayerAssets &,const SceneActorTransform &,
 CabinPlayerMotionRuntime &,Common::String &error);
// Exact initial affine owner/epoch0, after original local/world composition.
// Does not reconstruct, normalize or compose actor/parent transforms.
bool initializeCabinPlayerMotionRuntimeWithWorld(const CabinPlayerAssets &,const SceneActorTransform &,
 const CabinPlayerMotionWorldPlacement &,CabinPlayerMotionRuntime &,Common::String &error);
// Canonical raw78DFE0/7F41D0 output, whose producer has completed the supplied
// sampling epoch. These overloads transpose all16 row-vector source words exactly;
// the source host retains parent selection, local/world order and cache writes.
bool initializeCabinPlayerMotionRuntimeWithSourceWorld(const CabinPlayerAssets &,const SceneActorTransform &,
 const SourceActorWorldState &,uint64 producerEpoch,CabinPlayerMotionRuntime &,Common::String &error);
bool publishCabinPlayerMotionSourceWorld(CabinPlayerMotionRuntime &,const SourceActorWorldState &,uint64 producerEpoch,Common::String &error);
// Bind parsed original MOD rows and validate physical/animation/mirror IDs
// against this actual model. Required before reaching a mirrored motion.
bool bindCabinPlayerMotionMirrorModel(const CabinPlayerAssets &,CabinPlayerMotionRuntime &,const CabinMirrorModel &,Common::String &error);
// Source control fields only. No HP/poison/inventory authority is exposed.
struct CabinPlayerScriptFields {
 uint32 busy13D8=0,queryFF4=0,parameter1500=0,movie1540=0;
 // Real476160 bound spatial-owner state (actor FF8); caller must bind it.
 bool querySpatialBindingKnown=false,querySpatialBound=false; uint32 querySpatialFlags10=0;
 uint32 primary1430=1,action1434=0,phase1438=0,parameter143C=0;
 uint32 motionSource15EC=0,motionSource15F0=0,motionSource15F4=0;
};
// Complete6A4FE0 field/common-helper semantics; does NOT call an invented
// capture-manager cleanup or change the active motion/equipped weapon bank.
bool beginCabinPlayerScript6A4FE0(CabinPlayerScriptFields &,Common::String &error);
bool cabinPlayerScriptStance6A55D0(const CabinPlayerScriptFields &);
// Complete571E20 model/controller portion: retires real channel1 first,
// assigns via680FB0, then query40/movie1540/controller4. No model-clock tick.
bool scriptCabinPlayerMotion571E20(const CabinPlayerAssets &,CabinPlayerMotionRuntime &,
 CabinPlayerScriptFields &,uint motion,uint start,uint32 flags,uint32 blend,Common::String &error);
// Underlying487370 float-duration API; source680FB0 converts its UINT32
// fourth argument to this float. Do not reinterpret source uint bits as float.
bool assignCabinPlayerMotion(const CabinPlayerAssets &,CabinPlayerMotionRuntime &,uint motion,uint start,uint32 flags,float blend,Common::String &error);
bool blendCabinPlayerMotion(const CabinPlayerAssets &,CabinPlayerMotionRuntime &,uint first,uint second,uint start,uint32 flags,float duration,byte weight,Common::String &error);
//487290 and487D50 are separate operations and NEVER advance model time.
bool queryCabinPlayerMotionCompletion(CabinPlayerMotionRuntime &,uint &result,Common::String &error);
bool publishCabinPlayerMotionControllerFrame(CabinPlayerMotionRuntime &,Common::String &error);
// Explicit source phase ordering. Every phase conserves runtime on refusal;
// new epochs require prior world publication to finish. Source order is
//sample locals→8000E0→7FDC00 captured blend→world hierarchy. No hidden tick.
bool beginCabinPlayerMotionFrame(CabinPlayerMotionRuntime &,float units,Common::String &error);
bool maintainCabinPlayerMotionFrame(const CabinPlayerAssets &,CabinPlayerMotionRuntime &,Common::String &error);
bool snapshotCabinPlayerMotionPrevious(CabinPlayerMotionRuntime &,Common::String &error);
bool sampleCabinPlayerMotionModel(const CabinPlayerAssets &,CabinPlayerMotionRuntime &,Common::String &error);
bool publishCabinPlayerMotionWorld(CabinPlayerMotionRuntime &,const CabinPlayerMotionWorldPlacement &,Common::String &error);
bool advanceCabinPlayerMotionClock(const CabinPlayerAssets &,CabinPlayerMotionRuntime &,Common::String &error);
bool blendCabinPlayerMotionTransitions(const CabinPlayerAssets &,CabinPlayerMotionRuntime &,Common::String &error);
//7F6020 animation-ID namespace; current/previous publications remain separate.
//For previous=true, epoch is the current capture/snapshot epoch;
//previous->epoch records the older actual world publication being preserved.
bool cabinPlayerMotionWorldJoint(const CabinPlayerMotionRuntime &,bool previous,int32 animationId,uint64 epoch,
 Math::Matrix4 &,bool &rootFallback,Common::String &error);
bool cabinPlayerMotionParentFrame(const CabinPlayerMotionRuntime &,uint64 epoch,CabinParentPoseFrame &,Common::String &error);
} }
#endif
