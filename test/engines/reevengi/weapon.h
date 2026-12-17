#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/weapon.h"
class HDWeaponTestSuite : public CxxTest::TestSuite {
	Common::Array<Reevengi::HD::MotionClip> clips() {
		using namespace Reevengi::HD; Common::Array<MotionClip> result; result.resize(0x22e);
		for (uint i=0;i<result.size();++i) {
			result[i].frames=32; result[i].loopFrame=(i>=0x221 && i<=0x229) ? 0 : -1;
			MotionTrack track; track.boneId=255; track.usage=4; MotionKey key; track.keys.push_back(key);
			key.frame=31; key.value=Math::Vector4d(0,0,31,0); track.keys.push_back(key); result[i].tracks.push_back(track);
		}
		result[0x220].frames=17; result[0x22d].frames=37; return result;
	}
public:
	void testWeaponNoticeEntryOccursOnceAndClearsEvenWithoutAControllerTick() {
		using namespace Reevengi::HD; KnifeState state; state.phase=KnifeState::kReady; state.motion=0x222;
		KnifeInput input; input.ready=true; input.attack=true; KnifeStep step;
		TS_ASSERT(advanceKnife(state,clips(),34,input,step)); TS_ASSERT(state.actionEntry);
		TS_ASSERT_EQUALS(state.phase,KnifeState::kSwing); TS_ASSERT_EQUALS(state.frame,1);
		TS_ASSERT(advanceKnife(state,clips(),1,input,step)); TS_ASSERT(!state.actionEntry); TS_ASSERT_EQUALS(state.frame,1);
		TS_ASSERT(advanceKnife(state,clips(),100,input,step)); TS_ASSERT(!state.actionEntry); TS_ASSERT_EQUALS(state.frame,4);
	}
	void testThreeHeightsSingleFrameEightQueryRecoveryAndHeldRepeat() {
		using namespace Reevengi::HD; const Common::Array<MotionClip> motions=clips();
		for (uint height=0;height<3;++height) {
			KnifeState state; KnifeStep step; KnifeInput input; input.ready=true; input.height=height;
			for (uint i=0;i<8;++i) TS_ASSERT(advanceKnife(state,motions,100,input,step));
			TS_ASSERT_EQUALS(state.phase,KnifeState::kReady); TS_ASSERT_EQUALS(state.motion,0x221+height);
			input.attack=true; uint hits=0;
			for (uint i=0;i<4;++i) { TS_ASSERT(advanceKnife(state,motions,100,input,step)); hits+=step.hitCheck; }
			TS_ASSERT_EQUALS(state.phase,KnifeState::kSwing); TS_ASSERT_EQUALS(state.motion,0x22a+height); TS_ASSERT_EQUALS(hits,1U);
			for (uint i=0;i<5;++i) { TS_ASSERT(advanceKnife(state,motions,100,input,step)); hits+=step.hitCheck; }
			TS_ASSERT_EQUALS(hits,1U);
			for (uint i=0;i<8;++i) { TS_ASSERT(advanceKnife(state,motions,100,input,step)); hits+=step.hitCheck; }
			TS_ASSERT_EQUALS(hits,2U);
			input.ready=false; input.attack=false;
			for (uint i=0;i<30;++i) TS_ASSERT(advanceKnife(state,motions,100,input,step));
			TS_ASSERT_EQUALS(state.phase,KnifeState::kLowered);
		}
	}
	void testUpdateChunkingAndInvalidInputsDoNotLoseRootOrPublishState() {
		using namespace Reevengi::HD; Common::Array<MotionClip> motions=clips();
		KnifeState a,b; KnifeInput input; input.ready=true; input.attack=true; KnifeStep sa,sb; uint ha=0,hb=0; Math::Vector3d pa,pb;
		for (uint i=0;i<100;++i) { TS_ASSERT(advanceKnife(a,motions,10,input,sa)); ha+=sa.hitCheck; pa+=sa.translation; }
		for (uint i=0;i<10;++i) { TS_ASSERT(advanceKnife(b,motions,100,input,sb)); hb+=sb.hitCheck; pb+=sb.translation; }
		TS_ASSERT_EQUALS(a.phase,b.phase); TS_ASSERT_EQUALS(a.motion,b.motion); TS_ASSERT_EQUALS(a.frame,b.frame); TS_ASSERT_EQUALS(ha,hb); TS_ASSERT_DELTA(pa.z(),pb.z(),0.0001f);
		const KnifeState before=a; input.height=3; sa.yaw=5;
		TS_ASSERT(!advanceKnife(a,motions,100,input,sa)); TS_ASSERT_EQUALS(a.frame,before.frame); TS_ASSERT_EQUALS(sa.yaw,5);
		input.height=1; a.motion=99999;
		TS_ASSERT(!advanceKnife(a,motions,100,input,sa)); TS_ASSERT_EQUALS(a.motion,99999U);
	}
	void testCooldownStartsDecrementingOnTheEntryUpdate() {
		using namespace Reevengi::HD; const Common::Array<MotionClip> motions=clips();
		KnifeState state; state.phase=KnifeState::kReady; state.motion=0x222;
		KnifeInput input; input.ready=true; input.attack=true; KnifeStep step;
		TS_ASSERT(advanceKnife(state,motions,34,input,step));
		TS_ASSERT_EQUALS(state.phase,KnifeState::kSwing); TS_ASSERT_EQUALS(state.cooldown,31);
	}
	void testHitQueryRetainsFrameEightRootBeforeTheDisplayPoseAdvances() {
		using namespace Reevengi::HD; const Common::Array<MotionClip> motions=clips();
		KnifeState state; state.phase=KnifeState::kSwing; state.motion=0x22b; state.frame=7; state.cooldown=20;
		KnifeInput input; input.ready=true; KnifeStep step;
		TS_ASSERT(advanceKnife(state,motions,100,input,step)); TS_ASSERT(step.hitCheck);
		TS_ASSERT_EQUALS(step.hitMotion,0x22bU); TS_ASSERT_EQUALS(state.frame,10);
		TS_ASSERT_DELTA(step.hitTranslation.z(),1,0.0001f); TS_ASSERT_DELTA(step.translation.z(),3,0.0001f);
	}
	void testRotatingLoopsComposeInThePriorRootFrame() {
		using namespace Reevengi::HD; MotionClip clip; clip.frames=3; clip.loopFrame=0;
		MotionTrack position; position.boneId=255; position.usage=4; MotionKey key; position.keys.push_back(key); key.frame=2; key.value=Math::Vector4d(0,0,10,0); position.keys.push_back(key); clip.tracks.push_back(position);
		MotionTrack rotation; rotation.boneId=255; rotation.usage=3; key.frame=0; key.value=Math::Vector4d(0,0,0,1); rotation.keys.push_back(key); key.frame=2; key.value=Math::Vector4d(0,sinf(float(M_PI)/4),0,cosf(float(M_PI)/4)); rotation.keys.push_back(key); clip.tracks.push_back(rotation);
		Math::Vector3d delta; float yaw=0, frame=0;
		TS_ASSERT(loopedPlanarRoot(clip,0,4,delta,yaw,frame)); TS_ASSERT_DELTA(delta.x(),10,0.0001f); TS_ASSERT_DELTA(delta.z(),10,0.0001f); TS_ASSERT_DELTA(yaw,float(M_PI),0.0001f);
		TS_ASSERT(loopedPlanarRoot(clip,0,8,delta,yaw,frame)); TS_ASSERT_DELTA(delta.length(),0,0.0001f);
		clip.loopFrame=2; delta=Math::Vector3d(4,5,6); yaw=7; frame=8;
		TS_ASSERT(!loopedPlanarRoot(clip,0,4,delta,yaw,frame)); TS_ASSERT_EQUALS(delta.x(),4); TS_ASSERT_EQUALS(yaw,7); TS_ASSERT_EQUALS(frame,8);
	}
	void testWeaponUsesAnimationIdRatherThanArrayIndexAndRetainsFullHandTransform() {
		using namespace Reevengi::HD; SceneMesh mesh; mesh.vertices.push_back(Math::Vector3d(1,2,3));
		Common::Array<PlayerBone> bones; bones.resize(2); bones[0].animationId=14; bones[1].animationId=9;
		Common::Array<Math::Matrix4> pose; pose.resize(2); pose[1].setToIdentity(); pose[1](0,0)=0; pose[1](0,2)=1; pose[1](2,0)=-1; pose[1](2,2)=0; pose[1](1,3)=100;
		Common::Array<Math::Vector3d> output; TS_ASSERT(attachKnife(mesh,bones,pose,output)); TS_ASSERT_EQUALS(output[0].x(),3); TS_ASSERT_EQUALS(output[0].y(),102); TS_ASSERT_EQUALS(output[0].z(),-1);
		bones[1].animationId=13; TS_ASSERT(!attachKnife(mesh,bones,pose,output)); TS_ASSERT_EQUALS(output[0].y(),102);
	}
};
