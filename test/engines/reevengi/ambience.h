#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/ambience.h"
#include "common/endian.h"
class HDAmbienceTestSuite : public CxxTest::TestSuite {
public:
 Common::Array<byte> staticFireProfile() {
  Common::Array<byte> b;b.resize(0x300);memset(b.data(),0,b.size());
  memcpy(b.data(),"EFL\0",4);WRITE_LE_UINT32(b.data()+4,0x20120306);WRITE_LE_UINT32(b.data()+8,b.size()-48);
  WRITE_LE_FLOAT32(b.data()+12,30);WRITE_LE_UINT16(b.data()+16,1);WRITE_LE_UINT16(b.data()+18,1);
  WRITE_LE_UINT32(b.data()+52,(0x40<<8)|2);WRITE_LE_UINT32(b.data()+64,0x230);
  byte *g=b.data()+48+0x230;WRITE_LE_UINT32(g,0x20400400);WRITE_LE_UINT32(g+4,0x28);
  for(uint i=0;i<3;++i)WRITE_LE_FLOAT32(g+8+i*8,1);WRITE_LE_FLOAT32(g+0x3c,1);WRITE_LE_FLOAT32(g+0x24,5);
  byte *p=b.data()+48+0x40;WRITE_LE_FLOAT32(p+0x28,.5f);
  WRITE_LE_UINT32(p+0x1a0,0x100644);WRITE_LE_UINT32(p+0x50,3);WRITE_LE_UINT16(p+0x56,29);WRITE_LE_FLOAT32(p+0x58,1);
  WRITE_LE_FLOAT32(p+0x1c0,100);WRITE_LE_FLOAT32(p+0x1c8,120);for(uint i=0;i<4;++i)WRITE_LE_FLOAT32(p+0x1e0+4*i,1);
  memcpy(p+0x70,"effect\\tex\\st\\fixture_BM",25);memcpy(p+0x130,"effect\\tex\\st\\fixture",22);return b;
 }
 void testOriginalFireProfileUsesEffectDimensionsAndRejectsOtherProgramsAtomically() {
  using namespace Reevengi::HD;auto bytes=staticFireProfile();FlameSprite sprite;Common::String error;
  TS_ASSERT(decodeFlameSprite(bytes,sprite,error));TS_ASSERT(sprite.enabled);TS_ASSERT_EQUALS(sprite.halfWidth,100);TS_ASSERT_EQUALS(sprite.halfHeight,120);TS_ASSERT_EQUALS(sprite.randomFrames,29);TS_ASSERT_EQUALS(sprite.particleScale,.5f);TS_ASSERT_EQUALS(sprite.emitterOffset.y(),5);
  TS_ASSERT_EQUALS(sprite.animation,"effect\\tex\\st\\fixture");
  for(uint length=0;length<bytes.size();++length){auto truncated=bytes;truncated.resize(length);TS_ASSERT(!decodeFlameSprite(truncated,sprite,error));TS_ASSERT_EQUALS(sprite.halfWidth,100);}
  for(uint offset:{52U,0x70U+0x1a0,0x70U+0x44,0x70U+0x1c4,0x70U+0x1e0}) {
   auto bad=bytes;WRITE_LE_UINT32(bad.data()+offset,1);TS_ASSERT(!decodeFlameSprite(bad,sprite,error));TS_ASSERT_EQUALS(sprite.animation,"effect\\tex\\st\\fixture");
  }
 }
 void testFireAnimationUsesIndependentPhasesLoopAndSourceTimeCoefficient() {
  using namespace Reevengi::HD;FlameSprite sprite;Common::String error;TS_ASSERT(decodeFlameSprite(staticFireProfile(),sprite,error));
  for(uint phase=0;phase<30;++phase)for(uint frame=0;frame<150;++frame)TS_ASSERT_EQUALS(flameSpriteFrame(sprite,frame,1,phase,30),(frame+phase)%30);
  TS_ASSERT_EQUALS(flameSpriteFrame(sprite,12,0.5f,3,30),9U);TS_ASSERT_EQUALS(flameSpriteFrame(sprite,12,0,3,30),3U);
  TS_ASSERT_EQUALS(flameSpriteFrame(sprite,-1,1,0,30),0U);TS_ASSERT_EQUALS(flameSpriteFrame(sprite,1,1,0,0),0U);
 }
 void testFireQuadUsesCameraUpAndHalfExtentsWithoutOpaqueDepth() {
  using namespace Reevengi::HD;RoomFlames flames;flames.stage=2;flames.room=11;RoomFlame flame;flame.cut=5;flame.effect=0x1003238;flame.scale=Math::Vector3d(.2f,.2f,1);flames.placements.push_back(flame);
  auto &atlas=flames.fire;atlas.sprite.enabled=true;atlas.sprite.halfWidth=100;atlas.sprite.halfHeight=120;atlas.texture.width=2;atlas.texture.height=2;atlas.texture.pixels.resize(4);for(auto &p:atlas.texture.pixels)p=0xff804020;atlas.frames.push_back(Common::Rect(0,0,2,2));
  RoomCamera camera={};camera.position[1]=70;camera.position[2]=-70;camera.fovY=45;RoomProjection projection(camera,100,100);
  Graphics::Surface image;image.create(100,100,Graphics::PixelFormat::createFormatRGBA32());image.fillRect(image.getRect(),0);Common::Array<float> depth;depth.resize(10000);for(auto &z:depth)z=1;const auto before=depth;
  drawRoomFlames(image,projection,depth,5,flames);TS_ASSERT_DIFFERS(READ_UINT32(image.getBasePtr(50,24)),0U);TS_ASSERT_DIFFERS(READ_UINT32(image.getBasePtr(50,76)),0U);TS_ASSERT(depth==before);
  image.fillRect(image.getRect(),0);for(auto &z:depth)z=0;drawRoomFlames(image,projection,depth,5,flames);TS_ASSERT_EQUALS(READ_UINT32(image.getBasePtr(50,50)),0U);image.free();
 }
 void testFireRotationMatchesOriginalOrder4Quaternion() {
  using namespace Reevengi::HD;RoomFlame flame;flame.scale=Math::Vector3d(1,1,1);flame.angle=Math::Vector3d(.2f,.3f,.4f);
  FlameSprite sprite;sprite.halfWidth=20;sprite.halfHeight=30;RoomCamera camera={};camera.position[2]=-100;camera.fovY=45;RoomProjection projection(camera,100,100);ProjectedPoint p[4];TS_ASSERT(flameSpriteQuad(flame,sprite,projection,p));
  // Original78d510 q=(.126285180,.126116529,.180835590,.967184126).
  const float expected[4][3]={{11.861577f,23.120704f,87.337515f},{60.791806f,6.015309f,95.268799f},{40.183227f,90.010700f,104.731201f},{79.565433f,70.837202f,112.662485f}};
  for(uint i=0;i<4;++i){TS_ASSERT_DELTA(p[i].x,expected[i][0],.0001f);TS_ASSERT_DELTA(p[i].y,expected[i][1],.0001f);TS_ASSERT_DELTA(p[i].z,expected[i][2],.0001f);}
 }
 void testFireTiltHasPerspectiveDepthAndPartialOcclusion() {
  using namespace Reevengi::HD;RoomFlames flames;RoomFlame flame;flame.cut=5;flame.effect=0x1003238;flame.scale=Math::Vector3d(1,1,1);flame.angle=Math::Vector3d(.2f,.6f,.1f);flames.placements.push_back(flame);
  auto &atlas=flames.fire;atlas.sprite.enabled=true;atlas.sprite.halfWidth=20;atlas.sprite.halfHeight=20;
  atlas.texture.width=2;atlas.texture.height=2;atlas.texture.pixels.resize(4);for(auto &p:atlas.texture.pixels)p=0xffffffff;atlas.frames.push_back(Common::Rect(0,0,2,2));
  RoomCamera camera={};camera.position[2]=-100;camera.fovY=45;RoomProjection projection(camera,100,100);ProjectedPoint corners[4];TS_ASSERT(flameSpriteQuad(flame,atlas.sprite,projection,corners));
  TS_ASSERT(fabsf(corners[0].z-corners[1].z)>10);
  Graphics::Surface image;image.create(100,100,Graphics::PixelFormat::createFormatRGBA32());Common::Array<float> depth;depth.resize(10000);for(auto &z:depth)z=1;image.fillRect(image.getRect(),0);
  drawRoomFlames(image,projection,depth,5,flames);uint full=0;for(int y=0;y<100;++y)for(int x=0;x<100;++x)full+=READ_UINT32(image.getBasePtr(x,y))!=0;
  for(auto &z:depth)z=projection.depth(100);image.fillRect(image.getRect(),0);drawRoomFlames(image,projection,depth,5,flames);uint partial=0;for(int y=0;y<100;++y)for(int x=0;x<100;++x)partial+=READ_UINT32(image.getBasePtr(x,y))!=0;
  TS_ASSERT(full>100);TS_ASSERT(partial>10);TS_ASSERT(partial<full-10);image.free();
 }
	void testOriginalCommonEffectCameraListsAllowSpecificAndCommonTogether() {
		using namespace Reevengi::HD;
		for(uint cut:{0U,6U,7U,14U,17U,21U,26U,32U,38U,39U,60U,61U})TS_ASSERT(!roomFlameVisible(1,6,-1,cut));
		for(uint cut:{1U,5U,11U,12U,27U,55U,59U})TS_ASSERT(roomFlameVisible(1,6,-1,cut));
		TS_ASSERT(roomFlameVisible(1,6,11,11));TS_ASSERT(roomFlameVisible(1,6,-1,11));
		TS_ASSERT(!roomFlameVisible(1,5,-1,0));TS_ASSERT(roomFlameVisible(1,5,-1,11));TS_ASSERT(roomFlameVisible(1,5,11,11));
		for(uint cut=0;cut<24;++cut) {
			const bool common=(cut>=1 && cut<=9) || (cut>=15 && cut<=17) || cut==20 || cut==21;
			TS_ASSERT_EQUALS(roomFlameVisible(3,0x19,-1,cut),common);
			TS_ASSERT(roomFlameVisible(3,0x19,cut,cut));
		}
		TS_ASSERT(!roomFlameVisible(2,6,-1,1));TS_ASSERT(!roomFlameVisible(1,6,6,5));
	}
	void testCalibratedHallWickRequiresMatchingSourcePlacementAndView() {
		using namespace Reevengi::HD;
		RoomFlame flame;flame.cut=0;flame.effect=0x1003038;
		flame.position=Math::Vector3d(202.3222046f,501.4898071f,-60.6716690f);
		float x=-1,y=-1;TS_ASSERT(hallCandleWick(flame,0,x,y));
		TS_ASSERT_EQUALS(x,301);TS_ASSERT_EQUALS(y,120);
		x=y=-1;TS_ASSERT(!hallCandleWick(flame,1,x,y));TS_ASSERT_EQUALS(x,-1);TS_ASSERT_EQUALS(y,-1);
		flame.cut=-1;TS_ASSERT(!hallCandleWick(flame,0,x,y));flame.cut=0;
		flame.position+=Math::Vector3d(1,0,0);TS_ASSERT(!hallCandleWick(flame,0,x,y));
		flame.position=Math::Vector3d(-317.5f,500.5f,588.5f);
		TS_ASSERT(!hallCandleWick(flame,0,x,y)); // Foreground placement is unchanged.
	}
	void testHallWickAttachmentScalesWithWorldCanvasAndKeepsDepthOcclusion() {
		using namespace Reevengi::HD;
		RoomFlames flames;flames.stage=1;flames.room=6;RoomFlame flame;
		flame.cut=0;flame.effect=0x1003038;flame.scale=Math::Vector3d(.08f,.1f,1);
		flame.position=Math::Vector3d(202.3222046f,501.4898071f,-60.6716690f);flames.placements.push_back(flame);
		flames.candle.texture.width=128;flames.candle.texture.height=128;
		flames.candle.texture.pixels.resize(128*128);for(auto &p:flames.candle.texture.pixels)p=0xffffffff;
		flames.candle.frames.push_back(Common::Rect(0,0,128,128));
		RoomCamera camera={};camera.position[0]=camera.target[0]=flame.position.x();
		camera.position[1]=camera.target[1]=flame.position.y();
		camera.target[2]=flame.position.z();camera.position[2]=camera.target[2]-200;camera.fovY=45;
		for(uint scale:{1U,2U}) {
			RoomProjection projection(camera,800*scale,600*scale);Graphics::Surface image;
			image.create(800*scale,600*scale,Graphics::PixelFormat::createFormatRGBA32());image.fillRect(image.getRect(),0);
			Common::Array<float> depth;depth.resize(image.w*image.h);for(auto &z:depth)z=1;
			drawRoomFlames(image,projection,depth,0,flames);
			TS_ASSERT_DIFFERS(READ_UINT32(image.getBasePtr(301*scale,119*scale)),0U);
			TS_ASSERT_EQUALS(READ_UINT32(image.getBasePtr(400*scale,300*scale)),0U);
			image.fillRect(image.getRect(),0);for(auto &z:depth)z=0;
			drawRoomFlames(image,projection,depth,0,flames);
			TS_ASSERT_EQUALS(READ_UINT32(image.getBasePtr(301*scale,119*scale)),0U);
			image.free();
		}
	}
	void testHallCandleUsesOriginalTintAndDoesNotWriteDepth() {
		using namespace Reevengi::HD;RoomFlames flames;flames.stage=1;flames.room=6;RoomFlame flame;flame.effect=0x1003038;flame.scale=Math::Vector3d(1,1,1);flame.color=0xff80a0ff;flames.placements.push_back(flame);
		flames.candle.texture.width=8;flames.candle.texture.height=8;flames.candle.texture.pixels.resize(64);for(auto &p:flames.candle.texture.pixels)p=0xffffffff;flames.candle.frames.push_back(Common::Rect(0,0,8,8));
		RoomCamera camera={};camera.position[2]=-100;camera.fovY=45;RoomProjection projection(camera,64,64);Graphics::Surface image;image.create(64,64,Graphics::PixelFormat::createFormatRGBA32());image.fillRect(image.getRect(),0);
		Common::Array<float> depth;depth.resize(64*64);for(auto &z:depth)z=1;const auto before=depth;drawRoomFlames(image,projection,depth,1,flames);
		byte r,g,b;image.format.colorToRGB(READ_UINT32(image.getBasePtr(32,32)),r,g,b);TS_ASSERT_EQUALS(r,255);TS_ASSERT_EQUALS(g,160);TS_ASSERT_EQUALS(b,128);TS_ASSERT(depth==before);
		image.fillRect(image.getRect(),0);for(auto &z:depth)z=0;drawRoomFlames(image,projection,depth,1,flames);TS_ASSERT_EQUALS(READ_UINT32(image.getBasePtr(32,32)),0U);
		image.free();
	}
 void testSignedFlameScaleAndExplicitTextureFlipAreIndependent() {
  using namespace Reevengi::HD;RoomFlames flames;flames.stage=3;flames.room=6;RoomFlame flame;
  flame.cut=0;flame.effect=0x1003832;flame.scale=Math::Vector3d(1,1,1);flames.placements.push_back(flame);
  auto &atlas=flames.fireTall;atlas.texture.width=8;atlas.texture.height=8;atlas.texture.pixels.resize(64);
  for(uint y=0;y<8;++y)for(uint x=0;x<8;++x)atlas.texture.pixels[y*8+x]=x<4 ? 0xffff0000:0xff0000ff;
  atlas.frames.push_back(Common::Rect(0,0,8,8));RoomCamera camera={};camera.position[2]=-100;camera.fovY=45;
  RoomProjection projection(camera,64,64);Common::Array<float> depth;depth.resize(64*64);for(auto &z:depth)z=1;
  Graphics::Surface image;image.create(64,64,Graphics::PixelFormat::createFormatRGBA32());uint32 reference[64*64];
  for(uint variant=0;variant<4;++variant) {
   flames.placements[0].scale.x()=(variant&1) ? -1:1;flames.placements[0].flipX=(variant&2)!=0;
   image.fillRect(image.getRect(),0);drawRoomFlames(image,projection,depth,0,flames);
   uint visible=0;for(int y=0;y<64;++y)for(int x=0;x<64;++x) {
    const uint32 pixel=READ_UINT32(image.getBasePtr(x,y));visible+=pixel!=0;
    if(!variant)reference[y*64+x]=pixel;
    else TS_ASSERT_EQUALS(pixel,reference[y*64+((variant==3) ? x:63-x)]);
   }
   TS_ASSERT(visible>4);
  }
  image.free();
 }
	void testCameraSpecificFlamesDoNotLeakBetweenViews() {
		using namespace Reevengi::HD;RoomFlames flames;flames.stage=1;flames.room=6;RoomFlame flame;flame.effect=0x1003038;flame.cut=6;flame.scale=Math::Vector3d(1,1,1);flames.placements.push_back(flame);
		flames.candle.texture.width=8;flames.candle.texture.height=8;flames.candle.texture.pixels.resize(64);for(auto &p:flames.candle.texture.pixels)p=0xffffffff;flames.candle.frames.push_back(Common::Rect(0,0,8,8));
		RoomCamera camera={};camera.position[2]=-100;camera.fovY=45;RoomProjection projection(camera,64,64);Graphics::Surface image;image.create(64,64,Graphics::PixelFormat::createFormatRGBA32());image.fillRect(image.getRect(),0);
		Common::Array<float> depth;depth.resize(64*64);for(auto &z:depth)z=1;drawRoomFlames(image,projection,depth,1,flames);TS_ASSERT_EQUALS(READ_UINT32(image.getBasePtr(32,32)),0U);
		drawRoomFlames(image,projection,depth,6,flames);TS_ASSERT_DIFFERS(READ_UINT32(image.getBasePtr(32,32)),0U);image.free();
	}
};
