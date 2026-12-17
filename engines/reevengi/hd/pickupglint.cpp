/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/pickupglint.h"
#include "engines/reevengi/hd/texture.h"
#include "engines/reevengi/hd/gameplay.h"
#include "common/endian.h"
#include "common/file.h"
#include "common/fs.h"
#include <cmath>
namespace Reevengi { namespace HD {
bool decodePickupGlintFrames(const Common::Array<byte> &data,uint width,uint height,
 Common::Array<Common::Rect> &ordinary,Common::Array<Common::Rect> &arrow,Common::String &error) {
 const auto fail=[&](){error="Invalid common pickup EAN banks";return false;};
 if(data.size()<16 || memcmp(data.data(),"EAN\0",4) || READ_LE_UINT32(data.data()+4)!=0x20120224 || READ_LE_UINT32(data.data()+8)!=data.size()-16)return fail();
 const uint banks=READ_LE_UINT32(data.data()+12);
 if(banks<6 || banks>64 || 16+banks*32>data.size())return fail();
 Common::Array<Common::Rect> sequences[2];
 // a9e1c0 ->bc4070 selects the bank from type+52, not type+0.
 // Both installed pickup effects use bank0 (glow) and5 (streak).
 for(uint kind=0;kind<2;++kind) {
  const byte *bank=data.data()+16+(kind ? 5 : 0)*32;
  const uint offset=READ_LE_UINT32(bank),count=READ_LE_UINT32(bank+4);
  if(!count || count>256 || offset<banks*32 || offset>data.size()-16 || count>(data.size()-16-offset)/24)return fail();
  for(uint f=0;f<count;++f) {
   const byte *cell=data.data()+16+offset+f*24;
   const uint x=READ_LE_UINT16(cell),y=READ_LE_UINT16(cell+2),w=READ_LE_UINT16(cell+4),h=READ_LE_UINT16(cell+6);
   if(!w || !h || x+w>width || y+h>height)return fail();
   sequences[kind].push_back(Common::Rect(x,y,x+w,y+h));
  }
 }
 ordinary=sequences[0];arrow=sequences[1];error.clear();return true;
}
bool decodePickupGlintProfile(const Common::Array<byte> &data,PickupGlintProfile &profile,Common::String &error) {
 const auto fail=[&](){error="Unsupported original pickup EFL profile";return false;};
 if(data.size()<96 || memcmp(data.data(),"EFL\0",4) || READ_LE_UINT32(data.data()+4)!=0x20120306 || READ_LE_UINT32(data.data()+8)!=data.size()-48 || READ_LE_FLOAT32(data.data()+12)!=30 || READ_LE_UINT16(data.data()+16)!=3)return fail();
 PickupGlintProfile next;
 for(uint i=0;i<3;++i){
  const byte *row=data.data()+48+i*16;
  const uint type=READ_LE_UINT32(row+4),extra=READ_LE_UINT32(row+8),group=48+(READ_LE_UINT32(row+12)>>8);
  const uint at=48+(type>>8),aux=48+(extra>>8);
  if((type&255) || ((extra&255)!=17 && (extra&255)!=18) || at>data.size() || data.size()-at<0x1a0 || aux>data.size() || data.size()-aux<16 || group>data.size() || data.size()-group<0x30)return fail();
  const byte *p=data.data()+at;
  if(READ_LE_UINT32(data.data()+group+0x10)!=0x20400400)return fail();
  const float groupScale=READ_LE_FLOAT32(data.data()+group+0x18);
  if(!(groupScale>0 && groupScale<=4))return fail();
  if(!i)next.groupScale=groupScale;else if(groupScale!=next.groupScale)return fail();
  PickupGlintLayer layer;layer.bank=p[0x52];layer.firstFrame=READ_LE_UINT16(p+0x54);
  if((layer.bank!=0 && layer.bank!=5) || p[0x53] || READ_LE_UINT16(p+0x56) || READ_LE_FLOAT32(p+0x58)!=0)return fail();
  // Static type0 point sprites: logical dimensions, initial scale, linear
  // scale step, packed opacity, and a sampled rotation (no rotation velocity).
  layer.width=READ_LE_UINT32(p+0x60);layer.height=READ_LE_UINT32(p+0x64);
  layer.scale=READ_LE_FLOAT32(p+0x28);layer.randomScale=READ_LE_FLOAT32(p+0x2c);layer.scaleStep=READ_LE_FLOAT32(p+0x30);
  layer.alpha=p[0x4b]/255.f;layer.angle=READ_LE_FLOAT32(p+0x170);layer.randomAngle=READ_LE_FLOAT32(p+0x174);
  if(!(layer.width>0 && layer.width<=1024 && layer.height>0 && layer.height<=1024 && layer.scale>0 && layer.scale<=4 && layer.randomScale>=0 && layer.randomScale<=4 && layer.scaleStep>=-1 && layer.scaleStep<=0 && fabsf(layer.angle)<=7 && fabsf(layer.randomAngle)<=7))return fail();
  const uint life=MAX(READ_LE_UINT32(data.data()+aux+4),READ_LE_UINT32(data.data()+aux+8));
  if(!life || life>300 || (i && life!=next.activeFrames))return fail();next.activeFrames=life;
  next.layers.push_back(layer);
 }
 const uint rest=48+READ_LE_UINT32(data.data()+32);
 if(rest>data.size() || data.size()-rest<0x58)return fail();
 next.restFrames=READ_LE_UINT16(data.data()+rest+0x54);
 if(next.activeFrames!=30 || next.restFrames!=60 || READ_LE_UINT16(data.data()+rest+0x56)!=60)return fail();
 profile=next;error.clear();return true;
}
bool loadPickupGlints(const Common::Path &game,PickupGlints &glints,Common::String &error) {
 if(!glints.texture.pixels.empty())return true;
 Common::File file;ArcIndex arc;Common::Array<byte> tex,ean,efl[2];
 if(!file.open(Common::FSNode(game.join("nativePC/arc/effectcommon.arc"))) || !arc.load(file,error))return false;
 for(uint i=0;i<arc.entries().size();++i) {
  const auto &entry=arc.entries()[i];
  if(entry.path=="effect\\tex\\cm\\t_cm00_00_BM" && entry.type==0x241f5deb) { if(!arc.readEntry(file,i,tex,error))return false; }
  if(entry.path=="effect\\tex\\cm\\t_cm00_00" && entry.type==0x4e397417) { if(!arc.readEntry(file,i,ean,error))return false; }
  for(uint variant=0;variant<2;++variant)if(entry.path==Common::String::format("effect\\efl\\cm\\l_cm00_it00_000%u",variant) && entry.type==0x6d5ae854)if(!arc.readEntry(file,i,efl[variant],error))return false;
 }
 PickupGlints next;Graphics::Surface image;
 if(tex.empty() || ean.empty()){error="Original pickup sparkle atlas is missing";return false;}
 if(!decodeTexture(tex,image,error))return false;
 if(image.w>2048 || image.h>2048 || !decodePickupGlintFrames(ean,image.w,image.h,next.glow,next.streak,error)){image.free();return false;}
 for(uint i=0;i<2;++i)if(!decodePickupGlintProfile(efl[i],next.profiles[i],error)){image.free();return false;}
 next.texture.width=image.w;next.texture.height=image.h;next.texture.pixels.resize(image.w*image.h);
 for(int y=0;y<image.h;++y)for(int x=0;x<image.w;++x){byte a,r,g,b;image.format.colorToARGB(READ_UINT32(image.getBasePtr(x,y)),a,r,g,b);next.texture.pixels[y*image.w+x]=(uint32(a)<<24)|(uint32(r)<<16)|(uint32(g)<<8)|b;}
 image.free();glints=next;error.clear();return true;
}
int pickupGlintVariant(const RoomPickup &pickup,const ProgressState &progress) {
 if(!pickup.hasModel || !(pickup.sourceFlags&8) || !pickupAvailable(pickup,progress))return -1;
 return (pickup.sourceFlags&0x100) ? 1 : 0;
}
float pickupGlintStrength(uint32 timeMs) {
 return timeMs%3000<1000 ? 1.f : 0.f;
}
uint drawPickupGlint(Graphics::Surface &image,const Common::Array<float> &depth,
 const ProjectedPoint &center,float pixelsPerUnit,float nearDepth,const PickupGlints &glints,int variant,uint phase) {
 if(variant<0 || variant>1 || image.format.bytesPerPixel!=4 || depth.size()!=uint(image.w*image.h) ||
    !std::isfinite(pixelsPerUnit) || !std::isfinite(center.x) || !std::isfinite(center.y) || !std::isfinite(nearDepth) || pixelsPerUnit<=0 || pixelsPerUnit>image.w)return 0;
 const auto &profile=glints.profiles[variant];
 if(profile.layers.empty() || !profile.activeFrames || !glints.texture.width || !glints.texture.height || uint64(glints.texture.width)*glints.texture.height!=glints.texture.pixels.size())return 0;
 const float frame=(glints.timeMs%3000)*.03f;if(frame>=profile.activeFrames)return 0;
 uint drawn=0;
 for(uint layerIndex=0;layerIndex<profile.layers.size();++layerIndex){
  const auto &layer=profile.layers[layerIndex];const auto &frames=layer.bank==5 ? glints.streak : glints.glow;
  if(layer.firstFrame>=frames.size())continue;const auto &cell=frames[layer.firstFrame];
  if(cell.left<0 || cell.top<0 || cell.width()<=0 || cell.height()<=0 || cell.right>int(glints.texture.width) || cell.bottom>int(glints.texture.height))continue;
  // Visual-only sample, independent of the campaign RNG. Full original
  // emitter random sequencing and material/gamma execution remain separate.
  const uint sample=(phase*1664525U+layerIndex*1013904223U+12345U)&65535;
  const float random=sample/65536.f;
  const float size=MAX(0.f,layer.scale+layer.randomScale*random+layer.scaleStep*frame)*profile.groupScale;
  const float width=layer.width*size*pixelsPerUnit,height=layer.height*size*pixelsPerUnit;
  if(width<.1f || height<.1f || width>image.w*2 || height>image.h*2)continue;
  const float angle=layer.angle+layer.randomAngle*random,c=cosf(angle),s=sinf(angle);
  const float half=(fabsf(width*c)+fabsf(height*s))*.5f,halfY=(fabsf(width*s)+fabsf(height*c))*.5f;
  const int left=MAX(0,int(floorf(center.x-half))),right=MIN<int>(image.w,int(ceilf(center.x+half))),top=MAX(0,int(floorf(center.y-halfY))),bottom=MIN<int>(image.h,int(ceilf(center.y+halfY)));
  for(int y=top;y<bottom;++y)for(int x=left;x<right;++x){
   if(nearDepth>depth[y*image.w+x]+.000001f)continue;
   const float dx=x+.5f-center.x,dy=y+.5f-center.y;
   const float u=(dx*c+dy*s)/width+.5f,v=(-dx*s+dy*c)/height+.5f;if(u<0 || u>=1 || v<0 || v>=1)continue;
   const float tx=CLIP(cell.left+u*cell.width(),cell.left+.5f,cell.right-.5f),ty=CLIP(cell.top+v*cell.height(),cell.top+.5f,cell.bottom-.5f);
   const uint32 pixel=sampleSceneTexture(glints.texture,tx/glints.texture.width,ty/glints.texture.height,true);
   const float alpha=(pixel>>24)/255.f*layer.alpha;if(alpha<=0)continue;
   byte r,g,b;image.format.colorToRGB(READ_UINT32(image.getBasePtr(x,y)),r,g,b);
   const uint32 color=image.format.RGBToColor(MIN<uint>(255,r+uint(((pixel>>16)&255)*alpha)),MIN<uint>(255,g+uint(((pixel>>8)&255)*alpha)),MIN<uint>(255,b+uint((pixel&255)*alpha)));
   if(color!=READ_UINT32(image.getBasePtr(x,y)))++drawn;WRITE_UINT32(image.getBasePtr(x,y),color);
  }
 }
 return drawn;
}
} }
