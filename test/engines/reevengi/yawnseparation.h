#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/yawnseparation.h"
class HDYawnSeparationTestSuite : public CxxTest::TestSuite {
 class Host : public Reevengi::HD::YawnSeparationHost {public:
  bool player=true,resolve=false,immediate=false;uint action=0,stop=49,failPair=~0U,presentReads=0,actionReads=0,pairReads=0,submissions=0;float radius=20,foot=40;
  Math::Vector3d root,pending,points[49];Common::Array<Math::Vector3d> shifts;Common::Array<Reevengi::HD::YawnContactCircle> circles;
  Host(){for(uint i=0;i<49;++i)points[i]=Math::Vector3d(float(i)*10,0,0);}
  bool playerPresent()override{++presentReads;return player;}
  uint playerAction()override{++actionReads;return action;}
  Math::Vector3d playerPoint()override{return root;}
  Math::Vector3d playerPendingDisplacement()override{return pending;}
  float playerRadius()override{return radius;}
  float playerFootOffset()override{return foot;}
  Math::Vector3d bonePoint(uint id)override{return points[id];}
  bool bodyPair(uint id,Math::Vector3d &point,Math::Vector3d &parent,bool &present)override{++pairReads;if(id==failPair)return false;present=id<stop;point=points[id];parent=points[id-1];return true;}
  bool shiftPlayer(const Math::Vector3d &v)override{shifts.push_back(v);pending+=v;return true;}
  bool bodyOwnedByPlayer()override{return immediate;}
  bool shiftPlayerImmediately(const Math::Vector3d &v)override{shifts.push_back(v);if(v.getSquareMagnitude()>1.1920928955078125e-7f)root+=v;return true;}
  bool separate(const Common::Array<Reevengi::HD::YawnContactCircle> &list)override{++submissions;circles=list;return !resolve || Reevengi::HD::resolveYawnPlayerCircles(list,*this);}
 };
public:
 void testSeparationGatesPreserveOriginalReadOrder(){
  using namespace Reevengi::HD;
  for(uint flags:{0x40U,0x100U,0x200U}){YawnControlState s;s.damage.flags=flags;Host h;TS_ASSERT(advanceYawnPlayerSeparation(s,1,h));TS_ASSERT_EQUALS(h.presentReads,1U);TS_ASSERT_EQUALS(h.actionReads,flags==0x200 ? 1U:0U);TS_ASSERT_EQUALS(h.pairReads,0U);}
  for(uint action:{9U,10U}){YawnControlState s;Host h;h.action=action;TS_ASSERT(advanceYawnPlayerSeparation(s,1,h));TS_ASSERT_EQUALS(h.pairReads,0U);}
 }
 void testFullBodyBuildsMidpointsAndTapersBeforeSentinel(){
  using namespace Reevengi::HD;YawnControlState s;Host h;TS_ASSERT(advanceYawnPlayerSeparation(s,1,h));TS_ASSERT_EQUALS(h.pairReads,33U);TS_ASSERT_EQUALS(h.circles.size(),62U);TS_ASSERT_EQUALS(h.circles[0].position,Math::Vector3d(155,40,0));TS_ASSERT_EQUALS(h.circles[1].position.x(),160.f);TS_ASSERT_EQUALS(h.circles[60].radius,25.f);TS_ASSERT_DELTA(h.circles[61].radius,15.f,.000002f);
 }
 void testRaisedFrontStartsAtAnimationId23(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.flags=8;Host h;TS_ASSERT(advanceYawnPlayerSeparation(s,1,h));TS_ASSERT_EQUALS(h.pairReads,26U);TS_ASSERT_EQUALS(h.circles.size(),48U);TS_ASSERT_EQUALS(h.circles[0].position.x(),225.f);
 }
 void testOrdinaryHeightWeightExpiresAt150ButScriptJointRadiusRemains(){
  using namespace Reevengi::HD;
  for(uint setting:{0U,1U}){YawnControlState s;s.damage.setting=setting;Host h;for(auto &p:h.points)p.y()=150;TS_ASSERT(advanceYawnPlayerSeparation(s,1,h));TS_ASSERT_EQUALS(h.circles.size(),setting ? 29U:0U);if(setting)TS_ASSERT_EQUALS(h.circles[0].radius,50.f);}
 }
 void testShortChainRetainsSourceSlotZeroTailFallback(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.setting=1;Host h;h.stop=21;for(auto &p:h.points)p.y()=151;
  TS_ASSERT(advanceYawnPlayerSeparation(s,1,h));TS_ASSERT_EQUALS(h.circles.size(),1U);TS_ASSERT_DELTA(h.circles[0].radius,7.5f,.000001f);
  h.stop=20;TS_ASSERT(advanceYawnPlayerSeparation(s,1,h));TS_ASSERT(h.circles.empty());
 }
 void testScriptBarrierResetsBeforeRouteThreeAndAdvancesFrom50(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.setting=1;s.routeIndex=2;s.scriptBarrier=200;Host h;h.root.z()=-100;
  TS_ASSERT(advanceYawnPlayerSeparation(s,1,h));TS_ASSERT_EQUALS(s.scriptBarrier,0.f);s.routeIndex=3;TS_ASSERT(advanceYawnPlayerSeparation(s,0,h));TS_ASSERT_EQUALS(s.scriptBarrier,50.f);s.scriptBarrier=319;TS_ASSERT(advanceYawnPlayerSeparation(s,1,h));TS_ASSERT_EQUALS(s.scriptBarrier,320.f);
 }
 void testFirstScriptBarrierClampsHeadZAtMinus600(){
  using namespace Reevengi::HD;YawnControlState s;s.damage.setting=1;s.routeIndex=1;Host h;h.points[0]=Math::Vector3d(0,0,-700);
  TS_ASSERT(advanceYawnPlayerSeparation(s,1,h));TS_ASSERT_EQUALS(h.shifts.size(),1U);TS_ASSERT_EQUALS(h.shifts[0].z(),-650.f);TS_ASSERT_DELTA(h.shifts[0].x(),-.0000568248f,.00000001f);
 }
 void testCircleResolverAccumulatesEachPushAndCapsAtPlayerRadius(){
  using namespace Reevengi::HD;Host h;h.root.x()=10;h.radius=5;Common::Array<YawnContactCircle> circles;YawnContactCircle c;c.radius=20;circles.push_back(c);circles.push_back(c);
  TS_ASSERT(resolveYawnPlayerCircles(circles,h));TS_ASSERT_EQUALS(h.shifts.size(),2U);TS_ASSERT_EQUALS(h.shifts[0].x(),5.f);TS_ASSERT_EQUALS(h.shifts[1].x(),5.f);TS_ASSERT_EQUALS(h.pending.x(),10.f);
 }
 void testPlayerOwnedBodyUsesImmediateMovementAndKeepsPendingOffset(){
  using namespace Reevengi::HD;Host h;h.immediate=true;h.root.x()=10;h.radius=5;Common::Array<YawnContactCircle> circles;YawnContactCircle c;c.radius=20;circles.push_back(c);circles.push_back(c);
  TS_ASSERT(resolveYawnPlayerCircles(circles,h));TS_ASSERT_EQUALS(h.root.x(),20.f);TS_ASSERT_EQUALS(h.pending,Math::Vector3d());TS_ASSERT_EQUALS(h.shifts.size(),2U);
 }
 void testCircleResolverRetainsStrictTouchAndCoincidentZeroShift(){
  using namespace Reevengi::HD;Common::Array<YawnContactCircle> circles;YawnContactCircle c;c.radius=20;circles.push_back(c);Host h;h.radius=5;h.root.x()=25;
  TS_ASSERT(resolveYawnPlayerCircles(circles,h));TS_ASSERT(h.shifts.empty());h.root.x()=0;TS_ASSERT(resolveYawnPlayerCircles(circles,h));TS_ASSERT_EQUALS(h.shifts.size(),1U);TS_ASSERT_EQUALS(h.pending,Math::Vector3d());
  h.shifts.clear();h.root.x()=1.1920928955078125e-7f;TS_ASSERT(resolveYawnPlayerCircles(circles,h));TS_ASSERT_EQUALS(h.pending.x(),5.f);
 }
 void testMissingPairStopsButRefusedPairDoesNotPublish(){
  using namespace Reevengi::HD;YawnControlState s;Host h;h.stop=18;TS_ASSERT(advanceYawnPlayerSeparation(s,1,h));TS_ASSERT_EQUALS(h.pairReads,3U);TS_ASSERT_EQUALS(h.submissions,1U);
  Host refused;refused.failPair=18;TS_ASSERT(!advanceYawnPlayerSeparation(s,1,refused));TS_ASSERT_EQUALS(refused.submissions,0U);
 }
};
