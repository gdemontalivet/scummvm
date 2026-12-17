#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/yawnweaponframe.h"
#include <limits>
class HDYawnWeaponFrameTestSuite:public CxxTest::TestSuite {public:
 void testEveryAimAndHeadingMapsCurrentMuzzleThirtyUnitsIntoQueryFrame(){
  using namespace Reevengi::HD;
  for(uint height=0;height<3;++height)for(float yaw:{0.f,.7f,1.57079637f,-3.14159274f}){
   Math::Matrix4 inverse;const Math::Vector3d hand(10,120,30);TS_ASSERT(prepareYawnWeaponFrame(height,yaw,hand,inverse));
   auto local=hand;inverse.transform(&local,true);TS_ASSERT_DELTA(local.x(),0,.001f);TS_ASSERT_DELTA(local.y(),0,.001f);TS_ASSERT_DELTA(local.z(),30,.001f);
  }
 }
 void testInvalidFrameDoesNotPublishAndModelWorldBindingUsesRowMajorConvention(){
  using namespace Reevengi::HD;Math::Matrix4 inverse;inverse.setToIdentity();inverse.setPosition(Math::Vector3d(1,2,3));
  TS_ASSERT(!prepareYawnWeaponFrame(3,0,Math::Vector3d(),inverse));TS_ASSERT_EQUALS(inverse.getPosition(),Math::Vector3d(1,2,3));
  TS_ASSERT(!prepareYawnWeaponFrame(0,std::numeric_limits<float>::infinity(),Math::Vector3d(),inverse));TS_ASSERT_EQUALS(inverse.getPosition(),Math::Vector3d(1,2,3));
  EnemyModel model;model.bones.resize(1);model.bones[0].animationId=20;EnemyActor actor;actor.scale=1;actor.position=Math::Vector3d(100,200,300);actor.yaw=1.57079637f;actor.bonePose.resize(1);actor.bonePose[0].setToIdentity();actor.bonePose[0].setPosition(Math::Vector3d(10,20,30));
  YawnModelWeaponPose pose(model,actor);Math::Matrix4 world;bool present=false;TS_ASSERT(pose.weaponBone(20,world,present));TS_ASSERT(present);
  TS_ASSERT_DELTA(world.getPosition().x(),130,.001f);TS_ASSERT_DELTA(world.getPosition().y(),220,.001f);TS_ASSERT_DELTA(world.getPosition().z(),290,.001f);
  TS_ASSERT(pose.weaponBone(19,world,present));TS_ASSERT(!present);actor.bonePose.clear();TS_ASSERT(!pose.weaponBone(20,world,present));
 }
};
