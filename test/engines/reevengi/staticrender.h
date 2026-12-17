/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/staticrender.h"
class HDStaticRasterTestSuite : public CxxTest::TestSuite {
 Reevengi::HD::SceneMesh mesh(){using namespace Reevengi::HD;SceneMesh m;m.vertices.push_back(Math::Vector3d(-35,-35,100));m.vertices.push_back(Math::Vector3d(35,-35,100));m.vertices.push_back(Math::Vector3d(0,35,100));SceneTriangle t;t.vertex[0]=0;t.vertex[1]=1;t.vertex[2]=2;t.color[0]=220;t.color[1]=70;t.color[2]=30;m.triangles.push_back(t);return m;}
 Reevengi::HD::RoomCamera camera(){Reevengi::HD::RoomCamera c={};c.target[2]=1;c.fovY=55;return c;}
 void compare(const Graphics::Surface &a,const Graphics::Surface &b,const Common::Array<float> &az,const Common::Array<float> &bz){TS_ASSERT_EQUALS(az.size(),bz.size());for(uint i=0;i<az.size();++i){TS_ASSERT_EQUALS(az[i],bz[i]);TS_ASSERT_EQUALS(READ_UINT32(a.getBasePtr(i%a.w,i/a.w)),READ_UINT32(b.getBasePtr(i%b.w,i/b.w)));}}
public:
 void testCachedOpaqueDepthMatchesLiveWithChangingForegroundAndActors(){using namespace Reevengi::HD;const auto m=mesh();const RoomProjection p(camera(),64,64);StaticRasterCache cache;
  Graphics::Surface a,b;a.create(64,64,Graphics::PixelFormat::createFormatRGBA32());b.create(64,64,a.format);Common::Array<float> az,bz;az.resize(4096);
  for(uint pass=0;pass<3;++pass){a.fillRect(a.getRect(),a.format.RGBToColor(20,40,60));b.copyFrom(a);for(uint i=0;i<az.size();++i)az[i]=pass && i%64<32 ? 0:1;bz=az;drawPlayer(a,m,p,Math::Vector3d(),0,az);cache.draw(b,m,p,Math::Vector3d(),0,bz);compare(a,b,az,bz);
   // Dynamic actor drawn later must still win/lose the same depth tests.
   drawPlayer(a,m,p,Math::Vector3d(4,0,-15),0,az);drawPlayer(b,m,p,Math::Vector3d(4,0,-15),0,bz);compare(a,b,az,bz);
  }TS_ASSERT_EQUALS(cache.misses,1U);TS_ASSERT_EQUALS(cache.hits,2U);a.free();b.free();
 }
 void testPoseViewAndTransformChangesInvalidateCachedPixels(){using namespace Reevengi::HD;auto m=mesh();StaticRasterCache cache;Graphics::Surface a,b;a.create(64,64,Graphics::PixelFormat::createFormatRGBA32());b.create(64,64,a.format);Common::Array<float> az,bz;az.resize(4096);auto pose=m.vertices;
  for(uint pass=0;pass<4;++pass){auto c=camera();if(pass==2)c.position[0]=10;RoomProjection p(c,64,64);const auto position=pass==3 ? Math::Vector3d(10,0,0):Math::Vector3d();if(pass==1)pose[0].x()+=8;a.fillRect(a.getRect(),0);b.copyFrom(a);for(float &v:az)v=1;bz=az;drawPlayer(a,m,p,position,0,az,nullptr,nullptr,&pose);cache.draw(b,m,p,position,0,bz,nullptr,nullptr,&pose);compare(a,b,az,bz);}
  TS_ASSERT_EQUALS(cache.misses,4U);TS_ASSERT_EQUALS(cache.hits,0U);cache.clear();TS_ASSERT_EQUALS(cache.bytes(),0U);a.free();b.free();
 }
 void testTransparentAndLightningPassesUseLiveRenderer(){using namespace Reevengi::HD;auto m=mesh();RoomProjection p(camera(),64,64);StaticRasterCache cache;Common::Array<SceneMaterial> materials;materials.resize(1);materials[0].sourceAlphaBlend=true;Graphics::Surface a,b;a.create(64,64,Graphics::PixelFormat::createFormatRGBA32());b.create(64,64,a.format);Common::Array<float> az,bz;az.resize(4096);
  for(uint pass=0;pass<2;++pass){a.fillRect(a.getRect(),0);b.copyFrom(a);for(float &v:az)v=1;bz=az;ActorFlash flash;flash.strength=pass ? .5f:0;const auto *mats=pass ? nullptr:&materials;drawPlayer(a,m,p,Math::Vector3d(),0,az,mats,nullptr,nullptr,&flash);cache.draw(b,m,p,Math::Vector3d(),0,bz,mats,nullptr,nullptr,&flash);compare(a,b,az,bz);}TS_ASSERT_EQUALS(cache.hits,0U);TS_ASSERT_EQUALS(cache.misses,0U);a.free();b.free();
 }
 void testCoplanarStepBackWithinBiasMatchesLiveRenderer(){using namespace Reevengi::HD;
  auto m=mesh();const uint baseCount=m.vertices.size();
  m.vertices.push_back(Math::Vector3d(-35,-35,100.006f));m.vertices.push_back(Math::Vector3d(35,-35,100.006f));m.vertices.push_back(Math::Vector3d(0,35,100.006f));
  SceneTriangle t2;t2.vertex[0]=baseCount;t2.vertex[1]=baseCount+1;t2.vertex[2]=baseCount+2;t2.color[0]=40;t2.color[1]=180;t2.color[2]=240;m.triangles.push_back(t2);
  const RoomProjection p(camera(),64,64);StaticRasterCache cache;
  const float z1=p.depth(100.f),z2=p.depth(100.006f);TS_ASSERT(z2>z1 && z2<=z1+.00001f);
  Graphics::Surface a,b;a.create(64,64,Graphics::PixelFormat::createFormatRGBA32());b.create(64,64,a.format);
  Common::Array<float> az,bz;az.resize(4096);
  for(uint pass=0;pass<2;++pass){a.fillRect(a.getRect(),0);b.copyFrom(a);for(float &v:az)v=z1-.000008f;bz=az;
   drawPlayer(a,m,p,Math::Vector3d(),0,az);cache.draw(b,m,p,Math::Vector3d(),0,bz);compare(a,b,az,bz);
  }a.free();b.free();
 }
};
