#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/cinematic.h"
#include "engines/reevengi/hd/roomgeometry.h"

class HDCinematicTestSuite : public CxxTest::TestSuite {
	Reevengi::HD::SceneTimelineTrack control(bool scalar,float value,byte mode=0) {
		using namespace Reevengi::HD;
		SceneTimelineTrack track; track.kind=scalar ? 9 : 6; track.propertyType=scalar ? 12 : 6;
		SceneTimelineKey key; key.mode=mode; key.value.resize(4);
		if (scalar) WRITE_LE_FLOAT32(key.value.data(),value); else WRITE_LE_UINT32(key.value.data(),uint32(value));
		track.keys.push_back(key); return track;
	}
	Reevengi::HD::CinematicDefinition fixture() {
		using namespace Reevengi::HD;
		CinematicDefinition scene; scene.name="fixture"; scene.timeline.frames=11;
		scene.stageTrack=0; scene.roomTrack=1; scene.cutTrack=2; scene.cameraClipTrack=3;
		scene.cameraFrameTrack=4; scene.cameraSpeedTrack=5; scene.nearTrack=6; scene.farTrack=7;
		for (uint i=0;i<4;++i) scene.timeline.tracks.push_back(control(false,i==0 ? 1 : 0));
		scene.timeline.tracks.push_back(control(true,0,1)); scene.timeline.tracks.push_back(control(true,0));
		scene.timeline.tracks.push_back(control(true,1)); scene.timeline.tracks.push_back(control(true,100));
		scene.timeline.tracks.push_back(control(false,0)); scene.timeline.tracks.push_back(control(true,0,1)); scene.timeline.tracks.push_back(control(true,0));
		CinematicScreen screen; screen.stage=1; scene.screens.push_back(screen);
		CameraMotion camera; camera.frames=11; MotionKey a,b; a.value=Math::Vector4d(0,0,-10,0);
		camera.position.keys.push_back(a); a.value=Math::Vector4d(0,0,0,0); camera.target.keys.push_back(a);
		a.value=Math::Vector4d(0,0,0,1); camera.rotation.keys.push_back(a); scene.cameras.push_back(camera);
		CinematicActorAsset actor; actor.clipTrack=8; actor.frameTrack=9; actor.speedTrack=10;
		PlayerBone bone; bone.localBind.setToIdentity(); bone.inverseBind.setToIdentity(); actor.model.bones.push_back(bone);
		ModelStreams *streams=new ModelStreams; streams->metadata.resize(284); memset(streams->metadata.data(),0,284);
		memcpy(streams->metadata.data(),"MOD",3); streams->metadata[4]=210; WRITE_LE_UINT16(streams->metadata.data()+6,1); WRITE_LE_UINT32(streams->metadata.data()+36,132);
		for (uint i=0;i<4;++i) WRITE_LE_FLOAT32(streams->metadata.data()+220+i*20,1);
		actor.model.mesh.streams=Common::SharedPtr<const ModelStreams>(streams);
		actor.model.mesh.vertices.push_back(Math::Vector3d(-1,0,0));actor.model.mesh.normals.push_back(Math::Vector3d(1,1,0)); SkinWeights skin; skin.weight[0]=1; actor.model.mesh.skin.push_back(skin);
		MotionClip clip; clip.frames=11; MotionTrack position; position.usage=1;
		a.frame=0; a.value=Math::Vector4d(0,0,0,0); b.frame=10; b.value=Math::Vector4d(10,0,0,0);
		position.keys.push_back(a); position.keys.push_back(b); clip.tracks.push_back(position);
		position.usage=4; position.boneId=255; clip.tracks.push_back(position); actor.motions.push_back(clip); scene.actors.push_back(actor);
		return scene;
	}
public:
 void testTangentSkinningUsesForwardScaleAndStaysOrthogonalToInverseScaledNormal(){
  using namespace Reevengi::HD;auto scene=fixture();scene.actors[0].model.mesh.tangents.push_back(Math::Vector3d(1,-1,0));
  CinematicState state;Common::String error;TS_ASSERT(beginCinematic(scene,state,error));auto &a=state.actors[0];
  a.transform.position=Math::Vector3d(300,400,500);a.transform.scale=Math::Vector3d(2,1,1);a.transform.rotation=Math::Vector4d(0,0,sqrtf(.5f),sqrtf(.5f));
  TS_ASSERT(updateCinematicModels(scene,state,error));const auto t=state.actors[0].tangents[0],n=state.actors[0].normals[0];
  TS_ASSERT_DELTA(t.x(),1/sqrtf(5.f),.000002f);TS_ASSERT_DELTA(t.y(),2/sqrtf(5.f),.000002f);TS_ASSERT_DELTA(t.length(),1,.000002f);TS_ASSERT_DELTA(Math::Vector3d::dotProduct(t,n),0,.000002f);
  state.actors[0].transform.scale.x()=0;TS_ASSERT(!updateCinematicModels(scene,state,error));TS_ASSERT_EQUALS(state.actors[0].tangents[0],t);
  scene.actors[0].model.mesh.tangents[0]=Math::Vector3d();state.actors[0].transform.scale=Math::Vector3d(1,1,1);TS_ASSERT(updateCinematicModels(scene,state,error));TS_ASSERT_EQUALS(state.actors[0].tangents[0],Math::Vector3d());TS_ASSERT_DELTA(state.actors[0].normals[0].length(),1,.000002f);
 }
 void testPointLightUsesOriginalFullModelSphereInsteadOfVisibleVertexBounds(){
  using namespace Reevengi::HD;auto scene=fixture();auto &asset=scene.actors[0];
  auto streams=Common::SharedPtr<ModelStreams>(new ModelStreams(*asset.model.mesh.streams));asset.model.mesh.streams=streams;
  const float sphere[]={0,50,0,10};for(uint i=0;i<4;++i)WRITE_LE_FLOAT32(streams->metadata.data()+0x40+4*i,sphere[i]);
  RoomDiffuseLighting source,posed;RoomGeometryLight point;point.kind=0x49a43f8e;point.position=Math::Vector3d(0,200,0);point.color=Math::Vector3d(1,.5f,.25f);point.start=100;point.end=200;source.points.push_back(point);
  CinematicActorPose actor;Common::String error;TS_ASSERT(cinematicActorLighting(asset,actor,source,posed,error));TS_ASSERT(posed.points.empty());
  ShaderSHCoefficients expected;TS_ASSERT(preparePointSH(point.position.getData(),point.color.getData(),100,200,sphere,expected,error));
  for(uint c=0;c<3;++c)for(uint k=0;k<9;++k)TS_ASSERT_DELTA(posed.ambient.channel[c][k],expected.channel[c][k],.000002f);
  actor.transform.position.y()=200;TS_ASSERT(cinematicActorLighting(asset,actor,source,posed,error));TS_ASSERT(fabsf(posed.ambient.channel[0][0]-expected.channel[0][0])>.01f);
  const auto before=posed;asset.model.mesh.streams.reset();TS_ASSERT(!cinematicActorLighting(asset,actor,source,posed,error));TS_ASSERT_EQUALS(memcmp(&posed.ambient,&before.ambient,sizeof(posed.ambient)),0);
 }
 void testLiveCinematicLightsHonorColorDirectionDrawAndModelGroup(){
  using namespace Reevengi::HD;CinematicDefinition scene;CinematicState state;scene.timeline.tracks.resize(5);
  scene.timeline.tracks[0].hashOrIndex=0x5982031d;
  const char *names[]={"mGroup","mColor","mDir","Draw"};SceneLightBinding b;b.unit=0;
  for(uint i=0;i<4;++i){scene.timeline.tracks[i+1].name=names[i];b.properties.push_back(i+1);}scene.lights.push_back(b);state.lights.resize(1);state.lights[0].properties.resize(4);
  auto &p=state.lights[0].properties;for(auto &v:p)v.assigned=true;p[0].integer=1;p[1].vector=Math::Vector4d(1,.2f,.1f,0);p[2].vector=Math::Vector4d(0,1,0,0);p[3].boolean=true;
  RoomDiffuseLighting light;Common::String error;TS_ASSERT(cinematicDiffuseLighting(scene,state,light,error));
  const auto front=sampleRoomDiffuseLighting(light,Math::Vector3d(),Math::Vector3d(0,1,0)),back=sampleRoomDiffuseLighting(light,Math::Vector3d(),Math::Vector3d(0,-1,0));
  TS_ASSERT(fabsf(front.x()-back.x())>.5f);TS_ASSERT(front.x()>front.y() && front.y()>front.z());
  p[0].integer=0x80000000;TS_ASSERT(cinematicDiffuseLighting(scene,state,light,error));TS_ASSERT_EQUALS(sampleRoomDiffuseLighting(light,Math::Vector3d(),Math::Vector3d(0,1,0)),Math::Vector3d());
  p[0].integer=1;p[3].boolean=false;TS_ASSERT(cinematicDiffuseLighting(scene,state,light,error));TS_ASSERT_EQUALS(sampleRoomDiffuseLighting(light,Math::Vector3d(),Math::Vector3d(0,1,0)),Math::Vector3d());
  const auto before=light;state.lights.clear();TS_ASSERT(!cinematicDiffuseLighting(scene,state,light,error));TS_ASSERT_EQUALS(memcmp(&light.ambient,&before.ambient,sizeof(light.ambient)),0);
 }

 void testAnimatedNormalsFollowActorRotationAndInverseScaleWithoutTranslation(){
  using namespace Reevengi::HD;auto scene=fixture();CinematicState state;Common::String error;TS_ASSERT(beginCinematic(scene,state,error));
  auto &actor=state.actors[0];actor.transform.position=Math::Vector3d(500,600,700);actor.transform.scale=Math::Vector3d(2,1,1);actor.transform.rotation=Math::Vector4d(0,0,sqrtf(.5f),sqrtf(.5f));
  TS_ASSERT(updateCinematicModels(scene,state,error));TS_ASSERT_EQUALS(state.actors[0].normals.size(),1U);const auto n=state.actors[0].normals[0];
  TS_ASSERT_DELTA(n.x(),-2/sqrtf(5.f),.000002f);TS_ASSERT_DELTA(n.y(),1/sqrtf(5.f),.000002f);TS_ASSERT_DELTA(n.z(),0,.000002f);TS_ASSERT_DELTA(n.length(),1,.000002f);
  state.actors[0].transform.scale.x()=0;const auto previous=state.actors[0].normals;TS_ASSERT(!updateCinematicModels(scene,state,error));TS_ASSERT_EQUALS(state.actors[0].normals[0],previous[0]);
 }
 void testAuthoredPositionSetterDoesNotAccumulateAndHonorsPause(){
  using namespace Reevengi::HD;auto scene=fixture();SceneTimelineTrack track;track.kind=8;track.propertyType=20;SceneTimelineKey key;key.value.resize(16);memset(key.value.data(),0,16);WRITE_LE_FLOAT32(key.value.data(),2);track.keys.push_back(key);scene.actors[0].positionTrack=scene.timeline.tracks.size();scene.timeline.tracks.push_back(track);
  CinematicState state;Common::String error;TS_ASSERT(beginCinematic(scene,state,error));TS_ASSERT_EQUALS(state.actors[0].transform.position,Math::Vector3d(2,0,0));
  SceneTimelineEvaluation sample;sample.apply=true;sample.previous=0;sample.frame=1;TS_ASSERT(applyCinematicProperties(scene,sample,state,error));TS_ASSERT(updateCinematicModels(scene,state,error));TS_ASSERT_EQUALS(state.actors[0].transform.position,Math::Vector3d(2,0,0));
  sample.frame=2;sample.previous=1;TS_ASSERT(applyCinematicProperties(scene,sample,state,error));TS_ASSERT_EQUALS(state.actors[0].transform.position,Math::Vector3d(2,0,0));
  state.actors[0].transform.position=Math::Vector3d(3,4,5);sample.apply=false;TS_ASSERT(applyCinematicProperties(scene,sample,state,error));TS_ASSERT_EQUALS(state.actors[0].transform.position,Math::Vector3d(3,4,5));
  scene.actors[0].positionTrack=999;sample.apply=true;TS_ASSERT(!applyCinematicProperties(scene,sample,state,error));TS_ASSERT_EQUALS(state.actors[0].transform.position,Math::Vector3d(3,4,5));
 }
	void testNullMotionUsesBindPoseWithoutMovingTheActorAndRebindsOnReturn() {
		using namespace Reevengi::HD; CinematicDefinition scene=fixture(); CinematicState state; Common::String error;
		TS_ASSERT(beginCinematic(scene,state,error));
		scene.actors[0].motions.push_back(MotionClip()); state.actors[0].clip=1; state.actors[0].visible=false;
		state.actors[0].transform.position=Math::Vector3d(4,5,6); state.actors[0].root.previousPosition=Math::Vector3d(7,8,9);
		TS_ASSERT(updateCinematicModels(scene,state,error)); TS_ASSERT_EQUALS(state.actors[0].vertices.size(),1U);
		TS_ASSERT_EQUALS(state.actors[0].vertices[0],Math::Vector3d(3,5,6));
		TS_ASSERT_EQUALS(state.actors[0].jointRows.count,1U); TS_ASSERT_EQUALS(state.actors[0].root.previousPosition.x(),0);
		TS_ASSERT_EQUALS(state.actors[0].transform.position,Math::Vector3d(4,5,6));
		state.actors[0].visible=true;
		TS_ASSERT(updateCinematicModels(scene,state,error)); TS_ASSERT_EQUALS(state.actors[0].transform.position,Math::Vector3d(4,5,6));
		SceneTimelineEvaluation sample; sample.apply=true; sample.frame=5; sample.previous=0;
		TS_ASSERT(applyCinematicProperties(scene,sample,state,error)); TS_ASSERT(updateCinematicModels(scene,state,error));
		TS_ASSERT_EQUALS(state.actors[0].clip,0U); TS_ASSERT_EQUALS(state.actors[0].vertices.size(),1U);
		TS_ASSERT_EQUALS(state.actors[0].transform.position,Math::Vector3d(4,5,6));
		state.actors[0].clip=99; TS_ASSERT(updateCinematicModels(scene,state,error)); TS_ASSERT_EQUALS(state.actors[0].vertices[0],Math::Vector3d(3,5,6));
		state.actors[0].clip=256; TS_ASSERT(!updateCinematicModels(scene,state,error));
	}
	void testRichardPartsSelectWoundedBodyWithoutTheAlternateBody() {
		using namespace Reevengi::HD;
		SceneTimeline scene; SceneTimelineTrack unit; unit.kind=2; unit.hashOrIndex=0x33304d55; scene.tracks.push_back(unit);
		Common::Array<uint> groups; Common::String error;
		TS_ASSERT(sceneActorInitialParts(scene,0,groups,error)); TS_ASSERT_EQUALS(groups.size(),1U); TS_ASSERT_EQUALS(groups[0],0U);
		SceneTimelineTrack clear; clear.kind=15; clear.propertyType=28; clear.name="AllOff"; clear.parentOrSlot=0;
		SceneTimelineKey key; key.mode=2; key.value.resize(4); WRITE_LE_UINT32(key.value.data(),0); clear.keys.push_back(key); scene.tracks.push_back(clear);
		SceneTimelineTrack part; part.kind=11; part.propertyType=3; part.name="PartsDisp"; part.parentOrSlot=0;
		key.mode=0; key.value.resize(1); key.value[0]=1; part.keys.push_back(key);
		scene.tracks.push_back(part); part.hashOrIndex=1; scene.tracks.push_back(part);
		part.hashOrIndex=2; part.keys[0].value[0]=0; scene.tracks.push_back(part);
		TS_ASSERT(sceneActorInitialParts(scene,0,groups,error)); TS_ASSERT_EQUALS(groups.size(),2U);
		TS_ASSERT_EQUALS(groups[0],0U); TS_ASSERT_EQUALS(groups[1],1U);
		// A later override cannot be silently compiled away.
		scene.tracks[3].keys[0].frame=1; TS_ASSERT(!sceneActorInitialParts(scene,0,groups,error));
		TS_ASSERT_EQUALS(groups.size(),2U); TS_ASSERT_EQUALS(groups[1],1U);
	}
	void testPartsSetupRefusesCallbacksOrderingAliasesAndInvalidBits() {
		using namespace Reevengi::HD;
		SceneTimeline scene; SceneTimelineTrack unit; unit.kind=2; unit.hashOrIndex=0x33304d55; scene.tracks.push_back(unit);
		SceneTimelineTrack clear; clear.kind=15; clear.propertyType=28; clear.name="AllOff"; clear.parentOrSlot=0;
		SceneTimelineKey key; key.mode=2; key.value.resize(4); WRITE_LE_UINT32(key.value.data(),0); clear.keys.push_back(key); scene.tracks.push_back(clear);
		SceneTimelineTrack part; part.kind=11; part.propertyType=3; part.name="PartsDisp"; part.parentOrSlot=0;
		key.mode=0; key.value.resize(1); key.value[0]=1; part.keys.push_back(key); scene.tracks.push_back(part);
		Common::Array<uint> groups; groups.push_back(47); Common::String error;
		const SceneTimeline original=scene;
		for (uint fault=0;fault<11;++fault) {
			scene=original;
			if (fault==0) scene.tracks[1].name="Destroy";
			if (fault==1) scene.tracks[1].keys[0].value[0]=1;
			if (fault==2) scene.tracks[1].keys[0].mode=0;
			if (fault==3) scene.tracks[1].propertyType=24;
			if (fault==4) scene.tracks[2].hashOrIndex=512;
			if (fault==5) scene.tracks[2].keys[0].value[0]=2;
			if (fault==6) scene.tracks.push_back(scene.tracks[2]);
			if (fault==7) scene.tracks[1]=original.tracks[2];
			if (fault==8) scene.tracks[2].keys.push_back(key);
			if (fault==9) scene.tracks[0].hashOrIndex=0;
			if (fault==10) scene.tracks[2].keys[0].mode=2;
			TS_ASSERT(!sceneActorInitialParts(scene,0,groups,error)); TS_ASSERT_EQUALS(groups.size(),1U); TS_ASSERT_EQUALS(groups[0],47U);
		}
		TS_ASSERT(!sceneActorInitialParts(original,99,groups,error));
	}
	void testAuthoredDrawTrackHidesAPropUntilItsKeyWithoutStoppingItsAnimation() {
		using namespace Reevengi::HD; CinematicDefinition scene=fixture(); CinematicState state; Common::String error;
		SceneTimelineTrack draw; draw.kind=11; draw.propertyType=3;
		SceneTimelineKey key; key.frame=0; key.value.push_back(0); draw.keys.push_back(key);
		key.frame=5; key.value[0]=1; draw.keys.push_back(key);
		scene.actors[0].drawTrack=scene.timeline.tracks.size(); scene.timeline.tracks.push_back(draw);
		TS_ASSERT(beginCinematic(scene,state,error)); TS_ASSERT(!state.actors[0].visible);
		SceneTimelineEvaluation sample; sample.apply=true; sample.frame=4; sample.previous=0;
		TS_ASSERT(applyCinematicProperties(scene,sample,state,error)); TS_ASSERT(updateCinematicModels(scene,state,error));
		TS_ASSERT(!state.actors[0].visible); TS_ASSERT_EQUALS(state.actors[0].frame,4);
		sample.frame=5; sample.previous=4; TS_ASSERT(applyCinematicProperties(scene,sample,state,error)); TS_ASSERT(state.actors[0].visible);
		sample.apply=false; sample.frame=0; TS_ASSERT(applyCinematicProperties(scene,sample,state,error)); TS_ASSERT(state.actors[0].visible);
	}
	void testControllerPhasePrecedesMovementAndHeldMotionAssignmentsRebind() {
		using namespace Reevengi::HD; CinematicDefinition scene=fixture(); CinematicState state; Common::String error;
		TS_ASSERT(beginCinematic(scene,state,error)); if (state.actors.empty()) return;
		TS_ASSERT_EQUALS(state.actors[0].vertices[0].x(),-1);
		SceneTimelineEvaluation sample; sample.apply=true; sample.frame=5; sample.previous=0;
		TS_ASSERT(applyCinematicProperties(scene,sample,state,error));
		TS_ASSERT(state.actors[0].rebind); TS_ASSERT_EQUALS(state.actors[0].frame,5);
		TS_ASSERT_EQUALS(state.actors[0].vertices[0].x(),-1); TS_ASSERT_EQUALS(state.actors[0].root.previousPosition.x(),0);
		TS_ASSERT(updateCinematicModels(scene,state,error));
		TS_ASSERT(!state.actors[0].rebind); TS_ASSERT_EQUALS(state.actors[0].vertices[0].x(),4);
		TS_ASSERT_EQUALS(state.actors[0].root.previousPosition.x(),5); TS_ASSERT_EQUALS(state.actors[0].transform.position.x(),0);
		TS_ASSERT_EQUALS(state.actors[0].jointRows.count,1U); TS_ASSERT_EQUALS(READ_LE_FLOAT32(state.actors[0].jointRows.data.data()+12),5);
		sample.frame=8; sample.previous=5;
		TS_ASSERT(applyCinematicProperties(scene,sample,state,error)); TS_ASSERT(updateCinematicModels(scene,state,error));
		TS_ASSERT_EQUALS(state.actors[0].vertices[0].x(),7); TS_ASSERT_EQUALS(state.actors[0].transform.position.x(),0);
	}
	void testQuantizationAndWithheldPropertyEvaluation() {
		using namespace Reevengi::HD; CinematicDefinition scene=fixture(); CinematicState state; Common::String error;
		TS_ASSERT(beginCinematic(scene,state,error)); if (state.actors.empty()) return;
		SceneTimelineEvaluation sample; sample.apply=true; sample.frame=5.75f; sample.previous=0.25f; sample.quantized=true;
		TS_ASSERT(applyCinematicProperties(scene,sample,state,error)); TS_ASSERT_EQUALS(state.cameraFrame,5); TS_ASSERT_EQUALS(state.actors[0].frame,5);
		TS_ASSERT(updateCinematicModels(scene,state,error));
		sample.apply=false; sample.frame=9;
		TS_ASSERT(applyCinematicProperties(scene,sample,state,error)); TS_ASSERT(!state.actors[0].rebind);
		TS_ASSERT_EQUALS(state.cameraFrame,5); TS_ASSERT_EQUALS(state.actors[0].frame,5);
	}
	void testMalformedReplacementAndLateMovementFailurePublishNoPartialState() {
		using namespace Reevengi::HD; CinematicDefinition scene=fixture(); CinematicState state; Common::String error;
		TS_ASSERT(beginCinematic(scene,state,error)); if (state.actors.empty()) return;
		const CinematicState before=state; scene.actors[0].speedTrack=999;
		SceneTimelineEvaluation sample; sample.apply=true; sample.frame=7;
		TS_ASSERT(!applyCinematicProperties(scene,sample,state,error)); TS_ASSERT(!beginCinematic(scene,state,error));
		TS_ASSERT_EQUALS(state.name,before.name); TS_ASSERT_EQUALS(state.actors[0].frame,before.actors[0].frame);
		scene=fixture(); scene.actors.push_back(scene.actors[0]); state.actors.push_back(state.actors[0]);
		state.actors[0].frame=7; state.actors[1].clip=999;
		TS_ASSERT(!updateCinematicModels(scene,state,error));
		TS_ASSERT_EQUALS(state.actors[0].vertices[0].x(),-1); TS_ASSERT_EQUALS(state.actors[0].root.previousPosition.x(),0);
		TS_ASSERT_EQUALS(READ_LE_FLOAT32(state.actors[0].jointRows.data.data()+12),0);
	}
};
