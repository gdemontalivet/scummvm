/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/collisionslide.h"
namespace Reevengi { namespace HD {
static float mul(float a,float b) { volatile float v=a*b;return v; }
static float dot(const Math::Vector3d &a,const Math::Vector3d &b) {
	return (mul(a.x(),b.x())+mul(a.y(),b.y()))+mul(a.z(),b.z());
}
static float dotYX(const Math::Vector3d &a,const Math::Vector3d &b) {
	return (mul(a.y(),b.y())+mul(a.x(),b.x()))+mul(a.z(),b.z());
}
static Math::Vector3d scaled(const Math::Vector3d &v,float s) {
	return Math::Vector3d(mul(v.x(),s),mul(v.y(),s),mul(v.z(),s));
}
static Math::Vector3d cross(const Math::Vector3d &a,const Math::Vector3d &b) {
	return Math::Vector3d(mul(a.y(),b.z())-mul(a.z(),b.y()),mul(a.z(),b.x())-mul(a.x(),b.z()),mul(a.x(),b.y())-mul(a.y(),b.x()));
}
static Math::Vector3d unit(const Math::Vector3d &v) {
	const float length=sqrtf(dotYX(v,v));
	return length>=1.1920928955078125e-7f ? scaled(v,1/length):v;
}
static bool finite(float v) { return v>=-1000000 && v<=1000000; }
static bool finite(const Math::Vector3d &v) { return finite(v.x()) && finite(v.y()) && finite(v.z()); }
static bool finite(const CollisionPlane &p) { return finite(p.normal) && finite(p.offset); }
bool collisionPlaneIntersection(const CollisionPlane &a,const CollisionPlane &b,
		Math::Vector3d &point,Math::Vector3d &direction,bool &intersects) {
	if (!finite(a) || !finite(b)) return false;
	if (dot(a.normal,b.normal)>=0.9999998807907104f) { intersects=false;return true; }
	const Math::Vector3d axis=cross(a.normal,b.normal);
	// Original752820 does not divide the point by |cross| squared.
	const Math::Vector3d offset=scaled(b.normal,-a.offset)-scaled(a.normal,-b.offset);
	const Math::Vector3d p=cross(offset,axis),d=unit(axis);
	if (!finite(p) || !finite(d)) return false;
	point=p;direction=d;intersects=true;return true;
}
static void adjust(const CollisionSlideInput &in,CollisionSlideState &s) {
	// Original799710 only corrects a purely vertical downward remainder
	// against a purely vertical upward normal. Preserve its additive form.
	if (s.adjustContact && s.movement.x()==0 && s.movement.y()<0 && s.movement.z()==0 &&
	    in.normal.x()==0 && in.normal.y()>0 && in.normal.z()==0 &&
	    (fabsf(in.adjustmentNormal.x()-in.normal.x())>9.999999747378752e-5f ||
	     fabsf(in.adjustmentNormal.y()-in.normal.y())>9.999999747378752e-5f ||
	     fabsf(in.adjustmentNormal.z()-in.normal.z())>9.999999747378752e-5f))
		s.position=(in.normal+in.adjustmentNormal)+s.position;
}
bool resolveCollisionSlide(const CollisionSlideInput &in,CollisionSlideState &state,byte &result) {
	if (!finite(in.classificationY) || !finite(in.staticStop) || !finite(in.dynamicStop) || !finite(in.turnThreshold) ||
	    !finite(in.start) || !finite(in.target) || !finite(in.beforeMovement) || !finite(in.referenceMovement) ||
	    !finite(in.contactReference) || !finite(in.normal) || !finite(in.adjustmentNormal) || !finite(in.contactPoint) ||
	    !finite(state.position) || !finite(state.movement) || !finite(state.fraction) ||
	    !finite(state.priorPlane) || !finite(state.lastPlane)) return false;
	CollisionSlideState next=state;byte code=0;
	uint32 kind;
	if (!classifyCollisionSurface(in.rules,uint16(in.flags),in.category,Math::Vector3d(0,in.classificationY,0),kind)) return false;
	const bool high=(in.flags&0x80000000U)!=0,special=(in.flags&0x40000000U)!=0;
	const Math::Vector3d original=next.movement;
	const Math::Vector3d up(0,1,0);
	const auto project=[&]() { const float d=dot(in.normal,next.movement);next.movement-=scaled(in.normal,d); };
	const auto horizontal=[&](const Math::Vector3d &v) { return unit(Math::Vector3d(v.x(),0,v.z())); };
	const auto alongPlanes=[&](const CollisionPlane &a,const CollisionPlane &b,float amount,bool useBefore,bool &hit) {
		Math::Vector3d point,direction;
		if (!collisionPlaneIntersection(a,b,point,direction,hit)) return false;
		if (hit) { next.movement=scaled(direction,useBefore ? mul(direction.x(),in.beforeMovement.x())+mul(direction.z(),in.beforeMovement.z()):mul(amount,direction.y()));code=4; }
		return true;
	};
	switch (kind&31) {
	case 1:
		if (next.stopped) { next.movement=Math::Vector3d();break; }
		{
			const Math::Vector3d direction=unit(next.movement);
			if (fabsf(direction.x())>0.0010000000474974513f || direction.y()>1.1920928955078125e-7f || fabsf(direction.z())>0.0010000000474974513f) {
				const float d=mul(in.normal.z(),next.movement.z())+mul(in.normal.x(),next.movement.x());
				next.movement=Math::Vector3d(next.movement.x()-mul(d,in.normal.x()),-mul(d,in.normal.y()),next.movement.z()-mul(d,in.normal.z()));
			} else {
				next.movement=Math::Vector3d();const float stop=in.proxyTransformed && !in.proxyVariant ? in.dynamicStop:in.staticStop;
				code=next.fraction<=stop ? 2:1;
			}
			next.corner=0;
		}
		break;
	case 2:case 8:
		if (!(in.optionC0 && !next.mode)) { adjust(in,next);project();next.corner=0;break; }
		// Source jumps into the wall/slope branch for this owner option.
		// fall through
	case 4:
		{
			const bool slope=!(in.optionC0 && in.worldMode && !next.mode && next.normalChanged) &&
				(!in.optionC4 || (in.optionC5 && !(in.rules.masks[2]&in.category)));
			adjust(in,next);project();
			if (!slope && !special) {
				if (!next.surfaces || (next.surfaces&4)) {
					if (next.movement.y()>0) { const Math::Vector3d axis=cross(up,in.normal);next.movement=scaled(axis,dot(axis,next.movement)); }
				} else {
					CollisionPlane plane;plane.normal=in.normal;plane.offset=-dotYX(in.normal,in.contactReference);bool hit;
					if (!alongPlanes(plane,next.priorPlane,0,true,hit)) return false;
				}
			}
			if (high && (special || fabsf(in.referenceMovement.x())>0.0010000000474974513f || fabsf(in.referenceMovement.z())>0.0010000000474974513f)) {
				const Math::Vector3d movement=horizontal(next.movement),reference=horizontal(in.referenceMovement),initial=horizontal(original);
				const float angles[]={mul(reference.x(),movement.x())+mul(reference.z(),movement.z()),mul(initial.z(),movement.z())+mul(initial.x(),movement.x())};
				const byte corner=next.corner;const CollisionPlane old=next.lastPlane;
				next.corner=1;next.lastPlane.normal=in.normal;next.lastPlane.offset=-dotYX(in.normal,in.contactReference);
				for (uint i=0;i<2;++i) if (angles[i]<in.turnThreshold) {
					if (!special && next.surfaces==1) next.stopped=true;
					const float amount=in.target.y()-in.start.y();bool hit=false;
					if (corner==1 && next.fraction<0.10000000149011612f) {
						if (!alongPlanes(next.lastPlane,old,amount,false,hit)) return false;
						if (hit) break;
					}
					// Original (normal x up) x normal, not a generic wall
					// tangent or normalized remaining-displacement fallback.
					const Math::Vector3d axis=unit(cross(cross(in.normal,up),in.normal));
					next.movement=scaled(axis,dotYX(axis,scaled(up,amount)));break;
				}
			}
		}
		break;
	case 16:
		adjust(in,next);project();
		if (dotYX(unit(in.referenceMovement),unit(next.movement))<0) { code=1;next.movement=Math::Vector3d(); }
		next.corner=0;break;
	default:break;
	}
	if (((in.flags&0x10000000U) && next.movement.y()<0) || ((kind&31)==4 && in.optionC2)) {
		if ((in.shape!=kSlideSphere && in.shape!=kSlideAxis) || !finite(in.body.start) || !finite(in.body.end) ||
		    !(in.body.radius>=0 && in.body.radius<10000)) return false;
		Math::Vector3d point;
		if (in.shape==kSlideSphere) point=Math::Vector3d(next.position.x()+in.body.start.x(),in.contactPoint.y(),next.position.z()+in.body.start.z());
		else {
			const Math::Vector3d a=next.position+in.body.start,delta=(next.position+in.body.end)-a;
			const float length=sqrtf(dotYX(delta,delta));if (!(length>=1.1920928955078125e-7f)) return false;
			const Math::Vector3d axis=scaled(delta,1/length);
			point=scaled(axis,dotYX(in.contactPoint-a,axis))+a;
		}
		const Math::Vector3d delta=point-in.contactPoint;const float length=sqrtf(dotYX(delta,delta));
		float amount=(in.body.radius-length)+0.009999999776482582f;
		const float before=sqrtf(dotYX(in.beforeMovement,in.beforeMovement));if (!(amount<=before)) amount=before;
		next.movement=scaled(unit(delta),amount);code=0;
	}
	if (!finite(next.position) || !finite(next.movement) || !finite(next.lastPlane)) return false;
	state=next;result=code;return true;
}
} }
