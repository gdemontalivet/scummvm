/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyPickupGlints() {
 const auto fail=[&](const char *text){_status=text;return false;};
 _progress.startChris();const Math::Vector3d arrival(-298.11f,0,-803.22f);
 if(!loadRoom(2,0x14,&arrival,0,0))return false;
 if(_pickupGlints.glow.size()!=6 || _pickupGlints.streak.size()!=1 || _pickupGlints.profiles[1].layers.size()!=3 || _pickups.empty() || pickupGlintVariant(_pickups[0],_progress)!=1)return fail("Original pickup sparkle banks or Arrow flags differ");
 if(fabsf(_pickups[0].pitch-.1745329350233078f)>.000001f || fabsf(_pickups[0].roll-2.356194496154785f)>.000001f)return fail("Golden Arrow's original tilt/roll are absent");
 _pickups.resize(1);_roomMode=true;_wide=false;
 Graphics::Surface ordinary;ordinary.create(64,64,Graphics::PixelFormat::createFormatRGBA32());ordinary.fillRect(ordinary.getRect(),0);
 Common::Array<float> clearDepth;clearDepth.resize(64*64);for(auto &z:clearDepth)z=1;
 _pickupGlints.timeMs=350;const ProjectedPoint point={32,32,100};
 const uint ordinaryPixels=drawPickupGlint(ordinary,clearDepth,point,1,.5f,_pickupGlints,0);ordinary.free();
 if(!ordinaryPixels)return fail("Original ordinary pickup sparkle has no visible texels");
 const bool supersample=ConfMan.getBool("hd_actor_supersampling");
 uint visible=0,views=0;
 for(uint scale:{1U,2U}) {
 ConfMan.setBool("hd_actor_supersampling",scale==2);bool sampled[256]={};
 for(const auto &region:_cameraRegions) {
  if(!region.enabled || region.cut>=256 || sampled[region.cut])continue;sampled[region.cut]=true;
  if(!loadBackground(region.cut))return false;
  _pickupGlints.timeMs=1000;draw();Graphics::Surface off;off.copyFrom(_scene);
  _pickupGlints.timeMs=350;draw();uint changed=0;
  for(int y=0;y<_scene.h;++y)for(int x=0;x<_scene.w;++x)changed+=READ_UINT32(_scene.getBasePtr(x,y))!=READ_UINT32(off.getBasePtr(x,y));
  off.free();visible+=changed;++views;
  if(changed && ConfMan.hasKey("hd_transition_capture")) {
   Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("pickup-glint-%ux-%u.png",scale,region.cut))).createWriteStream());
   if(!out || !Image::writePNG(*out,_scene))return fail("Cannot write pickup glint capture");
  }
  debug("HD pickup glint: mirror %ux cut%u, %u visible pixels",scale,region.cut,changed);
 }
 }
 ConfMan.setBool("hd_actor_supersampling",supersample);
 if(!visible)return fail("Golden Arrow sparkle has no visible production-render pixels");
 const uint before=_pickupGlints.timeMs;
 _gameMenuOpen=true;updateRoomAmbience(100);_gameMenuOpen=false;_focusPaused=true;updateRoomAmbience(100);_focusPaused=false;
 _inventoryOpen=true;updateRoomAmbience(100);_inventoryOpen=false;
 if(_pickupGlints.timeMs!=before)return fail("Pickup sparkle ignored a modal/focus pause");
 updateRoomAmbience(100);if(_pickupGlints.timeMs==before)return fail("Pickup sparkle did not resume");
 _progress.campaign.set(3,105);if(pickupGlintVariant(_pickups[0],_progress)>=0)return fail("Collected Arrow retained its sparkle");
 const uint stopped=_pickupGlints.timeMs;updateRoomAmbience(100);if(_pickupGlints.timeMs!=stopped)return fail("Collected pickup kept requesting sparkle redraws");
 if(!loadRoom(2,0x14,&arrival,0,0) || pickupGlintVariant(_pickups[0],_progress)>=0)return fail("Collected Arrow sparkle reappeared on room return");
 debug("HD pickup glints: PASS: original EFL layers/bank0 glow/bank5 streak, %u production views/%u pixels, menu/inventory/focus pause, collected-item suppression and room return",views,visible);
 return true;
}
} }
