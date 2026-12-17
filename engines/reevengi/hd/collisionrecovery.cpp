/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/collisionrecovery.h"
namespace Reevengi { namespace HD {
static bool finite(float value) { return value>=-1000000 && value<=1000000; }
static bool finite(const Math::Vector3d &v) { return finite(v.x()) && finite(v.y()) && finite(v.z()); }
static float product(float a,float b) { volatile float v=a*b;return v; }
static Math::Vector3d scale(const Math::Vector3d &v,float amount) {
	return Math::Vector3d(product(v.x(),amount),product(v.y(),amount),product(v.z(),amount));
}
static Math::Vector3d rotate(const CollisionRecoveryContact &c,const Math::Vector3d &v) {
	return (scale(c.basis[1],v.y())+scale(c.basis[0],v.x()))+scale(c.basis[2],v.z());
}
static bool validBox(const CollisionBox &b) {
	if (!finite(b.minimum) || !finite(b.maximum)) return false;
	for (uint axis=0;axis<3;++axis) if (b.minimum.getData()[axis]>b.maximum.getData()[axis]) return false;
	return true;
}
bool collisionRecoveryBounds(const CollisionMotionShape &shape,const Math::Vector3d &previous,
		const Math::Vector3d &movement,CollisionBox &bounds) {
	if ((shape.type!=5 && shape.type!=6 && shape.type!=7) || !finite(previous) || !finite(movement) ||
	    !finite(shape.first) || !finite(shape.second) || !(shape.radius>=0 && shape.radius<10000)) return false;
	CollisionBox next;
	const auto first=previous+shape.first,second=previous+shape.second;
	for (uint axis=0;axis<3;++axis) {
		const float a=first.getData()[axis],b=second.getData()[axis],m=movement.getData()[axis];
		float low,high;
		if (shape.type==5) {
			low=MIN(a-shape.radius,(a+m)-shape.radius);
			high=MAX(shape.radius+a,(a+m)+shape.radius);
		} else if (shape.type==6) {
			low=MIN(MIN(a,b)-shape.radius,MIN(m+a,m+b)-shape.radius);
			high=MAX(MAX(a,b)+shape.radius,MAX(m+a,m+b)+shape.radius);
		} else {
			if (a>b) return false;
			low=MIN(a,m+a);high=MAX(b,m+b);
		}
		next.minimum.getData()[axis]=low;next.maximum.getData()[axis]=high;
	}
	if (!validBox(next)) return false;
	bounds=next;return true;
}
bool resolveCollisionRecoveryContact(const CollisionSurfaceRules &rules,
		const Math::Vector3d &previous,const Math::Vector3d &movement,
		const CollisionRecoveryContact &contact,bool report,CollisionRecoveryState &state) {
	if (!finite(previous) || !finite(movement) || !finite(state.position)) return false;
	CollisionRecoveryState next=state;next.flags=0;
	if (!contact.hit) { state=next;return true; }
	if (!finite(contact.point) || !finite(contact.normal) || !finite(contact.plane.normal) ||
	    !finite(contact.plane.offset) || (!finite(contact.separation) && !(contact.travel!=0 && contact.separation==3.4028234663852886e+38f)) ||
	    !finite(contact.travel) || !finite(contact.fraction)) return false;
	if (contact.transformed) {
		if (!finite(contact.translation)) return false;
		for (const auto &column:contact.basis) if (!finite(column)) return false;
	}
	const auto normal=contact.transformed ? rotate(contact,contact.normal):contact.normal;
	const auto planeNormal=contact.transformed ? rotate(contact,contact.plane.normal):contact.plane.normal;
	if (contact.travel!=0) next.position=(scale(movement,contact.fraction)+previous)+scale(normal,0.10000000149011612f);
	else next.position=scale(normal,-(contact.separation-0.10000000149011612f))+previous;
	if (!classifyCollisionSurface(rules,0,contact.category,planeNormal,next.flags)) return false;
	if (contact.dynamic) next.flags|=0x20;
	if (report) {
		next.reported=true;next.normal=normal;next.plane.normal=planeNormal;
		next.point=contact.transformed ? rotate(contact,contact.point)+contact.translation:contact.point;
		next.plane.offset=contact.transformed ? -((product(planeNormal.y(),next.point.y())+product(planeNormal.x(),next.point.x()))+product(planeNormal.z(),next.point.z())):contact.plane.offset;
		next.travel=contact.travel;next.penetration=-contact.separation;
		if (!finite(next.point) || !finite(next.plane.offset)) return false;
	}
	if (!finite(next.position)) return false;
	state=next;return true;
}
} }
