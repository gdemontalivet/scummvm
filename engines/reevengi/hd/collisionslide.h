/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_COLLISIONSLIDE_H
#define REEVENGI_HD_COLLISIONSLIDE_H
#include "engines/reevengi/hd/collision.h"
namespace Reevengi { namespace HD {
enum CollisionSlideShape { kSlideSphere, kSlideAxis };
// Numeric remainder stage of the original scene resolver (0x7998a0).
// Proxy lookup and transforms are supplied by its owner. These explicit
// resolved values do not imply that the native scene manager exists yet.
struct CollisionSlideInput {
	CollisionSurfaceRules rules;
	uint32 flags=0,category=0x3fffffff;
	float classificationY=0,staticStop=0,dynamicStop=0,turnThreshold=0;
	// Historical proxyVariant name represents scope+49 (stationary byte),
	// NOT scope+18 (the geometry variant used by recovery response flag20).
	bool proxyTransformed=false,proxyVariant=false,worldMode=false;
	// Retain source option offsets until their scene-owner meaning is known.
	bool optionC0=false,optionC2=false,optionC4=false,optionC5=false;
	Math::Vector3d start,target,beforeMovement,referenceMovement,contactReference,normal;
	Math::Vector3d adjustmentNormal,contactPoint;
	// The source branches on sphere type5, otherwise an axis/radius layout.
	// These are native adapter tags, not inferred retail non-sphere type IDs.
	CollisionSlideShape shape=kSlideSphere;
	CollisionCapsule body;
};
struct CollisionSlideState {
	Math::Vector3d position,movement;
	float fraction=1;
	uint32 surfaces=0;
	int mode=0;
	bool normalChanged=false,adjustContact=false,stopped=false;
	byte corner=0;
	CollisionPlane priorPlane,lastPlane;
};
// The source near-same-direction rejection preserves the line outputs.
bool collisionPlaneIntersection(const CollisionPlane &a,const CollisionPlane &b,
	Math::Vector3d &point,Math::Vector3d &direction,bool &intersects);
// Returns calculation validity; result is the source status0/1/2/4. Invalid
// input preserves state/result. Does not sweep, enumerate proxies or integrate
// time. It consumes the original caller's already-selected contact.
bool resolveCollisionSlide(const CollisionSlideInput &input,CollisionSlideState &state,byte &result);
} }
#endif
