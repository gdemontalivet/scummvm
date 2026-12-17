/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINMOTION_H
#define REEVENGI_HD_CABINMOTION_H
#include "cabinassets.h"
#include "cabinchildpresentation.h"
#include "cabintransition.h"
#include "cabinordinarypose.h"
#include "cabinmirror.h"
#include "cabinposecache.h"
#include "engines/reevengi/hd/motionassignment.h"
#include "engines/reevengi/hd/motionbinding.h"
#include "engines/reevengi/hd/motionsignalframe.h"
#include "engines/reevengi/hd/motionsignalinterval.h"
#include "common/ptr.h"
#include "engines/reevengi/hd/sourceworld.h"
namespace Reevengi { namespace HD {
struct CabinMotionPose {
 uint64 epoch=0;
 Math::Matrix4 actorWorld;
 Common::Array<Math::Matrix4> modelJoints,worldJoints;
 Common::Array<Math::Vector3d> modelVertices,modelNormals,worldVertices,worldNormals;
};
// Temporary aliases of the SAME actor's common571E20/571EA0 fields.
// Query/spatial and controller owners are supplied by its live native actor.
struct CabinActorMovieFields {
 uint32 queryFF4=0,spatialFlags10=0,movie1540=0,parameter1500=0;
 uint32 primary1430=0,action1434=0,phase1438=0,parameter143C=0;
 bool spatialKnown=false,spatialBound=false;
};
struct CabinMotionRuntime {
 bool bound=false,frameOpen=false;
 int child=-1; //-1 mainLisa;0..4 retain five separate actual LMT owners.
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
 Common::Array<CabinPreviousPartPoint> previousParts; //Actual15B8/15C4 registration order.
 Common::SharedPtr<CabinMirrorModel> mirrorModel; //Raw original MOD inverse binds, immutable.
 MotionRootResult rootResult;
 byte animationMap[256];
 Common::Array<byte> jointFlags90; //Loader7F89E4 initializes0; real joint events retain overrides.
 uint64 updateEpoch=0,maintenanceEpoch=0,snapshotEpoch=0,sampledEpoch=0,transitionEpoch=0,worldEpoch=0,clockEpoch=0;
 uint64 clockSteps=0,cacheRevision=0,snapshotCacheRevision=0;
 //Immutable after publication; copying runtime state does not copy mesh data.
 //previous is an anchor-only history (world joints/root, no old vertex skin);
 //actual5E2550 registered positions are owned separately in previousParts.
 Common::SharedPtr<CabinMotionPose> published,previous,pendingModel;
 CabinMotionRuntime(){memset(animationMap,255,sizeof(animationMap));}
};
struct CabinMotionWorldPlacement {
 bool sourceWorldBound=false;
 uint64 sampledEpoch=0;
 Math::Matrix4 world;
};
// Convenience for isolated unparented resource previews only; requires near
// unit quaternion and invertible scale. Native actor/child placement instead
// MUST use sourceLocalMatrix78DFE0/sourceModelWorld7F41D0 and the exact full
// affine overload below. This helper never composes or normalizes a parent.
bool cabinActorWorldMatrix(const SceneActorTransform &,Math::Matrix4 &,Common::String &error);
bool initializeCabinMotionRuntime(const CabinAssets &,int child,const SceneActorTransform &,
 CabinMotionRuntime &,Common::String &error);
// Exact initial affine owner/epoch0, after original local/world composition.
// Does not reconstruct, normalize or compose actor/parent transforms.
bool initializeCabinMotionRuntimeWithWorld(const CabinAssets &,int child,const SceneActorTransform &,
 const CabinMotionWorldPlacement &,CabinMotionRuntime &,Common::String &error);
// Canonical raw78DFE0/7F41D0 output, whose producer has completed the supplied
// sampling epoch. These overloads transpose all16 row-vector source words exactly;
// the source host retains parent selection, local/world order and cache writes.
bool initializeCabinMotionRuntimeWithSourceWorld(const CabinAssets &,int child,const SceneActorTransform &,
 const SourceActorWorldState &,uint64 producerEpoch,CabinMotionRuntime &,Common::String &error);
bool publishCabinMotionSourceWorld(CabinMotionRuntime &,const SourceActorWorldState &,uint64 producerEpoch,Common::String &error);
// Placement/body publication from the existing sampled locals; no maintenance,
// root sampling, clock or previous-pose snapshot is performed.
bool reposeCabinMotionSourceWorld(const CabinAssets &,CabinMotionRuntime &,const SourceActorWorldState &,Common::String &error);
// Bind parsed original MOD rows and validate physical/animation/mirror IDs
// against this actual model. Required before reaching a mirrored motion.
bool bindCabinMotionMirrorModel(const CabinAssets &,CabinMotionRuntime &,const CabinMirrorModel &,Common::String &error);
// Source5E22E0 registration starts atZERO. Main5B3FB0 registers1,8,13,26;
// actual host registration is required; duplicate selectors remain distinct.
bool appendCabinMotionPartSelector(CabinMotionRuntime &,uint32 selector,Common::String &error);
Math::Vector3d cabinMotionPreviousPartPoint(const CabinMotionRuntime &,uint32 selector);
// Source body bridge for admitted681070 physical-node translation only.
bool translateCabinMotionCurrentJointCache(CabinMotionRuntime &,const Math::Vector3d &,Common::String &error);
bool assignCabinMotion(const CabinAssets &,CabinMotionRuntime &,uint motion,uint start,uint32 flags,float blend,Common::String &error);
bool scriptCabinActorMotion571E20(const CabinAssets &,CabinMotionRuntime &,CabinActorMovieFields &,uint motion,uint start,uint32 flags,uint32 blend,Common::String &error);
bool endCabinActorMovie571EA0(CabinActorMovieFields &,Common::String &error);
bool blendCabinMotion(const CabinAssets &,CabinMotionRuntime &,uint first,uint second,uint start,uint32 flags,float duration,byte weight,Common::String &error);
//487290 and487D50 are separate operations and NEVER advance model time.
bool queryCabinMotionCompletion(CabinMotionRuntime &,uint &result,Common::String &error);
bool publishCabinMotionControllerFrame(CabinMotionRuntime &,Common::String &error);
// Explicit source phase ordering. Every phase conserves runtime on refusal;
// new epochs require prior world publication to finish. Source order is
//sample locals→8000E0→7FDC00 captured blend→world hierarchy. No hidden tick.
bool beginCabinMotionFrame(CabinMotionRuntime &,float units,Common::String &error);
bool maintainCabinMotionFrame(const CabinAssets &,CabinMotionRuntime &,Common::String &error);
bool snapshotCabinMotionPrevious(CabinMotionRuntime &,Common::String &error);
//Bounded5E2E60/94: previous-point PREFIX,then681C20->7FDEF0 sampling
//and8000E0. The raw snapshot helper above is only the prefix. Leg20,
//local actor matrix,transitions and WORLD belong to later callbacks.
bool advanceCabinMotionRegistered94(const CabinAssets &,CabinMotionRuntime &,Common::String &error);
bool sampleCabinMotionModel(const CabinAssets &,CabinMotionRuntime &,Common::String &error);
bool publishCabinMotionWorld(CabinMotionRuntime &,const CabinMotionWorldPlacement &,Common::String &error);
bool advanceCabinMotionClock(const CabinAssets &,CabinMotionRuntime &,Common::String &error);
bool blendCabinMotionTransitions(const CabinAssets &,CabinMotionRuntime &,Common::String &error);
//7F6020 animation-ID namespace; current/previous publications remain separate.
//For previous=true, epoch is the current capture/snapshot epoch;
//previous->epoch identifies the underlying model publication; a body-cache
//translation may be newer. snapshotCacheRevision records that exact cache
//revision separately from snapshotEpoch (the capture/model-update epoch).
bool cabinMotionWorldJoint(const CabinMotionRuntime &,bool previous,int32 animationId,uint64 epoch,
 Math::Matrix4 &,bool &rootFallback,Common::String &error);
bool cabinMotionParentFrame(const CabinMotionRuntime &,uint64 epoch,CabinParentPoseFrame &,Common::String &error);
} }
#endif
