/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "poolnative.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyResidenceEnvironment(){
 const auto fail=[&](const char*m){warning("HD Residence environment detail: %s",_status.c_str());_status=m;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=_focusPaused=_gameMenuOpen=false;
 const auto capture=[&](const Common::String&name){if(!ConfMan.hasKey("hd_transition_capture"))return true;draw();Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());return out&&Image::writePNG(*out,_scene);};
 uint blockers=0,waterViews=0,animatedPixels=0;
 //Explicit state/room fixtures. These verify source barriers/rendering, not
 //an earned battery/shark/Plant42 route or any boss completion.
 for(uint character=0;character<2;++character)for(uint flowing=0;flowing<2;++flowing){
  ProgressState p;if(character)p.startJill();else p.startChris();p.campaign.set(1,44,flowing);_progress=p;
  const Math::Vector3d entry(-744.3484497070312f,50,-143.19610595703125f); //r304 ADR0.
  if(!loadRoom(3,2,&entry,5,0,&p,true)||!_poolNative||!_poolNative->_waterfall||_poolNative->_waterfallFlowing!=bool(flowing))return fail("Waterfall state fixture could not enter the original courtyard");
  if(_doors[3].enabled==bool(flowing)||_events[3].enabled!=bool(flowing)||poolSourceCut(5)!=(flowing?5U:11U))return fail("Waterfall cave gate/message/camera does not match pool water");
  for(const auto&r:_cameraRegions)if((flowing?(r.cut==9||r.cut==10):(r.cut==1||r.cut==2))&&r.enabled)return fail("Waterfall selected a disabled original camera region");
  uint expected=0;for(const auto&t:_poolNative->_baseCollision.triangles)if(collisionAttributeMatches(0x200,t.collisionFlags))++expected;
  uint extra=0;for(const auto&t:_poolNative->_barrier.triangles)if(collisionAttributeMatches(0x200,t.collisionFlags))++extra;
  if(!extra||_collisionMesh.triangles.size()!=expected+(flowing?extra:0))return fail("Waterfall descent omitted or retained its source collision incorrectly");
  if(flowing){
   bool blocked=false;
   for(float x=-70;x<=70&&!blocked;x+=20)for(float z=-85;z>=-310&&!blocked;z-=15){
    float y;if(!floorHeight(_poolNative->_baseCollision,x,z,50,30,30,y))continue;
    for(float sign:{-1.f,1.f}){auto base=Math::Vector3d(x,y,z),wet=base;const Math::Vector3d delta(0,0,sign*60);
     moveInRoom(_poolNative->_baseCollision,base,delta);moveInRoom(_collisionMesh,wet,delta);
     if((base-wet).length()>5)blocked=true;
    }
   }
   if(!blocked)return fail("Original waterfall SBC did not physically block player movement");++blockers;
   const auto bag=_progress.inventory;const uint health=_progress.health;const auto flags=_progress.campaign;
   useDoor(-1,3);
   if(_stage!=3||_room!=2||_progress.health!=health||memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots))||_progress.campaign.get(1,44)!=flags.get(1,44))return fail("Generic cave ADR bypassed the flowing waterfall");
  }
  const auto prefix=Common::String::format("waterfall-environment-%u-%u",character,flowing);
  if(!saveProgress(prefix.c_str())||!loadProgress(prefix.c_str())||_doors[3].enabled==bool(flowing))return fail("Private save restore lost the waterfall barrier");
  if(!capture(prefix+".png"))return false;
 }
 for(uint room:{0x0eU,0x0fU}){
  ProgressState p;p.startChris();_progress=p;
  const Math::Vector3d entry=room==0x0e?Math::Vector3d(-13.481696128845215f,800,-1182.365966796875f):Math::Vector3d(174.3446807861328f,0,294.3712463378906f);
  const uint entryCut=room==0x0e?0:2;
  if(!loadRoom(4,room,&entry,entryCut,0,&p,true)||!_residenceWater.loaded||_residenceWater.mesh.triangles.empty())return fail("Original Residence water asset did not load");
  const auto before=_residenceWater.clock;
  _focusPaused=true;updateGameplayStep(100);_focusPaused=false;_inventoryOpen=true;updateGameplayStep(100);_inventoryOpen=false;_mapOpen=true;updateGameplayStep(100);_mapOpen=false;_gameMenuOpen=true;updateGameplayStep(100);_gameMenuOpen=false;updateGameplayStep(0);
  if(_residenceWater.clock!=before)return fail("Water animation advanced under a pause/menu");
  updateGameplayStep(33);if(!(_residenceWater.clock>before))return fail("Residence water did not animate during gameplay");
  uint visible=0;
  for(uint cut=0;cut<_cameras.size();++cut){if(!loadBackground(cut))return false;
   Graphics::Surface first;first.copyFrom(_background);Common::Array<float> depth=_roomDepth;RoomProjection projection(_cameras[cut], kSceneWidth, kSceneHeight);
   drawRoomWater(first,projection,depth,_residenceWater.mesh,_residenceWater.normal,0);
   uint touched=0;for(int y=0;y<first.h;++y)for(int x=0;x<first.w;++x)if(first.getPixel(x,y)!=_background.getPixel(x,y))++touched;
   if(touched){++visible;++waterViews;Graphics::Surface second;second.copyFrom(_background);depth=_roomDepth;drawRoomWater(second,projection,depth,_residenceWater.mesh,_residenceWater.normal,60);
    uint changed=0;for(int y=0;y<first.h;++y)for(int x=0;x<first.w;++x)if(first.getPixel(x,y)!=second.getPixel(x,y))++changed;second.free();animatedPixels+=changed;
    if(!changed){first.free();return fail("Visible Residence water stayed static");}
    if(visible==1&&!capture(Common::String::format("residence-water-r4%02x-cut%u.png",room,cut))){first.free();return false;}
   }first.free();
  }
  if(!visible)return fail("Original Residence water was invisible from every real camera");
  p=_progress;p.campaign.set(1,320);_progress=p;
  if(!loadRoom(4,room,&entry,entryCut,0,&p,true)||_residenceWater.loaded)return fail("Drained Residence restored the undrained water surface");
  const auto clock=_residenceWater.clock;updateGameplayStep(33);if(_residenceWater.clock!=clock)return fail("Drained Residence retained a water clock");
 }
 debug("HD Residence environment: PASS %u physical waterfall blockers, C/J flowing/dry cave and camera gates/private saves, %u original water views/%u animated pixels, pause and drain retirement; explicit component fixtures, sharks/crates/Plant42 and earned progression remain separate",blockers,waterViews,animatedPixels);return true;
}
} }
