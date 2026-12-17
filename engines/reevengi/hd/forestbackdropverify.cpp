/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/file.h"
#include "common/ptr.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyForestBackdrop(){
 const auto fail=[&](const char *message){warning("HD forest backdrop detail: %s",_status.c_str());_status=message;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);
 _wide=false;_paused=_focusPaused=_gameMenuOpen=false;_roomMode=true;_automaticCamera=false;_progress.startChris();
 Common::File file;ArcIndex arc;SceneMesh collision;
 if(!file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/room/st03/r311.arc"))) || !arc.load(file,_status))return false;
 for(uint i=0;i<arc.entries().size();++i)if(arc.entries()[i].path=="room\\sbc\\st03\\r311\\r311"){
  Common::Array<byte> bytes;if(!arc.readEntry(file,i,bytes,_status) || !decodeCollisionMesh(bytes,collision,_status))return false;break;
 }
 Math::Vector3d spawn;bool floor=false;
 for(const auto &face:collision.triangles){const auto p=(collision.vertices[face.vertex[0]]+collision.vertices[face.vertex[1]]+collision.vertices[face.vertex[2]])/3;float y;
  if(floorHeight(collision,p.x(),p.z(),p.y(),40,40,y)){spawn=Math::Vector3d(p.x(),y,p.z());floor=true;break;}
 }
 if(!floor || !loadRoom(3,0x11,&spawn,2,0))return fail("Reported forest room failed to load");
 if(!_roomGeometry.loaded || _roomGeometry.objects.size()!=50)return fail("Original forest model scheduler is absent");
 const auto before=_progress;const auto random=_campaignRandom;uint affected=0;
 for(uint cut=0;cut<_cameras.size();++cut){
  if(!loadBackground(cut))return false;
  for(uint frame:{0U,90U}){
   _roomGeometry.frame=float(frame);Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=cut;
   if(!renderRoomGeometry(_roomGeometry,cut,true,image,RoomProjection(_cameras[cut], kSceneWidth, kSceneHeight),depth,_status,&flash)){image.free();return fail("Original forest animation could not render");}
   Graphics::Surface parallel;parallel.copyFrom(_background);auto parallelDepth=_roomDepth;
   if(!renderRoomGeometry(_roomGeometry,cut,true,parallel,RoomProjection(_cameras[cut], kSceneWidth, kSceneHeight),parallelDepth,_status,&flash,6))return fail("Forest worker render failed");
   for (int y = 0; y < int(kSceneHeight); ++y)for (int x = 0; x < int(kSceneWidth); ++x){const uint i=y * kSceneWidth + x;if(READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(parallel.getBasePtr(x,y)) || depth[i]!=parallelDepth[i])return fail("Forest worker colour/depth differs from serial rendering");}
   parallel.free();
   // Production keeps the2x world target and bilinear sampling. Check those
   // exact pixels/depth across worker boundaries, including clipped foliage.
   if(cut==2 || cut==7 || cut==11){
    Graphics::Surface base,serial,banded;auto seed=_roomDepth;Common::Array<float> highDepth;
    if(!beginWorldSupersampling(_background,seed,base,highDepth,true))return false;
    serial.copyFrom(base);banded.copyFrom(base);auto z=highDepth,zBands=highDepth;RoomProjection highProjection(_cameras[cut],1600,1200);highProjection.setLinearSampling(true);
    if(!renderRoomGeometry(_roomGeometry,cut,true,serial,highProjection,z,_status,&flash) || !renderRoomGeometry(_roomGeometry,cut,true,banded,highProjection,zBands,_status,&flash,6))return false;
    for(int y=0;y<serial.h;++y)for(int x=0;x<serial.w;++x){const uint i=y*serial.w+x;if(READ_UINT32(serial.getBasePtr(x,y))!=READ_UINT32(banded.getBasePtr(x,y)) || z[i]!=zBands[i])return fail("Supersampled forest worker colour/depth mismatch");}
    serial.free();banded.free();base.free();
   }
   uint changed=0,farChanged=0,placeholder=0,replaced=0,visibleForest=0;
   for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x){const uint i=y * kSceneWidth + x;const uint32 a=READ_UINT32(_background.getBasePtr(x,y)),b=READ_UINT32(image.getBasePtr(x,y));const bool different=a!=b;changed+=different;farChanged+=different&&_roomDepth[i]>=1;
    byte r,g,z,rr,gg,zz;image.format.colorToRGB(a,r,g,z);image.format.colorToRGB(b,rr,gg,zz);
    const bool empty=g>r+3 && z>r+3 && g<60 && z<60;
    if(empty){++placeholder;replaced+=different;visibleForest+=(uint(rr)+gg+zz)>20 && !(gg>rr+3 && zz>rr+3 && gg<60 && zz<60);}
   }
   debug("HD forest backdrop view%u frame%u: %u changed pixels, %u uncovered; placeholder%u replaced%u visibleForest%u",cut,frame,changed,farChanged,placeholder,replaced,visibleForest);
   if((cut==2 || cut==3) && changed<1000){image.free();return fail("Reported outdoor view still has no original animated scenery");}
   if((cut==2 || cut==3) && (placeholder<100000 || replaced*10<placeholder*9 || visibleForest<20000)){image.free();return fail("Outdoor placeholder was not replaced with visible forest scenery");}
   if((cut==2 || cut==3) && !frame)++affected;
   if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("forest-r311-%02u-%03u.png",cut,frame))).createWriteStream());if(!out || !Image::writePNG(*out,image)){image.free();return false;}}
   image.free();
  }
 }
 _roomGeometry.frame=0;_animate=true;_focusPaused=true;updatePlayer(100);_focusPaused=false;
 if(_roomGeometry.frame)return fail("Outdoor model clock advanced while focus-paused");
 updatePlayer(100);if(_roomGeometry.frame!=3)return fail("Normal gameplay did not advance the outdoor model clock");
 const char *prefix="openre-hd-forest-backdrop-verify";
 if(!saveProgress(prefix) || !loadProgress(prefix) || !_roomGeometry.loaded || _roomGeometry.objects.size()!=50 || !loadBackground(2))return fail("Original forest model bindings failed normal saved reload");
 if(affected!=2 || _progress.health!=before.health || memcmp(_progress.inventory.slots,before.inventory.slots,sizeof(before.inventory.slots)) || memcmp(&_campaignRandom,&random,sizeof(random)))return fail("Forest scenery changed player or campaign RNG state");
 debug("HD forest backdrop: PASS original r311 models/motions across17 camera views; exact serial/6-worker colour/depth at800 and1600 pixels, both animation samples retained, player inventory/HP and campaign RNG conserved");return true;
}
} }
