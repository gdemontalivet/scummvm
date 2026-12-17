#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/animation.h"
#include "engines/reevengi/hd/camera.h"
#include "math/quat.h"

class HDAnimationTestSuite : public CxxTest::TestSuite {
private:
	Common::Array<byte> motionFixture(uint format, uint usage, uint frames, const byte *payload, uint length, bool bounds) {
		Common::Array<byte> data;
		data.resize(112 + length + (bounds ? 32 : 0));
		memset(data.data(), 0, data.size());
		memcpy(data.data(), "LMT", 3);
		WRITE_LE_UINT16(data.data() + 4, 67);
		WRITE_LE_UINT16(data.data() + 6, 1);
		WRITE_LE_UINT32(data.data() + 8, 12);
		WRITE_LE_UINT32(data.data() + 12, 76);
		WRITE_LE_UINT32(data.data() + 16, 1);
		WRITE_LE_UINT32(data.data() + 20, frames);
		WRITE_LE_UINT32(data.data() + 24, 0xffffffffU);
		data[76] = format; data[77] = usage; data[79] = 20;
		WRITE_LE_FLOAT32(data.data() + 80, 1);
		WRITE_LE_UINT32(data.data() + 84, length);
		WRITE_LE_UINT32(data.data() + 88, length ? 112 : 0);
		WRITE_LE_FLOAT32(data.data() + 104, 1);
		if (length) memcpy(data.data() + 112, payload, length);
		if (bounds) {
			WRITE_LE_UINT32(data.data() + 108, 112 + length);
			for (uint i = 0; i < 4; ++i) WRITE_LE_FLOAT32(data.data() + 112 + length + i * 4, 1);
		}
		return data;
	}

	Common::Array<byte> rigFixture() {
		Common::Array<byte> data;
		data.resize(692);
		memset(data.data(), 0, data.size());
		memcpy(data.data(), "MOD", 3); data[4] = 210;
		WRITE_LE_UINT16(data.data() + 6, 2);
		WRITE_LE_UINT32(data.data() + 36, 132);
		const float minimum[] = {-2, -1, -3}, maximum[] = {7, 5, 4};
		for (uint i = 0; i < 3; ++i) {
			WRITE_LE_FLOAT32(data.data() + 80 + i * 4, minimum[i]);
			WRITE_LE_FLOAT32(data.data() + 96 + i * 4, maximum[i]);
		}
		data[132] = 10; data[133] = 255;
		data[156] = 20; data[157] = 0;
		for (uint b = 0; b < 2; ++b) {
			byte *local = data.data() + 180 + b * 64;
			byte *inverse = data.data() + 308 + b * 64;
			for (uint i = 0; i < 4; ++i) {
				WRITE_LE_FLOAT32(local + i * 20, 1);
				WRITE_LE_FLOAT32(inverse + i * 20, i == 3 ? 1 : 10);
			}
			WRITE_LE_FLOAT32(local + (b ? 48 : 52), b ? 5 : 10);
			WRITE_LE_FLOAT32(inverse + 48, b ? -7 : -2);
			WRITE_LE_FLOAT32(inverse + 52, -11);
			WRITE_LE_FLOAT32(inverse + 56, -3);
		}
		return data;
	}

public:
	void testRootReaderRetainsAuthoredWeightSeparatelyFromItsSamples() {
		using namespace Reevengi::HD;
		Common::Array<MotionClip> clips; Common::String error;
		for (uint usage : {3U,4U}) {
			auto data=motionFixture(usage==3 ? 2:1,usage,1,nullptr,0,false);
			data[79]=255; WRITE_LE_FLOAT32(data.data()+80,.375f);
			TS_ASSERT(decodeMotions(data,clips,error));
			if(clips.size()!=1 || clips[0].tracks.size()!=1) continue;
			TS_ASSERT_EQUALS(clips[0].tracks[0].sourceWeight,.375f);
			TS_ASSERT_EQUALS(sampleTrack(clips[0].tracks[0],0).w(),1);
			WRITE_LE_FLOAT32(data.data()+80,NAN); TS_ASSERT(!decodeMotions(data,clips,error));
			WRITE_LE_FLOAT32(data.data()+80,.375f); data[79]=20;
			TS_ASSERT(!decodeMotions(data,clips,error)); // Weighted bone channels need their separate evaluator.
		}
	}
	void testRetailGaitsAtHealthBoundaryAndPoisonStatuses() {
		using namespace Reevengi::HD;
		// Retail idle 69fcc0, forward 6a0120, reverse 6a0720, run
		// 6a0a70. The selector 4fb260 divides max HP as a signed int.
		const uint cases[][6] = {
			{1400,1400,0,0,0,0x200},{700,1400,0,1,0,0x201},
			{699,1400,0,1,0,40},{699,1400,0,0,0,39},
			{1400,1400,1,1,0,40},{1400,1400,4,1,1,42},
			{1400,1400,2,1,1,0x204},{700,1401,0,1,0,0x201},
			{1400,1400,0,2,0,0x205},{200,1400,0,2,1,41}
		};
		for(const auto &c:cases) TS_ASSERT_EQUALS(playerLocomotionMotion(c[0],c[1],c[2],c[3]==2 ? -1 : c[3],c[4]),c[5]);
	}
	void testMotionCameraSamplesAuthoredViewAndRefusesDegenerateTargets() {
		using namespace Reevengi::HD; CameraMotion clip; clip.frames=11; clip.fov=60;
		MotionKey key; key.value=Math::Vector4d(0,0,10,0); clip.position.keys.push_back(key);
		key.frame=10; key.value=Math::Vector4d(10,0,10,0); clip.position.keys.push_back(key);
		key.frame=0; key.value=Math::Vector4d(); clip.target.keys.push_back(key);
		key.value=Math::Vector4d(0,0,0,1); clip.rotation.keys.push_back(key);
		RoomCamera camera={}; TS_ASSERT(sampleMotionCamera(clip,5,camera));
		TS_ASSERT_EQUALS(camera.position[0],5); TS_ASSERT_EQUALS(camera.position[2],10); TS_ASSERT_EQUALS(camera.target[0],0); TS_ASSERT_EQUALS(camera.fovY,60); TS_ASSERT_EQUALS(camera.roll,0);
		TS_ASSERT(sampleMotionCamera(clip,100,camera)); TS_ASSERT_EQUALS(camera.position[0],10);
		clip.target.keys[0].value=Math::Vector4d(10,0,10,0);
		TS_ASSERT(!sampleMotionCamera(clip,100,camera)); TS_ASSERT_EQUALS(camera.position[0],10); TS_ASSERT_EQUALS(camera.fovY,60);
		clip.target.keys.clear(); TS_ASSERT(!sampleMotionCamera(clip,0,camera));
	}
	void testSecondaryPoseMatchesOriginalModelEvaluatorAtByteWeights() {
		using namespace Reevengi::HD;
		SceneMesh mesh; Common::Array<PlayerBone> bones;
		PlayerBone bone; bone.animationId=10; bone.localBind.setToIdentity(); bone.inverseBind.setToIdentity(); bones.push_back(bone);
		mesh.vertices.push_back(Math::Vector3d(1,0,0)); SkinWeights skin; skin.bone[0]=0; skin.weight[0]=1; mesh.skin.push_back(skin);
		MotionClip first,second; first.frames=second.frames=1;
		const Math::Vector4d a[]={Math::Vector4d(0,0,0,1),Math::Vector4d(2,3,4,0),Math::Vector4d(1,1,1,0)};
		const Math::Vector4d b[]={Math::Vector4d(0,0.8660254f,0,0.5f),Math::Vector4d(8,-3,10,0),Math::Vector4d(2,3,4,0)};
		for (uint channel=0;channel<3;++channel) {
			MotionTrack track; track.boneId=10; track.usage=channel; MotionKey key; key.value=a[channel]; track.keys.push_back(key); first.tracks.push_back(track);
			track.keys[0].value=b[channel]; second.tracks.push_back(track);
		}
		// Original 0x801aa0 run with synthetic bones/samples. Values are
		// independently recorded output, not generated by the native lerp.
		const float golden[][9]={
			{0,0,1,1,1,1,2,3,4},
			{64,0.241206794977f,0.970473766327f,1.25098037720f,1.50196075439f,1.75294125080f,3.50588250160f,1.49411749840f,5.50588226318f},
			{128,0.501959502697f,0.864891111851f,1.50196075439f,2.00392150879f,2.50588250160f,5.01176500320f,-0.0117650032043f,7.01176500320f},
			{255,0.866025388241f,0.5f,2,3,4,8,-3,10}
		};
		for (const auto &row:golden) for (uint negative=0;negative<2;++negative) {
			second.tracks[0].keys[0].value=b[0]*(negative ? -1.0f : 1.0f);
			Common::Array<Math::Vector3d> posed; Common::Array<Math::Matrix4> world; Common::String error;
			TS_ASSERT(posePlayer(mesh,bones,&first,0,posed,error,false,&world,&second,0,uint(row[0])));
			if (posed.empty() || world.empty()) continue;
			Math::Matrix4 expected=Math::Quaternion(0,row[1],0,row[2]).toMatrix();
			for (uint r=0;r<3;++r) for (uint c=0;c<3;++c) expected(r,c)*=row[3+c];
			expected.setPosition(Math::Vector3d(row[6],row[7],row[8]));
			for (uint r=0;r<4;++r) for (uint c=0;c<4;++c) TS_ASSERT_DELTA(world[0](r,c),expected(r,c),0.00001f);
			Math::Vector3d point(1,0,0); expected.transform(&point,true); TS_ASSERT_DELTA((point-posed[0]).length(),0,0.00001f);
		}
		// The source does not blend absent secondary rotation/scale back to bind.
		second.tracks.remove_at(2); second.tracks.remove_at(0);
		Common::Array<Math::Vector3d> posed; Common::Array<Math::Matrix4> world; Common::String error;
		TS_ASSERT(posePlayer(mesh,bones,&first,0,posed,error,false,&world,&second,0,255));
		if (!posed.empty()) { TS_ASSERT_EQUALS(posed[0].x(),9); TS_ASSERT_EQUALS(posed[0].y(),-3); TS_ASSERT_EQUALS(posed[0].z(),10); }
		world.clear(); TS_ASSERT(!posePlayer(mesh,bones,&first,0,posed,error,false,&world,&second,0,256)); TS_ASSERT(world.empty());
		TS_ASSERT(!posePlayer(mesh,bones,&first,0,posed,error,false,&world,nullptr,0,1));
	}
	void testSecondaryPoseHasIndependentTimeAndMirroredCounterpartChannels() {
		using namespace Reevengi::HD; SceneMesh mesh; Common::Array<PlayerBone> bones;
		for (uint b=0;b<2;++b) {
			PlayerBone bone; bone.animationId=10+b; bone.mirror=1-b; bone.localBind.setToIdentity(); bone.inverseBind.setToIdentity(); bones.push_back(bone);
			mesh.vertices.push_back(Math::Vector3d()); SkinWeights skin; skin.bone[0]=b; skin.weight[0]=1; mesh.skin.push_back(skin);
		}
		MotionClip first,second; first.frames=second.frames=11;
		for (uint b=0;b<2;++b) {
			MotionTrack track; track.boneId=10+b; track.usage=1;
			MotionKey key; key.value=Math::Vector4d(b ? 20 : 2,0,0,0); track.keys.push_back(key);
			key.frame=10; key.value.x()+=10; track.keys.push_back(key); first.tracks.push_back(track);
			track.keys[0].value.x()+=100; track.keys[1].value.x()+=100; second.tracks.push_back(track);
		}
		Common::Array<Math::Vector3d> posed; Common::String error;
		TS_ASSERT(posePlayer(mesh,bones,&first,2,posed,error,true,nullptr,&second,8,255));
		if (posed.size()==2) { TS_ASSERT_EQUALS(posed[0].x(),-128); TS_ASSERT_EQUALS(posed[1].x(),-110); }
		// An ignored zero-weight layer cannot alter the primary pose/time.
		TS_ASSERT(posePlayer(mesh,bones,&first,2,posed,error,false,nullptr,&second,NAN,0));
		if (posed.size()==2) { TS_ASSERT_EQUALS(posed[0].x(),4); TS_ASSERT_EQUALS(posed[1].x(),22); }
		TS_ASSERT(!posePlayer(mesh,bones,&first,2,posed,error,false,nullptr,&second,NAN,1));
	}
 void testThreePoseChannelsMatchOriginalOrderedModelEvaluator(){
  using namespace Reevengi::HD;SceneMesh mesh;Common::Array<PlayerBone> bones;PlayerBone bone;bone.animationId=10;bone.localBind.setToIdentity();bone.inverseBind.setToIdentity();bones.push_back(bone);
  mesh.vertices.push_back(Math::Vector3d(1,0,0));SkinWeights skin;skin.bone[0]=0;skin.weight[0]=1;mesh.skin.push_back(skin);
  MotionClip clips[3];const Math::Vector4d values[3][3]={
   {Math::Vector4d(0,0,0,1),Math::Vector4d(2,3,4,0),Math::Vector4d(1,1,1,0)},
   {Math::Vector4d(0,.8660254f,0,.5f),Math::Vector4d(8,-3,10,0),Math::Vector4d(2,3,4,0)},
   {Math::Vector4d(.70710677f,0,0,.70710677f),Math::Vector4d(-5,7,11,0),Math::Vector4d(.5f,2,1.5f,0)}};
  for(uint l=0;l<3;++l){clips[l].frames=1;for(uint channel=0;channel<3;++channel){MotionTrack track;track.boneId=10;track.usage=channel;MotionKey key;key.value=values[l][channel];track.keys.push_back(key);clips[l].tracks.push_back(track);}}
  // Independently recorded source801aa0 with three actor slots. The third
  // channel blends against the result of the first two, in local space.
  const float golden[][12]={
   {64,128,.3865546584f,.1308305413f,0,.9129396081f,.8740176558f,1.7519569397f,1.6259746552f,-.7637369633f,4.2578544617f,8.2637138367f},
   {128,64,.1920464635f,.4068585038f,0,.8930757046f,1.2504882813f,2.0029373169f,2.2534255981f,2.4990081787f,1.7480506897f,8.0127334595f},
   {128,255,.7071068287f,0,0,.7071068287f,.5f,2,1.5f,-4.9999995232f,7,11},
   {255,128,.4314500391f,.5242879391f,0,.7341478467f,1.2470587492f,2.4980392456f,2.7450981140f,1.4745092392f,2.0196080208f,10.5019607544f},
   {0,255,.7071068287f,0,0,.7071068287f,.5f,2,1.5f,-5,7,11}};
  for(const auto &row:golden)for(bool negative:{false,true}){
   clips[2].tracks[0].keys[0].value=values[2][0]*(negative ? -1.f:1.f);
   Common::Array<Math::Vector3d> posed;Common::Array<Math::Matrix4> world;Common::String error;
   TS_ASSERT(posePlayer(mesh,bones,&clips[0],0,posed,error,false,&world,&clips[1],0,uint(row[0]),&clips[2],0,uint(row[1])));
   if(world.empty() || posed.empty())continue;
   auto expected=Math::Quaternion(row[2],row[3],row[4],row[5]).toMatrix();for(uint r=0;r<3;++r)for(uint c=0;c<3;++c)expected(r,c)*=row[6+c];expected.setPosition(Math::Vector3d(row[9],row[10],row[11]));
   for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)TS_ASSERT_DELTA(world[0](r,c),expected(r,c),.00001f);
   Math::Vector3d point(1,0,0);expected.transform(&point,true);TS_ASSERT_DELTA((posed[0]-point).length(),0,.00001f);
  }
  // A sparse third position track must retain the blended rotation/scale.
  clips[2].tracks.remove_at(2);clips[2].tracks.remove_at(0);Common::Array<Math::Vector3d> posed;Common::Array<Math::Matrix4> world;Common::String error;
  TS_ASSERT(posePlayer(mesh,bones,&clips[0],0,posed,error,false,&world,&clips[1],0,128,&clips[2],0,255));
  if(!world.empty()){TS_ASSERT_DELTA(world[0].getPosition().x(),-4.9999995232f,.000001f);TS_ASSERT_DELTA(world[0](1,1),2.0039215088f,.000001f);}
 }
 void testThirdPoseChannelHasIndependentTimeAndSparseMirroring(){
  using namespace Reevengi::HD;SceneMesh mesh;Common::Array<PlayerBone> bones;MotionClip first,second,third;first.frames=second.frames=third.frames=11;
  for(uint b=0;b<2;++b){PlayerBone bone;bone.animationId=10+b;bone.mirror=1-b;bone.localBind.setToIdentity();bone.inverseBind.setToIdentity();bones.push_back(bone);mesh.vertices.push_back(Math::Vector3d());SkinWeights skin;skin.bone[0]=b;skin.weight[0]=1;mesh.skin.push_back(skin);
   MotionTrack track;track.boneId=10+b;track.usage=1;MotionKey key;key.value=Math::Vector4d(b ? 20:2,0,0,0);track.keys.push_back(key);key.frame=10;key.value.x()+=10;track.keys.push_back(key);first.tracks.push_back(track);track.keys[0].value.x()+=100;track.keys[1].value.x()+=100;second.tracks.push_back(track);
  }
  MotionTrack track=first.tracks[0];track.keys[0].value.x()=1000;track.keys[1].value.x()=1010;third.tracks.push_back(track);Common::Array<Math::Vector3d> posed;Common::String error;
  TS_ASSERT(posePlayer(mesh,bones,&first,2,posed,error,true,nullptr,&second,8,255,&third,4,255));if(posed.size()==2){TS_ASSERT_EQUALS(posed[0].x(),-128.f);TS_ASSERT_EQUALS(posed[1].x(),-1004.f);}
  TS_ASSERT(posePlayer(mesh,bones,&first,2,posed,error,false,nullptr,nullptr,NAN,0,&third,4,255));if(posed.size()==2){TS_ASSERT_EQUALS(posed[0].x(),1004.f);TS_ASSERT_EQUALS(posed[1].x(),22.f);}
 }
 void testInactiveThirdChannelPreservesTwoChannelPoseAndRejectsInvalidActiveLayers(){
  using namespace Reevengi::HD;SceneMesh mesh;Common::Array<PlayerBone> bones;PlayerBone bone;bone.animationId=10;bone.localBind.setToIdentity();bone.inverseBind.setToIdentity();bones.push_back(bone);mesh.vertices.push_back(Math::Vector3d(1,2,3));SkinWeights skin;skin.weight[0]=1;mesh.skin.push_back(skin);MotionClip first,second;first.frames=second.frames=1;Common::Array<Math::Vector3d> before,after;Common::String error;
  TS_ASSERT(posePlayer(mesh,bones,&first,0,before,error,false,nullptr,&second,0,128));TS_ASSERT(posePlayer(mesh,bones,&first,0,after,error,false,nullptr,&second,0,128,nullptr,NAN,0));TS_ASSERT_EQUALS(after,before);
  Common::Array<Math::Matrix4> world;Math::Matrix4 retained;retained.setPosition(Math::Vector3d(1,2,3));world.push_back(retained);
  TS_ASSERT(!posePlayer(mesh,bones,&first,0,after,error,false,&world,&second,0,128,nullptr,0,1));TS_ASSERT_EQUALS(world[0].getPosition(),retained.getPosition());
  TS_ASSERT(!posePlayer(mesh,bones,&first,0,after,error,false,&world,&second,0,128,&second,NAN,1));TS_ASSERT(!posePlayer(mesh,bones,&first,0,after,error,false,&world,&second,0,128,&second,0,256));
 }
	void testTurningRootComposesAcrossIntervalsAndMirrorsTheWholeTransform() {
		using namespace Reevengi::HD; MotionClip clip; clip.frames=11;
		MotionTrack position; position.boneId=255; position.usage=4;
		MotionKey key; position.keys.push_back(key); key.frame=10; key.value=Math::Vector4d(20,0,40,0); position.keys.push_back(key);
		clip.tracks.push_back(position); MotionTrack rotation; rotation.boneId=255; rotation.usage=3;
		key.frame=0; key.value=Math::Vector4d(0,sinf(0.2f),0,cosf(0.2f)); rotation.keys.push_back(key);
		key.frame=10; key.value=Math::Vector4d(0,sinf(1.2f),0,cosf(1.2f)); rotation.keys.push_back(key); clip.tracks.push_back(rotation);
		Math::Vector3d whole, a, b, mirror; float turn, ta, tb, tm;
		TS_ASSERT(planarRootDelta(clip,0,10,false,whole,turn)); TS_ASSERT_DELTA(turn,2,0.00001f);
		TS_ASSERT(planarRootDelta(clip,0,4,false,a,ta)); TS_ASSERT(planarRootDelta(clip,4,10,false,b,tb));
		const Math::Vector3d composed=a+Math::Vector3d(b.x()*cosf(ta)+b.z()*sinf(ta),b.y(),b.z()*cosf(ta)-b.x()*sinf(ta));
		TS_ASSERT_DELTA((composed-whole).length(),0,0.0001f); TS_ASSERT_DELTA(ta+tb,turn,0.00001f);
		TS_ASSERT(planarRootDelta(clip,0,10,true,mirror,tm));
		TS_ASSERT_DELTA(mirror.x(),-whole.x(),0.00001f); TS_ASSERT_DELTA(mirror.z(),whole.z(),0.00001f); TS_ASSERT_DELTA(tm,-turn,0.00001f);
		clip.tracks[1].keys[0].value=Math::Vector4d(0.1f,0,0,0.995f);
		mirror=Math::Vector3d(1,2,3); tm=4;
		TS_ASSERT(!planarRootDelta(clip,0,10,false,mirror,tm)); TS_ASSERT_EQUALS(mirror.z(),3); TS_ASSERT_EQUALS(tm,4);
	}
	void testMirroredPoseRemapsBoneChannelsWithoutReflectingTheMesh() {
		using namespace Reevengi::HD; SceneMesh mesh;
		Common::Array<PlayerBone> bones;
		for (uint i=0;i<2;++i) {
			PlayerBone bone; bone.animationId=10+i; bone.mirror=1-i; bone.localBind.setToIdentity(); bone.inverseBind.setToIdentity(); bones.push_back(bone);
			mesh.vertices.push_back(Math::Vector3d(i ? 1 : -1,0,0)); SkinWeights weights; weights.bone[0]=i; weights.weight[0]=1; mesh.skin.push_back(weights);
		}
		MotionClip clip; clip.frames=2; MotionTrack track; track.boneId=10; track.usage=1;
		MotionKey key; key.value=Math::Vector4d(-2,3,4,0); track.keys.push_back(key); clip.tracks.push_back(track);
		Common::Array<Math::Vector3d> normal, mirror; Common::String error;
		TS_ASSERT(posePlayer(mesh,bones,&clip,0,normal,error)); TS_ASSERT(posePlayer(mesh,bones,&clip,0,mirror,error,true));
		if (normal.size()!=2 || mirror.size()!=2) return;
		TS_ASSERT_EQUALS(normal[0].x(),-3); TS_ASSERT_EQUALS(normal[1].x(),1);
		TS_ASSERT_EQUALS(mirror[0].x(),-1); TS_ASSERT_EQUALS(mirror[1].x(),3); TS_ASSERT_EQUALS(mirror[1].y(),3); TS_ASSERT_EQUALS(mirror[1].z(),4);
		bones[0].mirror=255;
		TS_ASSERT(posePlayer(mesh,bones,&clip,0,mirror,error,true));
		if (mirror.size()==2) {
			TS_ASSERT_EQUALS(mirror[0].x(),-3); // Source leaves unpaired channels unmirrored.
			TS_ASSERT_EQUALS(mirror[1].x(),3); // Destination-based mapping also supports asymmetric pairs.
		}
		bones[0].mirror=2; TS_ASSERT(!posePlayer(mesh,bones,&clip,0,mirror,error,true));
	}
	void testLoopedRootPreservesForwardStrideAcrossRepeatedAndPartialLoops() {
		using namespace Reevengi::HD; MotionClip clip; clip.frames=11; clip.loopFrame=2;
		MotionTrack track; track.boneId=255; track.usage=4; MotionKey a,b;
		a.value=Math::Vector4d(0,0,5,0); b.frame=10; b.value=Math::Vector4d(0,0,105,0);
		track.keys.push_back(a); track.keys.push_back(b); clip.tracks.push_back(track);
		Math::Vector3d delta; float frame;
		TS_ASSERT(loopedRootTranslation(clip,9,3,delta,frame)); TS_ASSERT_DELTA(delta.z(),30,0.001f); TS_ASSERT_DELTA(frame,4,0.001f);
		TS_ASSERT(loopedRootTranslation(clip,0,26,delta,frame)); TS_ASSERT_DELTA(delta.z(),260,0.001f); TS_ASSERT_DELTA(frame,2,0.001f);
		Math::Vector3d total; float cursor=0;
		for (uint i=0;i<52;++i) { TS_ASSERT(loopedRootTranslation(clip,cursor,0.5f,delta,frame)); total+=delta; cursor=frame; }
		TS_ASSERT_DELTA(total.z(),260,0.001f);
		clip.loopFrame=-1; delta=Math::Vector3d(1,2,3); frame=99;
		TS_ASSERT(!loopedRootTranslation(clip,0,3,delta,frame)); TS_ASSERT_EQUALS(delta.z(),3); TS_ASSERT_EQUALS(frame,99);
		clip.loopFrame=10; TS_ASSERT(!loopedRootTranslation(clip,0,3,delta,frame));
		clip.loopFrame=0; TS_ASSERT(!loopedRootTranslation(clip,11,3,delta,frame)); TS_ASSERT(!loopedRootTranslation(clip,0,-1,delta,frame));
	}
	void testActorRootIsCumulativeAndIndependentOfTheSkeletonPose() {
		using namespace Reevengi::HD; MotionClip clip; clip.frames=11;
		MotionTrack track; track.boneId=255; track.usage=4;
		MotionKey a,b; a.value=Math::Vector4d(2,0,5,0); b.frame=10; b.value=Math::Vector4d(12,0,105,0);
		track.keys.push_back(a); track.keys.push_back(b); clip.tracks.push_back(track);
		Math::Vector3d delta(90,90,90), first, second;
		TS_ASSERT(rootTranslationDelta(clip,0,10,delta)); TS_ASSERT_DELTA(delta.x(),10,0.001f); TS_ASSERT_DELTA(delta.z(),100,0.001f);
		TS_ASSERT(rootTranslationDelta(clip,0,3.5f,first)); TS_ASSERT(rootTranslationDelta(clip,3.5f,10,second));
		TS_ASSERT_DELTA((first+second-delta).length(),0,0.001f);
		TS_ASSERT(!rootTranslationDelta(clip,10,0,delta)); TS_ASSERT_DELTA(delta.z(),100,0.001f);
		TS_ASSERT(!rootTranslationDelta(clip,0,11,delta)); TS_ASSERT(!rootTranslationDelta(clip,-1,0,delta));
		clip.tracks[0].boneId=0; TS_ASSERT(!rootTranslationDelta(clip,0,10,delta));
		clip.tracks[0].boneId=255; clip.tracks[0].usage=1; TS_ASSERT(!rootTranslationDelta(clip,0,10,delta));
	}
	void testRootRotationNeedsCompositionRatherThanSilentTranslationOnly() {
		using namespace Reevengi::HD; MotionClip clip; clip.frames=2;
		MotionTrack track; track.boneId=255; track.usage=4;
		MotionKey key; key.value=Math::Vector4d(0,0,20,0); track.keys.push_back(key); clip.tracks.push_back(track);
		track.usage=3; track.keys[0].value=Math::Vector4d(0,0,0,-1); clip.tracks.push_back(track);
		Math::Vector3d delta(1,2,3); TS_ASSERT(rootTranslationDelta(clip,0,1,delta)); TS_ASSERT_EQUALS(delta.length(),0);
		clip.tracks[1].keys[0].value=Math::Vector4d(0,0.7071f,0,0.7071f);
		delta=Math::Vector3d(1,2,3); TS_ASSERT(!rootTranslationDelta(clip,0,1,delta)); TS_ASSERT_EQUALS(delta.z(),3);
	}
	void testConstantLcmCameraTracksAndMalformedRecords() {
		using namespace Reevengi::HD;
		Common::Array<byte> valid; valid.resize(184); memset(valid.data(),0,valid.size());
		memcpy(valid.data(),"LCM",3); WRITE_LE_UINT16(valid.data()+4,5); WRITE_LE_UINT16(valid.data()+6,1); WRITE_LE_UINT32(valid.data()+8,12);
		byte *clip=valid.data()+12; WRITE_LE_UINT32(clip+32,181);
		for (uint t=0;t<3;++t) { byte *track=clip+44+t*36; track[0]=t==2 ? 2 : 1; track[1]=t==2 ? 0 : 1; }
		WRITE_LE_FLOAT32(clip+44+20,11); WRITE_LE_FLOAT32(clip+44+24,25);
		WRITE_LE_FLOAT32(clip+80+20,11); WRITE_LE_FLOAT32(clip+80+24,-10);
		WRITE_LE_FLOAT32(clip+116+28,1); WRITE_LE_UINT32(clip+152,2); WRITE_LE_FLOAT32(clip+160,55);
		for (uint mode=0;mode<7;++mode) {
			Common::Array<byte> data=valid;
			if (mode==1) data.resize(183);
			if (mode==2) WRITE_LE_UINT32(data.data()+8,0xfffffff0);
			if (mode==3) WRITE_LE_UINT32(data.data()+12+32,0);
			if (mode==4) WRITE_LE_UINT32(data.data()+12+160,0x7fc00000);
			if (mode==5) WRITE_LE_UINT32(data.data()+12+44+4,1);
			if (mode==6) WRITE_LE_UINT32(data.data()+12+44+32,0xfffffff0);
			Common::Array<CameraMotion> cameras; Common::String error;
			TS_ASSERT_EQUALS(decodeCameraMotions(data,cameras,error),mode==0);
			if (!mode) { TS_ASSERT_EQUALS(cameras.size(),1U); TS_ASSERT_EQUALS(cameras[0].frames,181U); TS_ASSERT_EQUALS(sampleTrack(cameras[0].position,90).z(),25.0f); }
			else TS_ASSERT(cameras.empty());
		}
	}
	void testQuantizedCameraZoomUsesEightOffsetAndSourceRanges() {
		using namespace Reevengi::HD;
		for (uint format=4;format<=5;++format) {
			CameraMotion camera; camera.frames=11; camera.fovFormat=format; camera.fov=27; camera.fovScale=23;
			CameraFovKey key; key.encoded=format==4 ? 65528 : 248; camera.fovKeys.push_back(key);
			key.frame=10; key.encoded=8; camera.fovKeys.push_back(key);
			float fov=99; TS_ASSERT(sampleCameraFov(camera,0,fov)); TS_ASSERT_DELTA(fov,50,0.00001f);
			TS_ASSERT(sampleCameraFov(camera,5,fov)); TS_ASSERT_DELTA(fov,38.5f,0.00001f);
			TS_ASSERT(sampleCameraFov(camera,99,fov)); TS_ASSERT_EQUALS(fov,27);
			camera.fovKeys[1].frame=0; fov=99; TS_ASSERT(!sampleCameraFov(camera,5,fov)); TS_ASSERT_EQUALS(fov,99);
		}
	}
	void testLcmAnimatedZoomRetainsPackedKeysAndRejectsTruncatedTimeline() {
		using namespace Reevengi::HD;
		for (uint format=4;format<=5;++format) {
			const uint stride=format==4 ? 4 : 2; Common::Array<byte> data; data.resize(184+3*stride); memset(data.data(),0,data.size());
			memcpy(data.data(),"LCM",3); WRITE_LE_UINT16(data.data()+4,5); WRITE_LE_UINT16(data.data()+6,1); WRITE_LE_UINT32(data.data()+8,12);
			byte *clip=data.data()+12; WRITE_LE_UINT32(clip+32,11);
			for (uint i=0;i<3;++i) { byte *track=clip+44+i*36; track[0]=i==2 ? 2 : 1; track[1]=i==2 ? 0 : 1; }
			WRITE_LE_FLOAT32(clip+116+28,1); WRITE_LE_UINT32(clip+152,format); WRITE_LE_UINT32(clip+156,3*stride);
			WRITE_LE_FLOAT32(clip+160,27); WRITE_LE_FLOAT32(clip+164,23); WRITE_LE_UINT32(clip+168,184);
			for (uint i=0;i<3;++i) {
				byte *p=data.data()+184+i*stride; const uint encoded=i==1 ? 8 : format==4 ? 65528 : 248;
				if (stride==4) { WRITE_LE_UINT16(p,encoded); WRITE_LE_UINT16(p+2,i==2 ? 0 : 5); }
				else { p[0]=encoded; p[1]=i==2 ? 0 : 5; }
			}
			Common::Array<CameraMotion> cameras; Common::String error; TS_ASSERT(decodeCameraMotions(data,cameras,error));
			TS_ASSERT_EQUALS(cameras[0].fovFormat,format); TS_ASSERT_EQUALS(cameras[0].fovKeys.size(),3U);
			float fov=99; TS_ASSERT(sampleCameraFov(cameras[0],5,fov)); TS_ASSERT_EQUALS(fov,27);
			data.resize(data.size()-1); TS_ASSERT(!decodeCameraMotions(data,cameras,error)); TS_ASSERT(cameras.empty());
		}
	}
	void testScaleTrackTransformsTheAnimatedBoneBasis() {
		using namespace Reevengi::HD;
		SceneMesh mesh; mesh.vertices.push_back(Math::Vector3d(1,2,3)); SkinWeights weight; weight.weight[0]=1; mesh.skin.push_back(weight);
		Common::Array<PlayerBone> bones; PlayerBone bone; bone.animationId=0; bone.localBind.setToIdentity(); bone.inverseBind.setToIdentity(); bones.push_back(bone);
		MotionClip clip; clip.frames=2; MotionTrack track; track.boneId=0; track.usage=2;
		MotionKey key; key.value=Math::Vector4d(2,3,4,0); track.keys.push_back(key); clip.tracks.push_back(track);
		Common::Array<Math::Vector3d> pose; Common::String error; TS_ASSERT(posePlayer(mesh,bones,&clip,0,pose,error));
		if (!pose.empty()) { TS_ASSERT_EQUALS(pose[0].x(),2.0f); TS_ASSERT_EQUALS(pose[0].y(),6.0f); TS_ASSERT_EQUALS(pose[0].z(),12.0f); }
	}
	void testStaticReferenceAndInterpolation() {
		Common::Array<Reevengi::HD::MotionClip> clips;
		Common::String error;
		TS_ASSERT(Reevengi::HD::decodeMotions(motionFixture(2, 0, 10, nullptr, 0, false), clips, error));
		TS_ASSERT_EQUALS(clips[0].tracks[0].boneId, 20);
		TS_ASSERT_EQUALS(Reevengi::HD::sampleTrack(clips[0].tracks[0], 9).w(), 1);
		byte keys[32] = {};
		WRITE_LE_FLOAT32(keys, 2); WRITE_LE_UINT32(keys + 12, 2);
		WRITE_LE_FLOAT32(keys + 16, 6);
		TS_ASSERT(Reevengi::HD::decodeMotions(motionFixture(3, 1, 3, keys, 32, false), clips, error));
		TS_ASSERT_EQUALS(Reevengi::HD::sampleTrack(clips[0].tracks[0], 1).x(), 4);
		TS_ASSERT_EQUALS(Reevengi::HD::sampleTrack(clips[0].tracks[0], 0).x(), 2);
		TS_ASSERT_EQUALS(Reevengi::HD::sampleTrack(clips[0].tracks[0], 2).x(), 6);
	}

	void testPackedQuaternionBitRotations() {
		using namespace Reevengi::HD;
		// Invented golden payloads exercise component boundaries, including bits
		// that a plain consecutive bitfield interpretation would put elsewhere.
		const byte bits11[] = {0x55, 0x81, 0xc1, 0x5b, 0x11, 0x0e};
		const byte bits9[] = {0xaa, 0x81, 0x3d, 0xe3, 0x02};
		const float expected11[] = {341, 1025, 735, 1800};
		const float expected9[] = {341, 257, 123, 450};
		for (uint mode = 0; mode < 2; ++mode) {
			Common::Array<MotionClip> clips;
			Common::String error;
			TS_ASSERT(decodeMotions(motionFixture(mode ? 15 : 14, 0, 1, mode ? bits9 : bits11, mode ? 5 : 6, true), clips, error));
			if (clips.empty()) continue;
			const float *values = mode ? expected9 : expected11;
			const float norm = sqrtf(values[0]*values[0] + values[1]*values[1] + values[2]*values[2] + values[3]*values[3]);
			const Math::Vector4d decoded = sampleTrack(clips[0].tracks[0], 0);
			for (uint i = 0; i < 4; ++i) TS_ASSERT_DELTA(decoded.getData()[i], values[i] / norm, 0.00001f);
		}
	}

	void testOtherQuaternionAndVectorCodecs() {
		using namespace Reevengi::HD;
		{
			byte payload[16] = {};
			const uint64 bits = (uint64(1024) << 42) | (uint64(14335) << 28) | (uint64(512) << 14) | 3072;
			for (uint i = 0; i < 8; ++i) payload[i] = payload[i + 8] = (bits >> (i * 8)) & 255;
			payload[7] = 2;
			Common::Array<MotionClip> clips;
			Common::String error;
			TS_ASSERT(decodeMotions(motionFixture(6, 0, 3, payload, 16, false), clips, error));
			if (!clips.empty()) {
				const Math::Vector4d q = sampleTrack(clips[0].tracks[0], 1);
				const float norm = sqrtf(1024.0f * 1024 + 2048.0f * 2048 + 512.0f * 512 + 3072.0f * 3072);
				TS_ASSERT_DELTA(q.x(), 1024 / norm, 0.00001f);
				TS_ASSERT_DELTA(q.y(), -2048 / norm, 0.00001f);
				TS_ASSERT_DELTA(q.z(), 512 / norm, 0.00001f);
				TS_ASSERT_DELTA(q.w(), 3072 / norm, 0.00001f);
			}
		}
		for (uint format = 6; format <= 13; ++format) {
			if (format > 7 && format < 11) continue;
			byte payload[8] = {};
			const uint size = format == 6 ? 8 : 4;
			uint64 bits = format == 6 ? uint64(4096) : format == 7 ? 127 : uint64(16383) << 14;
			for (uint i = 0; i < size; ++i) payload[i] = (bits >> (i * 8)) & 255;
			Common::Array<MotionClip> clips;
			Common::String error;
			TS_ASSERT(decodeMotions(motionFixture(format, 0, 1, payload, size, format != 6), clips, error));
			if (!clips.empty()) TS_ASSERT_DELTA(sampleTrack(clips[0].tracks[0], 0).w(), 1, 0.00001f);
		}
		for (uint format = 4; format <= 5; ++format) {
			byte payload[16] = {};
			const uint size = format == 4 ? 8 : 4;
			if (format == 4) { WRITE_LE_UINT16(payload + 6, 2); WRITE_LE_UINT16(payload + 8, 65535); }
			else { payload[3] = 2; payload[4] = 255; }
			Common::Array<byte> data = motionFixture(format, 1, 3, payload, size * 2, true);
			WRITE_LE_FLOAT32(data.data() + 112 + size * 2, 10);
			WRITE_LE_FLOAT32(data.data() + 128 + size * 2, -3);
			Common::Array<MotionClip> clips;
			Common::String error;
			TS_ASSERT(decodeMotions(data, clips, error));
			if (!clips.empty()) TS_ASSERT_DELTA(sampleTrack(clips[0].tracks[0], 1).x(), 2, 0.0001f);
		}
	}

	void testMalformedMotionsAndDurationBounds() {
		for (uint mode = 0; mode < 11; ++mode) {
			byte payload[32] = {};
			WRITE_LE_UINT32(payload + 12, 2);
			Common::Array<byte> data = motionFixture(3, 1, 3, payload, 32, false);
			switch (mode) {
			case 0: data.resize(7); break;
			case 1: WRITE_LE_UINT32(data.data() + 8, 0xfffffff0U); break;
			case 2: WRITE_LE_UINT32(data.data() + 20, 0); break;
			case 3: WRITE_LE_UINT32(data.data() + 12, 0xfffffff0U); break;
			case 4: WRITE_LE_UINT32(data.data() + 88, 0xfffffff0U); break;
			case 5: WRITE_LE_UINT32(data.data() + 80, 0x7fc00000); break;
			case 6: WRITE_LE_UINT32(data.data() + 92, 0x7fc00000); break;
			case 7: WRITE_LE_UINT32(data.data() + 124, 0); break;
			case 8: WRITE_LE_UINT32(data.data() + 140, 1); break;
			case 9: WRITE_LE_UINT32(data.data() + 124, 0xffffffffU); break;
			case 10: data[76] = 14; break; // Rotation codec in a position track.
			}
			Common::Array<Reevengi::HD::MotionClip> clips;
			Common::String error;
			TS_ASSERT(!Reevengi::HD::decodeMotions(data, clips, error));
			TS_ASSERT(clips.empty());
		}
	}

	void testSkeletonBBoxConversionAndFailures() {
		Common::Array<Reevengi::HD::PlayerBone> bones;
		Common::String error;
		auto rig=rigFixture();WRITE_LE_FLOAT32(rig.data()+164,18);
		TS_ASSERT(Reevengi::HD::decodeSkeleton(rig, bones, error));
		TS_ASSERT_EQUALS(bones.size(), 2U);
		if (bones.size() != 2) return;
		TS_ASSERT_EQUALS(bones[1].animationId, 20);
		TS_ASSERT_EQUALS(bones[1].length,18);
		TS_ASSERT_DELTA(bones[1].inverseBind.getPosition().x(), -5, 0.0001f);
		TS_ASSERT_DELTA(bones[1].inverseBind.getPosition().y(), -10, 0.0001f);
		for (uint mode = 0; mode < 5; ++mode) {
			Common::Array<byte> data = rigFixture();
			if (mode == 0) data[157] = 1;
			if (mode == 1) data[156] = 10;
			if (mode == 2) WRITE_LE_UINT32(data.data() + 36, 0xfffffff0U);
			if (mode == 3) WRITE_LE_FLOAT32(data.data() + 308 + 48, 7);
			if (mode == 4) WRITE_LE_UINT32(data.data() + 180, 0x7fc00000);
			TS_ASSERT(!Reevengi::HD::decodeSkeleton(data, bones, error));
			TS_ASSERT(bones.empty());
		}
	}

	void testOffOriginSkeletonQuantizationRetainsBindClosure() {
		using namespace Reevengi::HD;
		const float bounds[][2]={{-8,-2},{2,8}};
		for(const auto &pair:bounds){
			auto data=rigFixture();
			for(uint i=0;i<3;++i){WRITE_LE_FLOAT32(data.data()+80+i*4,pair[0]);WRITE_LE_FLOAT32(data.data()+96+i*4,pair[1]);}
			for(uint b=0;b<2;++b){byte *inverse=data.data()+308+b*64;
				for(uint i=0;i<3;++i)WRITE_LE_FLOAT32(inverse+i*20,6);
				WRITE_LE_FLOAT32(inverse+48,pair[0]-(b ? 5 : 0));WRITE_LE_FLOAT32(inverse+52,pair[0]-10);WRITE_LE_FLOAT32(inverse+56,pair[0]);
			}
			Common::Array<PlayerBone> bones;Common::String error;TS_ASSERT(decodeSkeleton(data,bones,error));TS_ASSERT_EQUALS(bones.size(),2U);
		}
	}
	void testSkinningUsesAnimationIdsAndWeightedBindInverse() {
		using namespace Reevengi::HD;
		Common::Array<PlayerBone> bones;
		Common::String error;
		TS_ASSERT(decodeSkeleton(rigFixture(), bones, error));
		SceneMesh mesh;
		mesh.vertices.push_back(Math::Vector3d(6, 10, 0));
		SkinWeights skin;
		skin.bone[0] = 1; skin.weight[0] = 1;
		mesh.skin.push_back(skin);
		Common::Array<Math::Vector3d> pose;
		TS_ASSERT(posePlayer(mesh, bones, nullptr, 0, pose, error));
		TS_ASSERT_DELTA(pose[0].x(), 6, 0.0001f);
		TS_ASSERT_DELTA(pose[0].y(), 10, 0.0001f);
		MotionClip clip;
		clip.frames = 2;
		MotionTrack track;
		track.boneId = 20; track.usage = 0;
		MotionKey key;
		key.value = Math::Quaternion(0, 0, sqrtf(0.5f), sqrtf(0.5f));
		track.keys.push_back(key); clip.tracks.push_back(track);
		TS_ASSERT(posePlayer(mesh, bones, &clip, 0, pose, error));
		TS_ASSERT_DELTA(pose[0].x(), 5, 0.0001f);
		TS_ASSERT_DELTA(pose[0].y(), 11, 0.0001f);
		mesh.skin[0].weight[0] = 0.5f; mesh.skin[0].bone[1] = 0; mesh.skin[0].weight[1] = 0.5f;
		TS_ASSERT(posePlayer(mesh, bones, &clip, 0, pose, error));
		TS_ASSERT_DELTA(pose[0].x(), 5.5f, 0.0001f);
		TS_ASSERT_DELTA(pose[0].y(), 10.5f, 0.0001f);
		mesh.skin[0].bone[1] = 99;
		TS_ASSERT(!posePlayer(mesh, bones, &clip, 0, pose, error));
		TS_ASSERT(pose.empty());
	}
	void testCinematicSkinningIncludesTheEighthBone() {
		using namespace Reevengi::HD; Common::Array<PlayerBone> bones;
		for (uint i=0;i<8;++i) { PlayerBone bone; bone.animationId=i; bone.localBind.setToIdentity(); bone.inverseBind.setToIdentity(); bones.push_back(bone); }
		SceneMesh mesh; mesh.vertices.push_back(Math::Vector3d()); SkinWeights skin;
		for (uint w=0;w<8;++w) { skin.bone[w]=w; skin.weight[w]=0.125f; } mesh.skin.push_back(skin);
		MotionClip clip; clip.frames=1;
		for (uint i=0;i<8;++i) { MotionTrack track; track.boneId=i; track.usage=1; MotionKey key; key.value=Math::Vector4d(i,0,0,0); track.keys.push_back(key); clip.tracks.push_back(track); }
		Common::Array<Math::Vector3d> pose; Common::String error;
		TS_ASSERT(posePlayer(mesh,bones,&clip,0,pose,error)); TS_ASSERT_EQUALS(pose.size(),1U);
		TS_ASSERT_DELTA(pose[0].x(),3.5f,0.000001f);
		mesh.skin[0].bone[7]=8; TS_ASSERT(!posePlayer(mesh,bones,&clip,0,pose,error)); TS_ASSERT(pose.empty());
	}

	void testPlaybackAndQuaternionShortestPath() {
		using namespace Reevengi::HD;
		MotionClip clip;
		clip.frames = 10; clip.loopFrame = 3;
		TS_ASSERT_EQUALS(playbackFrame(clip, -1), 0);
		TS_ASSERT_EQUALS(playbackFrame(clip, 9), 9);
		TS_ASSERT_EQUALS(playbackFrame(clip, 10), 4);
		TS_ASSERT_EQUALS(playbackFrame(clip, 15), 3);
		clip.loopFrame = -1;
		TS_ASSERT_EQUALS(playbackFrame(clip, 100), 9);
		MotionTrack track;
		track.usage = 0;
		MotionKey a, b;
		a.value.set(0, 0, 0, 1); b.value.set(0, 0, 0, -1); b.frame = 10;
		track.keys.push_back(a); track.keys.push_back(b);
		TS_ASSERT_DELTA(fabsf(sampleTrack(track, 5).w()), 1, 0.0001f);
		track.keys[1].value.set(0, 0, 1, 0);
		TS_ASSERT_DELTA(fabsf(sampleTrack(track, 5).z()), sqrtf(0.5f), 0.0001f);
		TS_ASSERT_DELTA(fabsf(sampleTrack(track, 5).w()), sqrtf(0.5f), 0.0001f);
	}
};
