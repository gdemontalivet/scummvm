/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisionresponse.h"
class HDCollisionResponseTestSuite : public CxxTest::TestSuite {
 struct Recorder {uint primary=0,fallback=0,argument=0,seenProxy=0;};
 static void primary(void *owner,Reevengi::HD::CollisionSelectionScope &scope,uint32 argument) {
  auto &r=*static_cast<Recorder *>(owner);++r.primary;r.argument=argument;r.seenProxy=scope.proxy;scope.proxy=42;scope.variant=9;scope.category=0x100;scope.frame.matrix[0].value[12]=12;
 }
 static void fallback(void *owner,Reevengi::HD::CollisionSelectionContext &context,Reevengi::HD::CollisionSelectionScope &scope,uint32 argument) {
  auto &r=*static_cast<Recorder *>(owner);++r.fallback;r.argument=argument;r.seenProxy=scope.proxy;scope.subobject=77;scope.variant=0;
  context.query.position=Math::Vector3d(1000,1000,1000);context.query.movement=Math::Vector3d(10,0,0);context.result.selected.object.selected.sweep.outwardNormal=Math::Vector3d(2,0,0);scope.frame.matrix[0].value[0]=2;
 }
 static void invalid(void *owner,Reevengi::HD::CollisionSelectionContext &context,Reevengi::HD::CollisionSelectionScope &,uint32) {
  ++static_cast<Recorder *>(owner)->fallback;context.result.selected.object.selected.sweep.outwardNormal.x()=NAN;context.query.position.x()=999;
 }
 Reevengi::HD::CollisionSelectionContext context() {
  using namespace Reevengi::HD;CollisionSelectionContext c;c.query.position=Math::Vector3d(1,2,3);c.query.movement=Math::Vector3d(4,0,0);c.result.selected.proxy=10;c.result.selected.subobject=20;
  auto &s=c.result.selected.object.selected;s.hit=s.contact.hit=true;s.contact.point=Math::Vector3d(2,3,4);s.contact.separation=-.5f;s.contact.travel=1;s.sweep.fraction=.5f;s.sweep.outwardNormal=Math::Vector3d(1,0,0);s.sweep.category=0x6100;s.plane.normal=Math::Vector3d(0,1,0);s.plane.offset=-3;return c;
 }
 Reevengi::HD::CollisionSurfaceRules rules() {Reevengi::HD::CollisionSurfaceRules r;r.upperY=.7f;r.middleY=.3f;r.lowerY=-.3f;return r;}
public:
 void testNotificationPrimaryPrecedenceAndAliasedScope() {
  using namespace Reevengi::HD;auto c=context();Recorder r;CollisionSelectionCallbacks callbacks;callbacks.owner=&r;callbacks.argument=123;callbacks.primary=primary;callbacks.fallback=fallback;notifyCollisionSelection(callbacks,c);
  TS_ASSERT_EQUALS(r.primary,1U);TS_ASSERT_EQUALS(r.fallback,0U);TS_ASSERT_EQUALS(r.argument,123U);TS_ASSERT_EQUALS(r.seenProxy,10U);TS_ASSERT_EQUALS(c.result.selected.proxy,42U);TS_ASSERT_EQUALS(c.result.variant,9U);TS_ASSERT_EQUALS(c.result.selected.object.selected.sweep.category,0x100U);TS_ASSERT_EQUALS(c.result.frame.matrix[0].value[12],12);
 }
 void testNotificationOwnerGateAndFallbackArguments() {
  using namespace Reevengi::HD;auto c=context();Recorder r;CollisionSelectionCallbacks callbacks;callbacks.primary=primary;callbacks.fallback=fallback;notifyCollisionSelection(callbacks,c);TS_ASSERT_EQUALS(c.result.selected.proxy,10U);
  callbacks.owner=&r;callbacks.primary=nullptr;callbacks.argument=456;notifyCollisionSelection(callbacks,c);TS_ASSERT_EQUALS(r.primary,0U);TS_ASSERT_EQUALS(r.fallback,1U);TS_ASSERT_EQUALS(r.argument,456U);TS_ASSERT_EQUALS(c.result.selected.subobject,77U);TS_ASSERT_EQUALS(c.result.frame.matrix[0].value[0],2);TS_ASSERT_EQUALS(c.query.movement,Math::Vector3d(10,0,0));
  c.result.selected.object.selected.hit=false;notifyCollisionSelection(callbacks,c);TS_ASSERT_EQUALS(r.fallback,2U); // Dispatch itself has no hit gate.
 }
 void testWorldResponseUsesUnnormalizedBasisAndIndependentPlane() {
  using namespace Reevengi::HD;auto c=context();c.result.frame.transformed=true;c.result.frame.stationary=0;c.result.frame.matrix[0].value[0]=3;c.result.frame.matrix[0].value[12]=10;c.result.frame.matrix[0].value[13]=20;CollisionRecoveryState state;state.position=c.query.position+c.query.movement;CollisionSelectionCallbacks callbacks;
  TS_ASSERT(resolveCollisionRootRecoveryContact(rules(),c.query.position,callbacks,true,c,state));TS_ASSERT_EQUALS(state.normal,Math::Vector3d(3,0,0));TS_ASSERT_EQUALS(state.point,Math::Vector3d(16,23,4));TS_ASSERT_EQUALS(state.plane.normal,Math::Vector3d(0,1,0));TS_ASSERT_EQUALS(state.plane.offset,-23);TS_ASSERT_EQUALS(state.flags,1U);TS_ASSERT_DELTA(state.position.x(),3.3f,.00001f);TS_ASSERT_EQUALS(c.result.selected.object.selected.sweep.outwardNormal,Math::Vector3d(1,0,0));
 }
 void testScopeVariantIsIndependentOfMovingFrame() {
  using namespace Reevengi::HD;auto c=context();c.result.frame.stationary=0;c.result.variant=0;CollisionRecoveryState s;CollisionSelectionCallbacks callbacks;TS_ASSERT(resolveCollisionRootRecoveryContact(rules(),c.query.position,callbacks,false,c,s));TS_ASSERT_EQUALS(s.flags,1U);
  c.result.frame.stationary=1;c.result.variant=17;TS_ASSERT(resolveCollisionRootRecoveryContact(rules(),c.query.position,callbacks,false,c,s));TS_ASSERT_EQUALS(s.flags,0x21U);
 }
 void testFallbackChangesMovementBeforeCorrectionButExternalPreviousStaysDistinct() {
  using namespace Reevengi::HD;auto c=context();const auto previous=c.query.position;c.result.frame.transformed=true;Recorder r;CollisionSelectionCallbacks callbacks;callbacks.owner=&r;callbacks.fallback=fallback;CollisionRecoveryState s;
  TS_ASSERT(resolveCollisionRootRecoveryContact(rules(),previous,callbacks,true,c,s));TS_ASSERT_EQUALS(r.fallback,1U);TS_ASSERT_EQUALS(c.query.position.x(),1000);TS_ASSERT_DELTA(s.position.x(),6.4f,.00001f);TS_ASSERT_EQUALS(s.position.y(),2);TS_ASSERT_EQUALS(s.normal,Math::Vector3d(4,0,0));TS_ASSERT_EQUALS(s.flags,1U);
 }
 void testPrimaryUpdatesCategoryAndVariantBeforeClassification() {
  using namespace Reevengi::HD;auto c=context();Recorder r;CollisionSelectionCallbacks callbacks;callbacks.owner=&r;callbacks.primary=primary;auto rls=rules();rls.masks[0]=0x100;CollisionRecoveryState s;
  TS_ASSERT(resolveCollisionRootRecoveryContact(rls,c.query.position,callbacks,false,c,s));TS_ASSERT_EQUALS(s.flags,0xa1U);TS_ASSERT_EQUALS(c.result.selected.proxy,42U);
 }
 void testOverlapCorrectionAndAbsentReportPreservePreviousReport() {
  using namespace Reevengi::HD;auto c=context();c.result.selected.object.selected.contact.travel=0;c.result.frame.transformed=true;c.result.frame.matrix[0].value[0]=3;CollisionRecoveryState s;s.reported=true;s.point=Math::Vector3d(7,8,9);s.normal=Math::Vector3d(10,11,12);s.plane.offset=123;CollisionSelectionCallbacks callbacks;
  TS_ASSERT(resolveCollisionRootRecoveryContact(rules(),c.query.position,callbacks,false,c,s));TS_ASSERT_DELTA(s.position.x(),2.8f,.00001f);TS_ASSERT_EQUALS(s.point,Math::Vector3d(7,8,9));TS_ASSERT_EQUALS(s.normal,Math::Vector3d(10,11,12));TS_ASSERT_EQUALS(s.plane.offset,123);
 }
 void testMissDoesNotNotifyOrValidateUnusedTransform() {
  using namespace Reevengi::HD;auto c=context();c.result.selected.object.selected.contact.hit=false;c.result.frame.transformed=true;c.result.frame.matrix[0].value[0]=NAN;Recorder r;CollisionSelectionCallbacks callbacks;callbacks.owner=&r;callbacks.primary=primary;CollisionRecoveryState s;s.flags=123;s.position=Math::Vector3d(7,8,9);s.reported=true;
  TS_ASSERT(resolveCollisionRootRecoveryContact(rules(),c.query.position,callbacks,true,c,s));TS_ASSERT_EQUALS(r.primary,0U);TS_ASSERT_EQUALS(s.flags,0U);TS_ASSERT_EQUALS(s.position,Math::Vector3d(7,8,9));TS_ASSERT(s.reported);
 }
 void testInvalidNumericResponseConservesContextAndOutput() {
  using namespace Reevengi::HD;auto c=context();const auto previous=c.query.position;Recorder staged;CollisionSelectionCallbacks callbacks;callbacks.owner=&staged;callbacks.fallback=invalid;CollisionRecoveryState s;s.flags=77;s.position=Math::Vector3d(7,8,9);
  TS_ASSERT(!resolveCollisionRootRecoveryContact(rules(),previous,callbacks,true,c,s));TS_ASSERT_EQUALS(c.query.position,previous);TS_ASSERT_EQUALS(c.result.selected.object.selected.sweep.outwardNormal,Math::Vector3d(1,0,0));TS_ASSERT_EQUALS(s.flags,77U);TS_ASSERT_EQUALS(s.position,Math::Vector3d(7,8,9));TS_ASSERT_EQUALS(staged.fallback,1U); // Caller owns the notification journal.
 }
};
