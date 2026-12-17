#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/timeline.h"
#include "engines/reevengi/hd/scene.h"

class HDTimelineTestSuite : public CxxTest::TestSuite {
	Common::Array<byte> fixture() {
		Common::Array<byte> data; data.resize(232); memset(data.data(),0,data.size()); memcpy(data.data(),"SDL",3);
		WRITE_LE_UINT16(data.data()+4,22); WRITE_LE_UINT16(data.data()+6,5); WRITE_LE_UINT32(data.data()+8,123);
		WRITE_LE_UINT32(data.data()+12,0x01000014); WRITE_LE_UINT32(data.data()+16,2); WRITE_LE_UINT32(data.data()+20,232);
		const byte kinds[]={1,3,6,13,12},properties[]={0,0,6,128,2};
		const char *names[]={"Root","ScrManager","mEventCutNo","mpMotionList","mpTarget"};
		for (uint i=0;i<5;++i) {
			const uint at=24+i*32; data[at]=kinds[i]; data[at+1]=properties[i];
			WRITE_LE_UINT32(data.data()+at+8,data.size()-232);
			for (uint c=0;c<=strlen(names[i]);++c) data.push_back(names[i][c]);
			if (i>=2) WRITE_LE_UINT32(data.data()+at+4,1);
		}
		WRITE_LE_UINT32(data.data()+56+12,0x02f5af7d);
		WRITE_LE_UINT16(data.data()+88+2,4); WRITE_LE_UINT64(data.data()+88+16,0x0102030405060708ULL);
		WRITE_LE_UINT32(data.data()+88+24,184); WRITE_LE_UINT32(data.data()+88+28,200);
		const uint frames[]={0,5,5,10},values[]={3,4,7,9};
		for (uint i=0;i<4;++i) { WRITE_LE_UINT32(data.data()+184+i*4,frames[i]); WRITE_LE_UINT32(data.data()+200+i*4,values[i]); }
		WRITE_LE_UINT16(data.data()+120+2,1); WRITE_LE_UINT32(data.data()+120+24,216); WRITE_LE_UINT32(data.data()+120+28,220);
		WRITE_LE_UINT32(data.data()+220,data.size()-232);
		const uint resource=data.size(); data.resize(resource+4); WRITE_LE_UINT32(data.data()+resource,0x76820d81);
		const char *path="event\\fixture\\motion"; for (uint i=0;i<=strlen(path);++i) data.push_back(path[i]);
		WRITE_LE_UINT16(data.data()+152+2,1); WRITE_LE_UINT32(data.data()+152+24,224); WRITE_LE_UINT32(data.data()+152+28,228); WRITE_LE_UINT32(data.data()+228,1);
		return data;
	}
public:
	void testBytePropertyRetainsFourByteKeyStorageWithoutChangingTypedUIntContract() {
		using namespace Reevengi::HD;auto data=fixture();data[89]=4;SceneTimeline scene;Common::String error;
		TS_ASSERT(decodeSceneTimeline(data,scene,error));TS_ASSERT_EQUALS(scene.tracks[2].keys.size(),4U);
		TS_ASSERT_EQUALS(scene.tracks[2].keys[3].value.size(),4U);TS_ASSERT_EQUALS(READ_LE_UINT32(scene.tracks[2].keys[3].value.data()),9U);
		uint32 value=42;TS_ASSERT(!sceneTimelineUInt(scene.tracks[2],10,value));TS_ASSERT_EQUALS(value,42U);
	}
	void testDeathGuiVector2KeysRetainTheirPaddedStorageAndBounds() {
		using namespace Reevengi::HD;Common::Array<byte> data=fixture();data[88]=8;data[89]=34;WRITE_LE_UINT16(data.data()+90,1);
		for(uint i=0;i<4;++i)WRITE_LE_FLOAT32(data.data()+200+i*4,float(i+1));
		SceneTimeline scene;Common::String error;TS_ASSERT(decodeSceneTimeline(data,scene,error));
		TS_ASSERT_EQUALS(scene.tracks[2].propertyType,34);TS_ASSERT_EQUALS(scene.tracks[2].keys[0].value.size(),16U);
		for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(READ_LE_FLOAT32(scene.tracks[2].keys[0].value.data()+i*4),float(i+1));
		WRITE_LE_UINT32(data.data()+88+28,224);TS_ASSERT(!decodeSceneTimeline(data,scene,error));
		TS_ASSERT_EQUALS(READ_LE_FLOAT32(scene.tracks[2].keys[0].value.data()),1);
	}
	void testVectorTracksKeepTheirFourComponentsAndSourceCubicBasis() {
		using namespace Reevengi::HD; SceneTimelineTrack track; track.kind=8; track.propertyType=20;
		for (uint i=0;i<4;++i) {
			SceneTimelineKey key; key.frame=i*10; key.mode=5; key.value.resize(16);
			for (uint c=0;c<4;++c) WRITE_LE_FLOAT32(key.value.data()+4*c,(i==1 ? 10.0f : 0.0f)*(c+1));
			track.keys.push_back(key);
		}
		Math::Vector4d value; bool applied=false; TS_ASSERT(sceneTimelineVector(track,15,14,value,applied)); TS_ASSERT(applied);
		for (uint c=0;c<4;++c) TS_ASSERT_EQUALS(value.getData()[c],5.625f*(c+1));
		track.keys[1].mode=3; TS_ASSERT(sceneTimelineVector(track,15,14,value,applied));
		for (uint c=0;c<4;++c) TS_ASSERT_EQUALS(value.getData()[c],5.0f*(c+1));
		track.keys[1].mode=4; TS_ASSERT(sceneTimelineVector(track,15,14,value,applied));
		TS_ASSERT_EQUALS(value.w(),45);
	}
	void testVectorGatesAndInvalidReplacementPreserveThePublishedValue() {
		using namespace Reevengi::HD; SceneTimelineTrack track; track.kind=8; track.propertyType=21;
		SceneTimelineKey key; key.frame=10; key.mode=2; key.value.resize(16);
		for (uint c=0;c<4;++c) WRITE_LE_FLOAT32(key.value.data()+4*c,c+1);
		track.keys.push_back(key); Math::Vector4d value(9,8,7,6); bool applied=true;
		TS_ASSERT(sceneTimelineVector(track,9,8,value,applied)); TS_ASSERT(!applied); TS_ASSERT_EQUALS(value.x(),9);
		TS_ASSERT(sceneTimelineVector(track,11,9,value,applied)); TS_ASSERT(applied); TS_ASSERT_EQUALS(value.w(),4);
		value=Math::Vector4d(9,8,7,6); TS_ASSERT(sceneTimelineVector(track,11,10,value,applied)); TS_ASSERT(!applied); TS_ASSERT_EQUALS(value.w(),6);
		key.value.resize(15); track.keys[0]=key; applied=true;
		TS_ASSERT(!sceneTimelineVector(track,10,9,value,applied)); TS_ASSERT(applied); TS_ASSERT_EQUALS(value.w(),6);
	}
	void testBooleanAndUnsignedLightControlsPreserveCrossingAssignments() {
		using namespace Reevengi::HD; SceneTimelineTrack track; track.kind=11; track.propertyType=3;
		SceneTimelineKey key; key.frame=0; key.mode=2; key.value.push_back(0); track.keys.push_back(key);
		bool value=true,applied=false; TS_ASSERT(sceneTimelineBool(track,0,-1,value,applied)); TS_ASSERT(applied); TS_ASSERT(!value);
		value=true; TS_ASSERT(sceneTimelineBool(track,1,0,value,applied)); TS_ASSERT(!applied); TS_ASSERT(value);
		track.kind=6; track.propertyType=6; track.keys[0].value.resize(4); WRITE_LE_UINT32(track.keys[0].value.data(),0x80000000);
		uint32 group=7; TS_ASSERT(sceneTimelineGatedUInt(track,0,-1,group,applied)); TS_ASSERT(applied); TS_ASSERT_EQUALS(group,0x80000000U);
		group=7; TS_ASSERT(sceneTimelineGatedUInt(track,1,0,group,applied)); TS_ASSERT(!applied); TS_ASSERT_EQUALS(group,7U);
		TS_ASSERT(!sceneTimelineUInt(track,0,group)); TS_ASSERT_EQUALS(group,7U);
	}
	void testCinematicRootComposesPriorRotationAndNonuniformScale() {
		using namespace Reevengi::HD; SceneActorRoot root; SceneActorTransform actor;
		actor.position=Math::Vector3d(10,20,30); actor.rotation=Math::Vector4d(0,1,0,0); actor.scale=Math::Vector3d(2,3,4);
		TS_ASSERT(applySceneActorRoot(Math::Vector3d(1,2,3),Math::Vector4d(0,0,0,1),root,actor));
		TS_ASSERT_EQUALS(actor.position,Math::Vector3d(8,26,18)); TS_ASSERT_EQUALS(actor.rotation,Math::Vector4d(0,1,0,0));
		TS_ASSERT(applySceneActorRoot(Math::Vector3d(2,3,4),Math::Vector4d(0,1,0,0),root,actor));
		TS_ASSERT_EQUALS(actor.position,Math::Vector3d(6,29,14)); TS_ASSERT_EQUALS(actor.rotation,Math::Vector4d(0,0,0,-1));
		TS_ASSERT(applySceneActorRoot(Math::Vector3d(3,4,5),Math::Vector4d(0,0,0,1),root,actor));
		TS_ASSERT_EQUALS(actor.position,Math::Vector3d(4,32,10)); TS_ASSERT_EQUALS(actor.rotation,Math::Vector4d(0,1,0,0));
		TS_ASSERT_EQUALS(root.previousPosition,Math::Vector3d(3,4,5));
		TS_ASSERT(applySceneActorRoot(Math::Vector3d(3,4,5),Math::Vector4d(0,0,0,1),root,actor)); TS_ASSERT_EQUALS(actor.position,Math::Vector3d(4,32,10));
		TS_ASSERT(!applySceneActorRoot(Math::Vector3d(9,9,9),Math::Vector4d(0,0,0,0),root,actor));
		TS_ASSERT_EQUALS(root.previousPosition,Math::Vector3d(3,4,5)); TS_ASSERT_EQUALS(actor.position,Math::Vector3d(4,32,10));
	}
	void testCinematicPosePublishesWorldVerticesOnlyAfterCompleteSuccess() {
		using namespace Reevengi::HD; SceneActorModel model; PlayerBone bone;
		bone.localBind.setToIdentity(); bone.inverseBind.setToIdentity(); model.bones.push_back(bone);
		model.mesh.vertices.push_back(Math::Vector3d(1,0,0)); SkinWeights skin; skin.weight[0]=1; model.mesh.skin.push_back(skin);
		MotionClip clip; clip.frames=1;
		MotionTrack translation; translation.boneId=255; translation.usage=4; MotionKey key; key.value=Math::Vector4d(3,4,5,0); translation.keys.push_back(key); clip.tracks.push_back(translation);
		MotionTrack rotation; rotation.boneId=255; rotation.usage=3; key.value=Math::Vector4d(0,1,0,0); rotation.keys.push_back(key); clip.tracks.push_back(rotation);
		SceneActorRoot root; SceneActorTransform actor; actor.scale=Math::Vector3d(2,3,4);
		Common::Array<Math::Vector3d> pose; Common::String error;
		TS_ASSERT(bindSceneActorRoot(clip,100,root));
		TS_ASSERT(poseSceneActor(model,clip,100,root,actor,pose,error)); TS_ASSERT_EQUALS(pose.size(),1U); TS_ASSERT_EQUALS(pose[0],Math::Vector3d(2,0,0));
		TS_ASSERT_EQUALS(actor.position,Math::Vector3d());
		clip.tracks.push_back(rotation); TS_ASSERT(!poseSceneActor(model,clip,0,root,actor,pose,error));
		TS_ASSERT_EQUALS(actor.position,Math::Vector3d()); TS_ASSERT_EQUALS(root.previousPosition,Math::Vector3d(3,4,5)); TS_ASSERT_EQUALS(pose[0],Math::Vector3d(2,0,0));
	}
	void testOrdinaryMotionRebindingUsesCurrentRootsAndMissingChannelDefaults() {
		using namespace Reevengi::HD; MotionClip clip; clip.frames=11;
		MotionTrack track; track.boneId=255; track.usage=4; MotionKey a,b; a.value=Math::Vector4d(10,20,30,0); b.frame=10; b.value=Math::Vector4d(20,20,30,0);
		track.keys.push_back(a); track.keys.push_back(b); clip.tracks.push_back(track);
		SceneActorRoot root; SceneActorTransform actor; TS_ASSERT(bindSceneActorRoot(clip,0,root));
		TS_ASSERT_EQUALS(root.previousPosition,Math::Vector3d(10,20,30)); TS_ASSERT_EQUALS(root.previousRotation,Math::Vector4d(0,0,0,1));
		TS_ASSERT(applySceneActorRoot(Math::Vector3d(11,20,30),Math::Vector4d(0,0,0,1),root,actor)); TS_ASSERT_EQUALS(actor.position,Math::Vector3d(1,0,0));
		TS_ASSERT(bindSceneActorRoot(clip,2,root)); TS_ASSERT(applySceneActorRoot(Math::Vector3d(12,20,30),Math::Vector4d(0,0,0,1),root,actor)); TS_ASSERT_EQUALS(actor.position,Math::Vector3d(1,0,0));
		clip.tracks.clear(); TS_ASSERT(bindSceneActorRoot(clip,5,root)); TS_ASSERT_EQUALS(root.previousPosition,Math::Vector3d()); TS_ASSERT_EQUALS(root.previousRotation,Math::Vector4d(0,0,0,1));
	}
	void testCinematicModelSelectionUsesCampaignCostumeAndRetainsExistingChain() {
		using namespace Reevengi::HD;
		TS_ASSERT_EQUALS(selectSceneActorModel(0x100,0,2,false).model,"model\\pl\\pl09\\ep09");
		TS_ASSERT_EQUALS(selectSceneActorModel(0x100,1,2,false).model,"model\\pl\\pl00\\ep00");
		TS_ASSERT_EQUALS(selectSceneActorModel(0x101,1,1,false).model,"model\\pl\\pl0a\\ep0a");
		TS_ASSERT_EQUALS(selectSceneActorModel(0x101,0,1,false).model,"model\\pl\\pl01\\ep01");
		TS_ASSERT_EQUALS(selectSceneActorModel(0x103,0,1,false).model,"model\\pl\\pl0c\\ep0c");
		TS_ASSERT_EQUALS(selectSceneActorModel(0x100,0,0xffffffff,false).model,"model\\pl\\pl00\\ep00");
		// Source fallback accepts every ID except the explicit no-operation value.
		TS_ASSERT_EQUALS(selectSceneActorModel(0xffffffff,1,0,false).model,"model\\pl\\pl03\\ep03");
		TS_ASSERT(!selectSceneActorModel(0xff,1,3,false).replace);
		const SceneActorModelSelection special=selectSceneActorModel(0x101,1,3,false);
		TS_ASSERT(special.replace); TS_ASSERT(special.createChain); TS_ASSERT_EQUALS(special.model,"model\\pl\\pl21\\ep21");
		TS_ASSERT_EQUALS(special.chain,"model\\pl\\pl21\\pl21_chain"); TS_ASSERT_EQUALS(special.collision,"model\\pl\\pl21\\pl21_col");
		TS_ASSERT(!selectSceneActorModel(0x101,1,3,true).replace);
		TS_ASSERT(!selectSceneActorModel(0x101,1,3,true).createChain);
	}
	void testCinematicActorBindingUsesClassAndDirectPropertyParent() {
		using namespace Reevengi::HD; SceneTimeline scene; Common::String error;
		TS_ASSERT(decodeSceneTimeline(fixture(),scene,error));
		scene.tracks[1].kind=2; scene.tracks[1].name="Arbitrary actor name"; scene.tracks[1].hashOrIndex=0x33304d55;
		Common::Array<SceneActorBinding> actors;
		TS_ASSERT(sceneActorBindings(scene,actors,error)); TS_ASSERT_EQUALS(actors.size(),1U); TS_ASSERT_EQUALS(actors[0].unit,1U);
		TS_ASSERT_EQUALS(actors[0].motions,3U); TS_ASSERT_EQUALS(actors[0].model,~0U);
		// A nested object with its own mpModel is not the containing actor's model.
		SceneTimelineTrack nested; nested.kind=2; nested.parentOrSlot=1; scene.tracks.push_back(nested);
		SceneTimelineTrack model=scene.tracks[3]; model.name="mpModel"; model.parentOrSlot=5; model.keys[0].resourceType=0x58a15856;
		scene.tracks.push_back(model); TS_ASSERT(sceneActorBindings(scene,actors,error)); TS_ASSERT_EQUALS(actors[0].model,~0U);
		scene.tracks[6].parentOrSlot=1; TS_ASSERT(sceneActorBindings(scene,actors,error)); TS_ASSERT_EQUALS(actors[0].model,6U);
		scene.tracks.push_back(model); scene.tracks.back().parentOrSlot=1;
		TS_ASSERT(!sceneActorBindings(scene,actors,error)); TS_ASSERT_EQUALS(actors.size(),1U); TS_ASSERT_EQUALS(actors[0].model,6U);
		scene.tracks.remove_at(7); scene.tracks[6].keys[0].resourceType=0x76820d81;
		TS_ASSERT(!sceneActorBindings(scene,actors,error)); TS_ASSERT_EQUALS(actors[0].model,6U);
		scene.tracks[6].keys[0].resourceType=0x58a15856; scene.tracks[6].keys[0].mode=2;
		TS_ASSERT(!sceneActorBindings(scene,actors,error));
	}
	void testSceneClockEvaluatesBeforeAdvancingAndRefreshesAfterPause() {
		using namespace Reevengi::HD; SceneTimeline scene; Common::String error; TS_ASSERT(decodeSceneTimeline(fixture(),scene,error));
		SceneTimelineClock clock; clock.speed=2; TS_ASSERT(beginSceneTimeline(scene,clock)); TS_ASSERT(clock.bound); TS_ASSERT(clock.paused);
		TS_ASSERT(pauseSceneTimeline(clock,false)); SceneTimelineEvaluation evaluation;
		TS_ASSERT(advanceSceneTimeline(scene,0.25f,clock,evaluation)); TS_ASSERT(evaluation.apply); TS_ASSERT(evaluation.quantized);
		TS_ASSERT_EQUALS(evaluation.frame,0); TS_ASSERT_EQUALS(evaluation.previous,-1); TS_ASSERT_EQUALS(clock.frame,0.5f); TS_ASSERT_EQUALS(clock.previous,0);
		TS_ASSERT(pauseSceneTimeline(clock,true)); TS_ASSERT_EQUALS(clock.previous,-0.5f);
		TS_ASSERT(advanceSceneTimeline(scene,1,clock,evaluation)); TS_ASSERT(evaluation.apply); TS_ASSERT_EQUALS(evaluation.frame,0.5f); TS_ASSERT_EQUALS(clock.frame,0.5f);
		TS_ASSERT(advanceSceneTimeline(scene,1,clock,evaluation)); TS_ASSERT(!evaluation.apply); TS_ASSERT_EQUALS(clock.frame,0.5f);
		TS_ASSERT(pauseSceneTimeline(clock,false)); TS_ASSERT(advanceSceneTimeline(scene,100,clock,evaluation)); TS_ASSERT_EQUALS(clock.frame,20);
		clock.frame=0; clock.speed=-1; clock.loop=true; TS_ASSERT(advanceSceneTimeline(scene,1,clock,evaluation)); TS_ASSERT_EQUALS(clock.frame,20); TS_ASSERT_EQUALS(clock.previous,0);
		clock.frame=19; clock.speed=2; TS_ASSERT(advanceSceneTimeline(scene,1,clock,evaluation)); TS_ASSERT_EQUALS(clock.frame,0); TS_ASSERT_EQUALS(clock.previous,-1);
	}
	void testScalarTimelineElapsedLinearCubicAndCrossingModes() {
		using namespace Reevengi::HD; SceneTimelineTrack track; track.kind=9; track.propertyType=12;
		for (uint i=0;i<3;++i) { SceneTimelineKey key; key.frame=i*10; key.mode=5; key.value.resize(4); WRITE_LE_FLOAT32(key.value.data(),i==1 ? 10 : 0); track.keys.push_back(key); }
		float value=99; bool applied=false; TS_ASSERT(sceneTimelineFloat(track,5,-1,value,applied)); TS_ASSERT(applied); TS_ASSERT_EQUALS(value,5.625f);
		track.keys[0].mode=3; TS_ASSERT(sceneTimelineFloat(track,2.5f,-1,value,applied)); TS_ASSERT_EQUALS(value,2.5f);
		track.keys[0].mode=1; TS_ASSERT(sceneTimelineFloat(track,2.5f,-1,value,applied)); TS_ASSERT_EQUALS(value,2.5f);
		track.keys[0].frame=3; track.keys[0].mode=2; value=99;
		TS_ASSERT(sceneTimelineFloat(track,2,-1,value,applied)); TS_ASSERT(!applied); TS_ASSERT_EQUALS(value,99);
		TS_ASSERT(sceneTimelineFloat(track,3,3,value,applied)); TS_ASSERT(applied); TS_ASSERT_EQUALS(value,0);
		value=99; TS_ASSERT(sceneTimelineFloat(track,4,3,value,applied)); TS_ASSERT(!applied); TS_ASSERT_EQUALS(value,99);
		TS_ASSERT(sceneTimelineFloat(track,4,2,value,applied)); TS_ASSERT(applied); TS_ASSERT_EQUALS(value,0);
		track.keys[0].mode=255; TS_ASSERT(sceneTimelineFloat(track,4,3,value,applied)); TS_ASSERT(applied); TS_ASSERT_EQUALS(value,0);
	}
	void testMalformedScalarAndClockInputsPreservePublishedState() {
		using namespace Reevengi::HD; SceneTimelineTrack track; track.kind=9; track.propertyType=12; SceneTimelineKey key; key.value.resize(4); WRITE_LE_UINT32(key.value.data(),0x7fc00000); track.keys.push_back(key);
		float value=99; bool applied=true; TS_ASSERT(!sceneTimelineFloat(track,0,-1,value,applied)); TS_ASSERT_EQUALS(value,99); TS_ASSERT(applied);
		SceneTimeline scene; scene.frames=20; SceneTimelineClock clock; clock.bound=true; clock.frame=3; clock.previous=2; SceneTimelineEvaluation evaluation; evaluation.frame=99;
		TS_ASSERT(!advanceSceneTimeline(scene,1000001,clock,evaluation)); TS_ASSERT_EQUALS(clock.frame,3); TS_ASSERT_EQUALS(clock.previous,2); TS_ASSERT_EQUALS(evaluation.frame,99);
		clock.bound=false; TS_ASSERT(advanceSceneTimeline(scene,1,clock,evaluation)); TS_ASSERT(!evaluation.apply); TS_ASSERT_EQUALS(clock.frame,3);
	}
	void testEmptyPropertyTrackIsRetainedWithoutInventingAValue() {
		using namespace Reevengi::HD; auto data=fixture();
		WRITE_LE_UINT16(data.data()+90,0); WRITE_LE_UINT32(data.data()+112,0); WRITE_LE_UINT32(data.data()+116,0);
		SceneTimeline scene; Common::String error; TS_ASSERT(decodeSceneTimeline(data,scene,error)); TS_ASSERT(scene.tracks[2].keys.empty());
		uint32 value=99; TS_ASSERT(!sceneTimelineUInt(scene.tracks[2],0,value)); TS_ASSERT_EQUALS(value,99U);
	}
	void testSceneDescriptorsRetainHeaderModesBindingsAndReferences() {
		using namespace Reevengi::HD; SceneTimeline scene; Common::String error;
		TS_ASSERT(decodeSceneTimeline(fixture(),scene,error)); TS_ASSERT(error.empty());
		TS_ASSERT_EQUALS(scene.frames,20U); TS_ASSERT_EQUALS(scene.frameMode,1); TS_ASSERT_EQUALS(scene.checksum,123U); TS_ASSERT_EQUALS(scene.baseTrack,2U); TS_ASSERT_EQUALS(scene.tracks.size(),5U);
		TS_ASSERT_EQUALS(scene.tracks[2].unitGroup,0x0102030405060708ULL); TS_ASSERT_EQUALS(scene.tracks[2].keys.size(),4U);
		TS_ASSERT_EQUALS(scene.tracks[3].keys[0].resourceType,0x76820d81U); TS_ASSERT_EQUALS(scene.tracks[3].keys[0].resource,"event\\fixture\\motion");
		TS_ASSERT_EQUALS(READ_LE_UINT32(scene.tracks[4].keys[0].value.data()),1U);
		uint index=99; TS_ASSERT(eventCutTrack(scene,index)); TS_ASSERT_EQUALS(index,2U);
		scene.baseTrack=0; TS_ASSERT(eventCutTrack(scene,index)); TS_ASSERT_EQUALS(index,2U);
		scene.baseTrack=3; index=99; TS_ASSERT(!eventCutTrack(scene,index)); TS_ASSERT_EQUALS(index,99U);
	}
	void testOriginalKeyBoundariesDuplicatesAndUnsignedNegativeConversion() {
		using namespace Reevengi::HD; SceneTimeline scene; Common::String error; TS_ASSERT(decodeSceneTimeline(fixture(),scene,error));
		struct Golden { float frame; uint index,value; };
		const Golden golden[]={{-1,3,9},{-0.5f,0,3},{0,0,3},{4.999f,0,3},{5,2,7},{5.9f,2,7},{9.99f,2,7},{10,3,9},{20,3,9}};
		for (const auto &row:golden) {
			uint index=99; uint32 value=99; TS_ASSERT(sceneTimelineKey(scene.tracks[2],row.frame,index)); TS_ASSERT_EQUALS(index,row.index);
			TS_ASSERT(sceneTimelineUInt(scene.tracks[2],row.frame,value)); TS_ASSERT_EQUALS(value,row.value);
		}
		scene.tracks[2].keys[0].frame=3; uint index=99; TS_ASSERT(sceneTimelineKey(scene.tracks[2],0,index)); TS_ASSERT_EQUALS(index,0U);
	}
	void testNonzeroModesRemainDataAndCannotSilentlyBecomeStepControls() {
		using namespace Reevengi::HD; auto data=fixture(); WRITE_LE_UINT32(data.data()+184,5U<<24);
		SceneTimeline scene; Common::String error; TS_ASSERT(decodeSceneTimeline(data,scene,error)); TS_ASSERT_EQUALS(scene.tracks[2].keys[0].mode,5);
		uint32 value=99; TS_ASSERT(!sceneTimelineUInt(scene.tracks[2],1,value)); TS_ASSERT_EQUALS(value,99U);
	}
	void testMalformedSceneTablesPreservePreviousScene() {
		using namespace Reevengi::HD; SceneTimeline scene; scene.frames=99; Common::String error;
		for (uint failure=0;failure<7;++failure) {
			auto data=fixture();
			if (failure==0) WRITE_LE_UINT32(data.data()+20,32);
			if (failure==1) WRITE_LE_UINT32(data.data()+88+4,2);
			if (failure==2) WRITE_LE_UINT32(data.data()+192,4);
			if (failure==3) WRITE_LE_UINT32(data.data()+220,0xffffffff);
			if (failure==4) WRITE_LE_UINT32(data.data()+228,5);
			if (failure==5) data[89]=255;
			if (failure==6) data.resize(data.size()-1);
			TS_ASSERT(!decodeSceneTimeline(data,scene,error)); TS_ASSERT(!error.empty()); TS_ASSERT_EQUALS(scene.frames,99U); TS_ASSERT(scene.tracks.empty());
		}
	}
};
