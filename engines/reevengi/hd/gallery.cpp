/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/gallery.h"
namespace Reevengi { namespace HD {
uint galleryColor(uint switches,uint picture){
 if(picture>=3)return ~0U;
 const bool front=switches&(1U<<(1+picture*2)),back=switches&(1U<<(2+picture*2));
 return front ? (back ? 0:2):(back ? 1:3);
}
uint galleryPictureModel(uint picture,uint color){
 // Original factory69..74 resolves to ido107..118 (not its factory ID).
 return picture<3 && color<4 ? (picture==0 ? 111:picture==1 ? 107:115)+color:0;
}
bool toggleGallerySwitch(uint &switches,uint picture,bool back){
 if(picture>=3 || (switches&~0x7eU))return false;
 switches^=1U<<(1+picture*2+uint(back));return true;
}
bool gallerySolution(uint switches){return switches==0x2c;}
uint galleryScreen(uint camera,bool open){return open && camera==5 ? 10:open && camera==4 ? 11:camera;}
Math::Vector3d galleryPicturePosition(uint picture){
 return picture==0 ? Math::Vector3d(-325.4f,-.2f,2.9f):picture==1 ? Math::Vector3d(-42.103f,4.7f,-8.5f):Math::Vector3d(250.916f,-12.3f,-1.4f);
}
Math::Vector3d galleryLightColor(uint switches,uint picture){
 if(picture>=3)return Math::Vector3d();
 // Source60fd40/6be350 uses hue0..6, lightness and saturation, followed
 // by a1.48 gain for the first two lamps and2 for the saint's lamp.
 const uint color=galleryColor(switches,picture);
 static const float hue[3][4]={{.97f,0,2,0},{0,0,4.3f,0},{.97f,.41f,2,0}};
 const float l=color==3 ? .1f:.72f,s=color==3 ? 0:.72f;
 const float q=l<=.5f ? l*(1+s):l+s-l*s,p=2*l-q;
 const auto channel=[&](float h){if(h<0)h+=6;if(h>=6)h-=6;return h<1 ? p+(q-p)*h:h<3 ? q:h<4 ? p+(q-p)*(4-h):p;};
 return Math::Vector3d(channel(hue[picture][color]+2),channel(hue[picture][color]),channel(hue[picture][color]-2))*(picture==2 ? 2.f:1.48f);
}
bool configureGalleryEvents(Common::Array<RoomEvent> &events,bool open,Common::String &error){
 if(events.size()!=8 || events[0].type!=10 || events[1].type!=10 || events[1].number!=1 || events[2].type!=10 || events[3].type!=10 || events[4].type || events[4].number!=1 || events[6].type!=2 || events[7].type!=4){error="Original stained-glass gallery interaction profile differs";return false;}
 auto next=events;for(uint i=0;i<7;++i)next[i].enabled=!open;next[5].enabled=false;next[7].enabled=true;events=next;error.clear();return true;
}
bool loadGallery(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,
 const ProgressState &p,GalleryScene &scene,Common::String &error){
 GalleryScene next;if(stage!=1 || room!=0x17){scene=next;return true;}
 for(uint picture=0;picture<3;++picture)for(uint color=0;color<4;++color){const uint id=galleryPictureModel(picture,color);
  const auto resource=Common::String::format("model\\ido\\ido%03u\\ido%03u",id,id);
  if(!loadSceneActorModel(file,archive,resource,next.pictures[picture][color],error))return false;
 }
 if(!loadSceneActorModel(file,archive,"model\\ido\\ido030\\ido030",next.wall,error))return false;
 for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path=="room\\sbc\\st01\\r117\\r1176_no"){
  Common::Array<byte> b;if(!archive.readEntry(file,i,b,error) || !decodeCollisionMesh(b,next.barrier,error))return false;
 }
 if(next.barrier.vertices.size()!=8 || next.barrier.triangles.size()!=8){error="Original gallery wall barrier is absent";return false;}
 next.loaded=true;next.opened=next.barrierRemoved=p.campaign.get(1,147);next.switches=next.opened ? 0x2c:0x7e;scene=next;return true;
}
bool buildGalleryCollision(const GalleryScene &scene,SceneMesh &collision){
 if(!scene.loaded || scene.baseCollision.vertices.empty())return false;auto next=scene.baseCollision;
 if(!scene.barrierRemoved){const uint first=next.vertices.size();for(auto v:scene.barrier.vertices)next.vertices.push_back(v);for(auto f:scene.barrier.triangles){for(uint i=0;i<3;++i)f.vertex[i]+=first;next.triangles.push_back(f);}}
 collision=next;return true;
}
void configureGalleryLights(const GalleryScene &s,RoomGeometryScene &geometry){
 if(!s.loaded)return;
 for(uint cut=0;cut<geometry.lights.size();++cut)for(uint picture=0;picture<3;++picture){
  const uint unit=0xf1170000U+picture;RoomGeometryLight *light=nullptr;for(auto &v:geometry.lights[cut])if(v.unit==unit){light=&v;break;}
  if(!light){geometry.lights[cut].push_back(RoomGeometryLight());light=&geometry.lights[cut].back();light->unit=unit;light->kind=0x49a43f8e;light->group=0x13;light->start=60;light->end=200;}
  light->enabled=picture==0 ? (cut==0 || cut==4 || cut==5 || cut==10 || cut==11):picture==1 ? (cut==1 || cut==4 || cut==11):(cut==1 || cut==2 || cut==3);
  light->color=galleryLightColor(s.switches,picture);
  light->position=picture==0 ? (cut==0 ? Math::Vector3d(-323.18423f,179.6666f,-41.30301f):Math::Vector3d(-336.51178f,179.6666f,31.697f)):picture==1 ? Math::Vector3d(-12.953613f,189.65707f,cut==1 ? -27.359238f:46.640762f):cut==3 ? Math::Vector3d(229.06955f,180.3677f,44.753525f):Math::Vector3d(277.80032f,189.65707f,-28.233246f);
 }
}
} }
