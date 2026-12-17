/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/forestweather.h"
#include "engines/reevengi/hd/texture.h"
#include "common/endian.h"
#include "common/debug.h"
namespace Reevengi { namespace HD { namespace {
bool resource(Common::SeekableReadStream &f,const ArcIndex &a,const Common::String &name,uint type,Common::Array<byte> &b,Common::String &e){
 for(uint i=0;i<a.entries().size();++i)if(a.entries()[i].path==name && a.entries()[i].type==type)return a.readEntry(f,i,b,e);
 e="Original forest effect missing: "+name;return false;
}
Math::Vector3d rotate(const Math::Vector4d&q,const Math::Vector3d&v){const Math::Vector3d u(q.x(),q.y(),q.z());return v+Math::Vector3d::crossProduct(u,Math::Vector3d::crossProduct(u,v)+v*q.w())*2;}
uint32 hash(uint32 x){x^=x>>16;x*=0x7feb352d;x^=x>>15;x*=0x846ca68b;return x^(x>>16);}
void blend(Graphics::Surface &image,int x,int y,uint alpha){
 byte r,g,b;image.format.colorToRGB(READ_UINT32(image.getBasePtr(x,y)),r,g,b);
 WRITE_UINT32(image.getBasePtr(x,y),image.format.RGBToColor((r*(255-alpha)+145*alpha)/255,(g*(255-alpha)+165*alpha)/255,(b*(255-alpha)+180*alpha)/255));
}
} // namespace
bool loadForestWeather(Common::SeekableReadStream &file,const ArcIndex &arc,ForestWeather &out,Common::String &error){
 ForestWeather next;Common::Array<Common::String> names;Common::Array<byte> bytes;
 for(uint cut=0;cut<15;++cut){
  const auto name=Common::String::format("effect\\efl\\st\\r311\\l_st_r311_c%02u_p00",cut);
  if(!resource(file,arc,name,0x6d5ae854,bytes,error))return false;
  error="Malformed bounded r311 water effect";
  if(bytes.size()<64 || memcmp(bytes.data(),"EFL\0",4) || READ_LE_UINT32(bytes.data()+4)!=0x20120306 || READ_LE_UINT32(bytes.data()+8)!=bytes.size()-48)return false;
  const uint count=READ_LE_UINT16(bytes.data()+16),groups=READ_LE_UINT16(bytes.data()+18);
  if(!count || count>32 || !groups || groups>32 || 48+count*16+groups*4>bytes.size())return false;
  for(uint i=0;i<count;++i){
   const byte *record=bytes.data()+48+i*16;const uint packed=READ_LE_UINT32(record+4),type=packed&255,group=READ_LE_UINT32(record)&255,offset=48+(packed>>8);
   if(type!=2 && type!=5)continue; // Fog/bugs/ribbons require their own EFL executors.
   if(group>=groups || offset>bytes.size()-(type==2 ? 0x1f0:320))return false;
   const uint go=48+READ_LE_UINT32(bytes.data()+48+count*16+group*4);if(go>bytes.size()-112)return false;
   const byte *p=bytes.data()+offset,*g=bytes.data()+go;
   const Math::Vector3d position(READ_LE_FLOAT32(g+0x20),READ_LE_FLOAT32(g+0x24),READ_LE_FLOAT32(g+0x28));
   const Math::Vector4d rotation(READ_LE_FLOAT32(g+0x30),READ_LE_FLOAT32(g+0x34),READ_LE_FLOAT32(g+0x38),READ_LE_FLOAT32(g+0x3c));
   if(!(position.length()<10000))return false;
   if(type==5){
    if((cut!=4 && cut!=14) || !memchr(p+0x50,0,128))return false;
    auto &flow=next.flows[cut==14];flow.position=position;flow.rotation=rotation;
    const Common::String path((const char*)p+0x50);
    Common::Array<byte> modelBytes;flow.model.resource=path;
    // Original type5 effect geometry is rigid and has no actor skeleton.
    if(!resource(file,arc,path,0x58a15856,modelBytes,error) || !decodePlayerMesh(modelBytes,flow.model.mesh,error) || !loadModelMaterials(file,arc,path,flow.model.mesh.materialNames,flow.model.materials,flow.model.textures,error))return false;
    flow.pose=flow.model.mesh.vertices;flow.normals=flow.model.mesh.normals;
    for(auto &v:flow.pose)v=rotate(rotation,v);for(auto &v:flow.normals)v=rotate(rotation,v);
    // Each authored model owns the thirty consecutive waterfall textures.
    for(uint frame=0;frame<30;++frame){const auto texture=Common::String::format("effect\\mod\\st\\m_r311%02u_00\\r311%02u_%s%03u_BM",cut,cut,cut==14 ? "rgb_":"",frame);
     int textureIndex=-1;for(const auto &material:flow.model.materials)if(material.texturePath==texture){textureIndex=material.texture;break;}
     if(textureIndex<0 || uint(textureIndex)>=flow.model.textures.size()){error="Original waterfall frame lacks its material binding: "+texture;return false;}
     flow.frames.push_back(textureIndex);
    }
    for(auto &m:flow.model.materials){m.sourceAlphaBlend=true;m.sourceAlphaDepth=kSourceAlphaDepthNoWrite;}
    debug("HD forest flow cut%u: %u vertices/%u triangles/%u materials/%u frames",cut,flow.pose.size(),flow.model.mesh.triangles.size(),flow.model.materials.size(),flow.frames.size());
    continue;
   }
   if(!memchr(p+0x130,0,64))return false;const Common::String texture((const char*)p+0x130);
   uint index=0;while(index<names.size() && names[index]!=texture)++index;
   if(index==names.size()){RoomEffectAtlas a;if(!loadRoomEffectAtlas(file,arc,texture,a,error))return false;names.push_back(texture);next.atlases.push_back(a);}
   RoomEffectSprite layer;layer.position=position;layer.rotation=rotation;layer.type=type;layer.atlas=index;
   layer.bank=p[0x52];layer.first=READ_LE_UINT16(p+0x54);layer.randomFrames=READ_LE_UINT16(p+0x56);layer.speed=READ_LE_FLOAT32(p+0x58);
   layer.scale=READ_LE_FLOAT32(p+0x28);layer.color=(uint32(p[0x4b])<<24)|(uint32(p[0x48])<<16)|(uint32(p[0x49])<<8)|p[0x4a];
   layer.width=READ_LE_FLOAT32(p+0x1c0)*2;layer.height=READ_LE_FLOAT32(p+0x1c8)*2;const uint flags=READ_LE_UINT32(p+0x1a0);layer.plane=flags&7;layer.billboard=(flags&0x100000)!=0;layer.opacity=READ_LE_FLOAT32(p+0x1a4);
   if(layer.bank>=next.atlases[index].banks.size() || layer.first>=next.atlases[index].banks[layer.bank].size() || !(layer.scale>=0 && layer.scale<=4 && layer.speed>=0 && layer.speed<=8 && layer.width>0 && layer.width<=2000 && layer.height>0 && layer.height<=2000 && layer.opacity>=0 && layer.opacity<=1))return false;
   next.splashes[cut].push_back(layer);
  }
 }
 out=next;error.clear();return true;
}
void drawForestWeather(const ForestWeather &weather,uint cut,float frame,const RoomCamera &camera,Graphics::Surface &image,const RoomProjection &projection,Common::Array<float> &depth,uint parts){
 if(cut>=17 || !(frame>=0) || depth.size()!=uint(image.w*image.h))return;
 if((parts&1) && (cut==4 || cut==14)){const auto &flow=weather.flows[cut==14];auto materials=flow.model.materials;
  if(!flow.frames.empty()){for(auto &m:materials)m.texture=flow.frames[uint(frame)%flow.frames.size()];
   drawPlayer(image,flow.model.mesh,projection,flow.position,0,depth,&materials,&flow.model.textures,&flow.pose,nullptr,&flow.normals);}
 }
 if((parts&2) && cut<15)for(uint i=0;i<weather.splashes[cut].size();++i){const auto &layer=weather.splashes[cut][i];
  // Original atlas speed and per-emitter frame staggering; no gameplay RNG.
  drawRoomEffectSprite(layer,weather.atlases[layer.atlas],layer.width*layer.scale,layer.height*layer.scale,frame+i*3,layer.opacity,image,projection,depth);
 }
 // A bounded native rainfall layer complements the original runoff assets.
 // World-space drops depth-test against scenery and actors, never write depth,
 // and use deterministic hashes rather than consume the campaign RNG.
 if(!(parts&4))return;
 const Math::Vector3d center(camera.target[0],camera.target[1],camera.target[2]);
 for(uint i=0;i<160;++i){const uint32 h=hash(i+811);const float cycle=fmodf(frame*(9+(h&3))+(h>>16)%600,600);
  Math::Vector3d point=center+Math::Vector3d(int(h%1000)-500,450-cycle,int((h>>8)%1000)-500);
  ProjectedPoint a,b;if(!projection.project(point,a) || !projection.project(point+Math::Vector3d(-2,-22,0),b))continue;
  const float length=MAX(fabsf(b.x-a.x),fabsf(b.y-a.y));if(length<1 || length>90)continue;
  const uint samples=uint(length)+1;for(uint j=0;j<samples;++j){const float t=float(j)/samples;const int x=int(a.x+(b.x-a.x)*t),y=int(a.y+(b.y-a.y)*t);
   if(x<0 || y<0 || x>=image.w || y>=image.h)continue;
   const float z=1/(1/a.z+(1/b.z-1/a.z)*t);if(projection.depth(z)>depth[y*image.w+x])continue;
   blend(image,x,y,32+uint(38*sinf(float(M_PI)*t)));
  }
 }
}
} }
