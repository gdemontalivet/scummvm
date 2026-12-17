/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinlegik.h"
#include <cmath>
#include <cstring>
namespace Reevengi { namespace HD {
static float sourceLegProduct(float a, float b) {
	const float value = a * b;
	// x86 SSE invalid arithmetic produces the negative indefinite qNaN;
	// ARM produces a positive default qNaN. Preserve source bits for 0*INF.
	if (std::isnan(value) && !std::isnan(a) && !std::isnan(b)) {
		const std::uint32_t indefinite = 0xffc00000;
		float result;
		std::memcpy(&result, &indefinite, sizeof(result));
		return result;
	}
	return value;
}
bool cabinLegWeight7C35D0(CabinLegWeight &s, float globalUnits) {
	bool detach = false;
	if (s.hasTimeOwner && (s.timeOwnerFlags & 7) != 1 &&
	    (s.timeOwnerFlags & 7) != 2) {
		detach = true;
		s.hasTimeOwner = false;
	}
	if (s.snap) s.current = s.target;
	else {
		const float units = s.hasTimeOwner ? s.timeOwnerUnits : globalUnits;
		if (s.target <= s.current) {
			if (s.current <= s.target) return detach;
			s.current = s.current - units * s.rate;
			if (!(s.target < s.current)) s.current = s.target;
		} else {
			s.current = units * s.rate + s.current;
			if (!(s.current < s.target)) s.current = s.target;
		}
	}
	return detach;
}
void cabinLegEnabled6800E0(CabinLegWeights &s, std::uint8_t enabled,
	std::uint32_t mask) {
	s.disableMask = enabled == 1 ? (~mask & s.disableMask) :
		(s.disableMask | mask);
	for (int i = 0; i != 2; ++i) s.legs[i].enabled = (s.disableMask & 3) == 0;
}
void cabinLegWeights680050(CabinLegWeights &s, float globalUnits,
	bool (&detachRequired)[2]) {
	for (int i = 0; i != 2; ++i) {
		s.legs[i].nodeUnits = s.units;
		detachRequired[i] = cabinLegWeight7C35D0(s.legs[i], globalUnits);
	}
}
CabinLegGroundQuery cabinLegGroundQuery67FBA0(const CabinLegGroundState &s,
	const CabinLegPoint &p) {
	CabinLegGroundQuery q;
	q.upper.x = q.lower.x = p.x;
	q.upper.z = q.lower.z = p.z;
	q.upper.y = s.scale * s.upper + p.y;
	q.lower.y = p.y - s.lower * s.scale;
	return q;
}
int cabinLegGround67FBA0(CabinLegGroundState &s, CabinLegPoint &p,
	CabinLegGroundHit &hit) {
	s.distance = s.lower * s.scale;
	s.queryOutcome = hit.outcome;
	const float heel = s.scale * s.heelOffset;
	const float height = s.scale * s.height;
	if (!hit.outcome) {
		float distance = (p.y - heel) - s.groundLevel;
		s.distance = distance;
		if (distance < 0) s.distance = distance = 0;
		if (s.adaptDistance && !s.explicitTarget && s.hasAdaptHistory) {
			float relative = (p.y - heel) - s.actorY;
			if (relative <= 0) relative = 0;
			if (s.lower <= distance) distance = s.previousAdaptLevel;
			p.y = distance + relative + heel;
		}
		if (s.distance <= height) {
			s.queryOutcome = 1;
			hit.normal.x = s.rememberedNormal.x;
			hit.normal.y = s.rememberedNormal.y;
			hit.normal.z = s.rememberedNormal.z;
			hit.point.x = p.x;
			hit.point.y = s.groundLevel;
			hit.point.z = p.z;
			if (std::isnan(s.distance) == (s.distance == 0)) return 2;
			p.y = heel + hit.point.y;
			return 1;
		}
		return 0;
	}
	if (!s.adaptDistance || s.explicitTarget) {
		s.distance = (p.y - heel) - hit.point.y;
		if (s.distance < 0) s.distance = 0;
	} else {
		float relative = (p.y - heel) - s.actorY;
		s.distance = relative;
		if (relative < 0) s.distance = relative = 0;
		p.y = relative + hit.point.y + heel;
		s.previousAdaptLevel = hit.point.y;
		s.hasAdaptHistory = true;
	}
	if (height < s.distance) return 0;
	if (hit.materialAvailable && !(hit.materialFlags & 0x40)) {
		const float inverseLength = 1.0f / std::sqrt(hit.normal.x * hit.normal.x +
			hit.normal.y * hit.normal.y + hit.normal.z * hit.normal.z);
		s.rememberedNormal.x = sourceLegProduct(hit.normal.x, inverseLength);
		s.rememberedNormal.y = sourceLegProduct(hit.normal.y, inverseLength);
		s.rememberedNormal.z = sourceLegProduct(inverseLength, hit.normal.z);
	} else {
		s.rememberedNormal.x = 0;
		s.rememberedNormal.y = 1;
		s.rememberedNormal.z = 0;
	}
	s.rememberedNormal.w = 0;
	if (std::isnan(s.distance) == (s.distance == 0)) return 2;
	p.y = heel + hit.point.y;
	return 1;
}
bool runCabinLegGround67FBA0(CabinLegGroundState &s, CabinLegPoint &p,
	CabinLegGroundHit &hit, CabinLegGroundOwner *owner, int &result) {
	if (!owner) return false;
	CabinLegGroundHit nextHit = hit;
	if (!owner->query(cabinLegGroundQuery67FBA0(s, p), nextHit)) return false;
	CabinLegGroundState next = s;
	CabinLegPoint nextPoint = p;
	const int nextResult = cabinLegGround67FBA0(next, nextPoint, nextHit);
	s = next;
	p = nextPoint;
	hit = nextHit;
	result = nextResult;
	return true;
}
} }
