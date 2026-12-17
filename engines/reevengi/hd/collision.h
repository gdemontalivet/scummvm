/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_COLLISION_H
#define REEVENGI_HD_COLLISION_H
#include "math/vector3d.h"
namespace Reevengi {
namespace HD {
struct SceneTriangle;
// Original 0x79ace0 attribute predicate. Bit30 makes either operand an
// exclusion list; bit31 is outside the category field.
bool collisionAttributeMatches(uint32 query, uint32 surface);
struct TriangleDistance {
	Math::Vector3d point,normal;
	float distance=0;
};
struct SphereTriangleContact {
	Math::Vector3d point,normal;
	float separation=0;
	bool hit=false;
};
// Original 0x719900/0x6fdbf0 static triangle distance, including source region
// selection and near-zero fallback. Normal points from triangle toward query.
// Nonfinite/degenerate input preserves output.
bool pointTriangleDistance(const Math::Vector3d triangle[3], const Math::Vector3d &position, TriangleDistance &distance);
// Original 0x719790 static contact. Point lies on the sphere, normal points
// toward the triangle and hit uses the source strict 0.001 separation margin.
// A valid miss publishes contact too. This is not a swept room collision query.
bool sphereTriangleContact(const Math::Vector3d triangle[3], const Math::Vector3d &position,
	float radius, SphereTriangleContact &contact);
struct CollisionPlane {
	Math::Vector3d normal;
	float offset=0; // Plane equation: dot(normal,position)+offset=0.
};
struct SphereSweepContact {
	Math::Vector3d point,normal;
	float separation=0,travel=0;
	bool hit=false;
};
// Original 0x7437f0 sphere/plane sweep and initial-overlap helper 0x716180.
// The caller supplies the original plane coefficients (normally unit normal).
// Travel is distance along movement, not a fraction; misses can publish an
// intersection outside the interval. Parallel misses publish zero contact.
// True means valid calculation; contact.hit is the collision result. Invalid
// input preserves the previous contact.
// This infinite-plane primitive does not clip contact to a triangle or room.
bool sweepSpherePlane(const CollisionPlane &plane, const Math::Vector3d &position, float radius,
	const Math::Vector3d &movement, SphereSweepContact &contact);
// Original 0x73b1a0 finite segment/sphere intersection, including segments
// starting inside the sphere. True means valid calculation; hit receives the
// intersection result. A miss preserves contact, as the original does (even
// its old contact.hit field). Invalid/zero-length input preserves both outputs.
bool sweepSegmentSphere(const Math::Vector3d &start, const Math::Vector3d &end,
	const Math::Vector3d &center, float radius, SphereSweepContact &contact, bool &hit);
struct SegmentDistance {
	float squared=0,alongA=0,alongB=0;
};
// Original 0x6febe0 finite segment distance used by capsule sweep/contact.
// Parameters measure distance along normalized segments, not fractions.
// Degenerate/nonfinite/excessive inputs preserve output.
bool segmentDistance(const Math::Vector3d &startA, const Math::Vector3d &endA,
	const Math::Vector3d &startB, const Math::Vector3d &endB, SegmentDistance &distance);
struct CollisionCapsule {
	Math::Vector3d start,end;
	float radius=0;
};
// Original 0x739500 primary contact path, including initial overlap, cylindrical
// side and endpoint spheres. True means valid; hit receives the source return.
// Some miss branches preserve contact, others publish a missed endpoint test.
bool sweepSegmentCapsule(const Math::Vector3d &start, const Math::Vector3d &end,
	const CollisionCapsule &capsule, SphereSweepContact &contact, bool &hit);
// Original 0x743e60 finite triangle sweep. Bits 0/1/2 enable AB/BC/CA edge
// capsules; disabled edges retain the original seam-distance check. True means
// valid; hit receives the function's return separately from stored contact.hit.
// The scene wrapper's front-side filtering and contact ordering are separate.
bool sweepSphereTriangle(const Math::Vector3d triangle[3], const Math::Vector3d &normal,
	const Math::Vector3d &position, float radius, const Math::Vector3d &movement,
	byte edgeMask, SphereSweepContact &contact, bool &hit);
// Original 0xa563a0 SBC edge-byte selection: zero or bit 1 enables the edge.
// Preserve the raw bytes separately; other bits are not assumed unused.
byte collisionEdgeMask(const SceneTriangle &triangle);
// Original 0xa438e0 per-triangle scene wrapper: plane-side/velocity filtering,
// static/moving selection, source normal and SBC edge flags. True means valid;
// hit receives the original return. Contact/normalChanged retain the original
// branch's publication behavior. This does not order a room's candidate hits.
bool querySphereTriangle(const Math::Vector3d vertices[3], const SceneTriangle &triangle,
	const Math::Vector3d &position, float radius, const Math::Vector3d &movement,
	SphereSweepContact &contact, bool &hit, bool &normalChanged);
struct SpherePairContact {
	SphereSweepContact contact;
	Math::Vector3d vertices[3]; // Selected triangle, published only on a hit.
	float side=0;
	uint selected=~0U; // 0/1 within the supplied pair; misses may select a face.
	bool normalChanged=false;
};
// Original a43a80 recovery pair query. Seam indices address six vertices in
// face0/face1 order, rather than the ordinary triangle's edge-enable bytes.
// A valid miss retains the source's partial contact/side/face publication;
// invalid input preserves result and hit. The return in hit is distinct from
// contact.hit, including the source stationary separation acceptance rule.
bool querySphereTrianglePair(const Math::Vector3d vertices[6],const SceneTriangle triangles[2],
	const byte seam[3],const Math::Vector3d &position,float radius,const Math::Vector3d &movement,
	SpherePairContact &result,bool &hit);
// Original scene-manager +0x38..0x4c rules. Thresholds and masks must come from
// the calling scene context; zero initialization does not infer retail defaults.
struct CollisionSurfaceRules {
	float upperY=0,middleY=0,lowerY=0;
	uint32 masks[3]={};
};
// Original 0x79df00 classification, including mask priority and mode-specific
// normal thresholds. The normal is outward, unlike the inward contact normal.
bool classifyCollisionSurface(const CollisionSurfaceRules &rules, uint16 mode,
	uint32 category, const Math::Vector3d &outwardNormal, uint32 &classification);
struct CollisionSweepSelection {
	// Folds store the raw selected normal. acceptCollisionSweep expects its
	// prior-normal input converted to world space by the enclosing query.
	Math::Vector3d outwardNormal;
	float fraction=1,separation=3.4028234663852886e+38f;
	uint32 category=0x3fffffff;
	bool normalChanged=false;
};
// Original 0x79daa0/0x79dbe0 moving-candidate acceptance. Uses the two source
// category/normal classifications only for fractions within 0.001. Static
// penetration blocks moving candidates. This neither changes the selection
// nor enumerates/filters room proxies. Transformed prior normals must have
// been published in world space by the caller. Invalid input preserves accept.
bool acceptCollisionSweep(const CollisionSurfaceRules &rules, uint16 mode,
	const CollisionSweepSelection &previous, float fraction, uint32 category,
	const Math::Vector3d &inwardNormal, const Math::Vector3d &faceNormal,
	float tolerance, bool &accept);
struct CollisionTriangleSelection {
	CollisionSweepSelection sweep;
	SphereSweepContact contact; // Static separation includes the source 0.001 margin.
	CollisionPlane plane;
	// Original205 accepted-contact marker survives a4ef60 reset. The current
	// query's hit byte1f8 is contact.hit and is cleared by that reset.
	bool hit=false,backSide=false;
};
// Numeric selection/publication of original 0xa563a0 for world-space SBC
// triangles. Fold candidates in the caller's traversal order. Retains the
// source static-contact priority and separation margin; misses preserve state.
// Does not enumerate/filter proxies, transform dynamic meshes or slide motion.
// True means valid; accepted receives whether this triangle replaced state.
bool accumulateSphereTriangle(const Math::Vector3d vertices[3], const SceneTriangle &triangle,
	const Math::Vector3d &position, float radius, const Math::Vector3d &movement,
	const CollisionSurfaceRules &rules, uint16 mode, float tolerance, bool frontOnly,
	CollisionTriangleSelection &state, bool &accepted);
// Original a56b50 paired-face recovery fold. The reported plane retains the
// FIRST face's normal even when the selected contact belongs to face1.
bool accumulateSpherePair(const Math::Vector3d vertices[6],const SceneTriangle triangles[2],
	const byte seam[3],const Math::Vector3d &position,float radius,const Math::Vector3d &movement,
	const CollisionSurfaceRules &rules,uint16 mode,float tolerance,bool frontOnly,
	CollisionTriangleSelection &state,uint &selected,bool &accepted);
} // namespace HD
} // namespace Reevengi
#endif
