/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/collisionqueryframe.h"
namespace Reevengi { namespace HD {
static bool finiteValue(float value) { return value>=-1.e30f && value<=1.e30f; }
static bool finiteVector(const Math::Vector3d &v) {
	return finiteValue(v.x()) && finiteValue(v.y()) && finiteValue(v.z());
}
static bool finiteMatrix(const CollisionTransform &matrix) {
	for(float v:matrix.value)if(!finiteValue(v))return false;return true;
}
// Force the original separate SSE products on platforms with FMA support.
static float product(float a,float b) { volatile float value=a*b;return value; }
static Math::Vector3d transform(const CollisionTransform &matrix,const Math::Vector3d &v,bool point) {
	Math::Vector3d out;
	for(uint a=0;a<3;++a) {
		float value=(product(v.y(),matrix.value[4+a])+product(v.x(),matrix.value[a]))+product(v.z(),matrix.value[8+a]);
		if(point)value+=matrix.value[12+a];out.getData()[a]=value;
	}
	return out;
}
static float length(const Math::Vector3d &v) {
	return sqrtf((product(v.x(),v.x())+product(v.y(),v.y()))+product(v.z(),v.z()));
}
static Math::Vector3d scale(const Math::Vector3d &v,float factor) {
	return Math::Vector3d(product(v.x(),factor),product(v.y(),factor),product(v.z(),factor));
}
bool bindCollisionQueryFrame(const CollisionFrame &frame,uint slotA,uint slotB,CollisionQueryFrame &scope) {
	if(slotA>2 || slotB>2)return false;
	const uint slots[]={slotA,slotB};CollisionQueryFrame next;
	for(uint i=0;i<2;++i) {
		if(!finiteMatrix(frame.matrix[slots[i]]) || !finiteMatrix(frame.inverse[slots[i]]))return false;
		next.matrix[i]=frame.matrix[slots[i]];next.inverse[i]=frame.inverse[slots[i]];
	}
	next.transformed=frame.transformed;next.stationary=frame.stationary;scope=next;return true;
}
bool prepareCollisionSphereQuery(const CollisionSphereQuery &query,const CollisionQueryFrame *scope,
		CollisionPreparedSphere &prepared) {
	if(query.frameKind>2 || !finiteVector(query.position) || !finiteVector(query.offset) || !finiteVector(query.movement) ||
	   !(query.radius>=0 && query.radius<10000) || (scope && !finiteMatrix(scope->inverse[0])))return false;
	CollisionPreparedSphere next;static_cast<CollisionSphereQuery &>(next)=query;
	if(scope) {
		next.position=transform(scope->inverse[0],query.position,true);
		next.offset=transform(scope->inverse[0],query.offset,false);
		next.movement=transform(scope->inverse[0],query.movement,false);
	}
	for(uint a=0;a<3;++a) {
		const float lo=(next.offset.getData()[a]-next.radius)+next.position.getData()[a];
		const float hi=(next.offset.getData()[a]+next.radius)+next.position.getData()[a];
		next.bounds.minimum.getData()[a]=MIN(lo,lo+next.movement.getData()[a]);
		next.bounds.maximum.getData()[a]=MAX(hi,hi+next.movement.getData()[a]);
	}
	if(query.frameKind==1) {
		for(uint i=0;i<2;++i) {
			if(!finiteVector(query.endpoints[i]))return false;
			if(scope)next.endpoints[i]=transform(scope->inverse[0],query.endpoints[i],true);
		}
		for(uint a=0;a<3;++a) {
			next.bounds.minimum.getData()[a]=MIN(next.bounds.minimum.getData()[a],MIN(next.endpoints[0].getData()[a],next.endpoints[1].getData()[a]));
			next.bounds.maximum.getData()[a]=MAX(next.bounds.maximum.getData()[a],MAX(next.endpoints[0].getData()[a],next.endpoints[1].getData()[a]));
		}
	} else if(query.frameKind==2) {
		if(!finiteVector(query.extraCenter) || !finiteVector(query.extraMovement) || !(query.extraRadius>=0 && query.extraRadius<10000))return false;
		if(scope) {
			next.extraCenter=transform(scope->inverse[0],query.extraCenter,true);
			const float magnitude=length(query.extraMovement);
			const auto direction=magnitude>=1.1920928955078125e-7f ? scale(query.extraMovement,1/magnitude):query.extraMovement;
			next.extraMovement=scale(transform(scope->inverse[0],direction,false),magnitude);
		}
		for(uint a=0;a<3;++a) {
			const float center=next.extraCenter.getData()[a],movement=next.extraMovement.getData()[a];
			const float lo=center-next.extraRadius,hi=center+next.extraRadius;
			const float endHi=movement+hi;
			next.bounds.minimum.getData()[a]=MIN(MIN(next.bounds.minimum.getData()[a],lo),movement+lo);
			next.bounds.maximum.getData()[a]=MAX(MAX(next.bounds.maximum.getData()[a],hi),endHi);
		}
	}
	if(!finiteVector(next.position) || !finiteVector(next.offset) || !finiteVector(next.movement) ||
	   !finiteVector(next.bounds.minimum) || !finiteVector(next.bounds.maximum))return false;
	prepared=next;return true;
}
bool collisionQueryWorldNormal(const CollisionQueryFrame &scope,const Math::Vector3d &normal,Math::Vector3d &world) {
	if(!finiteVector(normal) || (scope.transformed && !finiteMatrix(scope.matrix[0])))return false;
	auto next=normal;
	if(scope.transformed) {
		next=transform(scope.matrix[0],normal,false);const float magnitude=length(next);
		if(magnitude>=1.1920928955078125e-7f)next=scale(next,1/magnitude);
	}
	if(!finiteVector(next))return false;world=next;return true;
}
} }
