/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OPENRE_STAGED_SOURCEWORLD_H
#define OPENRE_STAGED_SOURCEWORLD_H
#include "cabinchildpresentation.h"
namespace Reevengi { namespace HD {
// Explicit fields, not a native image of the original pointer-bearing actor.
struct SourceActorWorldState {
 uint32 parentToken=0; int32 parentSelector=-1; uint32 orderAndFlags=0x30004;
 float position[4]={}, quaternion[4]={0,0,0,1}, scale[4]={1,1,1,0};
 CabinSourceWorldMatrix local, world;
 uint32 modelFlags108=0;
 // Original contiguous cache 180..1EB: sphere4, OBB16, half-extents4,
 // duplicate sphere center3. Original 1EC and all other bytes are untouched.
 float boundsCache[27]={};
};
class SourceParentMatrixOwner {
public:
 virtual ~SourceParentMatrixOwner(){}
 // Actual parent virtual50. A read-only query of a completed real hierarchy;
 // never advances a clock, fabricates a joint, or substitutes skinning rows.
 virtual bool matrix50(int32 animationSelector,CabinSourceWorldMatrix &matrix,Common::String &error)=0;
};
struct SourceWorldParent {
 uint32 token=0,flags0c=0; bool worldAndHierarchyComplete=false; uint64 epoch=0;
 CabinSourceWorldMatrix root; SourceParentMatrixOwner *matrixOwner=nullptr;
};
struct SourceModelBounds {
 float sphere[4]={},minimum[3]={},maximum[3]={}; // Source F0+B0/C0/D0.
};
// Optional adapter to the separately staged real parent-pose lookup.
class CabinPoseWorldMatrixOwner:public SourceParentMatrixOwner {
public:
 CabinPoseWorldMatrixOwner(const CabinParentPoseFrame &f,uint64 e):frame(f),epoch(e){}
 bool matrix50(int32 selector,CabinSourceWorldMatrix &matrix,Common::String &error)override;
private: const CabinParentPoseFrame &frame; uint64 epoch;
};
// Original 78DFE0: quaternion/position -> actor-local70..AF. Ignores positionW,
// quaternion normalization, scale, parent, caches, flags and all model clocks.
bool sourceLocalMatrix78DFE0(SourceActorWorldState &state,Common::String &error);
// Original 78E180: consumes already-built local70..AF; writes worldB0..EF,
// and clears parentToken ONLY when absent or source flags0C low3 are not1/2.
// Valid parents require this native producer epoch. Negative selector reads
// root directly (no virtual50); nonnegative selector calls the required owner.
// Original high16 order flags 0/1/2 handling applies only to valid attachments.
bool sourceWorldMatrix78E180(SourceActorWorldState &state,const SourceWorldParent *parent,uint64 expectedEpoch,Common::String &error);
// Original model cache7F3DD0; null F0 means legal no-op. Signed maximum local
// scale controls sphere radius, not abs(scale) and not a guessed parent scale.
bool sourceModelBounds7F3DD0(SourceActorWorldState &state,const SourceModelBounds *model,Common::String &error);
// Whole7F41D0 wrapper: compose, flags108 C0/100 numeric identity predicates,
// then actual7F3DD0 cache writes. No hierarchy publication or clock ownership.
// All native refusals preserve state. Matrix callbacks must be read-only.
bool sourceModelWorld7F41D0(SourceActorWorldState &state,const SourceWorldParent *parent,uint64 expectedEpoch,const SourceModelBounds *model,Common::String &error);
} }
#endif
