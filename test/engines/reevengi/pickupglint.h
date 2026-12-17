#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/pickupglint.h"
#include "engines/reevengi/hd/gameplay.h"
#include "common/endian.h"
class HDPickupGlintTestSuite : public CxxTest::TestSuite {
 Common::Array<byte> fixture() {
  Common::Array<byte> b;b.resize(16+6*32+4*24);memset(b.data(),0,b.size());
  memcpy(b.data(),"EAN\0",4);WRITE_LE_UINT32(b.data()+4,0x20120224);WRITE_LE_UINT32(b.data()+8,b.size()-16);WRITE_LE_UINT32(b.data()+12,6);
  for(uint i=0;i<2;++i){const uint bank=16+(i ? 5 : 0)*32,offset=192+i*48;WRITE_LE_UINT32(b.data()+bank,offset);WRITE_LE_UINT32(b.data()+bank+4,2);
   for(uint f=0;f<2;++f){byte *p=b.data()+16+offset+f*24;WRITE_LE_UINT16(p,i*4+f*2);WRITE_LE_UINT16(p+4,2);WRITE_LE_UINT16(p+6,2);}}
  return b;
 }
public:
 void testLayerProfileUsesAuthoredBanksScaleStepAndRejectsPartialData() {
  using namespace Reevengi::HD;Common::Array<byte> bytes;bytes.resize(0x800);memset(bytes.data(),0,bytes.size());
  memcpy(bytes.data(),"EFL\0",4);WRITE_LE_UINT32(bytes.data()+4,0x20120306);WRITE_LE_UINT32(bytes.data()+8,bytes.size()-48);WRITE_LE_FLOAT32(bytes.data()+12,30);WRITE_LE_UINT16(bytes.data()+16,3);
  const uint group=0x660,rest=0x700;WRITE_LE_UINT32(bytes.data()+32,rest-48);WRITE_LE_UINT16(bytes.data()+rest+0x54,60);WRITE_LE_UINT16(bytes.data()+rest+0x56,60);
  WRITE_LE_UINT32(bytes.data()+group+0x10,0x20400400);WRITE_LE_FLOAT32(bytes.data()+group+0x18,1.25f);
  for(uint i=0;i<3;++i){const uint at=0x100+i*0x1a0,aux=0x620+i*16;
   WRITE_LE_UINT32(bytes.data()+48+i*16+4,(at-48)<<8);WRITE_LE_UINT32(bytes.data()+48+i*16+8,((aux-48)<<8)|17);WRITE_LE_UINT32(bytes.data()+48+i*16+12,(group-48)<<8);
   WRITE_LE_UINT32(bytes.data()+aux+4,30);bytes[at+0x52]=i==1 ? 5 : 0;
   WRITE_LE_UINT32(bytes.data()+at+0x60,64);WRITE_LE_UINT32(bytes.data()+at+0x64,64);WRITE_LE_FLOAT32(bytes.data()+at+0x28,.3f);WRITE_LE_FLOAT32(bytes.data()+at+0x30,-.01f);bytes[at+0x4b]=128;
  }
  PickupGlintProfile profile;Common::String error;TS_ASSERT(decodePickupGlintProfile(bytes,profile,error));TS_ASSERT_EQUALS(profile.layers.size(),3U);TS_ASSERT_EQUALS(profile.layers[1].bank,5U);TS_ASSERT_DELTA(profile.layers[0].scaleStep,-.01f,.00001f);TS_ASSERT_EQUALS(profile.groupScale,1.25f);
  bytes[0x100+0x52]=3;TS_ASSERT(!decodePickupGlintProfile(bytes,profile,error));TS_ASSERT_EQUALS(profile.layers[0].bank,0U);
  bytes.resize(20);TS_ASSERT(!decodePickupGlintProfile(bytes,profile,error));TS_ASSERT_EQUALS(profile.layers.size(),3U);
 }
 void testBankedAtlasAndTransactionalMalformedResourceRejection() {
  using namespace Reevengi::HD;Common::Array<Common::Rect> a,b;Common::String error;auto bytes=fixture();
  TS_ASSERT(decodePickupGlintFrames(bytes,8,2,a,b,error));TS_ASSERT_EQUALS(a.size(),2U);TS_ASSERT_EQUALS(b.size(),2U);
  TS_ASSERT_EQUALS(a[1].left,2);TS_ASSERT_EQUALS(b[0].left,4);
  WRITE_LE_UINT32(bytes.data()+16+5*32,0xfffffff0);TS_ASSERT(!decodePickupGlintFrames(bytes,8,2,a,b,error));TS_ASSERT_EQUALS(b[0].left,4);
  bytes=fixture();WRITE_LE_UINT16(bytes.data()+16+192+48+4,9);TS_ASSERT(!decodePickupGlintFrames(bytes,8,2,a,b,error));
  bytes=fixture();bytes.resize(10);TS_ASSERT(!decodePickupGlintFrames(bytes,8,2,a,b,error));
 }
 void testSourceFlagsCollectionAndGateControlGlints() {
  using namespace Reevengi::HD;ProgressState progress;RoomPickup p;p.item=21;p.quantity=1;p.collectedBit=105;
  TS_ASSERT_EQUALS(pickupGlintVariant(p,progress),-1);p.sourceFlags=0x108;TS_ASSERT_EQUALS(pickupGlintVariant(p,progress),1);
  p.sourceFlags=8;TS_ASSERT_EQUALS(pickupGlintVariant(p,progress),0);p.gateBank=1;p.gateBit=112;TS_ASSERT_EQUALS(pickupGlintVariant(p,progress),-1);
  progress.campaign.set(1,112);TS_ASSERT_EQUALS(pickupGlintVariant(p,progress),0);progress.campaign.set(3,105);TS_ASSERT_EQUALS(pickupGlintVariant(p,progress),-1);
  progress.campaign.set(3,105,false);p.hasModel=false;TS_ASSERT_EQUALS(pickupGlintVariant(p,progress),-1);
 }
 void testGlintPulseHasDarkIntervalWrapAndBoundedStep() {
  using namespace Reevengi::HD;TS_ASSERT_EQUALS(pickupGlintStrength(0),1);TS_ASSERT_EQUALS(pickupGlintStrength(1000),0);
  TS_ASSERT(pickupGlintStrength(350)>.8f);TS_ASSERT_EQUALS(pickupGlintStrength(350),pickupGlintStrength(3350));
  PickupGlints g;g.timeMs=2950;g.advance(5000);TS_ASSERT_EQUALS(g.timeMs,50U);
 }
 void testGlintAdditiveBlendOcclusionAndDepthConservationAtBothScales() {
  using namespace Reevengi::HD;PickupGlints g;g.timeMs=350;g.texture.width=g.texture.height=2;g.texture.pixels.resize(4);for(auto &p:g.texture.pixels)p=0xffffffff;
  g.glow.push_back(Common::Rect(0,0,2,2));g.streak=g.glow;PickupGlintLayer layer;layer.width=layer.height=12;layer.scale=1;layer.alpha=.5f;g.profiles[1].layers.push_back(layer);g.profiles[1].activeFrames=30;
  for(uint scale:{1U,2U}){Graphics::Surface image;image.create(32*scale,24*scale,Graphics::PixelFormat::createFormatRGBA32());const uint32 bg=image.format.RGBToColor(16,32,48);image.fillRect(image.getRect(),bg);
   Common::Array<float> depth;depth.resize(image.w*image.h);for(auto &z:depth)z=1;const ProjectedPoint center={16.f*scale,12.f*scale,200};
   TS_ASSERT(drawPickupGlint(image,depth,center,scale,.5f,g,1)>0);byte r,green,b;image.format.colorToRGB(READ_UINT32(image.getBasePtr(16*scale,12*scale)),r,green,b);TS_ASSERT(r>16 && green>32 && b>48);
   for(auto z:depth)TS_ASSERT_EQUALS(z,1.f);
   image.fillRect(image.getRect(),bg);for(auto &z:depth)z=.4f;TS_ASSERT_EQUALS(drawPickupGlint(image,depth,center,scale,.5f,g,1),0U);TS_ASSERT_EQUALS(READ_UINT32(image.getBasePtr(16*scale,12*scale)),bg);
   for(auto &z:depth)z=1;g.timeMs=1000;TS_ASSERT_EQUALS(drawPickupGlint(image,depth,center,scale,.5f,g,1),0U);g.timeMs=350;image.free();
  }
 }
};
