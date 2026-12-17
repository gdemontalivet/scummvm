#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/hallfloor.h"
#include "common/endian.h"
class HDHallFloorTestSuite : public CxxTest::TestSuite {
public:
	void testOriginalMirrorPlaneBoundsAndInvalidNormalConserveOutput() {
		using namespace Reevengi::HD;Common::Array<byte> data;data.resize(244);memset(data.data(),0,data.size());byte *b=data.data();
		memcpy(b,"XFS\0",4);WRITE_LE_UINT16(b+4,15);WRITE_LE_UINT32(b+8,2);WRITE_LE_UINT32(b+16,2);WRITE_LE_UINT32(b+20,152);WRITE_LE_UINT32(b+24,8);WRITE_LE_UINT32(b+28,64);
		WRITE_LE_UINT32(b+36,2);WRITE_LE_UINT32(b+92,2);
		const char *names[]={"mQuality","mSetData","mPos","mNormal"};const uint namesAt[]={144,153,162,167},types[]={0x9106,1,20,20},sizes[]={4,4,16,16},at[]={40,64,96,120};
		for(uint i=0;i<4;++i){memcpy(b+namesAt[i],names[i],strlen(names[i])+1);WRITE_LE_UINT32(b+at[i],namesAt[i]-24);WRITE_LE_UINT16(b+at[i]+4,types[i]);WRITE_LE_UINT16(b+at[i]+6,sizes[i]);}
		WRITE_LE_UINT32(b+176,1);WRITE_LE_UINT32(b+180,64);WRITE_LE_UINT32(b+184,1);WRITE_LE_UINT32(b+188,2);WRITE_LE_UINT32(b+192,1);WRITE_LE_UINT32(b+196,0x10003);WRITE_LE_UINT32(b+200,44);WRITE_LE_UINT32(b+204,1);WRITE_LE_FLOAT32(b+208,-650);WRITE_LE_FLOAT32(b+212,203);WRITE_LE_FLOAT32(b+216,700);WRITE_LE_UINT32(b+224,1);WRITE_LE_FLOAT32(b+232,1);
		Math::Vector3d point(1,2,3),normal(1,0,0);Common::String error;TS_ASSERT(decodeMirrorPlane(data,point,normal,error));TS_ASSERT_EQUALS(point.y(),203);TS_ASSERT_EQUALS(normal.y(),1);
		WRITE_LE_FLOAT32(b+232,0);TS_ASSERT(!decodeMirrorPlane(data,point,normal,error));TS_ASSERT_EQUALS(point.y(),203);TS_ASSERT_EQUALS(normal.y(),1);
		data.pop_back();TS_ASSERT(!decodeMirrorPlane(data,point,normal,error));
	}
	void testMirrorProjectionKeepsContactAndReflectsHeight() {
		using namespace Reevengi::HD;RoomCamera camera={};camera.position[1]=200;camera.position[2]=-500;camera.target[2]=100;camera.fovY=55;
		RoomProjection ordinary(camera,800,600),mirror(camera,800,600);ProjectedPoint a,b;
		TS_ASSERT(mirror.setReflection(Math::Vector3d(0,0,0),Math::Vector3d(0,1,0)));
		TS_ASSERT(ordinary.project(Math::Vector3d(20,0,100),a));TS_ASSERT(mirror.project(Math::Vector3d(20,0,100),b));
		TS_ASSERT_DELTA(a.x,b.x,.0001f);TS_ASSERT_DELTA(a.y,b.y,.0001f);TS_ASSERT_DELTA(a.z,b.z,.0001f);
		TS_ASSERT(ordinary.project(Math::Vector3d(20,-80,100),a));TS_ASSERT(mirror.project(Math::Vector3d(20,80,100),b));
		TS_ASSERT_DELTA(a.x,b.x,.0001f);TS_ASSERT_DELTA(a.y,b.y,.0001f);TS_ASSERT_DELTA(a.z,b.z,.0001f);
		TS_ASSERT(!mirror.setReflection(Math::Vector3d(),Math::Vector3d()));
	}
	void testFloorAlignmentPreservesForegroundAndMaskedDepth() {
		using namespace Reevengi::HD;Common::Array<float> receiver,mask,baked;receiver.resize(800*600);mask.resize(800*600);baked.resize(800*600);
		for(uint y=0;y<600;++y)for(uint x=0;x<800;++x){const uint i=y*800+x;receiver[i]=.94f+.04f*x/800+.005f*y/600;mask[i]=1;baked[i]=.01f+.99f*receiver[i];if(x>=200 && x<300)baked[i]=.91f;if(x>=500 && x<550)mask[i]=.90f;}
		const Common::Array<float> support=receiver;for(uint y=0;y<600;++y)for(uint x=0;x<100;++x)receiver[y*800+x]=1; // Carpet: supported but not a reflection receiver.
		HallFloor floor;Common::String error;TS_ASSERT(alignHallFloorDepth(receiver,mask,baked,floor,error,&support));
		TS_ASSERT(floor.active);TS_ASSERT_DELTA(floor.depthScale,.99f,.0001f);TS_ASSERT_DELTA(floor.depthOffset,.01f,.0001f);
		TS_ASSERT_EQUALS(baked[100*800+100],receiver[100*800+100]);TS_ASSERT_EQUALS(floor.coverage[100*800+100],1);
		TS_ASSERT_EQUALS(baked[100*800+50],support[100*800+50]);TS_ASSERT_EQUALS(floor.coverage[100*800+50],0);TS_ASSERT_EQUALS(floor.support[100*800+50],1);
		TS_ASSERT_EQUALS(baked[100*800+250],.91f);TS_ASSERT_EQUALS(floor.coverage[100*800+250],0);
		TS_ASSERT_DELTA(baked[100*800+525],.01f+.99f*receiver[100*800+525],.000001f);TS_ASSERT_EQUALS(floor.coverage[100*800+525],0);
		const Common::Array<float> saved=baked;receiver.pop_back();TS_ASSERT(!alignHallFloorDepth(receiver,mask,baked,floor,error));TS_ASSERT(baked==saved);
	}
	void testReflectionOnlyChangesVisibleReceiverAndPreservesDepth() {
		using namespace Reevengi::HD;const auto format=Graphics::PixelFormat::createFormatRGBA32();Graphics::Surface reflected,world;reflected.create(800,600,format);world.create(800,600,format);
		reflected.fillRect(reflected.getRect(),format.RGBToColor(200,200,200));world.fillRect(world.getRect(),format.RGBToColor(100,100,100));
		HallFloor floor;floor.active=true;floor.alpha=.35f;floor.coverage.resize(800*600);for(byte &v:floor.coverage)v=0;floor.coverage[0]=floor.coverage[2]=1;
		Common::Array<float> depth;depth.resize(800*600);for(float &z:depth)z=1;depth[0]=depth[1]=.9f;const Common::Array<float> saved=depth;
		TS_ASSERT(compositeHallReflection(reflected,depth,floor,world));TS_ASSERT_EQUALS(READ_UINT32(world.getBasePtr(0,0)),format.RGBToColor(135,135,135));
		TS_ASSERT_EQUALS(READ_UINT32(world.getBasePtr(1,0)),format.RGBToColor(100,100,100));TS_ASSERT_EQUALS(READ_UINT32(world.getBasePtr(2,0)),format.RGBToColor(100,100,100));TS_ASSERT(depth==saved);
		world.free();world.create(1600,1200,format);world.fillRect(world.getRect(),format.RGBToColor(100,100,100));
		TS_ASSERT(compositeHallReflection(reflected,depth,floor,world));TS_ASSERT_EQUALS(READ_UINT32(world.getBasePtr(1,1)),format.RGBToColor(135,135,135));TS_ASSERT_EQUALS(READ_UINT32(world.getBasePtr(2,0)),format.RGBToColor(100,100,100));TS_ASSERT(depth==saved);
		reflected.free();world.free();

		reflected.create(kSceneWidth,kSceneHeight,format);world.create(kSceneWidth,kSceneHeight,format);
		reflected.fillRect(reflected.getRect(),format.RGBToColor(200,200,200));world.fillRect(world.getRect(),format.RGBToColor(100,100,100));
		floor.coverage.resize(kScenePixels);for(byte &v:floor.coverage)v=0;floor.coverage[0]=1;
		depth.resize(kScenePixels);for(float &z:depth)z=1;depth[0]=.9f;
		TS_ASSERT(compositeHallReflection(reflected,depth,floor,world));
		TS_ASSERT_EQUALS(READ_UINT32(world.getBasePtr(0,0)),format.RGBToColor(135,135,135));
		TS_ASSERT_EQUALS(READ_UINT32(world.getBasePtr(1,0)),format.RGBToColor(100,100,100));
		reflected.free();world.free();
	}
};
