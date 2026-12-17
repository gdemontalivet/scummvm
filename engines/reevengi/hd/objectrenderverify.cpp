/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyObjectRendering(){
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth,kSceneHeight,&format);_wide=false;_automaticCamera=false;_roomMode=true;
 const auto fail=[&](const char *message){_staticRaster.enabled=true;_status=message;return false;};
 const auto props=[&](Graphics::Surface &image,const RoomProjection &p,Common::Array<float> &z,const ActorFlash &flash){drawPickups(image,p,z,flash);drawWorldItemBox(image,p,z,flash);drawArmory(image,p,z,flash);drawGallery(image,p,z,flash);drawTiger(image,p,z,flash);drawDiningClock(image,p,z,flash);drawCorridorCabinets(image,p,z,flash);if(_stage==1 && _room==11)drawGraveyard(image,p,z,flash);};
 struct Fixture{uint stage,room,cut;Math::Vector3d position;};
 const Fixture fixtures[]={{2,5,1,Math::Vector3d(450,0,-46)},{2,5,3,Math::Vector3d(450,0,-46)},{1,23,1,Math::Vector3d(-500,0,-200)},{1,23,5,Math::Vector3d(-500,0,-200)},{1,13,1,Math::Vector3d(85.42099f,0,89.567276f)},{1,24,1,Math::Vector3d(40.2122765f,0,-192.410294f)},{1,5,3,Math::Vector3d(528,0,250)},{1,8,5,Math::Vector3d(-759.000061f,0,474.449433f)},{1,11,9,Math::Vector3d(320,0,-4035)},{1,11,10,Math::Vector3d(320,0,-4035)},{1,11,11,Math::Vector3d(320,0,-4035)},{1,11,12,Math::Vector3d(320,0,-4035)}};
 uint totalHits=0,coffinPixels=0;
 for(const auto &f:fixtures){
  _progress.startChris();_progress.campaign.set(1,49);if(f.room==11)_progress.campaign.set(3,106);if(!loadRoom(f.stage,f.room,&f.position,f.cut,0) || !loadBackground(f.cut))return false;
  if(_armory.loaded){skipArmory();if(!loadBackground(f.cut))return false;}
  if(f.room==11){if(_graveyard.coffin.mesh.triangles.empty() || _graveyard.coffinPose.size()!=_graveyard.coffin.mesh.vertices.size())return fail("Original ceiling coffin was not loaded");}
  // Exercise the exact 1x and 2x live raster sizes at native HD resolution.
  for(uint scale:{1U,2U}){
   Graphics::Surface base,direct,cached;base.create(kSceneWidth*scale,kSceneHeight*scale,format);Common::Array<float> baseZ;
   if(scale==1){base.copyFrom(_background);baseZ=_roomDepth;}else{Graphics::Surface low;low.copyFrom(_background);if(!beginWorldSupersampling(low,_roomDepth,base,baseZ,true))return false;low.free();}
   const RoomProjection projection(_cameras[f.cut],base.w,base.h);RoomProjection linear=projection;linear.setLinearSampling(true);
   ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=f.cut;
   auto z=baseZ;direct.copyFrom(base);_staticRaster.enabled=false;const uint32 start=_system->getMillis();props(direct,linear,z,flash);const uint cold=_system->getMillis()-start;const auto referenceZ=z;
   cached.copyFrom(base);z=baseZ;_staticRaster.enabled=true;props(cached,linear,z,flash);
   uint changed=0;for(int y=0;y<base.h;++y)for(int x=0;x<base.w;++x){const uint i=y*base.w+x;if(READ_UINT32(direct.getBasePtr(x,y))!=READ_UINT32(cached.getBasePtr(x,y)) || z[i]!=referenceZ[i])++changed;}
   if(changed){debug("HD object render mismatch: r%u%02x cut%u scale%u, %u pixels",f.stage,f.room,f.cut,scale,changed);return fail("Static cached colour/depth differs from original renderer");}
   const uint hits=_staticRaster.hits;uint hot=0;
   for(uint repeat=0;repeat<12;++repeat){cached.copyFrom(base);z=baseZ;const uint32 at=_system->getMillis();props(cached,linear,z,flash);hot+=_system->getMillis()-at;}
   totalHits+=_staticRaster.hits-hits;if(_staticRaster.bytes()>96*1024*1024)return fail("Static raster cache exceeds96MiB");
   debug("HD object render timing: r%u%02x cut%u %ux, uncached%ums, cached12 total%ums, hits%u, resident%u, exact colour/depth",f.stage,f.room,f.cut,scale,cold,hot,_staticRaster.hits-hits,_staticRaster.bytes());
   if(f.room==11){
    for(uint i=0;i<z.size();++i)if(referenceZ[i]<baseZ[i])++coffinPixels;
    if(scale==1 && f.cut==12 && ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("crypt-ceiling-coffin.png")).createWriteStream());if(!out || !Image::writePNG(*out,cached))return false;}
   }
   direct.free();cached.free();base.free();
  }
 }
 if(!totalHits || !coffinPixels)return fail("Static cache or crypt coffin has no visible output");
 debug("HD object render: PASS: %u cache hits, %u coffin depth pixels; exact 1920/3840 rendering, bounded storage. Timings cover object passes, not total display FPS.",totalHits,coffinPixels);return true;
}
} }
