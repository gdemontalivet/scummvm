/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/collisionresponse.h"
namespace Reevengi { namespace HD {
void notifyCollisionSelection(const CollisionSelectionCallbacks &callbacks,CollisionSelectionContext &context) {
	if(!callbacks.owner)return;
	CollisionSelectionScope scope(context.result);
	if(callbacks.primary)callbacks.primary(callbacks.owner,scope,callbacks.argument);
	else if(callbacks.fallback)callbacks.fallback(callbacks.owner,context,scope,callbacks.argument);
}
bool resolveCollisionRootRecoveryContact(const CollisionSurfaceRules &rules,const Math::Vector3d &previous,
		const CollisionSelectionCallbacks &callbacks,bool report,CollisionSelectionContext &context,CollisionRecoveryState &state) {
	auto next=context;auto resolved=state;
	const bool hit=next.result.selected.object.selected.contact.hit;
	if(hit)notifyCollisionSelection(callbacks,next);
	const auto &selection=next.result.selected.object.selected;
	CollisionRecoveryContact contact;contact.hit=hit;
	if(hit) {
		contact.point=selection.contact.point;contact.normal=selection.sweep.outwardNormal;contact.plane=selection.plane;
		contact.separation=selection.contact.separation;contact.travel=selection.contact.travel;
		contact.fraction=selection.sweep.fraction;contact.category=selection.sweep.category;
		contact.transformed=next.result.frame.transformed;contact.dynamic=next.result.variant!=0;
		const auto &matrix=next.result.frame.matrix[0];
		for(uint column=0;column<3;++column)contact.basis[column]=Math::Vector3d(matrix.value[column*4],matrix.value[column*4+1],matrix.value[column*4+2]);
		contact.translation=Math::Vector3d(matrix.value[12],matrix.value[13],matrix.value[14]);
	}
	if(!resolveCollisionRecoveryContact(rules,previous,next.query.movement,contact,report,resolved))return false;
	context=next;state=resolved;return true;
}
bool recoverCollisionRootSphere(const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
		uint slotA,uint slotB,const CollisionSurfaceRules &rules,uint16 mode,float tolerance,bool frontOnly,
		const CollisionSelectionCallbacks &callbacks,bool report,CollisionSelectionContext &context,CollisionRecoveryState &state) {
	if(context.query.frameKind!=0)return false;
	auto next=context;auto resolved=state;
	const auto previous=next.query.position;
	CollisionMotionShape shape;shape.first=next.query.offset;shape.radius=next.query.radius;CollisionBox bounds;
	if(!collisionRecoveryBounds(shape,previous,next.query.movement,bounds))return false;
	// Original a4ef60 resets ordering/hit fields, retaining raw payload and
	// selected scope until a subsequent acceptance replaces them.
	auto &selection=next.result.selected.object.selected;
	selection.sweep.fraction=selection.sweep.separation=selection.contact.travel=3.4028234663852886e+38f;
	selection.contact.hit=selection.sweep.normalChanged=selection.backSide=false;
	if(!queryCollisionRootSphereFromBounds(registry,filter,next.query,bounds,slotA,slotB,rules,mode,tolerance,frontOnly,true,next.result) ||
	   !resolveCollisionRootRecoveryContact(rules,previous,callbacks,report,next,resolved))return false;
	context=next;state=resolved;return true;
}
} }
