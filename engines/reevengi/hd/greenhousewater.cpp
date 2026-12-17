/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/greenhouse.h"
#include "engines/reevengi/hd/texture.h"
#include "common/endian.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
bool readWater(Common::SeekableReadStream &file,const ArcIndex &arc,const Common::String &name,uint type,Common::Array<byte> &data,Common::String &error){
 for(uint i=0;i<arc.entries().size();++i)if(arc.entries()[i].path==name && arc.entries()[i].type==type)return arc.readEntry(file,i,data,error);
 error="Original greenhouse effect resource absent: "+name;return false;
}
bool atlas(Common::SeekableReadStream &file,const ArcIndex &arc,const Common::String &name,GreenhouseWaterAtlas &out,Common::String &error){
 Common::Array<byte> data;Graphics::Surface image;
 if(!readWater(file,arc,name+"_BM",0x241f5deb,data,error) || !decodeTexture(data,image,error))return false;
 GreenhouseWaterAtlas next;next.texture.width=image.w;next.texture.height=image.h;next.texture.pixels.resize(image.w*image.h);
 for(int y=0;y<image.h;++y)for(int x=0;x<image.w;++x){byte a,r,g,b;image.format.colorToARGB(READ_UINT32(image.getBasePtr(x,y)),a,r,g,b);next.texture.pixels[y*image.w+x]=(uint32(a)<<24)|(uint32(r)<<16)|(uint32(g)<<8)|b;}image.free();
 if(!readWater(file,arc,name,0x4e397417,data,error))return false;
 error="Malformed original greenhouse EAN";
 if(data.size()<48 || memcmp(data.data(),"EAN\0",4) || READ_LE_UINT32(data.data()+4)!=0x20120224 || READ_LE_UINT32(data.data()+8)!=data.size()-16)return false;
 const uint banks=READ_LE_UINT32(data.data()+12);if(!banks || banks>16 || 16+banks*32>data.size())return false;
 for(uint bank=0;bank<banks;++bank){const byte *p=data.data()+16+bank*32;const uint offset=READ_LE_UINT32(p),count=READ_LE_UINT16(p+4);
  if(!count || count>512 || offset<banks*32 || offset>data.size()-16 || count>(data.size()-16-offset)/24)return false;
  Common::Array<Common::Rect> cells;for(uint i=0;i<count;++i){p=data.data()+16+offset+i*24;const uint x=READ_LE_UINT16(p),y=READ_LE_UINT16(p+2),w=READ_LE_UINT16(p+4),h=READ_LE_UINT16(p+6);if(!w || !h || x+w>next.texture.width || y+h>next.texture.height)return false;cells.push_back(Common::Rect(x,y,x+w,y+h));}next.banks.push_back(cells);
 }
 out=next;error.clear();return true;
}
Math::Vector3d rotated(const Math::Vector4d &q,const Math::Vector3d &v){const Math::Vector3d u(q.x(),q.y(),q.z());return v+Math::Vector3d::crossProduct(u,Math::Vector3d::crossProduct(u,v)+v*q.w())*2;}
void quad(const GreenhouseWaterLayer &layer,const GreenhouseWaterAtlas &atlas,const Math::Vector3d &center,float width,float height,float age,float opacity,
 Graphics::Surface &image,const RoomProjection &projection,const Common::Array<float> &depth){
 if(layer.bank>=atlas.banks.size() || atlas.banks[layer.bank].empty() || !(width>0 && height>0 && width<2000 && height<2000))return;
 const auto &cells=atlas.banks[layer.bank];const auto &cell=cells[(layer.first+uint(age*layer.speed))%cells.size()];ProjectedPoint p[4];
 for(uint i=0;i<4;++i){const float x=(i&1 ? .5f:-.5f)*width,y=(i&2 ? -.5f:.5f)*height;
  const auto offset=rotated(layer.rotation,layer.plane==2 ? Math::Vector3d(x,0,y):Math::Vector3d(x,y,0));
  if(layer.billboard ? !projection.projectBillboard(center,offset,p[i]):!projection.project(center+offset,p[i]))return;
 }
 float left=p[0].x,right=left,top=p[0].y,bottom=top;for(uint i=1;i<4;++i){left=MIN(left,p[i].x);right=MAX(right,p[i].x);top=MIN(top,p[i].y);bottom=MAX(bottom,p[i].y);}
 const auto edge=[](const ProjectedPoint&a,const ProjectedPoint&b,float x,float y){return (x-a.x)*(b.y-a.y)-(y-a.y)*(b.x-a.x);};const uint tris[2][3]={{0,1,2},{2,1,3}};
 for(int y=MAX(0,int(floorf(top)));y<MIN<int>(image.h,ceilf(bottom));++y)for(int x=MAX(0,int(floorf(left)));x<MIN<int>(image.w,ceilf(right));++x)for(const auto &t:tris){
  const float area=edge(p[t[0]],p[t[1]],p[t[2]].x,p[t[2]].y);if(fabsf(area)<.00001f)continue;
  const float a=edge(p[t[1]],p[t[2]],x+.5f,y+.5f)/area,b=edge(p[t[2]],p[t[0]],x+.5f,y+.5f)/area,c=1-a-b;
  if(a<-.000001f || b<-.000001f || c<-.000001f)continue;const float q=a/p[t[0]].z+b/p[t[1]].z+c/p[t[2]].z;
  if(!(q>0) || projection.depth(1/q)>depth[y*image.w+x])break;
  const float u=(a*(t[0]&1)/p[t[0]].z+b*(t[1]&1)/p[t[1]].z+c*(t[2]&1)/p[t[2]].z)/q,v=(a*(t[0]>>1)/p[t[0]].z+b*(t[1]>>1)/p[t[1]].z+c*(t[2]>>1)/p[t[2]].z)/q;
  const float tx=CLIP(cell.left+u*cell.width(),cell.left+.5f,cell.right-.5f),ty=CLIP(cell.top+v*cell.height(),cell.top+.5f,cell.bottom-.5f);
  const uint32 pixel=sampleSceneTexture(atlas.texture,tx/atlas.texture.width,ty/atlas.texture.height,true);
  const uint alpha=uint(CLIP(opacity,0.f,1.f)*(pixel>>24)*(layer.color>>24)/255);if(!alpha)break;
  byte old[3];uint color[3];image.format.colorToRGB(READ_UINT32(image.getBasePtr(x,y)),old[0],old[1],old[2]);
  for(uint ch=0;ch<3;++ch){const uint shift=16-ch*8,value=((pixel>>shift)&255)*((layer.color>>shift)&255)/255;color[ch]=(old[ch]*(255-alpha)+value*alpha+127)/255;}
  WRITE_UINT32(image.getBasePtr(x,y),image.format.RGBToColor(color[0],color[1],color[2]));break;
 }
}
} // namespace
bool loadRoomEffectAtlas(Common::SeekableReadStream &file,const ArcIndex &arc,const Common::String &name,RoomEffectAtlas &out,Common::String &error){return atlas(file,arc,name,out,error);}
void drawRoomEffectSprite(const RoomEffectSprite &layer,const RoomEffectAtlas &a,float width,float height,float frame,float opacity,Graphics::Surface &image,const RoomProjection &projection,const Common::Array<float> &depth){
 quad(layer,a,layer.position,width,height,frame,opacity,image,projection,depth);
}
bool loadGreenhouseWater(Common::SeekableReadStream &file,const ArcIndex &arc,GreenhouseWater &water,Common::String &error){
 GreenhouseWater next;Common::Array<Common::String> names;Common::Array<byte> data;
 for(uint mode=0;mode<4;++mode){
  if(!readWater(file,arc,Common::String::format("effect\\efl\\gm\\l_gm10c_%02u",mode),0x6d5ae854,data,error))return false;
  error="Unsupported original greenhouse water EFL";
  if(data.size()<64 || memcmp(data.data(),"EFL\0",4) || READ_LE_UINT32(data.data()+4)!=0x20120306 || READ_LE_UINT32(data.data()+8)!=data.size()-48)return false;
  const uint count=READ_LE_UINT16(data.data()+16),groups=READ_LE_UINT16(data.data()+18);if(count!=(mode<2 ? 13U:6U) || groups!=(mode<2 ? 7U:5U))return false;
  for(uint i=0;i<count;++i){const byte *r=data.data()+48+16*i;const uint packed=READ_LE_UINT32(r+4),type=packed&255,offset=48+(packed>>8),group=READ_LE_UINT32(r)&255;
   if(type==6)continue; // Original splash ribbons require the general EFL executor.
   if((type!=1 && type!=2) || group>=groups || offset>data.size()-0x1f0)return false;
   const uint gpos=48+READ_LE_UINT32(data.data()+48+count*16+group*4);if(gpos>data.size()-112)return false;
   const byte *p=data.data()+offset,*g=data.data()+gpos;GreenhouseWaterLayer layer;layer.type=type;
   layer.position=Math::Vector3d(READ_LE_FLOAT32(g+0x20),READ_LE_FLOAT32(g+0x24),READ_LE_FLOAT32(g+0x28));layer.rotation=Math::Vector4d(READ_LE_FLOAT32(g+0x30),READ_LE_FLOAT32(g+0x34),READ_LE_FLOAT32(g+0x38),READ_LE_FLOAT32(g+0x3c));
   if(!(layer.position.length()<1000) || READ_LE_UINT32(g+0x2c)!=0xffffffff)return false;
   if(!memchr(p+0x130,0,64))return false;const Common::String name((const char*)p+0x130);
   uint index=0;while(index<names.size() && names[index]!=name)++index;
   if(index==names.size()){GreenhouseWaterAtlas a;if(!atlas(file,arc,name,a,error))return false;names.push_back(name);next.atlases.push_back(a);}layer.atlas=index;
   layer.bank=p[0x52];layer.first=READ_LE_UINT16(p+0x54);layer.randomFrames=READ_LE_UINT16(p+0x56);layer.speed=READ_LE_FLOAT32(p+0x58);layer.scale=READ_LE_FLOAT32(p+0x28);layer.growth=READ_LE_FLOAT32(p+0x30);
   layer.color=(uint32(p[0x4b])<<24)|(uint32(p[0x48])<<16)|(uint32(p[0x49])<<8)|p[0x4a];
   if(type==2){layer.width=READ_LE_FLOAT32(p+0x1c0)*2;layer.height=READ_LE_FLOAT32(p+0x1c8)*2;const uint flags=READ_LE_UINT32(p+0x1a0);layer.plane=flags&7;layer.billboard=(flags&0x100000)!=0;layer.opacity=READ_LE_FLOAT32(p+0x1a4);}
   else{layer.width=READ_LE_FLOAT32(p+0x1e8);layer.height=READ_LE_FLOAT32(p+0x1ec);layer.plane=4;layer.billboard=true;}
   if(layer.bank>=next.atlases[index].banks.size() || layer.first>=next.atlases[index].banks[layer.bank].size() || !(layer.scale>=0 && layer.scale<=16 && layer.speed>=0 && layer.speed<=16 && layer.growth>=0 && layer.growth<=1 && layer.width>0 && layer.height>0 && layer.opacity>=0 && layer.opacity<=1))return false;
   next.layers[mode].push_back(layer);
  }
 }
 water=next;error.clear();return true;
}
void drawGreenhouseWater(const GreenhouseWater &water,uint mode,float frame,Graphics::Surface &image,const RoomProjection &projection,const Common::Array<float> &depth){
 if(mode>3 || !(frame>=0 && frame<100000) || depth.size()!=uint(image.w*image.h) || image.format.bytesPerPixel!=4)return;
 // Bounded room presentation of the original stream/sprite profiles. Full
 // particle emission curves and type6 ribbon geometry remain separate work.
 for(uint i=0;i<water.layers[mode].size();++i){const auto &layer=water.layers[mode][i];if(layer.atlas>=water.atlases.size())continue;const auto &a=water.atlases[layer.atlas];
  if(layer.type==1){for(uint n=0;n<24;++n){const float age=fmodf(frame+n*50.f/24,50),speed=2.5f+(n%6);auto center=layer.position;center.y()-=age*speed;if(center.y()<10)continue;center.x()+=sinf(n*2.39996f)*2;center.z()+=cosf(n*2.39996f)*2;quad(layer,a,center,layer.width*layer.scale*.35f,layer.height*layer.scale,age,layer.opacity,image,projection,depth);}}
  else{const float age=fmodf(frame+i*3,20),scale=layer.scale+age*layer.growth;quad(layer,a,layer.position,layer.width*scale,layer.height*scale,frame,layer.opacity,image,projection,depth);}
 }
}
} }
