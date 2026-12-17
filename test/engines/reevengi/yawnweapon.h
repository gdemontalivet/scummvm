#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/yawnweapon.h"
#include <limits>
class HDYawnWeaponTestSuite : public CxxTest::TestSuite {
 class Host : public Reevengi::HD::YawnWeaponPoseHost {public:
  uint reads=0,missing=~0U,refuse=~0U,nonfinite=~0U;byte ids[28]={};bool roll=false;
  bool weaponBone(byte id,Math::Matrix4 &world,bool &present)override {
   ids[reads++]=id;if(id==refuse)return false;present=id!=missing;
   world.setToIdentity();world.setPosition(Math::Vector3d(id*10,id*20,id*30));
   if(roll){world(0,0)=0;world(0,1)=-1;world(1,0)=1;world(1,1)=0;}
   if(id==nonfinite)world(0,0)=std::numeric_limits<float>::infinity();return true;
  }
 };
 Math::Matrix4 identity() {Math::Matrix4 result;result.setToIdentity();return result;}
 Reevengi::HD::YawnWeaponMidpoint point(uint bone,float x,float y,float z) {
  Reevengi::HD::YawnWeaponMidpoint result;result.bone=bone;result.point=Math::Vector3d(x,y,z);return result;
 }
public:
 void testInitialProfilePreservesAllTwentyEightBonesAndFixedDimensions() {
  using namespace Reevengi::HD;Host host;KnifeTarget target;target.actor=7;
  TS_ASSERT(buildYawnWeaponTarget(Math::Vector3d(100,200,300),identity(),host,target));
  TS_ASSERT_EQUALS(target.actor,7U);TS_ASSERT_EQUALS(target.position,Math::Vector3d(100,200,300));
  TS_ASSERT_EQUALS(target.capsules.size(),28U);TS_ASSERT_EQUALS(host.reads,28U);TS_ASSERT_EQUALS(host.ids[0],1);
  TS_ASSERT_EQUALS(target.capsules[0].bottom,Math::Vector3d(10,-5,30));
  TS_ASSERT_EQUALS(target.capsules[0].radius,50.f);TS_ASSERT_EQUALS(target.capsules[0].height,50.f);
  for(uint i=1;i<28;++i){TS_ASSERT_EQUALS(host.ids[i],i+19);TS_ASSERT_EQUALS(target.capsules[i].radius,40.f);TS_ASSERT_EQUALS(target.capsules[i].height,20.f);}
 }
 void testBroadOffsetUsesVictimRootRotationButDetailedMidpointUsesBoneRotation() {
  using namespace Reevengi::HD;Host host;host.roll=true;Math::Matrix4 root=identity();
  root(0,0)=0;root(0,1)=-1;root(1,0)=1;root(1,1)=0;root.setPosition(Math::Vector3d(800,900,1000));
  KnifeTarget target;TS_ASSERT(buildYawnWeaponTarget(Math::Vector3d(),root,host,target));
  TS_ASSERT_EQUALS(target.capsules[0].bottom,Math::Vector3d(35,20,30));
  TS_ASSERT_EQUALS(target.capsules[1].bottom,Math::Vector3d(220,400,600));
  host.reads=0;Common::Array<YawnWeaponMidpoint> points;
  TS_ASSERT(sampleYawnWeaponMidpoints(identity(),host,points));
  TS_ASSERT_EQUALS(points[0].point,Math::Vector3d(10,20,30));TS_ASSERT_EQUALS(points[1].bone,20U);
  TS_ASSERT_EQUALS(points[1].point,Math::Vector3d(210,400,600));
  TS_ASSERT(points[1].point!=target.capsules[1].bottom+Math::Vector3d(0,10,0));
 }
 void testMissingBoneUsesVictimPositionForBroadAndAttackerRootForDetailed() {
  using namespace Reevengi::HD;Host host;host.missing=20;KnifeTarget target;
  Math::Matrix4 victim=identity();victim.setPosition(Math::Vector3d(900,1000,1100));
  TS_ASSERT(buildYawnWeaponTarget(Math::Vector3d(100,200,300),victim,host,target));
  TS_ASSERT_EQUALS(target.capsules[1].bottom,Math::Vector3d(100,180,300));
  host.reads=0;Math::Matrix4 attacker=identity();attacker.setPosition(Math::Vector3d(400,500,600));
  Common::Array<YawnWeaponMidpoint> points;TS_ASSERT(sampleYawnWeaponMidpoints(attacker,host,points));
  TS_ASSERT_EQUALS(points[1].bone,0U);TS_ASSERT_EQUALS(points[1].point,Math::Vector3d(400,490,600));
 }
 void testBroadUsesConstantHomogeneousOneAndDetailedDividesByFullMatrixW() {
  using namespace Reevengi::HD;Host host;host.missing=20;Math::Matrix4 matrix=identity();matrix(3,3)=2;
  matrix.setPosition(Math::Vector3d(400,500,600));KnifeTarget target;
  TS_ASSERT(buildYawnWeaponTarget(Math::Vector3d(100,200,300),matrix,host,target));
  TS_ASSERT_EQUALS(target.capsules[1].bottom,Math::Vector3d(100,180,300));
  host.reads=0;Common::Array<YawnWeaponMidpoint> points;TS_ASSERT(sampleYawnWeaponMidpoints(matrix,host,points));
  TS_ASSERT_EQUALS(points[1].point,Math::Vector3d(200,245,300));
  matrix(3,3)=0;host.reads=0;TS_ASSERT(sampleYawnWeaponMidpoints(matrix,host,points));
  TS_ASSERT_EQUALS(points[1].point,Math::Vector3d());
 }
 void testBroadReadsOnlyBoneTranslationWhileDetailedRequiresItsFullTransform() {
  using namespace Reevengi::HD;Host host;host.nonfinite=20;KnifeTarget target;
  TS_ASSERT(buildYawnWeaponTarget(Math::Vector3d(),identity(),host,target));
  Common::Array<YawnWeaponMidpoint> points;points.push_back(point(99,1,2,3));host.reads=0;
  TS_ASSERT(!sampleYawnWeaponMidpoints(identity(),host,points));TS_ASSERT_EQUALS(points.size(),1U);TS_ASSERT_EQUALS(points[0].bone,99U);
 }
 void testLastPoseFailurePreservesPublishedTargetAndMidpoints() {
  using namespace Reevengi::HD;Host host;host.refuse=46;KnifeTarget target;target.actor=7;
  target.position=Math::Vector3d(1,2,3);KnifeCapsule old;old.radius=9;target.capsules.push_back(old);
  TS_ASSERT(!buildYawnWeaponTarget(Math::Vector3d(),identity(),host,target));
  TS_ASSERT_EQUALS(target.actor,7U);TS_ASSERT_EQUALS(target.position,Math::Vector3d(1,2,3));
  TS_ASSERT_EQUALS(target.capsules.size(),1U);TS_ASSERT_EQUALS(target.capsules[0].radius,9.f);
  Common::Array<YawnWeaponMidpoint> points;points.push_back(point(99,1,2,3));host.reads=0;
  TS_ASSERT(!sampleYawnWeaponMidpoints(identity(),host,points));TS_ASSERT_EQUALS(host.reads,28U);
  TS_ASSERT_EQUALS(points.size(),1U);TS_ASSERT_EQUALS(points[0].bone,99U);
 }
 void testRankingKeepsLaterEqualWinnerAndReturnsZeroWhenAllBehindOrOutOfRange() {
  using namespace Reevengi::HD;Common::Array<YawnWeaponMidpoint> points;
  points.push_back(point(20,0,0,100));points.push_back(point(21,0,0,100));uint bone=88;
  TS_ASSERT(rankYawnWeaponBones(points,identity(),300,bone));TS_ASSERT_EQUALS(bone,21U);
  points[0].point.z()=-100;points[1].point.z()=301;
  TS_ASSERT(rankYawnWeaponBones(points,identity(),300,bone));TS_ASSERT_EQUALS(bone,0U);
  points[1].point.z()=300;TS_ASSERT(rankYawnWeaponBones(points,identity(),300,bone));TS_ASSERT_EQUALS(bone,21U);
 }
 void testHorizontalPenaltyChangesVerticalAngleBeforeTheSecondPenalty() {
  using namespace Reevengi::HD;Common::Array<YawnWeaponMidpoint> points;
  points.push_back(point(20,500,2500,100));points.push_back(point(21,100,1000,100));uint bone=88;
  TS_ASSERT(rankYawnWeaponBones(points,identity(),3000,bone));TS_ASSERT_EQUALS(bone,21U);
 }
 void testRankingFailureIsAtomicAndWeaponRangeUsesClassRatherThanItem() {
  using namespace Reevengi::HD;Common::Array<YawnWeaponMidpoint> points;
  points.push_back(point(20,0,0,100));points.push_back(point(21,std::numeric_limits<float>::infinity(),0,0));uint bone=88;
  TS_ASSERT(!rankYawnWeaponBones(points,identity(),300,bone));TS_ASSERT_EQUALS(bone,88U);
  for(uint c:{1U,6U,7U,9U,10U,11U})TS_ASSERT_EQUALS(yawnWeaponBoneRange(c),300.f);
  TS_ASSERT_EQUALS(yawnWeaponBoneRange(5),500.f);TS_ASSERT_EQUALS(yawnWeaponBoneRange(2),3000.f);
  TS_ASSERT_EQUALS(yawnWeaponBoneRange(4),3000.f);TS_ASSERT_EQUALS(yawnWeaponBoneRange(255),3000.f);
 }
 void testIngressOrsPendingFlagsAndReplacesLatestBoneClassAndClockWithoutConsuming() {
  using namespace Reevengi::HD;YawnControlState state;state.pendingHit.flags=2;state.pendingHit.superDamage=true;
  state.damage.health=1234;state.damage.primary=1;YawnWeaponHitPacket packet;
  packet.flags=5;packet.bone=46;packet.weapon=4;packet.hitClock=10;
  TS_ASSERT(latchYawnWeaponHit(state,packet));TS_ASSERT_EQUALS(state.pendingHit.flags,7U);
  TS_ASSERT_EQUALS(state.pendingHit.bone,46U);TS_ASSERT_EQUALS(state.pendingHit.weapon,4U);
  TS_ASSERT_EQUALS(state.damage.damageScale,10.f);TS_ASSERT_EQUALS(state.damage.health,1234);TS_ASSERT_EQUALS(state.damage.primary,1U);TS_ASSERT(state.pendingHit.superDamage);
  packet.flags=0;packet.bone=1;packet.weapon=2;packet.hitClock=0;
  TS_ASSERT(latchYawnWeaponHit(state,packet));TS_ASSERT_EQUALS(state.pendingHit.flags,7U);TS_ASSERT_EQUALS(state.pendingHit.bone,1U);
  packet.hitClock=std::numeric_limits<float>::infinity();packet.flags=0x80;packet.bone=20;
  TS_ASSERT(!latchYawnWeaponHit(state,packet));TS_ASSERT_EQUALS(state.pendingHit.flags,7U);TS_ASSERT_EQUALS(state.pendingHit.bone,1U);TS_ASSERT_EQUALS(state.damage.damageScale,0.f);
 }
};
