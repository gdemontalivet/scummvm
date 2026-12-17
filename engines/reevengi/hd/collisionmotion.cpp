/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/collisionmotion.h"
namespace Reevengi { namespace HD {
static float product(float a,float b) { volatile float v=a*b;return v; }
static float dot(const Math::Vector3d &a,const Math::Vector3d &b) {
	return (product(a.y(),b.y())+product(a.x(),b.x()))+product(a.z(),b.z());
}
static Math::Vector3d scale(const Math::Vector3d &v,float s) {
	return Math::Vector3d(product(v.x(),s),product(v.y(),s),product(v.z(),s));
}
static float length(const Math::Vector3d &v) { return sqrtf(dot(v,v)); }
static Math::Vector3d unit(const Math::Vector3d &v) { const float l=length(v);return l>=1.1920928955078125e-7f ? scale(v,1/l):v; }
static bool finite(float v) { return v>=-1000000 && v<=1000000; }
static bool finite(const Math::Vector3d &v) { return finite(v.x()) && finite(v.y()) && finite(v.z()); }
static bool boxValid(const CollisionBox &box) {
	if (!finite(box.minimum) || !finite(box.maximum)) return false;
	for (uint a=0;a<3;++a) if (box.minimum.getData()[a]>box.maximum.getData()[a]) return false;
	return true;
}
static CollisionBox bodyBounds(const CollisionMotionShape &shape,const Math::Vector3d &position) {
	CollisionBox box;
	const auto a=position+shape.first,b=position+shape.second;
	for (uint i=0;i<3;++i) {
		box.minimum.getData()[i]=shape.type==6 ? MIN(a.getData()[i],b.getData()[i]):a.getData()[i];
		box.maximum.getData()[i]=shape.type==6 ? MAX(a.getData()[i],b.getData()[i]):shape.type==5 ? a.getData()[i]:b.getData()[i];
		if (shape.type!=7) { box.minimum.getData()[i]-=shape.radius;box.maximum.getData()[i]+=shape.radius; }
	}
	return box;
}
static void include(CollisionBox &a,const CollisionBox &b) {
	for (uint i=0;i<3;++i) { a.minimum.getData()[i]=MIN(a.minimum.getData()[i],b.minimum.getData()[i]);a.maximum.getData()[i]=MAX(a.maximum.getData()[i],b.maximum.getData()[i]); }
}
static CollisionBox sweepBounds(const CollisionMotionShape &shape,const Math::Vector3d &position,const Math::Vector3d &movement) {
	CollisionBox box=bodyBounds(shape,position),end;
	if (shape.type==5) end=bodyBounds(shape,movement+position);
	else if (shape.type==6) {
		// Preserve source endpoint addition order at broad-phase boundaries.
		const auto a=(movement+position)+shape.first,b=(movement+shape.second)+position;
		for (uint i=0;i<3;++i) { end.minimum.getData()[i]=MIN(a.getData()[i],b.getData()[i])-shape.radius;end.maximum.getData()[i]=MAX(a.getData()[i],b.getData()[i])+shape.radius; }
	} else { end.minimum=(position+shape.first)+movement;end.maximum=(shape.second+position)+movement; }
	include(box,end);return box;
}
bool resolveCollisionMotion(const CollisionMotionConfig &config,const CollisionMotionBackend &backend,
		CollisionMotionState &state) {
	if ((config.shape.type!=5 && config.shape.type!=6 && config.shape.type!=7) || !finite(config.shape.first) ||
	    !finite(config.shape.second) || !(config.shape.radius>=0 && config.shape.radius<10000) ||
	    !finite(config.margin) || !finite(config.overlapAllowance) || !finite(config.speedBoundary) ||
	    !finite(config.slowDot) || !finite(config.fastDot) || !finite(config.smallMotionSquared) ||
	    !finite(config.finalMotionSquared) || !finite(config.finalDot) || config.iterations>10000 ||
	    config.overlapRetries>10000 || config.frameKind>2 || (bool(config.frameKind)!=config.hasFrameBounds) ||
	    (config.hasFrameBounds && !boxValid(config.frameBounds)) ||
	    !finite(state.slide.position) || !finite(state.slide.movement)) return false;
	CollisionMotionState next=state;next.flags=0;next.filterFlags=config.slide.flags;next.passes=next.slides=0;
	const Math::Vector3d start=next.slide.position,original=next.slide.movement,target=start+original;
	const Math::Vector3d initialXZ=unit(Math::Vector3d(original.x(),0,original.z()));
	const float heading=length(Math::Vector3d(original.x(),0,original.z()))<config.speedBoundary ? config.slowDot:config.fastDot;
	uint remaining=config.iterations,retries=config.overlapRetries;bool first=true,firstBounds=true,done=false;
	// Source counter can be disabled. Retain an independent refusal guard for
	// a malicious/nonconverging backend, never a successful truncated result.
	for (uint guard=0;!done && guard<10000;++guard) {
		const Math::Vector3d beforePosition=next.slide.position,beforeMovement=next.slide.movement;
		CollisionBox bounds=sweepBounds(config.shape,beforePosition,beforeMovement);
		if (firstBounds && config.hasFrameBounds) include(bounds,config.frameBounds);firstBounds=false;
		if (!boxValid(bounds)) return false;
		next.slide.fraction=3.4028234663852886e+38f;next.slide.normalChanged=false;
		CollisionMotionContact contact;
		if (!backend.query(bounds,config,next,contact)) return false;++next.passes;
		if (!contact.hit) { done=true;break; }
		const auto &normal=contact.proxy.normal;
		if (!finite(normal) || !finite(contact.separation) || !finite(contact.travel) ||
		    (contact.overlap!=3.4028234663852886e+38f && !finite(contact.overlap)) ||
		    !finite(next.slide.position) || !finite(next.slide.movement)) return false;
		Math::Vector3d point;
		if (contact.travel!=0) point=next.slide.position+scale(unit(next.slide.movement),contact.travel-0.009999999776482582f);
		else point=next.slide.position+scale(normal,0.009999999776482582f);
		uint32 kind;
		if (!classifyCollisionSurface(config.slide.rules,uint16(config.slide.flags),contact.proxy.category,normal,kind)) return false;
		if (next.frameLevel<config.frameLevels && config.frameKind) {
			if (!(uint16(next.filterFlags)) || (next.filterFlags&5)) {
				uint32 mode=next.filterFlags;
				if (!next.slide.mode) {
					mode=(kind&1) && next.slide.normalChanged && config.optionC1 ? (mode&0xd0000002U)|0x10000002U:(mode&0xc0000002U)|2;
					next.flags|=0x400;
				} else if (!(next.slide.mode&1)) mode|=2;
				else if ((mode&0x40000000U) && next.slide.normalChanged && config.optionC1) mode=(mode&0xd0000002U)|0x10000002U;
				if (next.filterFlags&0x80000000U) mode|=0x80000000U;
				next.filterFlags=mode;
			}
			++next.frameLevel;
		}
		next.flags|=kind;bool shrink=false,normalPath=false;
		if (contact.initialContact) {
			next.flags|=0x20;
			if (contact.separation!=0) {
				const auto previous=next.slide.position;
				if (first) next.slide.position+=scale(normal,-(contact.separation+0.10000000149011612f));
				else point+=scale(normal,-contact.separation);
				if (config.optionC6) { bool hit=false;if (!backend.recover(true,previous,config,next.slide.position,hit)) return false;next.slide.position+=scale(normal,0.10000000149011612f); }
				if (first) { if (retries) --retries;else first=false;continue; }
			} else shrink=original!=Math::Vector3d();
			normalPath=true;
		} else if (contact.separation!=0) {
			if (first) next.slide.position+=scale(normal,-((contact.separation-config.overlapAllowance)-0.10000000149011612f));
			else next.slide.position+=scale(normal,config.overlapAllowance-contact.separation);
			if (retries) { --retries;continue; }
		} else shrink=original!=Math::Vector3d();
		if (shrink) {
			const float amount=MAX(0.f,length(next.slide.movement)-length(point-next.slide.position));
			next.slide.movement=scale(unit(next.slide.movement),amount);
		}
		const auto previous=next.slide.position;
		next.slide.position=contact.proxy.proxyTransformed && !contact.proxy.proxyVariant ? point:point+scale(normal,config.margin);
		if (!normalPath && contact.overlap!=3.4028234663852886e+38f && contact.overlap<=-0.5f) {
			auto candidate=next.slide.position;bool hit=false;
			if (!backend.recover(false,previous,config,candidate,hit)) return false;
			if (hit) { next.slide.position=previous;next.slide.movement=Math::Vector3d();done=true;break; }
		}
		first=false;
		if (!(config.slide.flags&0x40000000U) && (kind&12)) {
			const auto direction=unit(Math::Vector3d(next.slide.position.x()-start.x(),0,next.slide.position.z()-start.z()));
			if (dot(next.slide.movement,next.slide.movement)<config.smallMotionSquared && dot(direction,initialXZ)<heading) { next.slide.movement.x()=0;next.slide.movement.z()=0; }
		}
		if (config.iterations && !--remaining) {
			next.slide.movement=Math::Vector3d();if (config.slide.rules.masks[2]&contact.proxy.category) next.slide.position.y()=previous.y();done=true;break;
		}
		CollisionSlideInput input=contact.proxy;input.rules=config.slide.rules;input.flags=next.filterFlags;
		input.staticStop=config.slide.staticStop;input.dynamicStop=config.slide.dynamicStop;input.turnThreshold=config.slide.turnThreshold;
		input.worldMode=config.frameKind==1;input.optionC0=config.slide.optionC0;input.optionC2=config.slide.optionC2;input.optionC4=config.slide.optionC4;input.optionC5=config.slide.optionC5;
		input.start=beforePosition;input.target=target;input.beforeMovement=beforeMovement;input.referenceMovement=original;input.contactReference=point;
		input.shape=config.shape.type==5 ? kSlideSphere:kSlideAxis;input.body.start=config.shape.first;input.body.end=config.shape.second;input.body.radius=config.shape.radius;
		byte code=0;if (!resolveCollisionSlide(input,next.slide,code)) return false;
		if (code==1) { done=true;break; }if (code==2) { next.slide.position=previous;done=true;break; }
		++next.slides;if (dot(next.slide.movement,next.slide.movement)<9.999999747378752e-6f) done=true;
	}
	if (!done) return false;
	next.resolved=next.slide.position+next.slide.movement;
	if (config.optionCB && (((next.flags&4) && config.slide.optionC2) || ((next.filterFlags&0x10000000U) && original.y()<0 && target.y()<next.resolved.y()))) {
		next.filterFlags=config.slide.flags; // Source791b70 restores the saved profile.
		const auto previous=next.resolved;next.resolved.y()=target.y();uint32 flags=0;
		if (config.shape.type!=7) { if (!backend.vertical(previous,config,next.resolved,flags)) return false;next.flags|=flags; }
	}
	if ((config.slide.flags&0x20000000U) && (fabsf(original.x())>1.1920928955078125e-7f || fabsf(original.z())>1.1920928955078125e-7f)) {
		const auto delta=next.resolved-start;
		if (dot(delta,delta)<config.finalMotionSquared && dot(unit(Math::Vector3d(delta.x(),0,delta.z())),initialXZ)<config.finalDot) next.resolved=start;
	}
	if (!finite(next.resolved)) return false;
	next.flags|=(uint32(next.slide.surfaces<<4)|uint32(next.slide.mode))<<20;
	state=next;return true;
}
} }
