#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/font.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/animation.h"
#include "engines/reevengi/hd/sound.h"
#include "common/endian.h"
#include "math/quat.h"

class HDPresentationTestSuite : public CxxTest::TestSuite {
	Common::Array<byte> fontFixture() {
		Common::Array<byte> data; data.resize(54+3*16); memset(data.data(),0,data.size());
		byte *b=data.data(); memcpy(b,"GFD\0",4);WRITE_LE_UINT32(b+4,0x10c06);
		WRITE_LE_UINT32(b+12,1); WRITE_LE_UINT32(b+20,4); WRITE_LE_UINT32(b+24,1);
		WRITE_LE_UINT32(b+28,3); WRITE_LE_UINT32(b+32,1);
		WRITE_LE_FLOAT32(b+36,3); WRITE_LE_FLOAT32(b+40,1); WRITE_LE_FLOAT32(b+44,1);
		WRITE_LE_UINT32(b+48,1); b[52]='x';
		const uint codes[]={32,63,65};
		for(uint i=0;i<3;++i) {
			byte *r=b+54+i*16;WRITE_LE_UINT32(r,codes[i]);
			WRITE_LE_UINT32(r+5,i==2 ? 0xff000002 : 0);
			WRITE_LE_UINT32(r+9,i ? 0x02004002 : 0x01000000);
			if(!i)r[14]=4;
		}
		return data;
	}
	void atlas(Graphics::Surface &surface) {
		surface.create(4,4,Graphics::PixelFormat::createFormatRGBA32());
		for(int y=0;y<4;++y)for(int x=0;x<4;++x) WRITE_UINT32(surface.getBasePtr(x,y),surface.format.ARGBToColor(x==2 ? 128 : 255,255,255,255));
	}
public:
	void testTurningSelectsOriginalLeftRightAndHealthFamilies() {
		using namespace Reevengi::HD;
		TS_ASSERT_EQUALS(playerTurningMotion(1400,1400,0,-1),0x208U);
		TS_ASSERT_EQUALS(playerTurningMotion(700,1400,0,1),0x209U);
		TS_ASSERT_EQUALS(playerTurningMotion(699,1400,0,-1),37U);
		TS_ASSERT_EQUALS(playerTurningMotion(1400,1400,4,1),38U);
		LocomotionBlend blend;blend.begin(0x200,5,0x208);TS_ASSERT_EQUALS(blend.weight(),255U);
	}
	void testSkinnedNormalsRotateWithoutBoneTranslation() {
		using namespace Reevengi::HD;SceneMesh mesh;mesh.vertices.push_back(Math::Vector3d());mesh.normals.push_back(Math::Vector3d(1,0,0));
		SkinWeights weights;weights.weight[0]=1;mesh.skin.push_back(weights);
		Common::Array<PlayerBone> bones;bones.resize(1);Common::Array<Math::Matrix4> pose;pose.resize(1);
		pose[0].setRotation(Math::Quaternion(0,0,sinf(float(M_PI)/4),cosf(float(M_PI)/4)).toMatrix().getRotation());
		pose[0].setPosition(Math::Vector3d(300,-500,40));Common::Array<Math::Vector3d> normals;
		TS_ASSERT(poseNormals(mesh,bones,pose,normals));TS_ASSERT_EQUALS(normals.size(),1U);
		TS_ASSERT_DELTA(normals[0].x(),0,.0001f);TS_ASSERT_DELTA(normals[0].y(),1,.0001f);TS_ASSERT_DELTA(normals[0].length(),1,.0001f);
		mesh.skin[0].bone[0]=2;TS_ASSERT(!poseNormals(mesh,bones,pose,normals));TS_ASSERT_DELTA(normals[0].y(),1,.0001f);
	}
	void testRoomMusicRequestGainAndMalformedReplacement() {
		using namespace Reevengi::HD;Common::Array<byte> data;data.resize(92+2*140);memset(data.data(),0,data.size());
		memcpy(data.data(),"STQR",4);WRITE_LE_UINT32(data.data()+4,2);WRITE_LE_UINT32(data.data()+8,1);WRITE_LE_UINT32(data.data()+12,2);
		WRITE_LE_UINT32(data.data()+36,92);WRITE_LE_UINT32(data.data()+92+8,1);WRITE_LE_FLOAT32(data.data()+92+0x24,-7);
		WRITE_LE_UINT32(data.data()+232+0x5c,0xffffffff);byte volume=77;
		TS_ASSERT(musicTrackVolume(data,0,volume));TS_ASSERT_EQUALS(volume,113);
		WRITE_LE_UINT32(data.data()+232+8,1);WRITE_LE_UINT32(data.data()+232+0x5c,0);
		TS_ASSERT(!musicTrackVolume(data,0,volume));TS_ASSERT_EQUALS(volume,113);
		WRITE_LE_UINT32(data.data()+232+8,0);WRITE_LE_UINT32(data.data()+92+0x24,0x7fc00000);
		TS_ASSERT(!musicTrackVolume(data,0,volume));TS_ASSERT_EQUALS(volume,113);
		data.resize(100);TS_ASSERT(!musicTrackVolume(data,0,volume));
	}

	void testOriginalPackedGlyphAdvanceBearingAndFallback() {
		using namespace Reevengi::HD;
		Graphics::Surface image;atlas(image);GameFont font;Common::String error;
		TS_ASSERT(font.load(fontFixture(),image,4,error));
		TS_ASSERT_EQUALS(font.getFontHeight(),4);TS_ASSERT_EQUALS(font.getCharWidth('A'),2);
		TS_ASSERT_EQUALS(font.getCharWidth(' '),1);TS_ASSERT_EQUALS(font.getCharWidth(0x1f600),2);
		TS_ASSERT_EQUALS(font.getBoundingBox('A'),Common::Rect(-1,0,1,4));
		TS_ASSERT(font.getBoundingBox(' ').isEmpty()); image.free();
	}
	void testFontAlphaBlendClippingAndBlankGlyph() {
		using namespace Reevengi::HD;Graphics::Surface source,screen;atlas(source);GameFont font;Common::String error;
		TS_ASSERT(font.load(fontFixture(),source,4,error)); screen.create(2,2,source.format);
		screen.fillRect(screen.getRect(),screen.format.RGBToColor(0,0,0));
		font.drawChar(&screen,'A',1,-1,screen.format.RGBToColor(255,0,0));
		byte r,g,b; screen.format.colorToRGB(READ_UINT32(screen.getBasePtr(0,0)),r,g,b);
		TS_ASSERT_EQUALS(r,128);TS_ASSERT_EQUALS(g,0);TS_ASSERT_EQUALS(b,0);
		TS_ASSERT_EQUALS(READ_UINT32(screen.getBasePtr(1,1)),screen.format.RGBToColor(255,0,0));
		const uint32 before=READ_UINT32(screen.getBasePtr(0,0));font.drawChar(&screen,' ',0,0,0);
		TS_ASSERT_EQUALS(READ_UINT32(screen.getBasePtr(0,0)),before);
		font.drawChar(&screen,'A',-100,100,0); source.free();screen.free();
	}
	void testMalformedGfdNeverReplacesPublishedFont() {
		using namespace Reevengi::HD;Graphics::Surface image;atlas(image);GameFont font;Common::String error;
		TS_ASSERT(font.load(fontFixture(),image,4,error));
		for(uint mode=0;mode<10;++mode) {
			Common::Array<byte> data=fontFixture();byte *b=data.data();
			switch(mode) {
			case 0:data.resize(data.size()-1);break;
			case 1:WRITE_LE_UINT32(b+28,0xffffffff);break;
			case 2:WRITE_LE_UINT32(b+32,0xffffffff);break;
			case 3:WRITE_LE_UINT32(b+48,0xffffffff);break;
			case 4:WRITE_LE_UINT32(b+36,0x7fc00000);break;
			case 5:WRITE_LE_UINT32(b+54+32,63);break;
			case 6:b[54+16+4]=1;break;
			case 7:WRITE_LE_UINT32(b+54+16+5,4095);break;
			case 8:b[53]='z';break;
			case 9:WRITE_LE_UINT32(b+8,1);break;
			}
			TS_ASSERT(!font.load(data,image,4,error));TS_ASSERT(!error.empty());TS_ASSERT_EQUALS(font.getCharWidth('A'),2);
		}
		image.free();
	}
	void testBilinearTexelCentersNegativeUVsAndSeam() {
		using namespace Reevengi::HD;SceneTexture t;t.width=2;t.height=1;
		t.pixels.push_back(0xff000000);t.pixels.push_back(0xffffffff);
		TS_ASSERT_EQUALS(sampleSceneTexture(t,.25f,.5f,true),0xff000000U);
		TS_ASSERT_EQUALS(sampleSceneTexture(t,.75f,.5f,true),0xffffffffU);
		TS_ASSERT_EQUALS(sampleSceneTexture(t,0,.5f,true),0xff808080U);
		TS_ASSERT_EQUALS(sampleSceneTexture(t,-.25f,1.5f,true),0xffffffffU);
		TS_ASSERT_EQUALS(sampleSceneTexture(t,.5f,0,false),0xffffffffU);
		t.pixels.clear();TS_ASSERT_EQUALS(sampleSceneTexture(t,0,0,true),0U);
	}
	void testSupersamplingPreservesBackdropDepthAndPartialCoverage() {
		using namespace Reevengi::HD;Graphics::Surface image,world;image.create(2,2,Graphics::PixelFormat::createFormatRGBA32());
		image.fillRect(image.getRect(),image.format.RGBToColor(0,0,0));
		WRITE_UINT32(image.getBasePtr(1,0),image.format.RGBToColor(11,77,233));
		Common::Array<float> original,depth;original.push_back(.1f);original.push_back(.2f);original.push_back(.3f);original.push_back(.4f);
		TS_ASSERT(beginWorldSupersampling(image,original,world,depth,true));
		TS_ASSERT_EQUALS(depth[0],.1f);TS_ASSERT_EQUALS(depth[3],.2f);TS_ASSERT_EQUALS(depth[15],.4f);
		TS_ASSERT(resolveWorldSupersampling(world,image));
		TS_ASSERT_EQUALS(READ_UINT32(image.getBasePtr(1,0)),image.format.RGBToColor(11,77,233));
		WRITE_UINT32(world.getBasePtr(0,0),image.format.RGBToColor(255,0,0));TS_ASSERT(resolveWorldSupersampling(world,image));
		TS_ASSERT_EQUALS(READ_UINT32(image.getBasePtr(0,0)),image.format.RGBToColor(64,0,0));
		TS_ASSERT(beginWorldSupersampling(image,original,world,depth,false));for(float z:depth)TS_ASSERT_EQUALS(z,1);
		original.clear();TS_ASSERT(!beginWorldSupersampling(image,original,world,depth,true));
		image.free();world.free();
	}
	void testSceneryDepthKeepsNearestRealSampleAtAnEdge() {
		using namespace Reevengi::HD; Common::Array<float> high,depth;
		for(float value:{1.f,.7f,.9f,1.f,.2f,1.f,1.f,.4f})high.push_back(value);
		TS_ASSERT(resolveSceneryDepth(high,2,1,depth));
		TS_ASSERT_EQUALS(depth.size(),2U); TS_ASSERT_EQUALS(depth[0],.2f); TS_ASSERT_EQUALS(depth[1],.4f);
		high.pop_back(); TS_ASSERT(!resolveSceneryDepth(high,2,1,depth));
		TS_ASSERT_EQUALS(depth[0],.2f); TS_ASSERT_EQUALS(depth[1],.4f);
		TS_ASSERT(!resolveSceneryDepth(high,0,1,depth));
	}
	void testSmoothAuthoredNormalsOverrideFlatTriangleLighting() {
		using namespace Reevengi::HD;Graphics::Surface image;image.create(32,32,Graphics::PixelFormat::createFormatRGBA32());image.fillRect(image.getRect(),0);
		RoomCamera camera={};camera.target[2]=1;camera.fovY=90;RoomProjection projection(camera,32,32,10,1000);
		SceneMesh mesh;mesh.vertices.push_back(Math::Vector3d(-30,-30,60));mesh.vertices.push_back(Math::Vector3d(30,-30,60));mesh.vertices.push_back(Math::Vector3d(30,30,100));mesh.vertices.push_back(Math::Vector3d(-30,30,60));
		SceneTriangle a={},b={};a.vertex[1]=1;a.vertex[2]=2;b.vertex[1]=2;b.vertex[2]=3;
		for(uint i=0;i<3;++i)a.color[i]=b.color[i]=255;mesh.triangles.push_back(a);mesh.triangles.push_back(b);
		Common::Array<float> depth;depth.resize(32*32);for(auto &z:depth)z=1;
		Common::Array<Math::Vector3d> normals;normals.resize(4);for(auto &n:normals)n=Math::Vector3d(0,1,0);
		drawPlayer(image,mesh,projection,Math::Vector3d(),0,depth,nullptr,nullptr,nullptr,nullptr,&normals);
		const uint32 expected=image.format.RGBToColor(221,221,221);
		TS_ASSERT_EQUALS(READ_UINT32(image.getBasePtr(15,16)),expected);TS_ASSERT_EQUALS(READ_UINT32(image.getBasePtr(17,16)),expected);
		image.free();
	}

	void testCameraOffsetsScaleWithWorldResolution() {
		using namespace Reevengi::HD;RoomCamera camera={};camera.target[2]=1;camera.fovY=60;camera.offsetX=31;camera.offsetY=-17;
		ProjectedPoint a,b;TS_ASSERT(RoomProjection(camera,800,600).project(Math::Vector3d(17,12,200),a));
		TS_ASSERT(RoomProjection(camera,1600,1200).project(Math::Vector3d(17,12,200),b));
		TS_ASSERT_DELTA(a.x*2,b.x,.001f);TS_ASSERT_DELTA(a.y*2,b.y,.001f);TS_ASSERT_EQUALS(a.z,b.z);
	}
	void testLocomotionFadeUsesIndependentContinuousTimeAndStopsAt100ms() {
		using namespace Reevengi::HD;Common::Array<MotionClip> clips;clips.resize(0x206);
		clips[0x200].frames=31;clips[0x200].loopFrame=0;clips[0x201].frames=31;
		LocomotionBlend blend;blend.begin(0x200,29,0x201);TS_ASSERT_EQUALS(blend.weight(),255U);
		blend.advance(clips,16);TS_ASSERT_EQUALS(blend.weight(),214U);TS_ASSERT_DELTA(blend.frame,29.48f,.001f);
		blend.advance(clips,0);TS_ASSERT_EQUALS(blend.weight(),214U);
		blend.advance(clips,84);TS_ASSERT_EQUALS(blend.weight(),0U);TS_ASSERT_EQUALS(blend.previous,-1);
		blend.begin(0x201,4,40);TS_ASSERT_EQUALS(blend.weight(),255U);
		blend.begin(40,4,60);TS_ASSERT_EQUALS(blend.weight(),0U);
		blend.begin(60,4,0x201);TS_ASSERT_EQUALS(blend.weight(),0U);
		blend.begin(40,4,40);TS_ASSERT_EQUALS(blend.weight(),0U);
	}
};
