#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/handgun.h"
#include "engines/reevengi/hd/enemycombat.h"
class HDHandgunTestSuite : public CxxTest::TestSuite {
	Common::Array<Reevengi::HD::MotionClip> clips() {
		using namespace Reevengi::HD; Common::Array<MotionClip> result; result.resize(0x235);
		for (uint i=0;i<result.size();++i) {
			result[i].frames=24; result[i].loopFrame=(i>=0x221 && i<=0x229) ? 0 : -1;
			MotionTrack track; track.boneId=255; track.usage=4; MotionKey key; track.keys.push_back(key);
			key.frame=60; key.value=Math::Vector4d(0,0,60,0); track.keys.push_back(key); result[i].tracks.push_back(track);
		}
		result[0x220].frames=9; result[0x234].frames=61; return result;
	}
public:
 void testMagnumReloadUsesItsLongReleaseAndCueWithoutShotgunShells(){
  using namespace Reevengi::HD;auto motions=clips();motions[0x234].frames=88;
  HandgunState state;state.phase=HandgunState::kReady;state.motion=0x222;HandgunInput input;input.ready=input.reload=true;HandgunStep step;
  TS_ASSERT(advanceHandgun(state,motions,34,input,0,8,step,6,true));TS_ASSERT(step.reload);TS_ASSERT_EQUALS(state.phase,HandgunState::kReload);
  uint cues=0,shells=0;input.ready=input.reload=false;
  for(uint i=0;i<60;++i){TS_ASSERT(advanceHandgun(state,motions,34,input,6,2,step,6,true));cues+=step.reloadSound;shells+=step.shellSounds;TS_ASSERT_EQUALS(state.phase,HandgunState::kReload);}
  TS_ASSERT_EQUALS(cues,1U);TS_ASSERT_EQUALS(shells,0U);
  for(uint i=0;i<50;++i)TS_ASSERT(advanceHandgun(state,motions,34,input,6,2,step,6,true));
  TS_ASSERT_EQUALS(state.phase,HandgunState::kLowered);
 }
 void testMagnumReleaseKeepsFireUntilFrameThirteen(){
  using namespace Reevengi::HD;auto motions=clips();HandgunState state;state.phase=HandgunState::kReady;state.motion=0x222;HandgunInput input;input.ready=input.attack=true;HandgunStep step;
  TS_ASSERT(advanceHandgun(state,motions,34,input,6,0,step,6,true));TS_ASSERT(step.shot);input.ready=input.attack=false;
  for(uint i=0;i<11;++i){TS_ASSERT(advanceHandgun(state,motions,34,input,5,0,step,6,true));TS_ASSERT_EQUALS(state.phase,HandgunState::kFire);TS_ASSERT(!step.shot);}
  for(uint i=0;i<4;++i)TS_ASSERT(advanceHandgun(state,motions,34,input,5,0,step,6,true));TS_ASSERT_DIFFERS(state.phase,HandgunState::kFire);
 }
	void testAllAimHeightsFireOnEntryOnlyAndRecoverToLocomotion() {
		using namespace Reevengi::HD; const auto motions=clips();
		for (uint height=0;height<3;++height) {
			HandgunState state; HandgunInput input; HandgunStep step; input.ready=true; input.height=height;
			for (uint i=0;i<6;++i) TS_ASSERT(advanceHandgun(state,motions,100,input,15,0,step));
			TS_ASSERT_EQUALS(state.phase,HandgunState::kReady); TS_ASSERT_EQUALS(state.motion,0x221+height);
			input.attack=true; TS_ASSERT(advanceHandgun(state,motions,34,input,15,0,step)); TS_ASSERT(step.shot);
			TS_ASSERT_EQUALS(step.shotMotion,0x230+height); TS_ASSERT_EQUALS(step.shotTranslation.z(),0); TS_ASSERT_EQUALS(state.cooldown,23);
			for (uint i=0;i<6;++i) { TS_ASSERT(advanceHandgun(state,motions,100,input,14,0,step)); TS_ASSERT(!step.shot); }
			input.attack=false; input.ready=false;
			for (uint i=0;i<30;++i) TS_ASSERT(advanceHandgun(state,motions,100,input,14,0,step));
			TS_ASSERT_EQUALS(state.phase,HandgunState::kLowered);
		}
	}
	void testEmptyClickIsLatchedAndReloadCommitsOnceWithFrameSevenCue() {
		using namespace Reevengi::HD; const auto motions=clips(); HandgunState state; state.phase=HandgunState::kReady; state.motion=0x222;
		HandgunInput input; input.ready=true; input.attack=true; HandgunStep step;
		TS_ASSERT(advanceHandgun(state,motions,100,input,0,0,step)); TS_ASSERT(step.empty); TS_ASSERT(!step.shot);
		TS_ASSERT(advanceHandgun(state,motions,100,input,0,0,step)); TS_ASSERT(!step.empty);
		input.attack=false; TS_ASSERT(advanceHandgun(state,motions,34,input,0,0,step));
		input.attack=true; TS_ASSERT(advanceHandgun(state,motions,34,input,0,0,step)); TS_ASSERT(step.empty);
		TS_ASSERT(advanceHandgun(state,motions,34,input,0,5,step)); TS_ASSERT(step.reload); TS_ASSERT(!step.shot); TS_ASSERT(!step.reloadSound);
		uint cues=0; input.attack=false;
		for (uint i=0;i<15;++i) { TS_ASSERT(advanceHandgun(state,motions,100,input,5,0,step)); TS_ASSERT(!step.reload); cues+=step.reloadSound; }
		TS_ASSERT_EQUALS(cues,1U); input.ready=false;
		for (uint i=0;i<30;++i) TS_ASSERT(advanceHandgun(state,motions,100,input,5,0,step));
		TS_ASSERT_EQUALS(state.phase,HandgunState::kLowered);
	}
	void testChunkingRetainsShotOriginAndInvalidMotionDoesNotPublish() {
		using namespace Reevengi::HD; const auto motions=clips(); HandgunState a,b; HandgunInput input; input.ready=true; input.attack=true;
		HandgunStep sa,sb; uint ha=0,hb=0; Math::Vector3d pa,pb;
		for (uint i=0;i<100;++i) { TS_ASSERT(advanceHandgun(a,motions,10,input,15-ha,0,sa)); ha+=sa.shot; pa+=sa.translation; }
		for (uint i=0;i<10;++i) { TS_ASSERT(advanceHandgun(b,motions,100,input,15-hb,0,sb)); hb+=sb.shot; pb+=sb.translation; }
		TS_ASSERT_EQUALS(a.phase,b.phase); TS_ASSERT_EQUALS(a.frame,b.frame); TS_ASSERT_EQUALS(a.clock,b.clock); TS_ASSERT_EQUALS(ha,hb); TS_ASSERT_DELTA(pa.z(),pb.z(),0.001f);
		const auto prior=a; input.height=3; sa.yaw=17; TS_ASSERT(!advanceHandgun(a,motions,100,input,15,0,sa)); TS_ASSERT_EQUALS(a.frame,prior.frame); TS_ASSERT_EQUALS(sa.yaw,17);
	}
	void testSourceGunVolumeHasRangeAndAimPitchAndRejectsBehindAndWalls() {
		using namespace Reevengi::HD; KnifeCapsule body; body.bottom=Math::Vector3d(0,0,1000); body.radius=20; body.height=180;
		TS_ASSERT(handgunVolumeContact(1,Math::Vector3d(),0,body)); TS_ASSERT(!knifeVolumeContact(1,Math::Vector3d(),0,body));
		TS_ASSERT(!handgunVolumeContact(0,Math::Vector3d(),0,body)); TS_ASSERT(!handgunVolumeContact(2,Math::Vector3d(),0,body));
		TS_ASSERT(!handgunVolumeContact(1,Math::Vector3d(),float(M_PI),body));
		body.bottom.z()=1600; TS_ASSERT(!handgunVolumeContact(1,Math::Vector3d(),0,body));
		Common::Array<KnifeTarget> targets; KnifeTarget far,near; far.actor=7; far.position=Math::Vector3d(0,0,1000); body.bottom.z()=1000; far.capsules.push_back(body);
		near=far; near.actor=9; near.position.z()=500; near.capsules[0].bottom.z()=500; targets.push_back(far); targets.push_back(near);
		SceneMesh walls; Common::Array<uint> selected; TS_ASSERT(selectHandgunTargets(1,Math::Vector3d(),0,Math::Vector3d(0,100,0),walls,targets,selected));
		TS_ASSERT_EQUALS(selected.size(),2U); TS_ASSERT_EQUALS(selected[0],9U);
		walls.vertices.push_back(Math::Vector3d(-1000,-1000,250)); walls.vertices.push_back(Math::Vector3d(1000,-1000,250)); walls.vertices.push_back(Math::Vector3d(0,2000,250));
		SceneTriangle face; face.vertex[0]=0; face.vertex[1]=1; face.vertex[2]=2; walls.triangles.push_back(face);
		TS_ASSERT(selectHandgunTargets(1,Math::Vector3d(),0,Math::Vector3d(0,100,0),walls,targets,selected)); TS_ASSERT(selected.empty());
	}
 void testShotgunCapacityAndOriginalReloadMarkers() {
  using namespace Reevengi::HD;auto motions=clips();motions[0x234].frames=70;
  HandgunState state;state.phase=HandgunState::kReady;state.motion=0x222;HandgunInput input;input.ready=true;input.reload=true;HandgunStep step;
  TS_ASSERT(advanceHandgun(state,motions,34,input,5,20,step,6));TS_ASSERT(step.reload);TS_ASSERT(!step.reloadSound);
  input.reload=false;
  for(uint i=0;i<11;++i){TS_ASSERT(advanceHandgun(state,motions,33,input,6,19,step,6));TS_ASSERT(!step.reloadSound);}
  uint cues=0,shells=0;for(uint i=0;i<20;++i){TS_ASSERT(advanceHandgun(state,motions,100,input,6,19,step,6));cues+=step.reloadSound;shells+=step.shellSounds;TS_ASSERT(!step.reload);}
  TS_ASSERT_EQUALS(cues,1U);TS_ASSERT_EQUALS(shells,2U);
  const auto before=state;TS_ASSERT(!advanceHandgun(state,motions,100,input,7,19,step,6));TS_ASSERT_EQUALS(state.frame,before.frame);
 }
};
