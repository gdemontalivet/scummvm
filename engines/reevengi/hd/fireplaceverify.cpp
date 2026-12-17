/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyFireplace() {
 const auto fail=[&](const char *text){_status=text;warning("HD study fireplace: %s",text);return false;};
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);
 _progress.startChris();_paused=false;_automaticCamera=true;
 const Math::Vector3d entry(239.9546356f,.000006f,-159.877884f);
 if(!loadRoom(2,11,&entry,0,-.15708f))return false;
 if(_fireplace.lit || !_events[3].enabled || _events[6].enabled || _roomFlames.placements.empty() || _roomFlames.fire.frames.empty())return fail("Unlit fireplace profile or authored fire atlas differs");
 const auto &sprite=_roomFlames.fire.sprite;
 if(!sprite.enabled || sprite.halfWidth!=100 || sprite.halfHeight!=120 || sprite.particleScale!=.5f || sprite.emitterOffset!=Math::Vector3d(0,5,0) || sprite.randomFrames!=29 || sprite.fps!=30 || _roomFlames.fire.frames.size()!=30)return fail("Original fireplace EFL/EAN profile differs");
 uint flameMillis=0,flameFrames=0;
 const auto capture=[&](const char *name)->bool{
  Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;const RoomProjection camera(_cameras[_cameraIndex], kSceneWidth, kSceneHeight);ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=fireplaceScreen(_cameraIndex,_fireplace.lit);
  drawPlayer(image,_playerMesh,camera,_playerPosition,_playerYaw,depth,&_playerMaterials,&_playerTextures,&_pose,&flash);
  const uint32 beforeFire=_system->getMillis();drawRoomFlames(image,camera,depth,fireplaceScreen(_cameraIndex,_fireplace.lit),_roomFlames);flameMillis+=_system->getMillis()-beforeFire;++flameFrames;bool ok=true;
  if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());ok=out && Image::writePNG(*out,image);}image.free();return ok;
 };
 _inventoryOpen=true;usePersonalItem();if(_fireplace.busy() || _progress.campaign.get(1,143) || !_inventoryOpen)return fail("Distant lighter use ignited the study");_inventoryOpen=false;
 bool reachable=false;
 Math::Vector3d center;for(const auto &p:_events[3].polygon)center+=Math::Vector3d(p.getX()*.25f,0,p.getY()*.25f);
 for(uint heading=0;heading<32 && !reachable;++heading)for(uint radius:{65U,90U,120U}){
  float angle=heading*float(M_PI/16);auto feet=center-Math::Vector3d(sinf(angle)*radius,0,cosf(angle)*radius);float floor;
  if(!floorHeight(_collisionMesh,feet.x(),feet.z(),0,40,40,floor))continue;feet.y()=floor;_playerPosition=feet;_playerYaw=angle;
  reachable=canReachEvent(_events[3],feet,angle) && currentInteraction()==5;if(reachable)break;
 }
 if(!reachable)return fail("Authored fireplace cannot be reached");
 interact();if(_dialogPages.empty())return fail("Unlit fireplace examination absent");while(!_dialogPages.empty())closeDialog(true);
 if(!loadBackground(1) || !capture("study-fireplace-unlit.png"))return false;
 Common::Array<uint32> unlit;unlit.resize(kScenePixels);memcpy(unlit.data(),_background.getPixels(),kScenePixels * 4);
 if(!_progress.inventory.addHandgun(9) || !_progress.equipWeapon(3))return fail("Cannot prepare aimed player fixture");
 _handgun.phase=HandgunState::kReady;const auto originalBag=_progress.inventory;const uint effects=_sound->effectsPlayed();
 // Same inventory P action used by players; Chris's lighter is personal.
 _inventoryOpen=true;inventoryKey(Common::KEYCODE_p);
 if(!fireplaceBusy() || _inventoryOpen || _progress.personalItem!=77 || _progress.inventory.count(77) || _progress.inventory.count(2)!=originalBag.count(2) || _sound->effectsPlayed()<=effects || _handgun.phase!=HandgunState::kLowered || _progress.handgunRounds()!=9)return fail("Personal lighter action did not start the study ignition");
 ProgressState ignored;if(writeProgress(_progress,"openre-hd-fireplace-transient",ignored))return fail("Transient lighting permitted a save");
 const auto before=_fireplace;_focusPaused=true;updateFireplace(100);_focusPaused=false;_paused=true;updateFireplace(100);_paused=false;_gameMenuOpen=true;updateFireplace(100);_gameMenuOpen=false;
 if(_fireplace.frame!=before.frame || _fireplace.phase!=before.phase)return fail("Study lighting advanced during focus/menu pause");
 for(uint i=0;i<40 && fireplaceBusy();++i)updateFireplace(100);
 if(fireplaceBusy() || !_fireplace.lit || !_progress.campaign.get(1,143) || _events[3].enabled || _events[5].enabled || !_events[6].enabled || _events[7].enabled)return fail("Study ignition failed to commit original presence/examination state");
 uint changed=0;for(uint i=0;i<unlit.size();++i)changed+=unlit[i]!=READ_UINT32(static_cast<const byte *>(_background.getPixels())+i*4);
 bool depthPaired=false;for(const auto &cache:_backdrops)if(cache.stage==2 && cache.room==11 && cache.camera==4)depthPaired=cache.depth==_roomDepth;
 if(changed<1000 || !depthPaired)return fail("Study ignition failed to replace original backdrop/depth pair");
 uint animated=0;const uint32 effectStart=_system->getMillis();
 for(uint cut=0;cut<3;++cut){
  if(!loadBackground(cut))return false;const RoomProjection camera(_cameras[cut], kSceneWidth, kSceneHeight);Graphics::Surface a,b;a.copyFrom(_background);b.copyFrom(_background);
  _roomFlames.frame=0;drawRoomFlames(a,camera,_roomDepth,fireplaceScreen(cut,true),_roomFlames);
  _roomFlames.frame=40;drawRoomFlames(b,camera,_roomDepth,fireplaceScreen(cut,true),_roomFlames);
  for(int y=0;y<a.h;++y)for(int x=0;x<a.w;++x)animated+=READ_UINT32(a.getBasePtr(x,y))!=READ_UINT32(b.getBasePtr(x,y));a.free();b.free();
  if(!capture(Common::String::format("study-fireplace-lit-%u.png",cut).c_str()))return false;
  if(cut==2)for(uint frame=0;frame<30;++frame){_roomFlames.frame=frame;if(!capture(Common::String::format("study-fire-animation-%02u.png",frame).c_str()))return false;}
  _roomFlames.frame=40;

 }
 debug("HD original fire draw timing: %u ms over %u captures (effect only; not complete game FPS)",flameMillis,flameFrames);
 debug("HD original fire effect: EFL half extents100/120, particle scale0.5, offset(0,5,0), rotated source layers,30 EAN frames at30Hz; rendered verification sequence in %u ms",_system->getMillis()-effectStart);
 if(animated<20 || !_sound->verifyFireplaceAudio(_status))return fail("Study fire animation/audio failed native verification");
 const float frame=_roomFlames.frame;_focusPaused=true;updateRoomAmbience(100);_focusPaused=false;if(_roomFlames.frame!=frame)return fail("Study flames advanced during focus pause");
 _inventoryOpen=true;inventoryKey(Common::KEYCODE_p);if(fireplaceBusy() || !_inventoryOpen)return fail("Already lit fireplace restarted ignition");_inventoryOpen=false;
 const char *prefix="openre-hd-fireplace-verify";auto *saves=_system->getSavefileManager();
 for(const char *name:{"openre-hd-fireplace-verify-a.sav","openre-hd-fireplace-verify-b.sav"}){saves->clearError();saves->removeSavefile(name);}
 if(!saveProgress(prefix))return false;_progress.startChris();if(!loadProgress(prefix) || !_fireplace.lit || !_progress.campaign.get(1,143) || !_sound->verifyFireplaceAudio(_status))return fail("Disk reload lost lit fireplace or crackling");
 for(const char *name:{"openre-hd-fireplace-verify-a.sav","openre-hd-fireplace-verify-b.sav"}){saves->clearError();saves->removeSavefile(name);}
 if(!loadRoom(1,6) || _sound->fireplaceActive())return fail("Study crackling leaked after exit");
 debug("HD study fireplace: PASS: real personal-item P action, authored reach and rejection, original examination, paired backdrop/depth/lights (%u changed pixels), animated source fire (%u pixels), native crackling/pause, saved lighting/reload and room-exit cleanup; Wooden Mount/map interaction separate",changed,animated);return true;
}
} }
