/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_CHAIN_H
#define REEVENGI_HD_CHAIN_H
#include "common/array.h"
#include "common/str.h"
#include "math/matrix4.h"
#include "math/quat.h"
#include "math/vector3d.h"
namespace Reevengi {
namespace HD {
struct PlayerBone;
struct ChainNode {
	byte animationId=255, flags[7]={};
	float radius=0, angleLimit=0, parameters[2]={};
	Math::Matrix4 frame;
};
struct ChainGroup {
	uint first=0, count=0;
	uint32 attributes=0, collisionFilter=0, categories[2]={};
	Math::Vector3d gravity;
	// Original record +0x30..+0x48, retained without guessing solver semantics.
	float parameters[7]={};
};
struct ChainCollision {
	uint32 attributes=0;
	uint boneA=255, boneB=255;
	byte type=0;
	Math::Vector3d offsetA,offsetB;
	float radius=0;
};
struct ChainDefinition {
	uint32 callbackFlags48=0,callbackPriority50=1000; // CTC+8/+12 -> rChain+68/+6C.
	uint32 attributes=0;
	float step=0, gravityScale=1, damping=0, translationForce=1, springScale=1, windScale=1;
	float reflectionScale=1; // Original chain-unit constructor default; not a CTC header field.
	byte iterations[6]={};
	Common::Array<ChainGroup> groups;
	Common::Array<ChainNode> nodes;
	Common::Array<ChainCollision> collisions;
};
// Original rChain loader: CTC version 22, 60/80/96-byte header/group/node.
// CCL version 0x80618: 16-byte header and 64-byte collision records.
// Both decoders preserve the output on failure and ignore reserved padding.
bool decodeChain(const Common::Array<byte> &data, ChainDefinition &definition, Common::String &error);
bool decodeChainCollisions(const Common::Array<byte> &data, Common::Array<ChainCollision> &collisions, Common::String &error);
struct ChainBinding {
	Common::Array<uint> nodes, collisionA, collisionB;
};
// Resource IDs address the MOD animation-ID map, not bone array indices.
bool bindChainSkeleton(const ChainDefinition &definition, const Common::Array<PlayerBone> &bones,
	ChainBinding &binding, Common::String &error);
struct ChainPoint {
	Math::Vector3d position, previous, beforeForces;
	// Source +0x170: rest length of the edge from this node to the next.
	float length=0;
	float windScale=1;
	uint32 contactFlags=0; // Source +0x184; reset by the separate frame-prepare pass.
};
// Original 0x934a80 distance-constraint pass, including source ordering,
// pinning, weighted corrections and previous-position coupling. This does
// not advance forces, run collision passes or apply results to model bones.
bool solveChainStretch(const ChainDefinition &definition, uint group, Common::Array<ChainPoint> &points);
struct ChainForceInput {
	float delta=0, previousDelta=0;
	Math::Vector3d wind;
};
// Source 0x927b00 ordinary world-space force path, including gravity,
// damping, root-motion transfer, constant wind and speed limiting. Animated
// spring targets, external wind queries and reference-frame transfer need
// their separate model/context bindings and are refused here.
bool advanceChainForces(const ChainDefinition &definition, uint group, const ChainForceInput &input,
	Common::Array<ChainPoint> &points);
struct ChainCapsule {
	Math::Vector3d start,end;
	float radius=0;
};
struct ChainContact {
	Math::Vector3d point,normal;
	float separation=0;
	bool hit=false;
};
// Original bone-bound CCL types 0/1. Bone poses and the resulting capsules
// use the same coordinate frame; unbound/foreign-model fallbacks are separate.
bool buildChainCapsules(const ChainDefinition &definition, const ChainBinding &binding,
	const Common::Array<Math::Matrix4> &bones, float scale, Common::Array<ChainCapsule> &capsules);
// Source capsule/sphere narrow phase. True means a valid calculation; hit
// includes touching, and normal points toward the body. Invalid input preserves
// contact. This query does not move the node or change its velocity history.
bool chainCapsuleContact(const ChainCapsule &capsule, const Math::Vector3d &position, float radius, ChainContact &contact);
bool applyChainContact(const ChainDefinition &definition, uint group, uint node,
	const Math::Vector3d &correction, ChainPoint &point);
// Original per-node sphere body pass; segment-node shapes need a separate path.
bool resolveChainBodyContacts(const ChainDefinition &definition, uint group,
	const Common::Array<ChainCapsule> &capsules, Common::Array<ChainPoint> &points);
// Original sphere-node self pass. Adjacent nodes are excluded. Scale is the
// source chain-unit multiplier applied by this pass to resolved node radii.
bool resolveChainSelfContacts(const ChainDefinition &definition, uint group, float scale,
	Common::Array<ChainPoint> &points);
struct ChainFrame {
	Math::Vector3d restDirection;
	Math::Quaternion rotation;
	Math::Matrix4 frame;
	float currentLength=0; // Source +0x174: incoming solved edge length.
};
// Source 0x9378d0 ordinary uniform-scale frame finalization. Transport the
// reference axes along the solved edges; inherit the final edge's axes for
// an ordinary tail, retaining translations. This does not publish model bones.
// The alternate global 0x1000 and nonuniform-scale paths remain separate.
bool finalizeChainFrames(const ChainDefinition &definition, uint group, const Math::Matrix4 &reference,
	bool normalizeReference, const Common::Array<ChainPoint> &points, Common::Array<ChainFrame> &frames);
} // namespace HD
} // namespace Reevengi
#endif
