/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "image/png.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyWeather(){
 const auto fail=[&](const char *message){warning("HD weather detail: %s r%u%02x cut%u",_status.c_str(),_stage,_room,_cameraIndex);_status=message;warning("HD weather failure: %s",message);return false;};
 const auto game=ConfMan.getPath("path");const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_showInfo=false;_gameMenuOpen=false;
 uint rooms=0,weatherRooms=0,views=0,flashes=0,actorRooms=0,cinematic=0;uint64 pixels=0;
 const auto capture=[&](const Common::String &name,const Graphics::Surface &image){if(!ConfMan.hasKey("hd_transition_capture"))return true;Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());return out && Image::writePNG(*out,image);};
 // Audit every installed room, including those with no weather. Presence of
 // multiple images alone must never turn an unrelated puzzle into lightning.
 for(uint stage=1;stage<=5;++stage){Common::FSList files;if(!Common::FSNode(game.join(Common::String::format("nativePC/arc/room/st%02u",stage))).getChildren(files,Common::FSNode::kListFilesOnly))return fail("Cannot enumerate original room archives");
  for(const auto &node:files){const auto name=node.getName();if(!name.hasSuffix(".arc") || name.size()!=8 || name[0]!='r')continue;const uint code=strtoul(name.c_str()+1,nullptr,16),room=code&255;
   Common::File file;ArcIndex archive;if(!file.open(node) || !archive.load(file,_status))return false;ThunderLight weather;
   for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path==Common::String::format("scheduler\\filter\\r%u%02x",stage,room) && archive.entries()[i].type==0x4c0db839){Common::Array<byte> bytes;if(!archive.readEntry(file,i,bytes,_status) || !decodeThunderLight(bytes,weather,_status))return fail("Original weather schedule cannot be decoded");}
   ++rooms;if(weather.enabled!=roomHasThunder(stage,room))return fail("Native weather scope differs from original room filter");if(!weather.enabled)continue;++weatherRooms;
   if(weather.cameraFrames.empty())return fail("Weather room lacks original camera ordinal keys");
   SceneMesh collision;for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path==Common::String::format("room\\sbc\\st%02u\\r%u%02x\\r%u%02x",stage,stage,room,stage,room)){Common::Array<byte> bytes;if(!archive.readEntry(file,i,bytes,_status) || !decodeCollisionMesh(bytes,collision,_status))return false;break;}
   Math::Vector3d spawn;bool supported=false;for(const auto &triangle:collision.triangles){const auto center=(collision.vertices[triangle.vertex[0]]+collision.vertices[triangle.vertex[1]]+collision.vertices[triangle.vertex[2]])/3;float ground;if(floorHeight(collision,center.x(),center.z(),center.y(),40,40,ground)){spawn=Math::Vector3d(center.x(),ground,center.z());supported=true;break;}}
   _progress.startChris();if(!supported || !loadRoom(stage,room,&spawn))return fail("Weather-room runtime fixture cannot load");
   // Explicit diagnostic task52 activation; this corpus does not play101.
   if(_yawnScene && !activateYawnWeather())return fail("Actual attic weather owner cannot activate");
   bool actorChecked=false,captured=false;uint roomViews=0,roomFlashes=0;
   for(uint cut=0;cut<_cameras.size();++cut){
    const auto path=game.join(Common::String::format("nativePC/arc/scr/st%02u/r%u%02x/r%u%02x%02u.arc",stage,stage,room,stage,room,cut));if(!Common::FSNode(path).exists())continue;
    Common::File cutFile;ArcIndex cutArchive;if(!cutFile.open(Common::FSNode(path)) || !cutArchive.load(cutFile,_status))return false;CutScreenParams params;
    for(uint i=0;i<cutArchive.entries().size();++i)if(cutArchive.entries()[i].type==0x3ada2f17){Common::Array<byte> bytes;if(!cutArchive.readEntry(cutFile,i,bytes,_status) || !decodeCutScreenParams(bytes,params,_status))return false;break;}
    if(!params.layers)continue; // Realtime/cinematic executors are separate.
    bool depth=false,walking=false;for(const auto &entry:cutArchive.entries())if(entry.path.hasSuffix("_000_z"))depth=true;for(const auto &region:_cameraRegions)walking|=region.enabled && region.cut==cut;
    if(!depth){if(walking)return fail("Walking weather camera has no original depth");++cinematic;continue;}
    if(!loadBackground(cut))return fail("Weather camera cannot load");++views;++roomViews;
    const bool expected=roomLightningLayer(stage,room,_cutScreen.layers)>=0;if(expected!=!_lightningBackdrop.empty())return fail("Weather camera selected the wrong flash layer");
    if(!expected)continue;++flashes;++roomFlashes;
    const auto baseDepth=_roomDepth;const auto peakCache=_lightningBackdrop;Graphics::Surface peak;peak.copyFrom(_background);
    if(!blendLightning(peak,_background,_lightningBackdrop,255))return fail("Peak lightning blend failed");uint changed=0;int64 gain=0;
    for (int y = 0; y < int(kSceneHeight); ++y)for (int x = 0; x < int(kSceneWidth); ++x){const uint32 a=READ_UINT32(_background.getBasePtr(x,y)),b=READ_UINT32(peak.getBasePtr(x,y));changed+=a!=b;for(uint shift:{0U,8U,16U})gain+=int((b>>shift)&255)-int((a>>shift)&255);}
    // Directional flashes can deepen shadows in a particular angle. Compare
    // the original endpoint, not an invented whole-image brightness rule.
    if(changed<100){peak.free();return fail("Authored lightning layer did not change its room");}pixels+=changed;
    if(gain<=0){debug("HD weather shadowed endpoint: r%u%02x cut%u, changed%u netRGB%lld",stage,room,cut,changed,(long long)gain);if(!capture(Common::String::format("weather-r%u%02x-%u-shadowed-base.png",stage,room,cut),_background) || !capture(Common::String::format("weather-r%u%02x-%u-shadowed-flash.png",stage,room,cut),peak)){peak.free();return false;}}
    if((!captured || (stage==1 && room==6 && cut==6)) && (!capture(Common::String::format("weather-r%u%02x-%u-base.png",stage,room,cut),_background) || !capture(Common::String::format("weather-r%u%02x-%u-flash.png",stage,room,cut),peak))){peak.free();return false;}captured=true;peak.free();
    if(!loadBackground(cut) || _roomDepth!=baseDepth || _lightningBackdrop!=peakCache)return fail("Weather cache changed depth or lost the flash endpoint");
    if(!actorChecked && roomLightningLightsActors(stage,room,cut)){
     const RoomProjection projection(_cameras[cut], kSceneWidth, kSceneHeight);Math::Vector3d feet;bool visible=false;
     for(const auto &triangle:collision.triangles){const auto center=(collision.vertices[triangle.vertex[0]]+collision.vertices[triangle.vertex[1]]+collision.vertices[triangle.vertex[2]])/3;float ground;if(!floorHeight(collision,center.x(),center.z(),center.y(),40,40,ground))continue;ProjectedPoint p,h;feet=Math::Vector3d(center.x(),ground,center.z());if(projection.project(feet,p) && projection.project(feet+Math::Vector3d(0,160,0),h) && p.x>kSceneWidth*0.1f && p.x<kSceneWidth*0.9f && p.y>kSceneHeight*0.25f && p.y<kSceneHeight*(580.f/600.f) && h.y>10.f*(kSceneHeight/600.f)){visible=true;break;}}
     if(visible){Graphics::Surface quiet,lit;quiet.create(kSceneWidth, kSceneHeight,format);lit.create(kSceneWidth, kSceneHeight,format);quiet.fillRect(quiet.getRect(),0);lit.fillRect(lit.getRect(),0);Common::Array<float> z;z.resize(kScenePixels);for(auto &v:z)v=1;auto z2=z;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=cut;flash.color=weather.colorAt(cut);flash.direction=weather.direction(cut);Common::Array<Math::Vector3d> normals;if(!poseNormals(_playerMesh,_bones,_playerBonePose,normals))return fail("Cannot pose weather actor normals");
      drawPlayer(quiet,_playerMesh,projection,feet,0,z,&_playerMaterials,&_playerTextures,&_pose,&flash,&normals);flash.strength=1;drawPlayer(lit,_playerMesh,projection,feet,0,z2,&_playerMaterials,&_playerTextures,&_pose,&flash,&normals);uint brighter=0;for (int y = 0; y < int(kSceneHeight); ++y)for (int x = 0; x < int(kSceneWidth); ++x){const auto a=READ_UINT32(quiet.getBasePtr(x,y)),b=READ_UINT32(lit.getBasePtr(x,y));brighter+=((b&255)+((b>>8)&255)+((b>>16)&255))>((a&255)+((a>>8)&255)+((a>>16)&255));}quiet.free();lit.free();if(brighter>10){
       // Exercise the actual world draw too, including actors, props,
       // reflections, supersampling and the weather-to-render bridge.
       _playerPosition=feet;_playerYaw=0;_showPlayer=true;_lightningClock=LightningClock();_thunderSerial=0;_thunderSoundMs=-1;_holdLightning=false;draw();Graphics::Surface live;live.copyFrom(_scene);
       if(!capture(Common::String::format("weather-live-r%u%02x-base.png",stage,room),live)){live.free();return false;}
       _holdLightning=true;draw();uint changedLive=0;for (int y = 0; y < int(kSceneHeight); ++y)for (int x = 0; x < int(kSceneWidth); ++x)changedLive+=READ_UINT32(live.getBasePtr(x,y))!=READ_UINT32(_scene.getBasePtr(x,y));live.free();_holdLightning=false;
       if(changedLive<100 || !capture(Common::String::format("weather-live-r%u%02x-flash.png",stage,room),_scene))return fail("Actual world draw did not display its lightning");
       actorChecked=true;++actorRooms;
      }
     }
    }
   }
   if(!roomFlashes || !actorChecked)return fail("Weather room has no verified visible flash/actor response");
   const uint sounds=_sound->thunderSoundsPlayed();_lightningClock.trigger();updateRoomAmbience(1);_lightningClock.advance(1000,false);updateRoomAmbience(1);_lightningClock.advance(2334,false);updateRoomAmbience(1);if(_sound->thunderSoundsPlayed()!=sounds+2)return fail("Weather room did not play both original delayed thunder cues");
   debug("HD weather room: r%u%02x PASS: %u views/%u flashes, authored camera keys/color/direction, actor response and delayed room thunder",stage,room,roomViews,roomFlashes);
  }
 }
 if(rooms!=118 || weatherRooms!=11 || actorRooms!=11)return fail("Original weather audit coverage changed");
 debug("HD weather: PASS: %u installed rooms audited, %u authored thunder rooms/%u actor profiles, %u baked views/%u source flash layers, %llu changed backdrop pixels, cache/depth conservation and original thunder cues; %u nonwalking cinematic images without depth excluded; cadence/HDR gain remain provisional",rooms,weatherRooms,actorRooms,views,flashes,(unsigned long long)pixels,cinematic);return true;
}
} }
