/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/collision.h"
#include "engines/reevengi/hd/geometry.h"
#include <cmath>
namespace Reevengi {
namespace HD {
bool collisionAttributeMatches(uint32 query,uint32 surface) {
	const bool overlap=(query & surface & 0x3fffffffU)!=0;
	return ((query ^ surface) & 0x40000000U) ? !overlap : overlap;
}
static float collisionProduct(float a,float b) { volatile float value=a*b; return value; }
static bool collisionFloat(float value) { return value>=-1000000 && value<=1000000; }
static bool collisionVector(const Math::Vector3d &value) {
	return collisionFloat(value.x()) && collisionFloat(value.y()) && collisionFloat(value.z());
}
static float collisionDot(const Math::Vector3d &a,const Math::Vector3d &b) {
	return (collisionProduct(a.y(),b.y())+collisionProduct(a.x(),b.x()))+collisionProduct(a.z(),b.z());
}
static Math::Vector3d collisionScaled(const Math::Vector3d &v,float scale) {
	return Math::Vector3d(collisionProduct(v.x(),scale),collisionProduct(v.y(),scale),collisionProduct(v.z(),scale));
}
static Math::Vector3d collisionCross(const Math::Vector3d &a,const Math::Vector3d &b) {
	return Math::Vector3d(collisionProduct(a.y(),b.z())-collisionProduct(a.z(),b.y()),
		collisionProduct(a.z(),b.x())-collisionProduct(a.x(),b.z()),collisionProduct(a.x(),b.y())-collisionProduct(a.y(),b.x()));
}
static uint triangleRegion(const Math::Vector3d triangle[3],const Math::Vector3d &position) {
	const Math::Vector3d ab=triangle[1]-triangle[0],ac=triangle[2]-triangle[0],ap=position-triangle[0];
	const float a=collisionDot(ab,ab),b=collisionDot(ac,ab),c=collisionDot(ac,ac);
	const float d=collisionDot(ap,ab),e=collisionDot(ap,ac);
	const float s=collisionProduct(e,a)-collisionProduct(d,b),t=collisionProduct(d,c)-collisionProduct(e,b);
	if (collisionProduct(c,a)-collisionProduct(b,b)<s+t) {
		if (t<0) return 6;
		return s<0 ? 5 : 4;
	}
	if (t<0) return s<0 ? 3 : 2;
	return s<0 ? 1 : 0;
}
bool pointTriangleDistance(const Math::Vector3d triangle[3],const Math::Vector3d &position,TriangleDistance &distance) {
	if (!triangle || !collisionVector(position)) return false;
	for (uint n=0;n<3;++n) if (!collisionVector(triangle[n])) return false;
	const Math::Vector3d ab=triangle[1]-triangle[0],ac=triangle[2]-triangle[0];
	Math::Vector3d normal=collisionCross(ab,ac);
	const float normalLength=sqrtf(collisionDot(normal,normal));
	if (!(normalLength>=1.1920928955078125e-7f)) return false;
	normal=collisionScaled(normal,1/normalLength);
	TriangleDistance next; next.normal=normal;
	const uint region=triangleRegion(triangle,position);
	if (!region) {
		const float signedDistance=collisionDot(position,normal)-collisionDot(triangle[0],normal);
		next.distance=fabsf(signedDistance);
		if (next.distance<0.0010000000474974513f) { next.point=position; next.distance=0; }
		else {
			next.point=position-collisionScaled(normal,signedDistance);
			if (signedDistance<0) next.normal=normal*-1;
		}
	} else {
		float squared;
		if (region==1 || region==2 || region==4) {
			const uint start=region==1 ? 0 : region==2 ? 2 : 1,end=region==1 ? 1 : region==2 ? 0 : 2;
			const Math::Vector3d edge=triangle[end]-triangle[start],relative=position-triangle[start];
			const float edgeSquared=collisionDot(edge,edge); if (!(edgeSquared>0)) return false;
			const Math::Vector3d unit=collisionScaled(edge,1/sqrtf(edgeSquared));
			float projection=collisionDot(unit,relative),length=collisionDot(unit,edge);
			if (projection>length) projection=length;
			if (projection<=0) projection=0;
			const Math::Vector3d residual=relative-collisionScaled(unit,projection);
			squared=collisionDot(residual,residual);
			next.point=triangle[start]+collisionScaled(unit,projection);
		} else {
			next.point=triangle[region==3 ? 0 : region==5 ? 1 : 2];
			const Math::Vector3d relative=position-next.point; squared=collisionDot(relative,relative);
		}
		if (squared<0.0010000000474974513f) next.distance=0;
		else {
			const Math::Vector3d relative=position-next.point;
			next.distance=sqrtf(squared);
			const float inverse=1/sqrtf(collisionDot(relative,relative));
			next.normal=collisionScaled(relative,inverse);
		}
	}
	if (!collisionVector(next.point) || !collisionVector(next.normal) || !collisionFloat(next.distance)) return false;
	distance=next; return true;
}
bool sphereTriangleContact(const Math::Vector3d triangle[3],const Math::Vector3d &position,float radius,SphereTriangleContact &contact) {
	if (!(radius>=0 && radius<10000)) return false;
	TriangleDistance distance; if (!pointTriangleDistance(triangle,position,distance)) return false;
	SphereTriangleContact next; next.normal=distance.normal*-1;
	next.point=collisionScaled(next.normal,radius)+position;
	next.separation=distance.distance-radius; next.hit=next.separation<0.0010000000474974513f;
	if (!collisionVector(next.point) || !collisionFloat(next.separation)) return false;
	contact=next; return true;
}
bool sweepSpherePlane(const CollisionPlane &plane,const Math::Vector3d &position,float radius,
	const Math::Vector3d &movement,SphereSweepContact &contact) {
	if (!collisionVector(plane.normal) || !collisionFloat(plane.offset) || !collisionVector(position) ||
	    !collisionVector(movement) || !(radius>=0 && radius<10000) ||
	    !(collisionDot(plane.normal,plane.normal)>1.1920928955078125e-7f)) return false;
	SphereSweepContact next;
	const Math::Vector3d &normal=plane.normal;
	const float initial=collisionDot(position,normal)+plane.offset;
	if (fabsf(initial)<radius) {
		next.hit=true;
		if (initial<=0) {
			next.point=collisionScaled(normal,radius)+position; next.normal=normal;
			next.separation=-radius-initial;
		} else {
			next.point=position-collisionScaled(normal,radius); next.normal=normal*-1;
			next.separation=initial-radius;
		}
	} else {
		// Unlike the static helper, this branch uses X/Y/Z summation.
		const float projection=(collisionProduct(movement.x(),normal.x())+collisionProduct(movement.y(),normal.y()))+collisionProduct(movement.z(),normal.z());
		if (fabsf(projection)>=9.999999747378752e-5f) {
			const float signedDistance=((collisionProduct(normal.x(),position.x())+collisionProduct(normal.y(),position.y()))+collisionProduct(normal.z(),position.z()))+plane.offset;
			float fraction;
			if (signedDistance<0) {
				const Math::Vector3d inward=normal*-1;
				fraction=(signedDistance+radius)/collisionDot(movement,inward);
				next.point=collisionScaled(movement,fraction)+position+collisionScaled(normal,radius); next.normal=normal;
			} else {
				fraction=collisionProduct(signedDistance-radius,-1/projection);
				next.point=(collisionScaled(movement,fraction)+position)-collisionScaled(normal,radius); next.normal=normal*-1;
			}
			next.hit=fraction>=0 && fraction<=1;
			const float squared=(collisionProduct(movement.x(),movement.x())+collisionProduct(movement.y(),movement.y()))+collisionProduct(movement.z(),movement.z());
			next.travel=collisionProduct(sqrtf(squared),fraction);
		}
	}
	// An infinite-plane miss can extrapolate far beyond the bounded input
	// coordinates, especially for a near-parallel sweep. Those finite derived
	// values are valid source results; rejecting them aborts the room query.
	if (!std::isfinite(next.point.x()) || !std::isfinite(next.point.y()) || !std::isfinite(next.point.z()) ||
	    !collisionVector(next.normal) || !std::isfinite(next.separation) || !std::isfinite(next.travel)) return false;
	contact=next; return true;
}
bool sweepSegmentSphere(const Math::Vector3d &start,const Math::Vector3d &end,const Math::Vector3d &center,
	float radius,SphereSweepContact &contact,bool &hit) {
	if (!collisionVector(start) || !collisionVector(end) || !collisionVector(center) || !(radius>=0 && radius<10000)) return false;
	const Math::Vector3d delta=end-start;
	const float length=sqrtf(collisionDot(delta,delta));
	if (!(length>=1.1920928955078125e-7f && length<=1000000)) return false;
	const Math::Vector3d unit=collisionScaled(delta,1/length),relative=start-center;
	const float squaredRadius=collisionProduct(radius,radius);
	const bool inside=collisionDot(relative,relative)<=squaredRadius;
	SphereSweepContact next;
	if (inside && collisionDot(end-center,end-center)<=squaredRadius) {
		next.point=end; next.normal=unit; next.travel=length;
		next.separation=sqrtf(collisionDot(end-center,end-center))-radius;
	} else {
		const Math::Vector3d origin=inside ? end : start,direction=inside ? unit*-1 : unit;
		const Math::Vector3d offset=center-origin;
		const float projection=collisionDot(offset,direction);
		const Math::Vector3d residual=offset-collisionScaled(direction,projection);
		// The line-distance helper returns an X/Y/Z squared sum.
		const float squared=(collisionProduct(residual.x(),residual.x())+collisionProduct(residual.y(),residual.y()))+collisionProduct(residual.z(),residual.z());
		if (!(projection>=0 && squared<=squaredRadius)) { hit=false; return true; }
		const float remaining=squaredRadius-squared;
		const float half=remaining>9.999999747378752e-5f ? sqrtf(remaining) : 0;
		const float distance=projection-half;
		if (distance>length) { hit=false; return true; }
		// Keep the two products separate; factoring out direction changes
		// the source contact's single-precision rounding.
		next.point=(collisionScaled(direction,projection)+origin)-collisionScaled(direction,half);
		next.travel=inside ? length-distance : distance;
		Math::Vector3d normal=next.point-center;
		const float normalLength=sqrtf(collisionDot(normal,normal));
		if (normalLength>=1.1920928955078125e-7f) normal=collisionScaled(normal,1/normalLength);
		next.normal=normal*-1;
	}
	next.hit=true;
	if (!collisionVector(next.point) || !collisionVector(next.normal) || !collisionFloat(next.travel) || !collisionFloat(next.separation)) return false;
	contact=next; hit=true; return true;
}
static float segmentPointDistance(const Math::Vector3d &start,const Math::Vector3d &end,
	const Math::Vector3d &position,float &along) {
	const Math::Vector3d delta=end-start,relative=position-start;
	const Math::Vector3d unit=collisionScaled(delta,1/sqrtf(collisionDot(delta,delta)));
	const float length=collisionDot(unit,delta); along=collisionDot(unit,relative);
	if (along>length) along=length;
	if (along<=0) along=0;
	const Math::Vector3d residual=relative-collisionScaled(unit,along);
	return collisionDot(residual,residual);
}
bool segmentDistance(const Math::Vector3d &startA,const Math::Vector3d &endA,
	const Math::Vector3d &startB,const Math::Vector3d &endB,SegmentDistance &distance) {
	if (!collisionVector(startA) || !collisionVector(endA) || !collisionVector(startB) || !collisionVector(endB)) return false;
	const Math::Vector3d deltaA=endA-startA,deltaB=endB-startB;
	const float squaredA=collisionDot(deltaA,deltaA),squaredB=collisionDot(deltaB,deltaB);
	const float normA=sqrtf(squaredA),normB=sqrtf(squaredB);
	if (!(normA>=1.1920928955078125e-7f && normB>=1.1920928955078125e-7f && normA<=1000000 && normB<=1000000)) return false;
	const Math::Vector3d unitA=collisionScaled(deltaA,1/normA),unitB=collisionScaled(deltaB,1/normB),relative=startA-startB;
	const float lengthA=collisionDot(unitA,deltaA),lengthB=collisionDot(unitB,deltaB),cosine=collisionDot(unitB,unitA);
	const float projectedB=collisionDot(relative,unitB),projectedA=collisionDot(startB-startA,unitA);
	const float determinant=1-collisionProduct(cosine,cosine);
	SegmentDistance next; next.squared=-1;
	if (determinant<=0.0010000000474974513f) {
		const bool reverse=cosine<0;
		const Math::Vector3d low=reverse ? endB : startB,high=reverse ? startB : endB;
		const float a0=collisionDot(unitA,startA),a1=collisionDot(unitA,endA),b0=collisionDot(unitA,low),b1=collisionDot(unitA,high);
		if (a0>=b0 && a0<=b1) {
			next.alongA=0; next.squared=segmentPointDistance(low,high,startA,next.alongB);
		} else if (a1>=b0 && a1<=b1) {
			next.alongA=lengthA; next.squared=segmentPointDistance(low,high,endA,next.alongB);
		} else if (b0>=a0 && b1<=a1) {
			next.alongB=0; next.squared=segmentPointDistance(startA,endA,low,next.alongA);
		} else if (a0<=b1) {
			next.alongA=lengthA; next.alongB=0; next.squared=collisionDot(endA-low,endA-low);
		} else {
			next.alongA=0; next.alongB=lengthB; next.squared=collisionDot(startA-high,startA-high);
		}
		if (reverse) next.alongB=lengthB-next.alongB;
	} else {
		const float inverse=1/determinant;
		next.alongA=collisionProduct(collisionProduct(projectedB,cosine)+projectedA,inverse);
		next.alongB=collisionProduct(collisionProduct(projectedA,cosine)+projectedB,inverse);
		if (next.alongA>lengthA || next.alongA<0) {
			const bool end=next.alongA>lengthA; const Math::Vector3d endpoint=end ? endA : startA;
			next.alongA=end ? lengthA : 0;
			const float fraction=collisionDot(endpoint-startB,deltaB)/squaredB;
			if (fraction>1) {
				next.squared=segmentPointDistance(startA,endA,endB,next.alongA); next.alongB=lengthB;
			} else if (fraction>=0) {
				next.squared=segmentPointDistance(startB,endB,endpoint,next.alongB);
			} else {
				next.squared=segmentPointDistance(startA,endA,startB,next.alongA); next.alongB=0;
			}
		}
		if (next.alongB>lengthB || next.alongB<0) {
			const bool end=next.alongB>lengthB;
			next.squared=segmentPointDistance(startA,endA,end ? endB : startB,next.alongA); next.alongB=end ? lengthB : 0;
		}
	}
	if (next.squared<0) {
		const Math::Vector3d difference=(collisionScaled(unitA,next.alongA)+startA)-(collisionScaled(unitB,next.alongB)+startB);
		next.squared=collisionDot(difference,difference);
	}
	if (!(next.squared>=0 && next.squared<=1e14f) || !collisionFloat(next.alongA) || !collisionFloat(next.alongB)) return false;
	distance=next; return true;
}
bool sweepSegmentCapsule(const Math::Vector3d &start,const Math::Vector3d &end,
	const CollisionCapsule &capsule,SphereSweepContact &contact,bool &hit) {
	if (!collisionVector(start) || !collisionVector(end) || !collisionVector(capsule.start) || !collisionVector(capsule.end) ||
	    !(capsule.radius>=0 && capsule.radius<10000)) return false;
	const Math::Vector3d axis=capsule.end-capsule.start,delta=end-start;
	const float axisSquared=collisionDot(axis,axis);
	if (axisSquared<1.1920928955078125e-7f) return sweepSegmentSphere(start,end,capsule.start,capsule.radius,contact,hit);
	const float length=sqrtf(collisionDot(delta,delta)),axisLength=sqrtf(axisSquared);
	if (!(length>=1.1920928955078125e-7f && length<=1000000 && axisLength<=1000000)) return false;
	const Math::Vector3d direction=collisionScaled(delta,1/length),unit=collisionScaled(axis,1/axisLength);
	const float radius=capsule.radius,radiusSquared=collisionProduct(radius,radius);
	auto publish=[&](const SphereSweepContact &next,bool result) {
		if (!collisionVector(next.point) || !collisionVector(next.normal) || !collisionFloat(next.separation) || !collisionFloat(next.travel)) return false;
		contact=next; hit=result; return true;
	};
	float along;
	if (segmentPointDistance(capsule.start,capsule.end,start,along)<=radiusSquared) {
		SegmentDistance nearest; if (!segmentDistance(capsule.start,capsule.end,start,end,nearest)) return false;
		const Math::Vector3d point=collisionScaled(unit,nearest.alongA)+capsule.start;
		Math::Vector3d outward;
		if (nearest.squared>=0.0010000000474974513f) {
			const Math::Vector3d relative=(collisionScaled(direction,nearest.alongB)+start)-point;
			outward=collisionScaled(relative,1/sqrtf(nearest.squared));
		} else {
			const Math::Vector3d reference=fabsf(unit.x())>0.9990000128746033f ? Math::Vector3d(0,1,0) : Math::Vector3d(1,0,0);
			outward=collisionCross(collisionCross(unit,reference),unit);
			outward=collisionScaled(outward,1/sqrtf(collisionDot(outward,outward)));
		}
		SphereSweepContact next; next.point=collisionScaled(outward,radius)+point; next.normal=outward*-1;
		next.separation=sqrtf(nearest.squared)-radius; next.hit=true;
		return publish(next,true);
	}
	const Math::Vector3d relative=start-capsule.start;
	const float cosine=collisionDot(unit,direction);
	Math::Vector3d endpoint; float trialTravel=0;
	if (fabsf(cosine)<0.9990000128746033f) {
		const float projected=collisionDot(relative,axis),axisMotion=collisionDot(axis,direction);
		const float a=axisSquared-collisionProduct(axisMotion,axisMotion);
		const float b=collisionProduct(collisionDot(relative,direction),axisSquared)-collisionProduct(axisMotion,projected);
		const float c=collisionProduct(collisionDot(relative,relative)-radiusSquared,axisSquared)-collisionProduct(projected,projected);
		const float discriminant=collisionProduct(b,b)-collisionProduct(c,a);
		if (discriminant<0) { hit=false; return true; }
		float travel=-b-sqrtf(discriminant); travel=travel!=0 ? travel/a : 0; trialTravel=travel;
		const Math::Vector3d point=collisionScaled(direction,travel)+start;
		const float projection=collisionDot(point-capsule.start,unit);
		if (projection>0 && projection<axisLength) {
			if (travel<0 || length<travel) { hit=false; return true; }
			Math::Vector3d outward=point-(collisionScaled(unit,projection)+capsule.start);
			const float normalLength=sqrtf(collisionDot(outward,outward));
			if (normalLength>=1.1920928955078125e-7f) outward=collisionScaled(outward,1/normalLength);
			SphereSweepContact next; next.point=point; next.normal=outward*-1; next.travel=travel; next.hit=true;
			return publish(next,true);
		}
		endpoint=projection>0 ? capsule.end : capsule.start;
	} else {
		SegmentDistance nearest; if (!segmentDistance(capsule.start,capsule.end,start,end,nearest)) return false;
		if (radiusSquared<nearest.squared) { hit=false; return true; }
		endpoint=cosine>0 ? capsule.start : capsule.end;
	}
	// Original 0x73e430 ray/sphere path, followed by the capsule's strict
	// endpoint interval checks. A miss retains the trial travel and clears
	// separation/hit, while preserving any unwritten point/normal fields.
	SphereSweepContact next=contact; float travel=trialTravel; bool intersects=false;
	const Math::Vector3d offset=endpoint-start;
	const bool inside=collisionDot(start-endpoint,start-endpoint)<=radiusSquared;
	const float projection=collisionDot(offset,direction);
	const Math::Vector3d residual=offset-collisionScaled(direction,projection);
	const float squared=(collisionProduct(residual.x(),residual.x())+collisionProduct(residual.y(),residual.y()))+collisionProduct(residual.z(),residual.z());
	if ((projection>=0 || inside) && squared<=radiusSquared) {
		const float remaining=radiusSquared-squared;
		float half=remaining>9.999999747378752e-5f ? sqrtf(remaining) : 0;
		if (projection<0 || inside) half=-half;
		next.point=(collisionScaled(direction,projection)+start)-collisionScaled(direction,half);
		Math::Vector3d outward=next.point-endpoint;
		const float normalSquared=(collisionProduct(outward.x(),outward.x())+collisionProduct(outward.y(),outward.y()))+collisionProduct(outward.z(),outward.z());
		const float normalLength=sqrtf(normalSquared);
		if (normalLength>=1.1920928955078125e-7f) outward=collisionScaled(outward,1/normalLength);
		next.normal=outward*-1; travel=projection-half; intersects=true;
	}
	const bool result=intersects && travel>0 && travel<length;
	next.travel=travel; next.separation=0; next.hit=result;
	return publish(next,result);
}
static float trianglePointSquared(const Math::Vector3d triangle[3],const Math::Vector3d &position) {
	const Math::Vector3d ab=triangle[1]-triangle[0],ac=triangle[2]-triangle[0],ap=position-triangle[0];
	const float a=collisionDot(ab,ab),b=collisionDot(ac,ab),c=collisionDot(ac,ac),d=collisionDot(ap,ab),e=collisionDot(ap,ac);
	const float inverse=1/(collisionProduct(c,a)-collisionProduct(b,b));
	const float u=collisionProduct(collisionProduct(d,c)-collisionProduct(e,b),inverse);
	const float v=collisionProduct(collisionProduct(e,a)-collisionProduct(d,b),inverse),w=(1-u)-v;
	const uint region=(w<0 ? 4 : 0)+(u<0 ? 2 : 0)+(v<0 ? 1 : 0);
	if (!region) {
		const Math::Vector3d raw=collisionCross(ac,ab),normal=collisionScaled(raw,1/sqrtf(collisionDot(raw,raw)));
		const float distance=collisionDot(normal,position)-collisionDot(normal,triangle[0]);
		return collisionProduct(distance,distance);
	}
	if (region==1 || region==2 || region==4) {
		const uint start=region==1 ? 0 : region==2 ? 2 : 1,end=region==1 ? 1 : region==2 ? 0 : 2; float along;
		return segmentPointDistance(triangle[start],triangle[end],position,along);
	}
	if (region==3 || region==5 || region==6) {
		const Math::Vector3d relative=position-triangle[region==3 ? 0 : region==5 ? 1 : 2];
		return collisionDot(relative,relative);
	}
	return 0;
}
bool sweepSphereTriangle(const Math::Vector3d triangle[3],const Math::Vector3d &normal,
	const Math::Vector3d &position,float radius,const Math::Vector3d &movement,byte edgeMask,SphereSweepContact &contact,bool &hit) {
	if (!triangle || edgeMask>7 || !collisionVector(position) || !collisionVector(movement) || !(radius>=0 && radius<10000)) return false;
	for (uint n=0;n<3;++n) if (!collisionVector(triangle[n])) return false;
	const Math::Vector3d cross=collisionCross(triangle[1]-triangle[0],triangle[2]-triangle[0]);
	if (!(collisionDot(cross,cross)>=1.1920928955078125e-7f)) return false;
	CollisionPlane plane; plane.normal=normal; plane.offset=-collisionDot(normal,triangle[0]);
	SphereSweepContact next=contact;
	if (!sweepSpherePlane(plane,position,radius,movement,next)) return false;
	bool result=next.hit;
	const uint region=triangleRegion(triangle,next.point);
	if (result && region) {
		const bool inside=trianglePointSquared(triangle,position)-collisionProduct(radius,radius)<=0.0010000000474974513f;
		bool useStatic=inside && next.travel==0;
		if (!inside) {
			if (collisionDot(movement,movement)<1.1920928955078125e-7f) useStatic=true;
			else {
				const uint edge=region==1 || region==3 ? 0 : region==2 || region==6 ? 2 : 1;
				const uint end=edge==2 ? 0 : edge+1;
				if (!(edgeMask&(1<<edge))) {
					float along; result=segmentPointDistance(triangle[edge],triangle[end],next.point,along)<0.0010000000474974513f;
				} else {
					CollisionCapsule capsule; capsule.start=triangle[edge]; capsule.end=triangle[end]; capsule.radius=radius;
					if (!sweepSegmentCapsule(position,position+movement,capsule,next,result)) return false;
					next.point=collisionScaled(next.normal,radius)+next.point;
				}
			}
		}
		if (useStatic) {
			SphereTriangleContact stationary; if (!sphereTriangleContact(triangle,position,radius,stationary)) return false;
			next.point=stationary.point; next.normal=stationary.normal; next.separation=stationary.separation; next.travel=0; next.hit=stationary.hit;
			if (!inside) result=stationary.hit;
		}
	}
	// Preserve the finite extrapolated point/travel of a plane miss here too.
	if (!std::isfinite(next.point.x()) || !std::isfinite(next.point.y()) || !std::isfinite(next.point.z()) ||
	    !collisionVector(next.normal) || !std::isfinite(next.separation) || !std::isfinite(next.travel)) return false;
	contact=next; hit=result; return true;
}
static bool validSurfaceRules(const CollisionSurfaceRules &rules) {
	return collisionFloat(rules.upperY) && collisionFloat(rules.middleY) && collisionFloat(rules.lowerY);
}
bool classifyCollisionSurface(const CollisionSurfaceRules &rules,uint16 mode,uint32 category,
	const Math::Vector3d &outwardNormal,uint32 &classification) {
	if (!validSurfaceRules(rules) || !collisionVector(outwardNormal)) return false;
	if (rules.masks[0]&category) classification=0x81;
	else if (rules.masks[1]&category) classification=0x102;
	else if (rules.masks[2]&category) classification=0x204;
	else {
		const float y=outwardNormal.y();
		const bool aboveUpper=y>rules.upperY,aboveMiddle=y>rules.middleY;
		const bool outside=y<=0 ? y<rules.lowerY : y>rules.middleY;
		switch (mode) {
		case 0: classification=aboveUpper ? 1 : aboveMiddle ? 2 : outside ? 8 : 4; break;
		case 1: classification=aboveUpper || aboveMiddle ? 1 : outside ? 8 : 4; break;
		case 2: classification=aboveUpper || aboveMiddle ? 2 : outside ? 8 : 4; break;
		case 3: classification=aboveUpper || aboveMiddle || !outside ? 4 : 8; break;
		case 4: classification=0x10; break;
		case 5: classification=aboveUpper ? 1 : aboveMiddle || !outside ? 4 : 8; break;
		default: classification=2; break;
		}
	}
	return true;
}
bool acceptCollisionSweep(const CollisionSurfaceRules &rules,uint16 mode,
	const CollisionSweepSelection &previous,float fraction,uint32 category,
	const Math::Vector3d &inwardNormal,const Math::Vector3d &faceNormal,float tolerance,bool &accept) {
	if (!validSurfaceRules(rules) || !collisionVector(previous.outwardNormal) || !collisionVector(inwardNormal) ||
		!collisionVector(faceNormal) || (previous.fraction!=3.4028234663852886e+38f && !collisionFloat(previous.fraction)) || !collisionFloat(fraction) ||
		!collisionFloat(tolerance) || (previous.separation!=3.4028234663852886e+38f && !collisionFloat(previous.separation))) return false;
	bool result=false;
	if (fraction!=0 && previous.separation==3.4028234663852886e+38f) {
		const float difference=fraction<=previous.fraction ? previous.fraction-fraction : fraction-previous.fraction;
		uint comparison=0;
		if (difference<=0.0010000000474974513f) {
			uint32 oldKind,newKind;
			classifyCollisionSurface(rules,mode,previous.category,previous.outwardNormal,oldKind);
			classifyCollisionSurface(rules,mode,category,collisionScaled(inwardNormal,-1),newKind);
			comparison=(newKind&1) ? ((oldKind&1) ? 0 : 2) : ((oldKind&1) ? 1 : 0);
		}
		if (fraction<=previous.fraction) result=comparison!=1;
		else if (comparison==2) result=true;
		else if (comparison!=1 && previous.normalChanged && inwardNormal.x()==-faceNormal.x() &&
			inwardNormal.y()==-faceNormal.y() && inwardNormal.z()==-faceNormal.z() && difference<=tolerance) result=true;
	}
	accept=result;
	return true;
}
byte collisionEdgeMask(const SceneTriangle &triangle) {
	byte mask=0;
	for (uint edge=0;edge<3;++edge) if (!triangle.collisionEdges[edge] || (triangle.collisionEdges[edge]&2)) mask|=1<<edge;
	return mask;
}
bool accumulateSphereTriangle(const Math::Vector3d vertices[3],const SceneTriangle &triangle,
	const Math::Vector3d &position,float radius,const Math::Vector3d &movement,
	const CollisionSurfaceRules &rules,uint16 mode,float tolerance,bool frontOnly,
	CollisionTriangleSelection &state,bool &accepted) {
	bool unused;
	if (!acceptCollisionSweep(rules,mode,state.sweep,0,triangle.collisionFlags,Math::Vector3d(),triangle.surfaceNormal,tolerance,unused)) return false;
	SphereSweepContact contact; contact.separation=3.4028234663852886e+38f;
	bool hit=false,changed=false;
	if (!querySphereTriangle(vertices,triangle,position,radius,movement,contact,hit,changed)) return false;
	if (!hit) { accepted=false; return true; }
	CollisionTriangleSelection next=state;
	if (contact.travel!=0) {
		const float length=sqrtf((collisionProduct(movement.x(),movement.x())+collisionProduct(movement.y(),movement.y()))+collisionProduct(movement.z(),movement.z()));
		if (!(length>0)) return false;
		const float fraction=contact.travel/length;
		if (!acceptCollisionSweep(rules,mode,state.sweep,fraction,triangle.collisionFlags,contact.normal,triangle.surfaceNormal,tolerance,hit)) return false;
		if (!hit) { accepted=false; return true; }
		next.sweep.fraction=fraction;
		// Moving contacts retain the previous overlap/back-side fields.
		const Math::Vector3d &n=triangle.surfaceNormal,&v=vertices[0];
		next.plane.offset=-((collisionProduct(v.x(),n.x())+collisionProduct(v.y(),n.y()))+collisionProduct(v.z(),n.z()));
	} else {
		next.plane.offset=-collisionDot(vertices[0],triangle.surfaceNormal);
		const float side=collisionDot(triangle.surfaceNormal,position)+next.plane.offset;
		if ((frontOnly && side<0) || (!(state.backSide && side>0) && !(contact.separation<state.sweep.separation))) { accepted=false; return true; }
		next.sweep.fraction=0;
		contact.separation-=0.0010000000474974513f;
		next.sweep.separation=contact.separation;
		next.backSide=side<=0;
	}
	next.contact=contact;
	next.plane.normal=triangle.surfaceNormal;
	next.sweep.outwardNormal=collisionScaled(contact.normal,-1);
	next.sweep.normalChanged=changed;
	next.sweep.category=triangle.collisionFlags;
	next.hit=true;
	state=next; accepted=true;
	return true;
}
bool querySphereTriangle(const Math::Vector3d vertices[3],const SceneTriangle &triangle,
	const Math::Vector3d &position,float radius,const Math::Vector3d &movement,SphereSweepContact &contact,bool &hit,bool &normalChanged) {
	if (!vertices || !collisionVector(position) || !collisionVector(movement) || !collisionVector(triangle.surfaceNormal) ||
	    !(radius>=0 && radius<10000) || !(collisionDot(triangle.surfaceNormal,triangle.surfaceNormal)>1.1920928955078125e-7f)) return false;
	for (uint n=0;n<3;++n) if (!collisionVector(vertices[n])) return false;
	const Math::Vector3d cross=collisionCross(vertices[1]-vertices[0],vertices[2]-vertices[0]);
	if (!(collisionDot(cross,cross)>=1.1920928955078125e-7f)) return false;
	const Math::Vector3d &normal=triangle.surfaceNormal;
	const float side=collisionDot(normal,position)-collisionDot(normal,vertices[0]);
	SphereSweepContact next=contact; bool result=false;
	if (-radius<=side) {
		const float squared=(collisionProduct(movement.x(),movement.x())+collisionProduct(movement.y(),movement.y()))+collisionProduct(movement.z(),movement.z());
		if (squared>=0.0010000000474974513f) {
			if (collisionDot(movement,normal)<=0 && !sweepSphereTriangle(vertices,normal,position,radius,movement,collisionEdgeMask(triangle),next,result)) return false;
		} else {
			SphereTriangleContact stationary;
			if (!sphereTriangleContact(vertices,position,radius,stationary)) return false;
			if (stationary.hit) {
				next.point=stationary.point; next.normal=stationary.normal; next.separation=stationary.separation; next.travel=0; next.hit=true; result=true;
			}
		}
	}
	if (result) {
		const Math::Vector3d sum=normal+next.normal;
		const float squared=(collisionProduct(sum.x(),sum.x())+collisionProduct(sum.y(),sum.y()))+collisionProduct(sum.z(),sum.z());
		normalChanged=squared>=1.1920928955078125e-7f;
	}
	contact=next; hit=result; return true;
}
bool querySphereTrianglePair(const Math::Vector3d vertices[6],const SceneTriangle triangles[2],
		const byte seam[3],const Math::Vector3d &position,float radius,const Math::Vector3d &movement,
		SpherePairContact &result,bool &hit) {
	if (!vertices || !triangles || !seam || !collisionVector(position) || !collisionVector(movement) || !(radius>=0 && radius<10000)) return false;
	for (uint i=0;i<6;++i) if (!collisionVector(vertices[i])) return false;
	for (uint i=0;i<3;++i) if (seam[i]>=6) return false;
	for (uint i=0;i<2;++i) {
		const auto cross=collisionCross(vertices[i*3+1]-vertices[i*3],vertices[i*3+2]-vertices[i*3]);
		if (!(collisionDot(cross,cross)>=1.1920928955078125e-7f) || !collisionVector(triangles[i].surfaceNormal)) return false;
	}
	const auto &normal=triangles[0].surfaceNormal;
	if (!(collisionDot(normal,normal)>1.1920928955078125e-7f)) return false;
	const float squared=(collisionProduct(movement.x(),movement.x())+collisionProduct(movement.y(),movement.y()))+collisionProduct(movement.z(),movement.z());
	const float length=sqrtf(squared);
	const auto direction=length>=1.1920928955078125e-7f ? collisionScaled(movement,1/length):movement;
	const bool moving=squared>=0.0010000000474974513f;
	const float heading=(collisionProduct(direction.x(),normal.x())+collisionProduct(direction.y(),normal.y()))+collisionProduct(direction.z(),normal.z());
	const float offset=-collisionDot(vertices[0],normal),side=collisionDot(position,normal)+offset;
	if ((moving && heading>0) || side<-radius) { hit=false;return true; }
	SpherePairContact next=result;next.side=side;bool found=false;
	Math::Vector3d seamTriangle[3];for (uint i=0;i<3;++i) seamTriangle[i]=vertices[seam[i]];
	if (!moving) {
		const auto projected=position-collisionScaled(normal,side);
		const uint region=triangleRegion(seamTriangle,projected);next.selected=region==1 ? 1:0;
		SphereTriangleContact stationary;
		if (!sphereTriangleContact(vertices+next.selected*3,position,radius,stationary)) return false;
		next.contact.point=stationary.point;next.contact.normal=stationary.normal;next.contact.separation=stationary.separation;
		next.contact.travel=0;next.contact.hit=stationary.hit;
		// The original compares the already radius-subtracted separation to
		// radius again and ignores the primitive's boolean return here.
		found=stationary.separation<=radius;
		if (found) next.normalChanged=region!=0;
	} else {
		CollisionPlane plane;plane.normal=normal;plane.offset=offset;
		if (!sweepSpherePlane(plane,position,radius,movement,next.contact)) return false;
		found=next.contact.hit;
		if (found) {
			next.selected=triangleRegion(seamTriangle,next.contact.point)==1 ? 1:0;
			const auto *triangle=vertices+next.selected*3;
			const uint region=triangleRegion(triangle,next.contact.point);
			if (!region) next.normalChanged=false;
			else {
				const uint edge=region==1 || region==3 ? 0:region==2 || region==6 ? 2:1,end=edge==2 ? 0:edge+1;
				if (collisionEdgeMask(triangles[next.selected])&(1U<<edge)) {
					CollisionCapsule capsule;capsule.start=triangle[edge];capsule.end=triangle[end];capsule.radius=radius;
					if (!sweepSegmentCapsule(position,position+movement,capsule,next.contact,found)) return false;
					if (found) {
						const auto difference=next.contact.normal+normal;
						next.normalChanged=collisionDot(difference,difference)<1.1920928955078125e-7f;
						next.contact.point=collisionScaled(next.contact.normal,radius)+next.contact.point;
					}
				} else {
					float along;found=segmentPointDistance(triangle[edge],triangle[end],next.contact.point,along)<0.0010000000474974513f;
					if (found) next.normalChanged=false;
				}
			}
		}
	}
	if (found) for (uint i=0;i<3;++i) next.vertices[i]=vertices[next.selected*3+i];
	if (!collisionVector(next.contact.point) || !collisionVector(next.contact.normal) ||
	    !collisionFloat(next.contact.separation) || !collisionFloat(next.contact.travel)) return false;
	result=next;hit=found;return true;
}
bool accumulateSpherePair(const Math::Vector3d vertices[6],const SceneTriangle triangles[2],
		const byte seam[3],const Math::Vector3d &position,float radius,const Math::Vector3d &movement,
		const CollisionSurfaceRules &rules,uint16 mode,float tolerance,bool frontOnly,
		CollisionTriangleSelection &state,uint &selected,bool &accepted) {
	bool unused;
	if (!triangles || !acceptCollisionSweep(rules,mode,state.sweep,0,triangles[0].collisionFlags,Math::Vector3d(),triangles[0].surfaceNormal,tolerance,unused)) return false;
	SpherePairContact query;query.contact.separation=3.4028234663852886e+38f;bool hit=false;
	if (!querySphereTrianglePair(vertices,triangles,seam,position,radius,movement,query,hit)) return false;
	if (!hit) { accepted=false;return true; }
	auto next=state;
	if (query.contact.travel!=0) {
		const float length=sqrtf((collisionProduct(movement.x(),movement.x())+collisionProduct(movement.y(),movement.y()))+collisionProduct(movement.z(),movement.z()));
		const float fraction=query.contact.travel/length;
		if (!acceptCollisionSweep(rules,mode,state.sweep,fraction,triangles[0].collisionFlags,query.contact.normal,triangles[0].surfaceNormal,tolerance,hit)) return false;
		if (!hit) { accepted=false;return true; }
		next.sweep.fraction=fraction;
	} else {
		if ((frontOnly && query.side<0) || (!(state.backSide && query.side>0) && !(query.contact.separation<state.sweep.separation))) { accepted=false;return true; }
		next.sweep.fraction=0;query.contact.separation-=0.0010000000474974513f;
		next.sweep.separation=query.contact.separation;next.backSide=query.side<=0;
	}
	next.contact=query.contact;
	// a56b50 sets context1f8 after copying the contact; this aliases its
	// stored hit byte even when the stationary primitive itself missed.
	next.contact.hit=true;
	next.plane.normal=triangles[0].surfaceNormal;next.plane.offset=-collisionDot(vertices[0],triangles[0].surfaceNormal);
	next.sweep.outwardNormal=collisionScaled(query.contact.normal,-1);next.sweep.normalChanged=query.normalChanged;
	next.sweep.category=triangles[0].collisionFlags;next.hit=true;
	state=next;selected=query.selected;accepted=true;return true;
}
} // namespace HD
} // namespace Reevengi
