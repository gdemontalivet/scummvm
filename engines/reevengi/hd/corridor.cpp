/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/corridor.h"
#include "engines/reevengi/hd/collision.h"
#include "engines/reevengi/hd/texture.h"
#include "common/endian.h"
#include "common/crc.h"
namespace Reevengi { namespace HD {
static uint cabinetSymbol(const char *name){const Common::CRC32 crc;return (crc.crcFast((const byte*)name,strlen(name))^0xffffffffU)&0xfffff;}
static uint cabinetTexture(Graphics::Surface &surface,Common::Array<SceneTexture> &textures,uint format){
 SceneTexture texture;texture.width=surface.w;texture.height=surface.h;texture.format=format;texture.pixels.resize(surface.w*surface.h);
 for(uint y=0;y<texture.height;++y)for(uint x=0;x<texture.width;++x){byte a,r,g,b;surface.format.colorToARGB(READ_UINT32(surface.getBasePtr(x,y)),a,r,g,b);texture.pixels[y*texture.width+x]=(uint32(a)<<24)|(uint32(r)<<16)|(uint32(g)<<8)|b;}
 surface.free();const uint index=textures.size();textures.push_back(texture);return index;
}
static bool cabinetSurfaceMaps(Common::SeekableReadStream &file,const ArcIndex &archive,SceneActorModel &model,Common::String &error){
 Common::Array<Common::String> paths;Common::Array<int> indices;
 for(auto &material:model.materials){
  Common::String mask,environment;bool specular=false;
  for(const auto &r:material.definition.resources){
   if(r.kind()==0 && (r.symbolID>>12)==cabinetSymbol("FSpecular"))specular=(r.value>>12)==cabinetSymbol("FSpecularMap");
   if(r.kind()==3 && (r.symbolID>>12)==cabinetSymbol("tSpecularMap"))mask=r.texturePath;
   if(r.kind()==3 && (r.symbolID>>12)==cabinetSymbol("tEnvMap"))environment=r.texturePath;
  }
  if(!specular)continue;
  material.specularStrength=.8f;material.glossPower=80;
  for(uint kind=0;kind<2;++kind){const auto &path=kind ? environment:mask;if(path.empty())continue;int index=-1;
   for(uint i=0;i<paths.size();++i)if(paths[i]==path)index=indices[i];
   if(index<0){
    Common::Array<byte> bytes;bool found=false;for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path==path && archive.entries()[i].type==0x241f5deb){if(!archive.readEntry(file,i,bytes,error))return false;found=true;break;}
    if(!found){error="Cabinet surface texture is absent: "+path;return false;}
    index=model.textures.size();
    if(!kind){Graphics::Surface surface;if(!decodeTexture(bytes,surface,error))return false;cabinetTexture(surface,model.textures,(READ_LE_UINT32(bytes.data()+12)>>8)&255);}
    else{
     // Original TEX cube: 27 SH floats, then six face-major mip tables.
     if(bytes.size()<124 || bytes[4]!=157 || (bytes[7]>>4)!=6 || (READ_LE_UINT32(bytes.data()+12)&255)!=6){error="Invalid original cabinet reflection cube";return false;}
     const uint dimensions=READ_LE_UINT32(bytes.data()+8),mips=dimensions&63,layout=READ_LE_UINT32(bytes.data()+12);
     if(!mips || mips>14 || 124+6*mips*4>bytes.size() || ((layout>>8)&255)!=20){error="Unsupported cabinet reflection cube layout";return false;}
     const uint mip=MIN(2U,mips-1),width=MAX(1U,((dimensions>>6)&8191)>>mip),height=MAX(1U,(dimensions>>19)>>mip);
     const uint size=((width+3)/4)*((height+3)/4)*8;
     for(uint face=0;face<6;++face){const uint offset=READ_LE_UINT32(bytes.data()+124+(face*mips+mip)*4);
      if(offset<124+6*mips*4 || uint64(offset)+size>bytes.size()){error="Truncated cabinet reflection face";return false;}
      Common::Array<byte> view;view.resize(20+size);memcpy(view.data(),bytes.data(),16);view[7]=0x20;
      WRITE_LE_UINT32(view.data()+8,1|(width<<6)|(height<<19));WRITE_LE_UINT32(view.data()+12,(layout&~255U)|1);WRITE_LE_UINT32(view.data()+16,20);memcpy(view.data()+20,bytes.data()+offset,size);
      Graphics::Surface surface;if(!decodeTexture(view,surface,error))return false;cabinetTexture(surface,model.textures,20);
     }
    }
    paths.push_back(path);indices.push_back(index);
   }
   if(kind)material.environmentMap=index;else material.specularMap=index;
  }
 }
 return true;
}
ShelfBody corridorCabinetBody(uint index){
 ShelfBody b;b.center=index ? Math::Vector3d(5,55,2) : Math::Vector3d(-2,55,5);
 b.halfX=index ? 48 : 63;b.halfY=33;b.halfZ=index ? 63 : 48;return b;
}
uint corridorCabinetContact(uint index,const Math::Vector3d &position,const Math::Vector3d &feet,float yaw){
 if(index>1 || fabsf(feet.y()-position.y())>10 || !(fabsf(yaw)<100000))return 0;
 const auto b=corridorCabinetBody(index);const auto p=feet-position-b.center;const float sx=sinf(yaw),sz=cosf(yaw);
 if(fabsf(p.z())<=b.halfZ && fabsf(p.x())>=b.halfX && fabsf(p.x())<=b.halfX+32){
  if(p.x()>0 && sx<-.707f)return 1;if(p.x()<0 && sx>.707f)return 3;
 }
 if(fabsf(p.x())<=b.halfX && fabsf(p.z())>=b.halfZ && fabsf(p.z())<=b.halfZ+32){
  if(p.z()>0 && sz<-.707f)return 2;if(p.z()<0 && sz>.707f)return 4;
 }return 0;
}
bool corridorPickupExposed(const CorridorScene &scene,const RoomPickup &pickup){
 if(!scene.loaded)return true;
 for(uint i=0;i<2;++i){const auto b=corridorCabinetBody(i);const auto relative=pickup.position-scene.positions[i]-b.center;
  if(fabsf(relative.x())<=b.halfX+4 && fabsf(relative.z())<=b.halfZ+4 && fabsf(pickup.position.y()-scene.positions[i].y())<20)return false;
 }return true;
}
bool buildCorridorCollision(const CorridorScene &scene,SceneMesh &mesh,int moving,const Math::Vector3d *position){
 if(!scene.loaded || scene.baseCollision.vertices.empty() || moving>1 || (moving>=0 && !position))return false;
 auto next=scene.baseCollision;
 for(uint i=0;i<2;++i){const auto b=corridorCabinetBody(i);const auto center=(int(i)==moving ? *position : scene.positions[i])+b.center;const uint first=next.vertices.size();
  for(uint y=0;y<2;++y)for(uint corner=0;corner<4;++corner)next.vertices.push_back(center+Math::Vector3d(corner==0 || corner==3 ? -b.halfX : b.halfX,y ? b.halfY : -b.halfY,corner<2 ? -b.halfZ : b.halfZ));
  for(uint edge=0;edge<4;++edge)for(uint half=0;half<2;++half){SceneTriangle face;const uint a=edge,c=(edge+1)%4;
   face.vertex[0]=first+a;face.vertex[1]=first+(half ? c+4 : c);face.vertex[2]=first+(half ? a+4 : c+4);
   const auto v=next.vertices[first+c]-next.vertices[first+a];face.surfaceNormal=Math::Vector3d(v.z(),0,-v.x());face.surfaceNormal.normalize();face.collisionFlags=0x40008000;next.triangles.push_back(face);
  }
  for(uint half=0;half<2;++half){SceneTriangle face;face.vertex[0]=first+4;face.vertex[1]=first+(half ? 6 : 5);face.vertex[2]=first+(half ? 7 : 6);face.surfaceNormal=Math::Vector3d(0,1,0);face.collisionFlags=0x40008000;next.triangles.push_back(face);}
 }mesh=next;return true;
}
bool corridorCabinetStepClear(const CorridorScene &scene,uint index,const Math::Vector3d &delta){
 if(!scene.loaded || index>1 || !(delta.length()<20))return false;if(delta.getSquareMagnitude()<.000001f)return true;
 const auto body=corridorCabinetBody(index),other=corridorCabinetBody(1-index);
 const auto center=scene.positions[index]+delta+body.center,relative=center-scene.positions[1-index]-other.center;
 if(fabsf(relative.x())<body.halfX+other.halfX && fabsf(relative.z())<body.halfZ+other.halfZ && fabsf(relative.y())<body.halfY+other.halfY)return false;
 // Bounded native finite-wall sweep around the source box. The original
 // scene-query category/response backend remains a separate integration.
 for(float x:{-body.halfX,0.f,body.halfX})for(float z:{-body.halfZ,0.f,body.halfZ}){
  if(!x && !z)continue;const auto point=scene.positions[index]+body.center+Math::Vector3d(x,0,z);
  for(const auto &face:scene.baseCollision.triangles){if(fabsf(face.surfaceNormal.y())>=.5f)continue;
   const Math::Vector3d tri[]={scene.baseCollision.vertices[face.vertex[0]],scene.baseCollision.vertices[face.vertex[1]],scene.baseCollision.vertices[face.vertex[2]]};bool candidate=true;
   for(uint a=0;a<3;++a){float lo=tri[0].getData()[a],hi=lo;for(uint v=1;v<3;++v){lo=MIN(lo,tri[v].getData()[a]);hi=MAX(hi,tri[v].getData()[a]);}const float p=point.getData()[a],q=p+delta.getData()[a];if(MAX(p,q)+1<lo || MIN(p,q)-1>hi)candidate=false;}
   if(!candidate)continue;SphereSweepContact contact;bool hit=false,changed=false;
   if(!querySphereTriangle(tri,face,point,1,delta,contact,hit,changed) || (hit && Math::Vector3d::dotProduct(delta,contact.normal)>.000001f))return false;
  }
 }
 // The original resting box overlaps the wall-side floor boundary: two
 // of its four corners have no walkable triangle even before movement.
 // Retain centre support and finite-wall checks, not a four-foot rule that
 // rejects the authored resting pose and every parallel slide.
 float ground;return floorHeight(scene.baseCollision,center.x(),center.z(),scene.positions[index].y(),10,10,ground);
}
bool loadCorridor(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,CorridorScene &scene,Common::String &error){
 CorridorScene next;if(stage!=1 || room!=8){scene=next;return true;}
 if(!loadSceneActorModel(file,archive,"model\\ido\\ido011\\ido011",next.cabinet,error,nullptr,true) ||
    !posePlayerWithNormals(next.cabinet.mesh,next.cabinet.bones,nullptr,0,next.pose,next.normals,error))return false;
 if(!cabinetSurfaceMaps(file,archive,next.cabinet,error))return false;
 // ido011's BSBlendAlpha/FTransparencyAlpha surfaces include the glass
 // panels. Opt in only this validated software profile, not every MRL.
 for(auto &material:next.cabinet.materials){material.sourceAlphaBlend=(material.definition.blendState>>12)==0x23baf;if(material.sourceAlphaBlend)material.opacityScale=.3f;}
 next.opaque=next.glass=next.cabinet.mesh;next.opaque.triangles.clear();next.glass.triangles.clear();
 for(const auto &triangle:next.cabinet.mesh.triangles){
  if(triangle.material<0 || uint(triangle.material)>=next.cabinet.materials.size()){error="Cupboard material index is outside the original library";return false;}
  (next.cabinet.materials[triangle.material].sourceAlphaBlend ? next.glass : next.opaque).triangles.push_back(triangle);
 }
 next.opaqueMaterials=next.cabinet.materials;
 for(auto &material:next.opaqueMaterials)material.sourceAlphaBlend=false; // Only opaque triangles use this binding/cache.
 next.loaded=true;scene=next;return true;
}
} }
