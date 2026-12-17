/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/staticrender.h"
#include "engines/reevengi/hd/roomgeometry.h"
namespace Reevengi { namespace HD {
struct RasterHash {
 uint64 value=14695981039346656037ULL;
 void word(uint64 v){for(uint i=0;i<8;++i){value^=byte(v>>(i*8));value*=1099511628211ULL;}}
 void scalar(float f){uint32 v;memcpy(&v,&f,4);word(v);}
 void vector(const Math::Vector3d &v){scalar(v.x());scalar(v.y());scalar(v.z());}
 void vectors(const Common::Array<Math::Vector3d> *v){word(v ? v->size():0);if(v)for(const auto &p:*v)vector(p);}
 void light(const RoomGeometryLight &v){word(v.kind);word(v.enabled);word(v.group);word(v.parentUnit);word(v.parentBone);vector(v.color);vector(v.reverse);vector(v.position);vector(v.direction);scalar(v.start);scalar(v.end);scalar(v.cone);scalar(v.spread);}
};
uint64 RoomProjection::rasterKey() const {
 RasterHash h;h.vector(_position);h.vector(_forward);h.vector(_right);h.vector(_up);h.scalar(_focal);h.scalar(_near);h.scalar(_far);h.scalar(_offsetX);h.scalar(_offsetY);h.word(_width);h.word(_height);h.word(_valid);h.word(_linearSampling);h.word(_reflected);if(_reflected){h.vector(_mirrorPoint);h.vector(_mirrorNormal);}return h.value;
}
void StaticRasterCache::draw(Graphics::Surface &screen,const SceneMesh &mesh,const RoomProjection &projection,
 const Math::Vector3d &position,float yaw,Common::Array<float> &depth,
 const Common::Array<SceneMaterial> *materials,const Common::Array<SceneTexture> *textures,
 const Common::Array<Math::Vector3d> *pose,const ActorFlash *flash,const Common::Array<Math::Vector3d> *normals,
 const Common::Array<Math::Vector3d> *vertexLight,uint64 hidden,const RoomDiffuseLighting *fragmentLights){
 const auto direct=[&](){drawPlayer(screen,mesh,projection,position,yaw,depth,materials,textures,pose,flash,normals,vertexLight,hidden,fragmentLights);};
 if(!enabled || screen.format.bytesPerPixel!=4 || depth.size()!=uint(screen.w*screen.h) || (flash && flash->strength)){direct();return;}
 // Blended surfaces depend on the colour behind them; retain their live path.
 if(materials)for(const auto &material:*materials)if(material.sourceAlphaBlend){direct();return;}
 RasterHash h;h.word(uintptr(&mesh));h.word(uintptr(materials));h.word(uintptr(textures));h.word(projection.rasterKey());h.word(screen.format.rLoss);h.word(screen.format.gLoss);h.word(screen.format.bLoss);h.word(screen.format.aLoss);h.word(screen.format.rShift);h.word(screen.format.gShift);h.word(screen.format.bShift);h.word(screen.format.aShift);
 h.vector(position);h.scalar(yaw);h.word(hidden);h.vectors(pose);h.vectors(normals);h.vectors(vertexLight);
 if(materials)for(const auto &material:*materials){h.scalar(material.specularStrength);h.scalar(material.glossPower);h.scalar(material.opacityScale);h.word(material.specularMap);h.word(material.environmentMap);}
 if(flash){h.word(1);h.vector(flash->baseColor);h.word(flash->lightGroup);h.word(flash->roomCut);h.word(uintptr(flash->roomLights));if(flash->roomLights && flash->roomCut<flash->roomLights->lights.size())for(const auto &light:flash->roomLights->lights[flash->roomCut]){h.light(light);if(light.parentUnit)h.scalar(flash->roomLights->frame);}}else h.word(0);
 if(fragmentLights){h.word(1);for(const auto &channel:fragmentLights->ambient.channel)for(float f:channel)h.scalar(f);for(const auto &light:fragmentLights->points)h.light(light);for(const auto &light:fragmentLights->specular)h.light(light);}else h.word(0);
 const Entry *entry=nullptr;
 for(uint i=0;i<_entries.size();++i)if(_entries[i].key==h.value){
  // Promote without copying a potentially large raster.
  for(uint j=i;j+1<_entries.size();++j){SWAP(_entries[j].key,_entries[j+1].key);_entries[j].pixels.swap(_entries[j+1].pixels);}entry=&_entries.back();++hits;break;
 }
 if(!entry){
  ++misses;Graphics::Surface layer;layer.create(screen.w,screen.h,screen.format);layer.fillRect(layer.getRect(),0);
  Common::Array<float> z,minZ;z.resize(depth.size());for(float &v:z)v=1;minZ=z;
  drawPlayer(layer,mesh,projection,position,yaw,z,materials,textures,pose,flash,normals,vertexLight,hidden,fragmentLights,nullptr,0,~0U,1,&minZ);
  Entry next;next.key=h.value;uint covered=0;for(float v:z)covered+=v<1;next.pixels.reserve(covered);for(uint i=0;i<z.size();++i)if(z[i]<1){Pixel p;p.index=i;p.color=READ_UINT32(layer.getBasePtr(i%screen.w,i/screen.w));p.minDepth=minZ[i];p.depth=z[i];next.pixels.push_back(p);}layer.free();
  const uint needed=next.pixels.size()*sizeof(Pixel);
  if(needed>96*1024*1024){direct();return;}
  while(!_entries.empty() && (_entries.size()>=32 || uint64(_bytes)+needed>96*1024*1024)){_bytes-=_entries[0].pixels.size()*sizeof(Pixel);_entries.remove_at(0);}
  _entries.push_back(Entry());_entries.back().key=next.key;_entries.back().pixels.swap(next.pixels);_bytes+=needed;entry=&_entries.back();
 }
 byte *base=(byte *)screen.getBasePtr(0,0);const uint pitch=screen.pitch,width=screen.w;
 for(const auto &p:entry->pixels)if(p.minDepth<=depth[p.index]+.00001f){depth[p.index]=p.depth;WRITE_UINT32(base+(p.index/width)*pitch+(p.index%width)*4,p.color);}
}
} }
