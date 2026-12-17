/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/texture.h"
#include "common/config-manager.h"
#include "common/endian.h"
#include "common/fs.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::refreshCurrentRoomMapLayout(){
 if(!_roomMode||_customRoom){_status="Room layout update has no current campaign room owner";return false;}
 bool changed=false;
 if(!_mapData.refreshRoomLayout(_progress.campaign,_stage,_room,_mapRoomContext,changed)){_status="Original room layout aliases are unavailable";return false;}
 return true;
}
static bool mapTexture(const Common::Path &game,const Common::String &path,const Common::String &resource,SceneTexture &result,Common::String &error){
 Common::File file;ArcIndex arc;Common::Array<byte> bytes;Graphics::Surface image;
 if(!file.open(Common::FSNode(game.join(path))) || !arc.load(file,error))return false;
 for(uint i=0;i<arc.entries().size();++i)if(arc.entries()[i].path==resource && arc.entries()[i].type==0x241f5deb){if(!arc.readEntry(file,i,bytes,error))return false;break;}
 if(bytes.size()<20 || bytes[13]!=43 || !decodeTexture(bytes,image,error))return false;
 SceneTexture next;next.width=image.w;next.height=image.h;next.pixels.resize(image.w*image.h);
 for(uint y=0;y<next.height;++y)for(uint x=0;x<next.width;++x){byte yy,cr,a,cb;image.format.colorToARGB(READ_UINT32(image.getBasePtr(x,y)),yy,cr,a,cb);
  const float r=cr/255.f-.482353003f,b=cb/255.f-.482353003f;
  next.pixels[y*next.width+x]=(uint32(a)<<24)|(uint32(byte(CLIP(yy+255*1.40199995f*r,0.f,255.f)))<<16)|(uint32(byte(CLIP(yy-255*(.344139992f*b+.714139997f*r),0.f,255.f)))<<8)|byte(CLIP(yy+255*1.771999952f*b,0.f,255.f));}
 image.free();result=next;return true;
}
bool ProbeEngine::loadMapArt(uint stage){
 if(stage<1 || stage>5){_status="This area has no original floor plan";return false;}
 const Common::Path game=ConfMan.getPath("path");
 if(_mapAtlas.pixels.empty()){
  SceneTexture ui;if(!mapTexture(game,"nativePC/arc/id/e_rom/tex/eng/map/map_00_ID_HQ.arc","id\\e_rom\\common\\tex\\eng\\sub\\map\\map_00_ID_HQ",ui,_status))return false;
  if(ui.width!=2048 || ui.height!=1024){_status="Original map UI dimensions differ";return false;}_mapAtlas=ui;
 }
 if(_mapArtStage==stage)return true;
 SceneTexture outlines[2],fills[2];
 for(uint page=0;page<(stage==3 ? 2U : 1U);++page)for(uint fill=0;fill<2;++fill){
  const Common::String name=Common::String::format("st%02u_%u%u_ID_HQ",stage,fill,page);
  SceneTexture &tex=fill ? fills[page] : outlines[page];
  if(!mapTexture(game,Common::String::format("nativePC/arc/id/e_rom/subscr/map_st%02u.arc",stage),"id\\e_rom\\common\\tex\\common\\sub\\map\\"+name,tex,_status))return false;
  if(tex.width!=(page ? 512U : 1024U) || tex.height!=(stage==5 ? 512U : 1024U)){_status="Original floor plan dimensions differ";return false;}
 }
 // Commit only after every required atlas is available.
 for(uint i=0;i<2;++i){_mapOutline[i]=outlines[i];_mapFill[i]=fills[i];}_mapArtStage=stage;return true;
}
bool ProbeEngine::openMap(){
 if(_customRoom || !_roomMode || !_progress.health || _playerDamage.reaction>=0 || _capture.active() || _doorTransition.active() || _examineOpen || _filesOpen || _boxOpen || !_dialogPages.empty() || _saveMenuMode!=kSaveMenuNone)return false;
 const auto *current=_mapData.locate(_stage,_room,_playerPosition.y(),_progress.campaign,&_mapRoomContext);
 if(!current || !current->drawable()){_inventoryNotice="No floor plan is available in this area.";return false;}
 if(!loadGameFonts() || !loadMapArt(_mapData.stageFor(current->region,current->floor))){_inventoryNotice=_status;return false;}
 _mapReturnInventory=_inventoryOpen;_inventoryOpen=true;_mapOpen=true;_mapRegion=current->region;_mapFloor=current->floor;
 _mapData.visit(_progress.campaign,_stage,_room,_playerPosition.y(),&_mapRoomContext);_inventoryMenu=-1;_combineSource=-1;_inventoryNotice.clear();
 memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();_handgunReload=false;_running=false;if(_sound)_sound->confirm();return true;
}
void ProbeEngine::mapKey(Common::KeyCode key){
 if(!_mapOpen)return;
 if(key==Common::KEYCODE_ESCAPE || key==Common::KEYCODE_m || key==Common::KEYCODE_i || key==Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER){_mapOpen=false;_inventoryOpen=_mapReturnInventory;_inventoryHeader=_mapReturnInventory ? 2 : -1;closeCabinMapView();return;}
 const auto available=[&](uint region,uint floor){const uint stage=_mapData.stageFor(region,floor);for(const auto &r:_mapData.rooms)if(r.stage==stage && r.region==region && r.floor==floor && _mapData.visible(_progress.campaign,r))return true;return false;};
 if(key==Common::KEYCODE_LEFT || key==Common::KEYCODE_RIGHT){
  const int direction=key==Common::KEYCODE_LEFT ? -1 : 1;
  for(uint step=1;step<5;++step){const uint region=(int(_mapRegion)+direction*int(step)+10)%5;
   for(uint candidate=0;candidate<7;++candidate){const uint floor=(_mapFloor+candidate)%7;if(!available(region,floor))continue;
    if(loadMapArt(_mapData.stageFor(region,floor))){_mapRegion=region;_mapFloor=floor;_inventoryNotice.clear();}else _inventoryNotice=_status;return;
   }
  }return;
 }
 const int direction=key==Common::KEYCODE_UP || key==Common::KEYCODE_PAGEUP ? 1 : key==Common::KEYCODE_DOWN || key==Common::KEYCODE_PAGEDOWN ? -1 : 0;
 if(!direction)return;
 // Visit order follows physical height, including the laboratory basements.
 static const uint floors[]={6,5,4,3,2,1,0};uint index=0;for(uint i=0;i<7;++i)if(floors[i]==_mapFloor)index=i;
 for(uint step=1;step<7;++step){const uint floor=floors[(int(index)+direction*int(step)+14)%7];if(!available(_mapRegion,floor))continue;
  if(loadMapArt(_mapData.stageFor(_mapRegion,floor))){_mapFloor=floor;_inventoryNotice.clear();}else _inventoryNotice=_status;return;
 }
}
// Original HQ sprites in physical menu pixels. The floor plan and marker
// share one proportional transform; no second widescreen Y compression.
static void mapSprite(Graphics::Surface &screen,const SceneTexture &atlas,const Common::Rect &source,const Common::Rect &target,uint32 tint=0xffffffff,float angle=0){
 if(source.isEmpty() || target.isEmpty() || source.left<0 || source.top<0 || source.right>int(atlas.width) || source.bottom>int(atlas.height))return;
 const int top=target.top,bottom=target.bottom;const float c=cosf(angle),s=sinf(angle);
 const float du = float(source.width()) / MAX(1, int(target.width())), dv = float(source.height()) / MAX(1, bottom - top);
 const uint tintA=(tint>>24)&255, tintR=(tint>>16)&255, tintG=(tint>>8)&255, tintB=tint&255;
 for(int y=MAX(0,top);y<MIN<int>(screen.h,bottom);++y){
  uint32 *dstRow = static_cast<uint32 *>(screen.getBasePtr(0, y));
  for(int x=MAX<int>(0,target.left);x<MIN<int>(screen.w,target.right);++x){
   float u = source.left + (x - target.left + .5f) * du - .5f, v = source.top + (y - top + .5f) * dv - .5f;
   if(angle){
    const float nx=(x-target.left+.5f)/target.width()-.5f, ny=(y-top+.5f)/MAX(1,bottom-top)-.5f;
    u = source.left + (nx*c+ny*s+.5f)*source.width() - .5f;
    v = source.top + (-nx*s+ny*c+.5f)*source.height() - .5f;
    if(u < source.left - .5f || v < source.top - .5f || u > source.right - .5f || v > source.bottom - .5f)continue;
   }
   const int x0=CLIP<int>(int(floorf(u)),source.left,source.right-1), x1=MIN<int>(x0+1,source.right-1);
   const int y0=CLIP<int>(int(floorf(v)),source.top,source.bottom-1), y1=MIN<int>(y0+1,source.bottom-1);
   const uint fx=uint(CLIP<int>(int((u-floorf(u))*256.f),0,256)), fy=uint(CLIP<int>(int((v-floorf(v))*256.f),0,256));
   const uint w00=(256-fx)*(256-fy), w10=fx*(256-fy), w01=(256-fx)*fy, w11=fx*fy;
   const uint32 p00=atlas.pixels[y0*atlas.width+x0], p10=atlas.pixels[y0*atlas.width+x1];
   const uint32 p01=atlas.pixels[y1*atlas.width+x0], p11=atlas.pixels[y1*atlas.width+x1];
   const uint pa=(((p00>>24)&255)*w00+((p10>>24)&255)*w10+((p01>>24)&255)*w01+((p11>>24)&255)*w11+32768)>>16;
   const uint a=(pa*tintA)/255;if(!a)continue;
   const uint pr=(((p00>>16)&255)*w00+((p10>>16)&255)*w10+((p01>>16)&255)*w01+((p11>>16)&255)*w11+32768)>>16;
   const uint pg=(((p00>>8)&255)*w00+((p10>>8)&255)*w10+((p01>>8)&255)*w01+((p11>>8)&255)*w11+32768)>>16;
   const uint pb=((p00&255)*w00+(p10&255)*w10+(p01&255)*w01+(p11&255)*w11+32768)>>16;
   byte r,g,b;screen.format.colorToRGB(dstRow[x],r,g,b);
   dstRow[x]=screen.format.RGBToColor((pr*tintR/255*a+r*(255-a))/255,(pg*tintG/255*a+g*(255-a))/255,(pb*tintB/255*a+b*(255-a))/255);
  }
 }
}
void ProbeEngine::drawMap(Graphics::Surface &screen){
 const float uiScale = screen.w / 800.0f;
 const auto sc = [&](int v) { return int(roundf(v * uiScale)); };
 screen.fillRect(screen.getRect(),screen.format.RGBToColor(18,17,16));
 mapSprite(screen,_mapAtlas,Common::Rect(0,0,1024,896),Common::Rect(0,0,screen.w,screen.h-sc(26)));
 const uint32 ivory=screen.format.RGBToColor(234,225,201),gold=screen.format.RGBToColor(238,196,101);
 const auto text=[&](const Common::String &s,int x,int y,int w,uint32 color){_dialogFont.drawString(&screen,s,x,y,w,color);};
 text(mapRegionName(_mapRegion),sc(258),sc(26),sc(420),ivory);text(mapFloorName(_mapFloor),sc(705),sc(26),sc(80),ivory);
 Common::Rect bounds;bool found=false;
 // Use the whole authored floor's extents, including unseen room records,
 // so exploring a room does not change zoom or reveal its hidden outline.
 for(const auto &r:_mapData.rooms)if(r.stage==_mapArtStage && r.region==_mapRegion && r.floor==_mapFloor && r.drawable()){
  if(!found){bounds=r.bounds();found=true;}else bounds.extend(r.bounds());
 }
 MapViewTransform view;if(!found || !fitMapView(bounds,Common::Rect(sc(28),sc(100),screen.w-sc(28),screen.h-sc(76)),view))return;
 const auto *current=_mapData.locate(_stage,_room,_playerPosition.y(),_progress.campaign,&_mapRoomContext);
 for(const auto &r:_mapData.rooms){if(r.stage!=_mapArtStage || r.region!=_mapRegion || r.floor!=_mapFloor || !_mapData.visible(_progress.campaign,r))continue;
  const auto dest=view.rectangle(r.bounds());
  // Do not claim item-completion status until all room scripts are connected.
  if(_mapData.explored(_progress.campaign,r))mapSprite(screen,_mapFill[r.atlas],r.source,dest,&r==current ? 0xffc5a35a : 0xff667d83);
  mapSprite(screen,_mapOutline[r.atlas],r.source,dest,0xff202325);
 }
 if(current && current->region==_mapRegion && current->floor==_mapFloor){
  const auto p=view.point(current->position(_playerPosition));const int x=int(p.getX()+.5f),y=int(p.getY()+.5f),rad=sc(8);
  mapSprite(screen,_mapAtlas,Common::Rect(1840,80,1872,112),Common::Rect(x-rad,y-rad,x+rad,y+rad),0xffffffff,float(M_PI)-_playerYaw);
 }
 text("Explored",sc(42),screen.h-sc(61),sc(130),ivory);screen.fillRect(Common::Rect(sc(25),screen.h-sc(57),sc(35),screen.h-sc(46)),screen.format.RGBToColor(102,125,131));
 text("Current room",sc(250),screen.h-sc(61),sc(220),gold);screen.fillRect(Common::Rect(sc(232),screen.h-sc(57),sc(242),screen.h-sc(46)),gold);
 text(_gamepad.used() ? "Left/Right: area   Up/Down or LB/RB: floor   B: return" : "Left/Right: area   Up/Down: floor   M / Esc: return",sc(28),screen.h-sc(25),sc(755),ivory);
 if(!_inventoryNotice.empty())text(_inventoryNotice,sc(50),screen.h-sc(89),sc(700),ivory);
}
} }
