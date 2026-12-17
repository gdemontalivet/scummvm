/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/collisionrootmotion.h"
namespace Reevengi { namespace HD {
static float product(float a,float b) { volatile float value=a*b;return value; }
static Math::Vector3d worldVector(const CollisionQueryFrame &frame,const Math::Vector3d &v) {
	if(!frame.transformed)return v;
	Math::Vector3d out;const auto &m=frame.matrix[0].value;
	for(uint a=0;a<3;++a)out.getData()[a]=(product(m[4+a],v.y())+product(m[a],v.x()))+product(m[8+a],v.z());
	return out;
}
class RootSphereMotionBackend final:public CollisionMotionBackend {
	const CollisionStaticRegistry &_registry;const CollisionRegistryFilter &_filter;
	uint _slotA,_slotB;bool _frontOnly;const CollisionSelectionCallbacks &_callbacks;
	bool _adjustContact;
	mutable CollisionSelectionContext _context;
public:
	mutable bool verticalCalled=false;
	mutable uint verticalSlides=0;
	RootSphereMotionBackend(const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
		uint slotA,uint slotB,bool frontOnly,const CollisionSelectionCallbacks &callbacks,bool adjustContact):
		_registry(registry),_filter(filter),_slotA(slotA),_slotB(slotB),_frontOnly(frontOnly),_callbacks(callbacks),_adjustContact(adjustContact) {}
	bool query(const CollisionBox &bounds,const CollisionMotionConfig &config,CollisionMotionState &state,
			CollisionMotionContact &contact) const override {
		auto context=_context;context.query.position=state.slide.position;
		context.query.movement=state.slide.movement;context.query.offset=config.shape.first;context.query.radius=config.shape.radius;
		auto &selection=context.result.selected.object.selected;
		selection.sweep.fraction=selection.sweep.separation=selection.contact.travel=3.4028234663852886e+38f;
		selection.contact.hit=selection.sweep.normalChanged=selection.backSide=false;
		if(!queryCollisionRootSphereFromBounds(_registry,_filter,context.query,bounds,_slotA,_slotB,config.slide.rules,
			uint16(state.filterFlags),config.margin,_frontOnly,false,context.result))return false;
		CollisionMotionContact next;next.hit=selection.contact.hit;
		if(!next.hit){_context=context;contact=next;return true;}
		// Ordinary kind0 root callbacks leave the extended contact planes and
		// mode/surfaces untouched. Notify before consuming mutable scope data.
		notifyCollisionSelection(_callbacks,context);
		if(context.result.variant)return false;
		const SbcCollision *resource=nullptr;
		for(const auto &proxy:_registry.proxies)if(proxy.identity==context.result.selected.proxy &&
			proxy.objectIdentity==context.result.selected.subobject){resource=proxy.resource;break;}
		if(!resource || context.result.selected.object.face>=resource->mesh.triangles.size())return false;
		const auto &frame=context.result.frame;
		const auto faceNormal=worldVector(frame,resource->mesh.triangles[context.result.selected.object.face].surfaceNormal);
		next.proxy.normal=worldVector(frame,selection.sweep.outwardNormal);
		next.proxy.adjustmentNormal=faceNormal;
		next.proxy.classificationY=state.slide.movement.y()<0 && (state.filterFlags&0x40000000U) ? faceNormal.y():next.proxy.normal.y();
		next.proxy.category=selection.sweep.category;next.proxy.proxyTransformed=frame.transformed;
		next.proxy.proxyVariant=frame.stationary!=0;
		next.proxy.contactPoint=worldVector(frame,selection.contact.point);
		if(frame.transformed)next.proxy.contactPoint+=Math::Vector3d(frame.matrix[0].value[12],frame.matrix[0].value[13],frame.matrix[0].value[14]);
		next.separation=selection.contact.separation;next.travel=selection.contact.travel;next.overlap=selection.sweep.separation;
		state.slide.position=context.query.position;state.slide.movement=context.query.movement;
		state.slide.fraction=selection.sweep.fraction;state.slide.normalChanged=selection.sweep.normalChanged;
		_context=context;contact=next;return true;
	}
	bool recover(bool,const Math::Vector3d &previous,const CollisionMotionConfig &config,
			Math::Vector3d &position,bool &hit) const override {
		CollisionSelectionContext context;context.query.position=previous;context.query.movement=position-previous;
		context.query.offset=config.shape.first;context.query.radius=config.shape.radius;
		CollisionRecoveryState report;report.position=position;
		if(!recoverCollisionRootSphere(_registry,_filter,_slotA,_slotB,config.slide.rules,uint16(config.slide.flags),
			.01f,_frontOnly,_callbacks,true,context,report))return false;
		position=report.position;hit=report.flags!=0;return true;
	}
	bool vertical(const Math::Vector3d &previous,const CollisionMotionConfig &config,
			Math::Vector3d &position,uint32 &flags) const override {
		// Original791b70 restores the saved profile, then clears CB before
		// calling796a10. That wrapper constructs a fresh owner/context and
		// runs the same7971f0 loop, not a separate floor-height shortcut.
		auto nestedConfig=config;nestedConfig.optionCB=false;
		// 7970d0 reads the new context margin from saved profile+50. The
		// caller's original context200 need not have the same value.
		nestedConfig.margin=config.overlapAllowance;
		CollisionMotionState nested;nested.slide.position=previous;nested.slide.movement=position-previous;
		nested.slide.adjustContact=_adjustContact;
		if(!resolveCollisionRootSphereMotion(_registry,_filter,_slotA,_slotB,_frontOnly,_callbacks,nestedConfig,nested))return false;
		position=nested.resolved;flags=nested.flags;verticalCalled=true;verticalSlides=nested.slides;return true;
	}
};
bool resolveCollisionRootSphereMotion(const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
		uint slotA,uint slotB,bool frontOnly,const CollisionSelectionCallbacks &callbacks,
		const CollisionMotionConfig &config,CollisionMotionState &state) {
	if(config.shape.type!=5 || config.frameKind || config.hasFrameBounds || slotA>2 || slotB>2)return false;
	RootSphereMotionBackend backend(registry,filter,slotA,slotB,frontOnly,callbacks,state.slide.adjustContact);
	auto next=state;if(!resolveCollisionMotion(config,backend,next))return false;
	// The source per-worker slide counter is reset by the nested owner and
	// is not restored when its vertical call returns.
	if(backend.verticalCalled)next.slides=backend.verticalSlides;
	state=next;return true;
}
bool resolveCollisionSplitSphereMotion(const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
		bool frontOnly,const CollisionSelectionCallbacks &callbacks,const CollisionMotionConfig &config,
		const Math::Vector3d &previous,uint minimumIterations,float split,CollisionSplitSphereState &state) {
	if(!(split>=-1000000 && split<=1000000) || minimumIterations>10000)return false;
	const auto delta=state.position-previous;
	const auto part=[](const Math::Vector3d &v,float f){return Math::Vector3d(product(v.x(),f),product(v.y(),f),product(v.z(),f));};
	const auto firstTarget=part(delta,split)+previous;
	auto savedConfig=config;auto savedCallbacks=callbacks;
	// Both796a10 calls construct their context margin from profile+50.
	auto firstConfig=config;firstConfig.margin=config.overlapAllowance;
	CollisionMotionState first;first.slide.position=previous;first.slide.movement=firstTarget-previous;
	first.slide.adjustContact=state.adjustContact;
	if(!resolveCollisionRootSphereMotion(registry,filter,state.slotA,state.slotB,frontOnly,callbacks,firstConfig,first))return false;
	const auto secondTarget=part(delta,1.f-split)+first.resolved;
	if(first.flags) {
		savedConfig.iterations=MAX(minimumIterations,first.slides);
		savedCallbacks.primary=callbacks.primary;
	}
	savedConfig.margin=savedConfig.overlapAllowance;
	CollisionMotionState second;second.slide.position=first.resolved;second.slide.movement=secondTarget-first.resolved;
	second.slide.adjustContact=state.adjustContact;
	if(!resolveCollisionRootSphereMotion(registry,filter,state.slotA,state.slotB,frontOnly,savedCallbacks,savedConfig,second))return false;
	auto next=state;next.position=second.resolved;next.flags=first.flags|second.flags;next.firstFlags=first.flags;
	next.firstSlides=first.slides;next.secondIterations=savedConfig.iterations;next.queries=first.passes+second.passes;next.slides=second.slides;
	next.slotA=0;next.slotB=2;state=next;return true;
}
bool resolveCollisionSlidingSphereMotion(const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
		bool frontOnly,const CollisionSelectionCallbacks &callbacks,const CollisionMotionConfig &config,
		const Math::Vector3d &previous,CollisionSplitSphereState &state) {
	auto savedConfig=config;auto savedCallbacks=callbacks;
	savedConfig.slide.flags|=0x80000000U;savedConfig.slide.optionC4=true;savedConfig.slide.optionC5=false;
	savedConfig.overlapAllowance=.1f;savedConfig.slide.turnThreshold=.1f;
	return resolveCollisionSplitSphereMotion(registry,filter,frontOnly,savedCallbacks,savedConfig,previous,3,.5f,state);
}
} }
