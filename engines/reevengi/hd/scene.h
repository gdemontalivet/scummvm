/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_SCENE_H
#define REEVENGI_HD_SCENE_H
#include "engines/reevengi/hd/timeline.h"
#include "engines/reevengi/hd/animation.h"
#include "engines/reevengi/hd/material.h"

namespace Reevengi {
namespace HD {
// Indices into the original descriptor array, never guessed from unit names.
// Unrepresented properties remain in SceneTimeline for their own executors.
struct SceneActorBinding {
	uint unit=0,model=~0U,capModel=~0U,motions=~0U;
};
bool sceneActorBindings(const SceneTimeline &scene,Common::Array<SceneActorBinding> &actors,Common::String &error);
// Compile the original frame-zero AllOff/PartsDisp setup into MOD groups.
// Dynamic part changes and other callbacks are not executed by this helper.
// No controls retains the existing group-zero default; failure preserves groups.
bool sceneActorInitialParts(const SceneTimeline &scene,uint unit,Common::Array<uint> &groups,Common::String &error);
struct SceneActorModelSelection {
	Common::String model,chain,collision;
	bool replace=false,createChain=false;
};
// Original CapModelId setter 0x5357a0. Character/costume are the saved selection
// words, not the unit's name. An existing special-costume chain suppresses that
// branch's repeated model replacement. Does not allocate or execute physics.
SceneActorModelSelection selectSceneActorModel(uint32 capModel,uint32 character,uint32 costume,bool chainPresent);
struct SceneActorModel {
	Common::String resource;
	SceneMesh mesh;
	Common::Array<PlayerBone> bones;
	Common::Array<SceneMaterial> materials;
	Common::Array<SceneTexture> textures;
};
// Load an already resolved MOD from the supplied archive, including its real
// skeleton and albedo dependencies. Failure preserves the previously loaded actor.
bool loadSceneActorModel(Common::SeekableReadStream &file,const ArcIndex &archive,const Common::String &resource,
	SceneActorModel &model,Common::String &error,const Common::Array<uint> *groups=nullptr,bool normalMaps=false);
struct SceneActorRoot {
	Math::Vector3d previousPosition;
	Math::Vector4d previousRotation=Math::Vector4d(0,0,0,1);
};
struct SceneActorTransform {
	Math::Vector3d position,scale=Math::Vector3d(1,1,1),motionScale=Math::Vector3d(1,1,1);
	Math::Vector4d rotation=Math::Vector4d(0,0,0,1);
};
struct ModelJointRows;
// Original 0x802f80 single ordinary, full-weight, unmirrored root path.
// Inputs are already sampled service channels; no loop unrolling, blending,
// absolute-root flags, physics or wall-clock scheduling is supplied here.
// Caller supplies the previous root established by the actual bind phase.
bool applySceneActorRoot(const Math::Vector3d &position,const Math::Vector4d &rotation,
	SceneActorRoot &root,SceneActorTransform &actor);
// Original ordinary 0x7fed20 binding initializes previous roots at the current
// frame, retaining the actor transform. Repeating a mode-zero motion assignment
// therefore suppresses root displacement for that update. Special bind flags
// (zero-origin, retained roots, transitions and loops) are not implemented here.
bool bindSceneActorRoot(const MotionClip &clip,float frame,SceneActorRoot &root);
// Clamp an explicitly authored frame, skin the local skeleton and apply the
// ordinary root path and complete actor quaternion/scale to world vertices.
// Missing channels use original 0xa7a3d0's zero XYZ/identity quaternion defaults.
// Refuses ambiguous service channels; failure publishes no state/pose.
// Optional original joint rows remain in model space, before actor transform.
// An empty clip represents the original null lookup: bind pose, cleared roots.
bool poseSceneActor(const SceneActorModel &model,const MotionClip &clip,float frame,
	SceneActorRoot &root,SceneActorTransform &actor,Common::Array<Math::Vector3d> &vertices,Common::String &error,
	ModelJointRows *jointRows=nullptr,Common::Array<Math::Vector3d> *normals=nullptr,Common::Array<Math::Vector3d> *tangents=nullptr);
} // namespace HD
} // namespace Reevengi
#endif
