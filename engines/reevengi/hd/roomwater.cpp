/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/roomwater.h"
#include "engines/reevengi/hd/texture.h"
#include "common/endian.h"
#include "common/file.h"
namespace Reevengi { namespace HD {
static bool supportedWaterRoom(uint stage,uint room){
 const uint code=(stage<<8)|room;
 return code==0x109||code==0x10c||code==0x21b||code==0x307||code==0x319||
  code==0x402||code==0x40b||code==0x40d||code==0x40e||code==0x40f||code==0x412;
}
bool roomWaterDrained(uint stage,uint room,const CampaignFlags &flags){
 const uint code=(stage<<8)|room;
 if(code==0x109)return flags.get(1,37);
 if(code==0x402)return flags.get(1,166);
 if(code==0x40b)return flags.get(1,167);
 if(code==0x40d||code==0x40e||code==0x40f)return flags.get(1,320);
 return false;
}
static bool decodeWaterSurface(Common::SeekableReadStream&file,const ArcIndex&arc,const Common::String&meshPath,SceneMesh&outMesh,SceneTexture*outNormal,Common::String&error){
 const auto read=[&](const Common::String&path,uint32 kind,Common::Array<byte>&data){bool found=false;
  for(uint i=0;i<arc.entries().size();++i){const auto&a=arc.entries()[i];if(a.path!=path||a.type!=kind)continue;
   if(found){error="Duplicate Residence water resource: "+path;return false;}found=true;if(!arc.readEntry(file,i,data,error))return false;
  }if(!found)error="Missing Residence water resource: "+path;return found;
 };
 Common::Array<byte> data;
 if(!read(meshPath,0x58a15856,data)||!decodePlayerMesh(data,outMesh,error))return false;
 if(outMesh.triangles.empty()||outMesh.uv.size()!=outMesh.vertices.size()){error="Residence water has no original surface or UVs";return false;}
 for(const auto&triangle:outMesh.triangles)for(uint i=0;i<3;++i)if(triangle.vertex[i]>=outMesh.uv.size()||!outMesh.uv[triangle.vertex[i]].valid){error="Residence water UV binding is absent";return false;}
 if(outNormal){
  Graphics::Surface image;
  if(!read("scr\\water\\water_NM",0x241f5deb,data)||!decodeTexture(data,image,error))return false;
  outNormal->width=image.w;outNormal->height=image.h;outNormal->pixels.resize(uint(image.w)*image.h);
  for(int y=0;y<image.h;++y)for(int x=0;x<image.w;++x){byte a,r,g,b;image.format.colorToARGB(image.getPixel(x,y),a,r,g,b);outNormal->pixels[y*image.w+x]=(uint32(a)<<24)|(uint32(r)<<16)|(uint32(g)<<8)|b;}
  image.free();
 }
 return true;
}
bool loadResidenceWater(Common::SeekableReadStream&file,const ArcIndex&arc,uint stage,uint room,bool drained,RoomWater&water,Common::String&error,const Common::Path *gameRoot){
 RoomWater next;
 if(!supportedWaterRoom(stage,room)||drained){water=next;error.clear();return true;}
 if(stage==4&&room==0x0d){
  if(!gameRoot){water=next;error.clear();return true;}
  Common::File f5,f7;ArcIndex a5,a7;
  if(!f5.open(Common::FSNode(gameRoot->join("nativePC/arc/scr/st04/r40d/r40d05.arc")))||!a5.load(f5,error))return false;
  if(!f7.open(Common::FSNode(gameRoot->join("nativePC/arc/scr/st04/r40d/r40d07.arc")))||!a7.load(f7,error))return false;
  if(!decodeWaterSurface(f5,a5,"scr\\water\\r40d00_water",next.cut5Mesh,&next.normal,error))return false;
  if(!decodeWaterSurface(f7,a7,"scr\\water\\r40d01_water",next.cut7Mesh,nullptr,error))return false;
  next.loaded=true;water=next;error.clear();return true;
 }
 const Common::String meshPath=Common::String::format("scr\\water\\r%u%02x_water",stage,room);
 bool present=false;
 for(const auto&a:arc.entries())if(a.path==meshPath&&a.type==0x58a15856)present=true;
 if(!present&&!(stage==4&&(room==0x0e||room==0x0f))){water=next;error.clear();return true;}
 if(!decodeWaterSurface(file,arc,meshPath,next.mesh,&next.normal,error))return false;
 next.loaded=true;water=next;error.clear();return true;
}
const SceneMesh *activeRoomWaterMesh(uint stage,uint room,uint camera,const CampaignFlags &flags,const RoomWater &water){
 if(!water.loaded||!supportedWaterRoom(stage,room)||roomWaterDrained(stage,room,flags))return nullptr;
 if(stage==4&&room==0x0d)return camera==5?&water.cut5Mesh:camera==7?&water.cut7Mesh:nullptr;
 return water.mesh.triangles.empty()?nullptr:&water.mesh;
}
static float edge(const ProjectedPoint&a,const ProjectedPoint&b,float x,float y){return (x-a.x)*(b.y-a.y)-(y-a.y)*(b.x-a.x);}
void drawRoomWater(Graphics::Surface&image,const RoomProjection&projection,Common::Array<float>&depth,const SceneMesh&mesh,const SceneTexture&normal,float clock){
 if(normal.pixels.empty()||!normal.width||!normal.height||depth.size()!=uint(image.w*image.h)||image.format.bytesPerPixel!=4)return;
 int minLeft=image.w,maxRight=0,minTop=image.h,maxBottom=0;
 for(const auto&t:mesh.triangles){ProjectedPoint p[3];bool valid=true;
  for(uint i=0;i<3;++i){if(t.vertex[i]>=mesh.vertices.size()||t.vertex[i]>=mesh.uv.size()||!mesh.uv[t.vertex[i]].valid){valid=false;break;}valid&=projection.project(mesh.vertices[t.vertex[i]],p[i]);}
  if(!valid||fabsf(edge(p[0],p[1],p[2].x,p[2].y))<.00001f)continue;
  minLeft=MIN(minLeft,MAX(0,int(floorf(MIN(p[0].x,MIN(p[1].x,p[2].x))))));maxRight=MAX(maxRight,MIN<int>(image.w,ceilf(MAX(p[0].x,MAX(p[1].x,p[2].x)))));
  minTop=MIN(minTop,MAX(0,int(floorf(MIN(p[0].y,MIN(p[1].y,p[2].y))))));maxBottom=MAX(maxBottom,MIN<int>(image.h,ceilf(MAX(p[0].y,MAX(p[1].y,p[2].y)))));
 }
 if(minLeft>=maxRight||minTop>=maxBottom)return;
 const int marginX=int(ceilf(3.f*image.w/800.f))+2,marginY=int(ceilf(3.f*image.h/600.f))+2;
 const int copyLeft=MAX(0,minLeft-marginX),copyRight=MIN<int>(image.w,maxRight+marginX),copyTop=MAX(0,minTop-marginY),copyBottom=MIN<int>(image.h,maxBottom+marginY);
 Graphics::Surface base;base.create(copyRight-copyLeft,copyBottom-copyTop,image.format);
 for(int row=0;row<base.h;++row)memcpy(base.getBasePtr(0,row),image.getBasePtr(copyLeft,copyTop+row),uint(base.w)*4);
 for(const auto&t:mesh.triangles){ProjectedPoint p[3];bool valid=true;
  for(uint i=0;i<3;++i){if(t.vertex[i]>=mesh.vertices.size()||t.vertex[i]>=mesh.uv.size()||!mesh.uv[t.vertex[i]].valid){valid=false;break;}valid&=projection.project(mesh.vertices[t.vertex[i]],p[i]);}
  if(!valid)continue;
  const float area=edge(p[0],p[1],p[2].x,p[2].y);if(fabsf(area)<.00001f)continue;
  const int left=MAX(0,int(floorf(MIN(p[0].x,MIN(p[1].x,p[2].x))))),right=MIN<int>(image.w,ceilf(MAX(p[0].x,MAX(p[1].x,p[2].x))));
  const int top=MAX(0,int(floorf(MIN(p[0].y,MIN(p[1].y,p[2].y))))),bottom=MIN<int>(image.h,ceilf(MAX(p[0].y,MAX(p[1].y,p[2].y))));
  for(int y=top;y<bottom;++y)for(int x=left;x<right;++x){const float a=edge(p[1],p[2],x+.5f,y+.5f)/area,b=edge(p[2],p[0],x+.5f,y+.5f)/area,c=1-a-b;if(a<0||b<0||c<0)continue;
   const float q=a/p[0].z+b/p[1].z+c/p[2].z;if(!(q>0)||projection.depth(1/q)>depth[y*image.w+x]+.0001f)continue;
   const auto uv=[&](uint i,bool v){const auto&u=mesh.uv[t.vertex[i]];return v?u.v:u.u;};
   const float u=(a*uv(0,false)/p[0].z+b*uv(1,false)/p[1].z+c*uv(2,false)/p[2].z)/q+clock*.0007f;
   const float v=(a*uv(0,true)/p[0].z+b*uv(1,true)/p[1].z+c*uv(2,true)/p[2].z)/q+clock*.0003f;
   const uint32 sample=sampleSceneTexture(normal,u,v,true);const float nx=float((sample>>24)&255)/127.5f-1,ny=float((sample>>8)&255)/127.5f-1;
   const int sx=CLIP<int>(x+nx*3.f*image.w/800,0,image.w-1),sy=CLIP<int>(y+ny*3.f*image.h/600,0,image.h-1);
   byte r,g,b0;base.format.colorToRGB(READ_UINT32(base.getBasePtr(sx-copyLeft,sy-copyTop)),r,g,b0);const int shine=int((nx+ny+2)*2);
   WRITE_UINT32(image.getBasePtr(x,y),image.format.RGBToColor(MIN(255,int(r)+shine),MIN(255,int(g)+shine),MIN(255,int(b0)+shine)));depth[y*image.w+x]=projection.depth(1/q);
  }
 }base.free();
}
} }
