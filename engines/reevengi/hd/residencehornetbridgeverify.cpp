/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/residenceentrance.h"
#include "engines/reevengi/hd/residencebridge.h"
#include "engines/reevengi/hd/residencebees.h"
#include "engines/reevengi/hd/residencebookcase.h"
#include "engines/reevengi/hd/cabinitems.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"

namespace Reevengi { namespace HD {

bool ProbeEngine::verifyResidenceHornetAndBridge() {
 const auto fail=[&](const char *m){warning("HD Residence hornet/bridge detail: %s (%s)",m,_status.c_str());_status=m;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();
 initGraphics(kSceneWidth,kSceneHeight,&format);
 _wide=false;_paused=_focusPaused=_gameMenuOpen=false;_automaticCamera=_automaticMotion=true;

 const auto captureScene=[&](const Common::String &name){
  if(!ConfMan.hasKey("hd_transition_capture"))return true;
  draw();
  Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
  return out && Image::writePNG(*out,_scene);
 };
 const auto captureScreen=[&](const Common::String &name){
  if(!ConfMan.hasKey("hd_transition_capture"))return true;
  draw();
  Graphics::Surface *scr=_system->lockScreen();
  if(!scr)return false;
  Graphics::Surface copy;copy.copyFrom(*scr);
  _system->unlockScreen();
  const bool ok=[&](){
   Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
   return out && Image::writePNG(*out,copy);
  }();
  copy.free();
  return ok;
 };
 const auto dismiss=[&](bool accept){
  for(uint n=0;n<32 && !_dialogPages.empty();++n){_dialogRevealAll=true;closeDialog(accept);}
 };
 const auto placeAtEvent=[&](uint idx){
  Math::Vector3d c;
  for(const auto &pt:_events[idx].polygon)c+=Math::Vector3d(pt.getX()*.25f,0,pt.getY()*.25f);
  c.y()=_playerPosition.y();
  float g=c.y();
  if(floorHeight(_collisionMesh,c.x(),c.z(),c.y(),80.f,80.f,g))c.y()=g;
  // Step 25 units back along Z or X if needed, or stand inside facing center
  _playerPosition=c;
  _playerYaw=0.f;
  for(uint dir=0;dir<8;++dir){
   const float yw=dir*float(M_PI*.25);
   if(canReachEvent(_events[idx],_playerPosition,yw)||canReachWorldPickup(_stage,_room,_events[idx],_playerPosition,yw)){_playerYaw=yw;break;}
  }
  if(_automaticCamera){const uint cut=selectCamera(_cameraRegions,_playerPosition,_cameraIndex);if(cut!=_cameraIndex)loadBackground(cut);}
  updatePose();
 };

 // 1. r400: 0x37 ido056 crate + 2 live uEm05 floor tentacles
 {
  ProgressState p;p.startChris();_progress=p;
  const Math::Vector3d r400Spawn(125.596f,0.f,422.258f);
  if(!loadRoom(4,0,&r400Spawn,5,3.0369f,&p,false))return fail("Could not load r400");
  if(!_residenceEntrance||_residenceEntrance->failed()||!_residenceBookcases[0]||!_residenceBookcases[0]->ready())
   return fail("r400 crate ido056 or Residence400Owner did not initialize");
  if(_residenceEntrance->activeTentacleCount()!=2)return fail("r400 did not spawn 2 uEm05 floor tentacles");
  // Trigger tentacle 0 emergence by standing in zone (70, 0, 190)
  _playerPosition=Math::Vector3d(110.f,0.f,190.f);_playerYaw=-1.57f;
  loadBackground(selectCamera(_cameraRegions,_playerPosition,_cameraIndex));
  updatePose();
  const uint hpBefore=_progress.health;
  for(uint t=0;t<25;++t)updateGameplayStep(33);
  if(!captureScene("r400-crate-tentacles.png"))return fail("Failed to capture r400 PNG");
  for(uint t=0;t<45;++t)updateGameplayStep(33);
  if(_progress.health>=hpBefore)return fail("r400 uEm05 floor tentacle did not strike player over uncovered crack");
  // Move crate over crack 0 -> tentacle must be suppressed
  Common::String err;
  if(!_residenceBookcases[0]->move681070(Math::Vector3d(70.f,0.f,190.f)-_residenceBookcases[0]->controller().position,false,err))
   return fail("Could not position r400 crate over crack 0");
  for(uint t=0;t<80;++t)updateGameplayStep(33);
  const uint hpBlocked=_progress.health;
  for(uint t=0;t<80;++t)updateGameplayStep(33);
  if(_progress.health!=hpBlocked)return fail("r400 crate over crack 0 did not suppress uEm05 tentacle damage");
 }

 // 2. r40d: 3 0x43 ido068 crates + water + 3-crate bridge + drained ladder
 {
  ProgressState p;p.startChris();_progress=p;
  const Math::Vector3d r40dSpawn(-1149.248f,900.f,-1750.88f);
  if(!loadRoom(4,0x0d,&r40dSpawn,3,1.5708f,&p,false))return fail("Could not load flooded r40d");
  if(!_residenceBridge||_residenceBridge->failed()||!_residenceWater.loaded)return fail("r40d bridge owner or water missing");
  for(uint i=0;i<3;++i)if(!_residenceBookcases[i]||!_residenceBookcases[i]->ready())return fail("r40d missing one of 3 ido068 crates");
  _playerPosition=Math::Vector3d(-960.f,900.f,-2044.9f);_playerYaw=1.5708f;loadBackground(5);updatePose();
  if(!captureScene("r40d-flooded-crates.png"))return fail("Failed to capture flooded r40d PNG");
  // Verify r40d0_emob at x=-857.4 blocks crossing into water channel before bridge completion
  Math::Vector3d crossTest(-940.f,900.f,-2044.9f);
  for(uint s=0;s<10;++s)moveInRoom(_collisionMesh,crossTest,Math::Vector3d(16.f,0.f,0.f));
  if(crossTest.x()>-855.f)return fail("r40d0_emob barrier did not block unbridged water channel");
  // Drop all 3 crates into AEV 1 drop polygon sequentially
  Math::Vector3d dropCenter;
  for(const auto &pt:_events[1].polygon)dropCenter+=Math::Vector3d(pt.getX()*.25f,0,pt.getY()*.25f);
  dropCenter.y()=900.f;
  Common::String err;
  for(uint c=0;c<3;++c){
   auto &b=_residenceBookcases[c];
   if(!b->move681070(dropCenter-b->controller().position,false,err))return fail("Could not move r40d crate into drop zone");
   for(uint t=0;t<160&&(t<4||residencePushOwnerBusy());++t)updateGameplayStep(33);
   if(!_progress.campaign.get(1,196+c))return fail("r40d crate drop did not set bridge progression flag");
  }
  _playerPosition=Math::Vector3d(-740.f,900.f,-2044.9f);_playerYaw=1.5708f;loadBackground(5);updatePose();
  if(!captureScene("r40d-bridge-complete.png"))return fail("Failed to capture bridged r40d PNG");
  // Barrier must now be unbound so player can cross the 3 floating crates onto far bank (x > -430)!
  Math::Vector3d bridgeWalk(-920.f,900.f,-2044.9f);
  for(uint s=0;s<35;++s)moveInRoom(_collisionMesh,bridgeWalk,Math::Vector3d(16.f,0.f,0.f));
  if(bridgeWalk.x()<-430.f)return fail("Completed 3-crate bridge in r40d still blocked player crossing");

  // Reload r40d in drained state (1/320)
  p.campaign.set(1,320);_progress=p;
  if(!loadRoom(4,0x0d,&r40dSpawn,5,1.5708f,&p,true))return fail("Could not load drained r40d");
  for(uint i=0;i<3;++i)if(fabsf(_residenceBookcases[i]->controller().position.y()-200.f)>5.f)return fail("Drained r40d crates did not rest at y=200");
  if(!captureScene("r40d-drained.png"))return fail("Failed to capture drained r40d PNG");
  placeAtEvent(2);
  interact();
  if(fabsf(_playerPosition.y()-200.f)>25.f)return fail("Drained r40d ladder AEV 2 did not descend to y=200");
  placeAtEvent(12);
  interact();
  if(fabsf(_playerPosition.y()-900.f)>25.f)return fail("Drained r40d ladder AEV 12 did not climb back to y=900");
 }

 // 3. r408 & r405: Hornet swarms, Insecticide Spray (100), Residence Map (307), Keypad (5,6,3), and 003 Key (50)
 {
  ProgressState p;p.startChris();_progress=p;
  const Math::Vector3d r408Spawn(-732.5f,1.25f,383.762f);
  const Math::Vector3d r405Spawn(191.086f,1.823f,66.929f);
  if(!loadRoom(4,8,&r408Spawn,0,1.5184f,&p,false))return fail("Could not load r408");
  if(!_residenceBees||_residenceBees->failed()||_residenceBees->bees().size()!=15)return fail("r408 did not spawn 15 uEm03 hornets");
  placeAtEvent(0);
  for(uint t=0;t<20;++t)updateGameplayStep(33);
  if(!captureScene("r408-hornets.png"))return fail("Failed to capture r408 hornets PNG");

  // Inspect researcher corpse (AEV 0) -> take Insecticide Spray (100, 3/354)
  placeAtEvent(0);
  interact();
  if(_dialogPages.empty())return fail("r408 corpse AEV 0 did not open message");
  dismiss(true);
  if(!_progress.campaign.get(3,354)||!_progress.inventory.count(100))return fail("r408 corpse did not grant Insecticide Spray 100");

  // Open keypad (AEV 4) and enter passcode 5-6-3
  placeAtEvent(4);
  interact();
  if(_dialogPages.empty())return fail("r408 keypad AEV 4 did not prompt");
  dismiss(true);
  if(!_residenceBees->keypadOpen())return fail("r408 keypad overlay did not open");
  uint32 last=_system->getMillis();
  const auto sendKey=[&](Common::KeyCode code){
   Common::Event ev;ev.type=Common::EVENT_KEYDOWN;ev.kbd.keycode=code;handleInputEvent(ev,last);
   ev.type=Common::EVENT_KEYUP;handleInputEvent(ev,last);
  };
  sendKey(Common::KEYCODE_5);
  sendKey(Common::KEYCODE_6);
  sendKey(Common::KEYCODE_3);
  if(!captureScreen("r408-keypad.png"))return fail("Failed to capture r408 keypad overlay PNG");
  sendKey(Common::KEYCODE_RETURN);
  if(_residenceBees->keypadOpen()||!_progress.campaign.get(1,169)||!_progress.campaign.get(4,70)||!_doors[1].enabled)
   return fail("Passcode 5-6-3 did not unlock r409 Chemistry Room door");

  // Enter r405 with Insecticide Spray (100)
  const ProgressState r405In=_progress;
  if(!loadRoom(4,5,&r405Spawn,0,0.5236f,&r405In,false))return fail("Could not load r405");
  if(!_residenceBees||_residenceBees->failed()||_residenceBees->bees().size()!=13)return fail("r405 did not spawn 13 uEm03 hornets");
  for(uint t=0;t<20;++t)updateGameplayStep(33);
  if(!captureScene("r405-hornets-map.png"))return fail("Failed to capture r405 hornets PNG");

  // Take Residence Map (307, 3/471) from AEV 0 -> reveals beehive hole AEV 1
  placeAtEvent(0);
  interact();
  if(_dialogPages.empty())return fail("r405 map AEV 0 did not prompt");
  dismiss(true);
  if(!_progress.campaign.get(3,471)||!_events[1].enabled)return fail("Taking Residence Map 307 did not reveal beehive hole AEV 1");

  // Inspect hole AEV 0 again -> wakes beehive hornets (1/188)
  interact();
  if(_dialogPages.empty())return fail("r405 beehive hole inspection did not show message");
  dismiss(true);
  if(!_progress.campaign.get(1,188))return fail("Inspecting beehive hole did not set 1/188");

  // Use Insecticide Spray (100) on AEV 1 -> kills swarm and sets 1/168
  placeAtEvent(1);
  if(!useResidenceRoomsItem(100))return fail("Using Insecticide Spray 100 on beehive hole AEV 1 was refused");
  for(uint t=0;t<120 && residenceBeesBusy();++t)updateGameplayStep(50);
  if(residenceBeesBusy()||!_progress.campaign.get(1,168)||_progress.inventory.count(100)||!_residenceBees->bees().empty())
   return fail("Insecticide Spray cutscene did not clear r405 hornets and set 1/168");

  // Return to r408 -> hornets cleared, 003 Key (50, 3/355) unlocked and collectible!
  const ProgressState r408Sprayed=_progress;
  if(!loadRoom(4,8,&r408Spawn,0,1.5184f,&r408Sprayed,false))return fail("Could not reload r408 after spraying");
  if(!_residenceBees->bees().empty()||!_events[2].enabled)return fail("Sprayed r408 still had hornets or did not enable 003 Key AEV 2");
  placeAtEvent(2);
  interact();
  if(_dialogPages.empty())return fail("r408 003 Key AEV 2 did not prompt pickup");
  dismiss(true);
  if(!_progress.campaign.get(3,355)||!_progress.inventory.count(50))return fail("003 Key (item 50) was not collected in r408");
 }

 return true;
}

} }
