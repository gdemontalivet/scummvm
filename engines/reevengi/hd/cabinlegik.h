/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINLEGIK_H
#define REEVENGI_HD_CABINLEGIK_H
#include <cstdint>
namespace Reevengi { namespace HD {
// Bounded original leaves. These do NOT replace the registered 8F17D0 pose
// evaluator or its model hierarchy dispatch. No native scene admission follows
// from successful weight/ground evaluation alone.
struct CabinLegPoint {
	float x, y, z, w;
	CabinLegPoint(float x_ = 0, float y_ = 0, float z_ = 0, float w_ = 0) :
		x(x_), y(y_), z(z_), w(w_) {}
};
struct CabinLegWeight {
	float current = 1, rate = 0.02f, target = 1;
	bool snap = false, enabled = true, hasTimeOwner = false;
	std::uint32_t timeOwnerFlags = 0;
	float timeOwnerUnits = 1, nodeUnits = 1;
};
struct CabinLegWeights {
	std::uint32_t disableMask = 0;
	float units = 1;
	CabinLegWeight legs[2];
};
// Returns the virtual60 detach requirement before clearing an invalid time
// owner. A host MUST apply that graph mutation; this leaf does not own pointers.
bool cabinLegWeight7C35D0(CabinLegWeight &, float globalUnits);
void cabinLegEnabled6800E0(CabinLegWeights &, std::uint8_t enabled,
	std::uint32_t mask);
void cabinLegWeights680050(CabinLegWeights &, float globalUnits,
	bool (&detachRequired)[2]);

struct CabinLegGroundState {
	float scale = 1;                 // 340, from gathered root scale
	float heelOffset = 11, height = 0; // B40/B44, actual em0a resource values
	float upper = 30, lower = 11;    // B4C/B50
	float groundLevel = -100000000;  // B74
	CabinLegPoint rememberedNormal; // B60..6C, caller owns ctor/resource binding
	float distance = 0;              // B70
	bool adaptDistance = false;     // B49
	bool hasAdaptHistory = false;   // D54
	bool explicitTarget = false;    // D55
	float previousAdaptLevel = 0;   // D50
	float actorY = 0;               // time owner54 +44
	int queryOutcome = 0;           // D0
};
struct CabinLegGroundQuery {
	CabinLegPoint upper, lower;
	// Actual680140 resource binding copies791DF0(1,8000,1,1) intoC30.
	std::uint32_t groupMask = 1, triangleMask = 0x8000, bucketMask = 1;
	std::uint32_t options = 15;
	// Source constructor 8F0F20 ->791A10, retained in argument order.
	std::uint32_t filters[10] = {
		0x7fffffff, 0x3fffffff, 0, 0, 10, 0, 1, 1, 0, 1
	};
};
struct CabinLegGroundHit {
	int outcome = 0;
	CabinLegPoint normal, point;    // original result+60/+70 (W retained)
	// Resolved via original metadata branch (resource triangle, direct34/40,
	// legacy18, or legacy availability). Missing metadata yields global UP.
	bool materialAvailable = false;
	std::uint32_t materialFlags = 0;
};
CabinLegGroundQuery cabinLegGroundQuery67FBA0(const CabinLegGroundState &,
	const CabinLegPoint &desired);
// Full arithmetic/branch leaf after the actual typed-line query and material
// resolution. Result is source 0(no correction),1(target set),2(no snap).
// Do not substitute synthetic hits or a fixed floor height for a missing owner.
int cabinLegGround67FBA0(CabinLegGroundState &, CabinLegPoint &desired,
	CabinLegGroundHit &);
class CabinLegGroundOwner {
public:
	virtual ~CabinLegGroundOwner() {}
	// Must perform original-compatible line collision/filter AND actual
	// material lookup. false means missing/failed owner, never a clear ray.
	virtual bool query(const CabinLegGroundQuery &, CabinLegGroundHit &) = 0;
};
// Transactional native boundary: unbound/failed geometry cannot change state.
bool runCabinLegGround67FBA0(CabinLegGroundState &, CabinLegPoint &,
	CabinLegGroundHit &, CabinLegGroundOwner *, int &result);
} }
#endif
