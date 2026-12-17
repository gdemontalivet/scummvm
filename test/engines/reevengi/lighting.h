#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/lighting.h"
#include "engines/reevengi/hd/roomgeometry.h"

class HDLightingTestSuite : public CxxTest::TestSuite {
	Common::Array<byte> fixture() {
		Common::Array<byte> d;
		d.resize(224); memset(d.data(),0,d.size());
		memcpy(d.data(),"SDL\0",4); WRITE_LE_UINT16(d.data()+4,22); WRITE_LE_UINT16(d.data()+6,4);
		WRITE_LE_UINT32(d.data()+20,224);
		const char *names[] = {"Thunder_Light","Draw","mColor","mDir"};
		for (uint i = 0; i < 4; ++i) {
			const uint offset = d.size()-224;
			for (uint c = 0; c <= strlen(names[i]); ++c) d.push_back(names[i][c]);
			byte *e = d.data()+24+i*32;
			e[0] = i == 0 ? 2 : i == 1 ? 11 : 8; e[1] = i == 0 ? 0 : i == 1 ? 3 : 20;
			WRITE_LE_UINT16(e+2,i == 0 ? 0 : i == 3 ? 2 : 1);
			WRITE_LE_UINT32(e+8,offset);
			WRITE_LE_UINT32(e+24,i == 1 ? 152 : i == 2 ? 160 : i == 3 ? 180 : 0);
			WRITE_LE_UINT32(e+28,i == 1 ? 156 : i == 2 ? 164 : i == 3 ? 188 : 0);
		}
		WRITE_LE_UINT32(d.data()+36,0x1e2ea697);
		d[156] = 1;
		WRITE_LE_UINT32(d.data()+160,0x03000000);
		WRITE_LE_FLOAT32(d.data()+164,6); WRITE_LE_FLOAT32(d.data()+168,10); WRITE_LE_FLOAT32(d.data()+172,10);
		WRITE_LE_UINT32(d.data()+184,4); WRITE_LE_FLOAT32(d.data()+192,1); WRITE_LE_FLOAT32(d.data()+204,1);
		return d;
	}
	Reevengi::HD::SceneTimeline roomFixture() {
		using namespace Reevengi::HD;SceneTimeline scene;SceneTimelineTrack unit;unit.kind=2;unit.hashOrIndex=0x60c10879;scene.tracks.push_back(unit);
		SceneTimelineTrack group;group.kind=6;group.name="mGroup";group.propertyType=6;SceneTimelineKey key;key.value.resize(4);WRITE_LE_UINT32(key.value.data(),1);group.keys.push_back(key);scene.tracks.push_back(group);
		SceneTimelineTrack color;color.kind=8;color.name="mColor";color.propertyType=20;
		for(uint i=0;i<2;++i){key.frame=4*i;key.value.resize(16);for(uint c=0;c<4;++c)WRITE_LE_FLOAT32(key.value.data()+4*c,i ? .02f : .2f);color.keys.push_back(key);}scene.tracks.push_back(color);scene.baseTrack=scene.tracks.size()-1;
		color.name="mRevColor";scene.tracks.push_back(color);
		SceneTimelineTrack direction;direction.kind=8;direction.name="mDir";direction.propertyType=20;key.frame=0;for(uint c=0;c<4;++c)WRITE_LE_FLOAT32(key.value.data()+4*c,c==1 ? 1 : 0);direction.keys.push_back(key);scene.tracks.push_back(direction);
		return scene;
	}

public:
	void testReflectionCubeUsesD3DFaceOrderAndUVOrientation(){
		using namespace Reevengi::HD;Common::Array<SceneTexture> textures;textures.resize(6);
		for(uint i=0;i<6;++i){textures[i].width=textures[i].height=2;textures[i].pixels.resize(4);for(auto &pixel:textures[i].pixels)pixel=0xff101010+i*0x10101;}
		const Math::Vector3d axes[]={Math::Vector3d(1,0,0),Math::Vector3d(-1,0,0),Math::Vector3d(0,1,0),Math::Vector3d(0,-1,0),Math::Vector3d(0,0,1),Math::Vector3d(0,0,-1)};
		for(uint i=0;i<6;++i)TS_ASSERT_EQUALS(sampleSceneCubeTexture(textures,0,axes[i]),0xff101010+i*0x10101);
		textures[0].pixels[0]=0xff334455;textures[0].pixels[3]=0xff998877;
		TS_ASSERT_EQUALS(sampleSceneCubeTexture(textures,0,Math::Vector3d(1,.5,.5)),0xff334455U);
		TS_ASSERT_EQUALS(sampleSceneCubeTexture(textures,0,Math::Vector3d(1,-.5,-.5)),0xff998877U);
		TS_ASSERT_EQUALS(sampleSceneCubeTexture(textures,0,Math::Vector3d()),0U);TS_ASSERT_EQUALS(sampleSceneCubeTexture(textures,1,axes[0]),0U);
	}
	void testShadowControllerUsesClassIdentityAndCameraKeysWithoutAllocatingMaps() {
		using namespace Reevengi::HD;SceneTimeline scene;SceneTimelineTrack light;light.kind=2;light.name="PointShadow";light.hashOrIndex=0x49a43f8e;scene.tracks.push_back(light);
		SceneTimelineTrack shadow;shadow.kind=2;shadow.name="Renamed shadow controller";shadow.hashOrIndex=0x237e1eb5;scene.tracks.push_back(shadow);
		SceneTimelineTrack track;track.parentOrSlot=1;track.kind=11;track.propertyType=3;track.name="Draw";
		SceneTimelineKey key;key.value.push_back(0);track.keys.push_back(key);key.frame=15;key.value[0]=1;track.keys.push_back(key);scene.tracks.push_back(track);
		track.name="mStandBy";track.keys[0].value[0]=1;track.keys[1].value[0]=0;scene.tracks.push_back(track);
		track.name="mpTargetLight";track.kind=12;track.keys.resize(1);track.keys[0].value.resize(4);WRITE_LE_UINT32(track.keys[0].value.data(),0);scene.tracks.push_back(track);
		track.name="mMapSize";track.kind=6;track.propertyType=6;WRITE_LE_UINT32(track.keys[0].value.data(),1024);scene.tracks.push_back(track);
		SceneTimelineTrack camera;camera.kind=6;camera.propertyType=6;SceneTimelineKey cameraKey;cameraKey.value.resize(4);camera.keys.push_back(cameraKey);cameraKey.frame=15;camera.keys.push_back(cameraKey);scene.baseTrack=scene.tracks.size();scene.tracks.push_back(camera);
		Common::Array<Common::Array<RoomGeometryShadow>> samples;Common::String error;
		TS_ASSERT(decodeRoomShadows(scene,3,samples,error));TS_ASSERT_EQUALS(samples.size(),3U);TS_ASSERT_EQUALS(samples[0].size(),1U);
		TS_ASSERT_EQUALS(samples[0][0].unit,1U);TS_ASSERT_EQUALS(samples[0][0].kind,0x237e1eb5U);
		TS_ASSERT(!samples[0][0].properties[0].value.boolean);TS_ASSERT(samples[1][0].properties[0].value.boolean);TS_ASSERT(samples[2][0].properties[0].value.boolean);
		TS_ASSERT(samples[0][0].properties[1].value.boolean);TS_ASSERT(!samples[1][0].properties[1].value.boolean);
		TS_ASSERT(samples[0][0].properties[2].value.assigned);TS_ASSERT_EQUALS(samples[0][0].properties[2].value.integer,0U);
		TS_ASSERT_EQUALS(samples[0][0].properties[3].value.integer,1024U); // Authored assignment, not a GPU allocation.
		scene.tracks[4].keys[0].value.resize(3);TS_ASSERT(!decodeRoomShadows(scene,2,samples,error));TS_ASSERT_EQUALS(samples.size(),3U);
		TS_ASSERT(!decodeRoomShadows(scene,257,samples,error));TS_ASSERT_EQUALS(samples.size(),3U);
	}
	void testShadowGatedStatePauseAndLateFailureAreTransactional() {
		using namespace Reevengi::HD;SceneTimeline scene;SceneTimelineTrack unit;unit.kind=2;unit.hashOrIndex=0x74482008;scene.tracks.push_back(unit);
		SceneTimelineTrack bias;bias.kind=9;bias.propertyType=12;bias.parentOrSlot=0;bias.name="mShadowDepthBias";
		SceneTimelineKey key;key.frame=10;key.mode=2;key.value.resize(4);WRITE_LE_FLOAT32(key.value.data(),2);bias.keys.push_back(key);scene.tracks.push_back(bias);
		SceneTimelineTrack target;target.kind=12;target.name="mpTargetLight";target.parentOrSlot=0;key.frame=0;key.mode=0;WRITE_LE_UINT32(key.value.data(),0);target.keys.push_back(key);scene.tracks.push_back(target);
		SceneTimelineTrack callback;callback.kind=15;callback.parentOrSlot=0;callback.name="UnsupportedCallback";scene.tracks.push_back(callback);
		Common::Array<SceneShadowBinding> bindings;Common::String error;TS_ASSERT(sceneShadowBindings(scene,bindings));TS_ASSERT_EQUALS(bindings.size(),1U);TS_ASSERT_EQUALS(bindings[0].unsupported.size(),1U);
		Common::Array<SceneShadowValues> values;values.resize(1);values[0].properties.resize(2);SceneTimelineEvaluation eval;eval.apply=true;eval.previous=11;eval.frame=12;
		TS_ASSERT(applySceneShadowProperties(scene,bindings,eval,values,error));TS_ASSERT(!values[0].properties[0].assigned);
		eval.previous=9;eval.frame=10;TS_ASSERT(applySceneShadowProperties(scene,bindings,eval,values,error));TS_ASSERT(values[0].properties[0].assigned);TS_ASSERT_EQUALS(values[0].properties[0].scalar,2);
		WRITE_LE_FLOAT32(scene.tracks[1].keys[0].value.data(),7);eval.apply=false;TS_ASSERT(applySceneShadowProperties(scene,bindings,eval,values,error));TS_ASSERT_EQUALS(values[0].properties[0].scalar,2);
		eval.apply=true;WRITE_LE_UINT32(scene.tracks[2].keys[0].value.data(),999);TS_ASSERT(!applySceneShadowProperties(scene,bindings,eval,values,error));TS_ASSERT_EQUALS(values[0].properties[0].scalar,2);
	}
	void testSpotLightSchedulesRetainConeSpreadAndSpatialGate(){
		using namespace Reevengi::HD;auto scene=roomFixture();scene.tracks[0].hashOrIndex=0x6a2ec243;
		for(const char *name:{"mCone","mSpread"}){SceneTimelineTrack track;track.kind=9;track.propertyType=12;track.name=name;SceneTimelineKey key;key.value.resize(4);WRITE_LE_FLOAT32(key.value.data(),track.name=="mCone" ? 90 : 30);track.keys.push_back(key);scene.tracks.push_back(track);}
		RoomGeometryScene room;Common::String error;TS_ASSERT(decodeRoomLights(scene,2,room.lights,error));if(room.lights.empty() || room.lights[0].empty())return;
		TS_ASSERT_EQUALS(room.lights[0][0].kind,0x6a2ec243U);TS_ASSERT_EQUALS(room.lights[0][0].cone,90);TS_ASSERT_EQUALS(room.lights[0][0].spread,30);
		Common::Array<Math::Vector3d> positions,normals,colors;positions.push_back(Math::Vector3d(0,50,0));normals.push_back(Math::Vector3d(0,-1,0));positions.push_back(Math::Vector3d(50,0,0));normals.push_back(Math::Vector3d(-1,0,0));
		TS_ASSERT(roomGeometryVertexLighting(room,0,positions,normals,1,colors,error));TS_ASSERT(colors[0].x()>0);TS_ASSERT_EQUALS(colors[1].length(),0);
	}
	void testNormalMapsUseAlphaGreenAndOriginalTangentHandedness(){
		using namespace Reevengi::HD;const Math::Vector3d n(0,0,1),t(1,0,0),b(0,-1,0);
		const auto flat=sceneNormalMapNormal(0x7fff7f00,n,t,b);
		TS_ASSERT_DELTA(flat.z(),1,.000001f);TS_ASSERT_DELTA(flat.x(),0,.000001f);TS_ASSERT_DELTA(flat.y(),0,.000001f);
		const auto tilted=sceneNormalMapNormal(0xbfff7f00,n,t,b);TS_ASSERT(tilted.x()>.49f);TS_ASSERT(tilted.z()<.88f);
		const auto green=sceneNormalMapNormal(0x7f00bf00,n,t,b),mirrored=sceneNormalMapNormal(0x7f00bf00,n,t,-b);
		TS_ASSERT(green.y()<-.49f);TS_ASSERT_DELTA(mirrored.y(),-green.y(),.000001f);
		TS_ASSERT_EQUALS(sceneNormalMapNormal(0xffffffff,n,Math::Vector3d(),b),n);
		TS_ASSERT_DELTA(sceneNormalMapNormal(0xffffffff,n,t,b).length(),1,.000001f);
	}
	void testFragmentLightingFindsLocalLightMissedByAllTriangleVertices(){
		using namespace Reevengi::HD;RoomGeometryScene room;room.lights.resize(1);RoomGeometryLight light;
		light.kind=0x49a43f8e;light.group=1;light.color=Math::Vector3d(1,1,1);light.position=Math::Vector3d(0,0,-10);light.start=10;light.end=35;room.lights[0].push_back(light);
		RoomDiffuseLighting lighting;Common::String error;TS_ASSERT(prepareRoomDiffuseLighting(room,0,1,lighting,error));
		SceneMesh mesh;for(const auto &v:{Math::Vector3d(-45,-40,0),Math::Vector3d(45,-40,0),Math::Vector3d(0,50,0)}){mesh.vertices.push_back(v);mesh.normals.push_back(Math::Vector3d(0,0,-1));}
		Common::Array<Math::Vector3d> vertexColors;TS_ASSERT(roomGeometryVertexLighting(room,0,mesh.vertices,mesh.normals,1,vertexColors,error));for(const auto &v:vertexColors)TS_ASSERT_EQUALS(v.length(),0);
		TS_ASSERT(sampleRoomDiffuseLighting(lighting,Math::Vector3d(),Math::Vector3d(0,0,-1)).x()>.1f);
		SceneTriangle tri={};for(uint i=0;i<3;++i){tri.vertex[i]=i;tri.color[i]=255;}mesh.triangles.push_back(tri);
		RoomCamera camera={};camera.position[2]=-100;camera.fovY=60;RoomProjection projection(camera,64,64);Graphics::Surface image;image.create(64,64,Graphics::PixelFormat::createFormatRGBA32());
		Common::Array<float> depth;depth.resize(4096);image.fillRect(image.getRect(),0);for(auto &z:depth)z=1;
		drawPlayer(image,mesh,projection,Math::Vector3d(),0,depth,nullptr,nullptr,nullptr,nullptr,nullptr,&vertexColors);
		byte r,g,b;image.format.colorToRGB(READ_UINT32(image.getBasePtr(32,32)),r,g,b);TS_ASSERT_EQUALS(r,0);
		for(auto &z:depth)z=1;drawPlayer(image,mesh,projection,Math::Vector3d(),0,depth,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,0,&lighting);
		image.format.colorToRGB(READ_UINT32(image.getBasePtr(32,32)),r,g,b);TS_ASSERT(r>70);TS_ASSERT(depth[32*64+32]<1);image.free();
		TS_ASSERT(prepareRoomDiffuseLighting(room,0,2,lighting,error));TS_ASSERT_EQUALS(sampleRoomDiffuseLighting(lighting,Math::Vector3d(),Math::Vector3d(0,0,-1)).length(),0);
		auto invalid=mesh.vertices;invalid[0]=Math::Vector3d(1e30f,0,0);vertexColors[0]=Math::Vector3d(123,0,0);
		TS_ASSERT(!roomGeometryVertexLighting(room,0,invalid,mesh.normals,1,vertexColors,error));TS_ASSERT_EQUALS(vertexColors[0].x(),123);
	}
	void testRoomLightCameraKeyLookupClampingAndGroupSelection() {
		using namespace Reevengi::HD;const auto scene=roomFixture();RoomGeometryScene filter,bo;Common::String error;
		TS_ASSERT(decodeRoomLights(scene,2,filter.lights,error));TS_ASSERT(decodeRoomLights(scene,2,bo.lights,error));
		TS_ASSERT_DELTA(filter.lights[1][0].color.x(),.02f,.00001f);TS_ASSERT_DELTA(bo.lights[1][0].color.x(),.02f,.00001f);
		TS_ASSERT(decodeRoomLights(scene,9,bo.lights,error));TS_ASSERT_DELTA(bo.lights[8][0].color.x(),.02f,.00001f);
		Common::Array<Math::Vector3d> positions,normals,colors;positions.push_back(Math::Vector3d());normals.push_back(Math::Vector3d(0,1,0));
		TS_ASSERT(roomGeometryVertexLighting(filter,0,positions,normals,1,colors,error));const float bright=colors[0].x();TS_ASSERT(bright>0);
		TS_ASSERT(roomGeometryVertexLighting(filter,1,positions,normals,1,colors,error));TS_ASSERT_DELTA(colors[0].x(),bright*.1f,.00001f);
		TS_ASSERT(roomGeometryVertexLighting(filter,0,positions,normals,2,colors,error));TS_ASSERT_EQUALS(colors[0].length(),0);
	}
	void testRoomLightingDrawGateAndMalformedProfileAreTransactional() {
		using namespace Reevengi::HD;auto scene=roomFixture();SceneTimelineTrack draw;draw.kind=11;draw.propertyType=3;draw.name="Draw";
		SceneTimelineKey key;key.value.push_back(1);draw.keys.push_back(key);key.frame=4;key.value[0]=0;draw.keys.push_back(key);scene.tracks.push_back(draw);
		RoomGeometryScene room;Common::String error;TS_ASSERT(decodeRoomLights(scene,2,room.lights,error));TS_ASSERT(room.lights[0][0].enabled);TS_ASSERT(!room.lights[1][0].enabled);
		TS_ASSERT(!decodeRoomLights(scene,257,room.lights,error));TS_ASSERT_EQUALS(room.lights.size(),2U);
		TS_ASSERT(!decodeRoomLights(scene,0,room.lights,error));TS_ASSERT_EQUALS(room.lights.size(),2U);
		SceneTimeline empty;TS_ASSERT(decodeRoomLights(empty,2,room.lights,error));TS_ASSERT(room.lights.empty());
	}
	void testSharedObjectRendererUsesWorldNormalsAndKeepsFlashAdditive() {
		using namespace Reevengi::HD;RoomGeometryScene room;Common::String error;TS_ASSERT(decodeRoomLights(roomFixture(),1,room.lights,error));
		SceneMesh mesh;for(const auto &v:{Math::Vector3d(-20,-20,0),Math::Vector3d(20,-20,0),Math::Vector3d(0,20,0)}){mesh.vertices.push_back(v);mesh.normals.push_back(Math::Vector3d(0,0,-1));}
		SceneTriangle tri={};tri.vertex[0]=0;tri.vertex[1]=1;tri.vertex[2]=2;tri.color[0]=tri.color[1]=tri.color[2]=180;tri.material=-1;mesh.triangles.push_back(tri);
		RoomCamera camera={};camera.position[2]=-100;camera.fovY=45;RoomProjection projection(camera,64,64);Graphics::Surface image;image.create(64,64,Graphics::PixelFormat::createFormatRGBA32());
		Common::Array<float> depth;depth.resize(64*64);ActorFlash flash;flash.roomLights=&room;flash.roomCut=0;
		const auto sample=[&](){image.fillRect(image.getRect(),0);for(auto &z:depth)z=1;drawPlayer(image,mesh,projection,Math::Vector3d(),0,depth,nullptr,nullptr,nullptr,&flash);byte r,g,b;image.format.colorToRGB(READ_UINT32(image.getBasePtr(32,32)),r,g,b);return r;};
		const uint base=sample();TS_ASSERT(base>0);flash.color=Math::Vector3d(1,1,1);flash.direction=Math::Vector3d(0,0,-1);flash.strength=1;TS_ASSERT(sample()>base);
		flash.direction=Math::Vector3d(0,0,1);TS_ASSERT_EQUALS(sample(),base);flash.roomLights=nullptr;TS_ASSERT(sample()>base);image.free();
	}

	void testNaturalThunderUsesFlashAgeAndSurvivesLongRenderFrames() {
		using namespace Reevengi::HD;LightningClock clock;uint32 serial=clock.strikes();int32 handled=-1;
		TS_ASSERT_EQUALS(lightningThunderCues(clock,serial,handled),0U); // No old storm on room entry.
		clock.advance(6000,false);TS_ASSERT_EQUALS(lightningThunderCues(clock,serial,handled),0U);
		clock.advance(999,false);TS_ASSERT_EQUALS(lightningThunderCues(clock,serial,handled),0U);
		clock.advance(1,false);TS_ASSERT_EQUALS(lightningThunderCues(clock,serial,handled),1U);
		clock.advance(5000,true);TS_ASSERT_EQUALS(lightningThunderCues(clock,serial,handled),0U);
		clock.advance(2334,false);TS_ASSERT_EQUALS(lightningThunderCues(clock,serial,handled),2U);
		TS_ASSERT_EQUALS(lightningThunderCues(clock,serial,handled),0U);
		clock.advance(8666,false);TS_ASSERT_EQUALS(lightningThunderCues(clock,serial,handled),0U);
		clock.advance(3500,false);TS_ASSERT_EQUALS(lightningThunderCues(clock,serial,handled),3U); // Both boundaries in a stalled render callback.
		TS_ASSERT_EQUALS(lightningThunderCues(clock,serial,handled),0U);
		const uint32 prior=clock.strikes();clock.advance(24000,false);
		TS_ASSERT_EQUALS(clock.strikes(),prior+2);TS_ASSERT_EQUALS(lightningThunderCues(clock,serial,handled),3U);
	}
	void testThunderBanksFollowRecoveredMansionRoomProfiles() {
		using namespace Reevengi::HD;for(uint room:{3U,5U,6U,8U,9U,10U})TS_ASSERT(roomHasThunder(1,room));
		for(uint room:{2U,7U,11U,16U})TS_ASSERT(roomHasThunder(2,room));TS_ASSERT(roomHasThunder(3,20));
		TS_ASSERT(!roomHasThunder(1,0x12));TS_ASSERT(!roomHasThunder(2,3));TS_ASSERT(!roomHasThunder(9,255));
	}
	void testLightningLayerAndSourceActorExceptionsStayIndependent(){using namespace Reevengi::HD;
		TS_ASSERT_EQUALS(roomLightningLayer(1,6,1),-1);TS_ASSERT_EQUALS(roomLightningLayer(1,6,2),1);TS_ASSERT_EQUALS(roomLightningLayer(2,11,3),2);TS_ASSERT_EQUALS(roomLightningLayer(1,7,3),-1);
		TS_ASSERT(!roomLightningLightsActors(1,6,3));TS_ASSERT(!roomLightningLightsActors(1,3,3));TS_ASSERT(!roomLightningLightsActors(1,3,18));TS_ASSERT(roomLightningLightsActors(1,6,0));TS_ASSERT(roomLightningLightsActors(1,5,3));
	}
	void testThunderUsesIrregularCameraKeysAndPerViewColour(){using namespace Reevengi::HD;
		auto d=fixture();ThunderLight light;Common::String error;TS_ASSERT(decodeThunderLight(d,light,error));light.cameraFrames.push_back(0);light.cameraFrames.push_back(1);light.cameraFrames.push_back(9);
		TS_ASSERT_DELTA(light.direction(1).y(),1,.00001f);TS_ASSERT_DELTA(light.direction(2).x(),1,.00001f);TS_ASSERT_DELTA(light.direction(100).x(),1,.00001f);
		LightKey key;key.frame=9;key.value=Math::Vector3d(1,2,3);light.colors.push_back(key);TS_ASSERT_EQUALS(light.colorAt(1),Math::Vector3d(6,10,10));TS_ASSERT_EQUALS(light.colorAt(2),key.value);
	}

	void testThunderStrikeRequestsAreSeparateFromBrightnessChangesAndPause() {
		using namespace Reevengi::HD;LightningClock clock;
		clock.advance(6001,false);TS_ASSERT_EQUALS(clock.strikes(),1U);
		clock.advance(25,false);clock.advance(100,false);TS_ASSERT_EQUALS(clock.strikes(),1U);
		clock.advance(11999,true);TS_ASSERT_EQUALS(clock.strikes(),1U);
		clock.trigger();TS_ASSERT_EQUALS(clock.strikes(),2U);
	}
	void testAuthoredLightValuesRetainGatesAndMissingAssignmentsWithoutInventingDefaults() {
		using namespace Reevengi::HD; SceneTimeline scene; SceneTimelineTrack unit; unit.kind=2; unit.hashOrIndex=0x49a43f8e; scene.tracks.push_back(unit);
		SceneTimelineTrack color; color.kind=8; color.propertyType=20; color.name="mColor";
		for (uint i=0;i<2;++i) {
			SceneTimelineKey key; key.frame=i*10; key.mode=i ? 2 : 0; key.value.resize(16);
			for (uint c=0;c<4;++c) WRITE_LE_FLOAT32(key.value.data()+c*4,i+1);
			color.keys.push_back(key);
		}
		scene.tracks.push_back(color); SceneTimelineTrack draw; draw.kind=11; draw.propertyType=3; draw.name="Draw";
		SceneTimelineKey key; key.value.push_back(0); draw.keys.push_back(key); scene.tracks.push_back(draw);
		SceneTimelineTrack resource; resource.kind=13; resource.propertyType=128; scene.tracks.push_back(resource);
		Common::Array<SceneLightBinding> bindings; TS_ASSERT(sceneLightBindings(scene,bindings)); TS_ASSERT_EQUALS(bindings.size(),1U); if (bindings.empty()) return;
		TS_ASSERT_EQUALS(bindings[0].properties.size(),2U); TS_ASSERT_EQUALS(bindings[0].unsupported.size(),1U);
		Common::Array<SceneLightValues> values; values.resize(1); values[0].properties.resize(2); Common::String error; SceneTimelineEvaluation evaluation;
		TS_ASSERT(applySceneLightProperties(scene,bindings,evaluation,values,error)); TS_ASSERT(!values[0].properties[0].assigned);
		evaluation.apply=true; evaluation.previous=-1;
		TS_ASSERT(applySceneLightProperties(scene,bindings,evaluation,values,error)); TS_ASSERT(values[0].properties[0].assigned); TS_ASSERT_EQUALS(values[0].properties[0].vector.x(),1);
		TS_ASSERT(values[0].properties[1].assigned); TS_ASSERT(!values[0].properties[1].boolean);
		evaluation.frame=11; evaluation.previous=10; TS_ASSERT(applySceneLightProperties(scene,bindings,evaluation,values,error)); TS_ASSERT_EQUALS(values[0].properties[0].vector.x(),1);
		evaluation.previous=9; TS_ASSERT(applySceneLightProperties(scene,bindings,evaluation,values,error)); TS_ASSERT_EQUALS(values[0].properties[0].vector.x(),2);
		values[0].properties[0].vector=Math::Vector4d(3,3,3,3); bindings[0].properties[1]=999;
		TS_ASSERT(!applySceneLightProperties(scene,bindings,evaluation,values,error)); TS_ASSERT_EQUALS(values[0].properties[0].vector.x(),3);
	}
	void testThunderTrackParsingAndSteppedDirection() {
		using namespace Reevengi::HD;
		ThunderLight light; Common::String error;
		TS_ASSERT(decodeThunderLight(fixture(),light,error));
		TS_ASSERT(error.empty()); TS_ASSERT(light.enabled); TS_ASSERT_EQUALS(light.directions.size(),2U);
		TS_ASSERT_DELTA(light.color.x(),6,0.0001f);
		TS_ASSERT_DELTA(light.direction(0).y(),1,0.0001f);
		TS_ASSERT_DELTA(light.direction(1).x(),1,0.0001f);
		TS_ASSERT_DELTA(light.direction(100).x(),1,0.0001f);
	}
	void testMalformedTracksNeverPublishPartialLight() {
		using namespace Reevengi::HD;
		for (uint mode = 0; mode < 10; ++mode) {
			Common::Array<byte> d = fixture();
			if (mode == 0) d[4] = 20;
			if (mode == 1) WRITE_LE_UINT32(d.data()+20,0xffffffff);
			if (mode == 2) WRITE_LE_UINT32(d.data()+32,0xffffffff);
			if (mode == 3) WRITE_LE_UINT16(d.data()+122,513);
			if (mode == 4) WRITE_LE_UINT32(d.data()+148,0xffffffff);
			if (mode == 5) WRITE_LE_UINT32(d.data()+184,0);
			if (mode == 6) WRITE_LE_UINT32(d.data()+192,0x7fc00000);
			if (mode == 7) d[156] = 2;
			if (mode == 8) d[88] = 9;
			if (mode == 9) WRITE_LE_UINT32(d.data()+180,0x04000000);
			ThunderLight light; light.enabled = true; Common::String error;
			TS_ASSERT(!decodeThunderLight(d,light,error));
			TS_ASSERT(!light.enabled); TS_ASSERT(light.directions.empty()); TS_ASSERT(!error.empty());
		}
	}
	void testAbsentThunderIsSupportedAndDoesNotInventLight() {
		using namespace Reevengi::HD;
		Common::Array<byte> d = fixture(); d[224] = 'X';
		ThunderLight light; Common::String error;
		TS_ASSERT(decodeThunderLight(d,light,error)); TS_ASSERT(!light.enabled); TS_ASSERT(light.directions.empty());
	}
	void testClockPulsePauseAndIndependentCadence() {
		using namespace Reevengi::HD;
		LightningClock a,b;
		TS_ASSERT_EQUALS(a.level(),0); a.advance(6000,false); a.advance(25,false);
		TS_ASSERT_EQUALS(a.level(),255); TS_ASSERT(!a.advance(400,true)); TS_ASSERT_EQUALS(a.level(),255);
		a.advance(125,false); TS_ASSERT_EQUALS(a.level(),0);
		a.advance(60,false); TS_ASSERT_EQUALS(a.level(),217);
		a.advance(270,false); TS_ASSERT_EQUALS(a.level(),0);
		a.trigger(); a.advance(25,false); TS_ASSERT_EQUALS(a.level(),255);
		b.trigger(); for (uint i = 0; i < 12025; ++i) b.advance(1,false);
		TS_ASSERT_EQUALS(a.level(),b.level());
	}
	void testBlendEndpointsAndBounds() {
		using namespace Reevengi::HD;
		Graphics::Surface base,out; base.create(2,1,Graphics::PixelFormat::createFormatRGBA32()); out.create(2,1,base.format);
		base.fillRect(base.getRect(),base.format.RGBToColor(10,40,80));
		Common::Array<byte> flash; flash.resize(8);
		for (uint i = 0; i < 2; ++i) WRITE_UINT32(flash.data()+i*4,base.format.RGBToColor(210,140,100));
		TS_ASSERT(blendLightning(out,base,flash,0)); TS_ASSERT_EQUALS(READ_UINT32(out.getPixels()),READ_UINT32(base.getPixels()));
		TS_ASSERT(blendLightning(out,base,flash,255)); TS_ASSERT_EQUALS(READ_UINT32(out.getPixels()),READ_UINT32(flash.data()));
		TS_ASSERT(blendLightning(out,base,flash,128));
		byte r,g,b; out.format.colorToRGB(READ_UINT32(out.getPixels()),r,g,b); TS_ASSERT_EQUALS(r,110); TS_ASSERT_EQUALS(g,90); TS_ASSERT_EQUALS(b,90);
		TS_ASSERT_EQUALS(READ_UINT32(base.getPixels()),base.format.RGBToColor(10,40,80));
		flash.resize(7); TS_ASSERT(!blendLightning(out,base,flash,255));
		base.free(); out.free();
	}
	void testDirectionalCharacterFlashDoesNotLightOppositeFace() {
		using namespace Reevengi::HD;
		ActorFlash flash; flash.direction = Math::Vector3d(0,1,0); flash.color = Math::Vector3d(6,10,10); flash.strength = 1;
		const Math::Vector3d lit = flashContribution(Math::Vector3d(0,1,0),flash);
		TS_ASSERT_DELTA(lit.x(),0.84f,0.0001f); TS_ASSERT_DELTA(lit.y(),1.4f,0.0001f);
		TS_ASSERT_EQUALS(flashContribution(Math::Vector3d(0,-1,0),flash).length(),0);
		TS_ASSERT_EQUALS(flashContribution(Math::Vector3d(1,0,0),flash).length(),0);
		flash.strength = 0; TS_ASSERT_EQUALS(flashContribution(Math::Vector3d(0,1,0),flash).length(),0);
	}
};
