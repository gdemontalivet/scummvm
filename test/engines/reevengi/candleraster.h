/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/ambience.h"
#include "common/endian.h"

class HDCandleRasterTestSuite : public CxxTest::TestSuite {
public:
 void testUprightNarrowFlamesAvoidTheOldSquareFootprint() {
  using namespace Reevengi::HD;
  const Common::Rect bounds=candleRasterBounds(100,100,8,80,0,200,200);
  TS_ASSERT_EQUALS(bounds,Common::Rect(96,60,104,140));
  // The old 88x88 square visited over twelve times as many pixels.
  TS_ASSERT_LESS_THAN(bounds.width()*bounds.height()*12,88*88);
  TS_ASSERT_EQUALS(candleRasterBounds(100,100,-8,80,0,200,200),bounds);
  const Common::Rect clipped=candleRasterBounds(-2,2,8,80,0,200,200);
  TS_ASSERT_EQUALS(clipped,Common::Rect(0,0,2,42));
  TS_ASSERT(candleRasterBounds(-100,-100,8,80,0,200,200).isEmpty());
 }

 void testRotatedBoundsContainEveryPixelAdmittedByTheTextureTransform() {
  using namespace Reevengi::HD;
  for(float width:{-73.f,-8.f,8.f,73.f})for(float height:{8.f,80.f})
  for(float angle:{-3.1415927f,-1.5707964f,-.73f,0.f,.034907f,.643008f,1.5707964f,3.1415927f})
  for(float x:{-1.25f,50.f,99.75f})for(float y:{-.75f,50.f,99.25f}) {
   const Common::Rect bounds=candleRasterBounds(x,y,width,height,angle,100,100);
   const float cs=cosf(angle),sn=sinf(angle);
   for(int py=0;py<100;++py)for(int px=0;px<100;++px) {
    const float dx=px+.5f-x,dy=py+.5f-y;
    const float u=(dx*cs+dy*sn)/width+.5f,v=(-dx*sn+dy*cs)/height+.5f;
    if(u>=0 && u<1 && v>=0 && v<1)TS_ASSERT(bounds.contains(px,py));
   }
  }
 }

 // Deliberately retain the former broad-square rasterizer as an independent
 // image oracle. Tight bounds must not change sampling, alpha/tint, flips,
 // animation cells, screen clipping or the read-only scenery depth test.
 void drawFormerCandle(Graphics::Surface &image,const Reevengi::HD::RoomProjection &projection,
                       const Common::Array<float> &depth,const Reevengi::HD::RoomFlames &flames) {
  using namespace Reevengi::HD;
  const RoomFlame &flame=flames.placements[0];const FlameAtlas &atlas=flames.candle;
  const uint frame=uint(flames.frame*flame.speed),start=MIN<uint>(flame.loop,atlas.frames.size()-1);
  const uint sample=frame<atlas.frames.size() ? frame:start+(frame-start)%(atlas.frames.size()-start);
  const Common::Rect &source=atlas.frames[sample];ProjectedPoint center,top;
  if(!projection.project(flame.position,center) || !projection.project(flame.position+Math::Vector3d(0,source.height()*flame.scale.y(),0),top))return;
  const float h=MAX(1.f,fabsf(top.y-center.y));
  const float w=h*source.width()/source.height()*flame.scale.x()/flame.scale.y();
  if(!(fabsf(w)>0 && h>0) || fabsf(w)>image.w*2 || h>image.h*2)return;
  const float z=projection.depth(center.z),cs=cosf(flame.angle.z()),sn=sinf(flame.angle.z()),radius=(fabsf(w)+h)*.5f;
  const int left=MAX(0,int(center.x-radius)),right=MIN<int>(image.w,ceilf(center.x+radius));
  const int up=MAX(0,int(center.y-radius)),bottom=MIN<int>(image.h,ceilf(center.y+radius));
  for(int y=up;y<bottom;++y)for(int x=left;x<right;++x) {
   const float dx=x+.5f-center.x,dy=y+.5f-center.y;
   float u=(dx*cs+dy*sn)/w+.5f,v=(-dx*sn+dy*cs)/h+.5f;
   if(u<0 || u>=1 || v<0 || v>=1 || z>depth[y*image.w+x]+.0001f)continue;
   if(flame.flipX)u=1-u;if(flame.flipY)v=1-v;
   const uint sx=source.left+MIN<uint>(source.width()-1,uint(u*source.width()));
   const uint sy=source.top+MIN<uint>(source.height()-1,uint(v*source.height()));
   const uint32 pixel=atlas.texture.pixels[sy*atlas.texture.width+sx];
   const uint a=uint((pixel>>24)*flame.alpha*((flame.color>>24)&255)/255.f);if(!a)continue;
   byte r,g,b;image.format.colorToRGB(READ_UINT32(image.getBasePtr(x,y)),r,g,b);
   WRITE_UINT32(image.getBasePtr(x,y),image.format.RGBToColor(
    ((((pixel>>16)&255)*(flame.color&255)*a/255+r*(255-a))/255),
    ((((pixel>>8)&255)*((flame.color>>8)&255)*a/255+g*(255-a))/255),
    (((pixel&255)*((flame.color>>16)&255)*a/255+b*(255-a))/255)));
  }
 }

 void testTightRasterMatchesFormerImagesForRotationMirroringClippingAlphaAndDepth() {
  using namespace Reevengi::HD;
  RoomFlames flames;flames.stage=1;flames.room=3;RoomFlame flame;flame.cut=7;flame.effect=0x1003038;
  flame.color=0xb980c0ff;flame.alpha=.73f;flame.loop=1;flames.placements.push_back(flame);
  FlameAtlas &atlas=flames.candle;atlas.texture.width=16;atlas.texture.height=16;atlas.texture.pixels.resize(256);
  for(uint y=0;y<16;++y)for(uint x=0;x<16;++x)
   atlas.texture.pixels[y*16+x]=(((x+y)%4)*85U<<24)|(x*17U<<16)|(y*17U<<8)|((x*7U+y*3U)&255);
  atlas.frames.push_back(Common::Rect(0,0,8,16));atlas.frames.push_back(Common::Rect(8,0,16,16));
  RoomCamera camera={};camera.position[2]=-100;camera.fovY=45;
  for(uint size:{64U,128U}) {
   RoomProjection projection(camera,size,size);Graphics::Surface actual,expected;
   actual.create(size,size,Graphics::PixelFormat::createFormatRGBA32());expected.create(size,size,actual.format);
   Common::Array<float> depth;depth.resize(size*size);
   for(uint y=0;y<size;++y)for(uint x=0;x<size;++x)
    depth[y*size+x]=(x+y)%3==0 ? 0.f:1.f;
   const auto originalDepth=depth;
   for(float angle:{-.73f,0.f,.034907f,.643008f,1.5707964f,3.1415927f})
   for(float position:{-80.f,0.f,80.f})for(uint variant=0;variant<8;++variant) {
    auto &p=flames.placements[0];p.angle.z()=angle;p.position=Math::Vector3d(position,position*.37f,0);
    p.scale=Math::Vector3d((variant&1) ? -2.f:2.f,4,1);p.flipX=variant&2;p.flipY=variant&4;
    flames.frame=variant+1;const uint32 backdrop=actual.format.RGBToColor(39,75,123);
    actual.fillRect(actual.getRect(),backdrop);expected.fillRect(expected.getRect(),backdrop);
    drawFormerCandle(expected,projection,depth,flames);drawRoomFlames(actual,projection,depth,7,flames);
    bool identical=true;for(uint y=0;y<size;++y)
     identical &= !memcmp(actual.getBasePtr(0,y),expected.getBasePtr(0,y),size*actual.format.bytesPerPixel);
    TS_ASSERT(identical);TS_ASSERT(depth==originalDepth);
   }
   actual.free();expected.free();
  }
 }
};
