/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/system.h"
#include "common/savefile.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyRichardGameplay(bool acquired) {
 const ProgressState original=_progress; const CampaignRandom random=_campaignRandom; const EnemyScene enemies=_enemies;
 const uint stage=_stage,room=_room,cut=_cameraIndex; const Math::Vector3d position=_playerPosition; const float yaw=_playerYaw;
 const bool info=_showInfo,automatic=_automaticCamera; _showInfo=false; _automaticCamera=true; _paused=false;
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32(); initGraphics(kSceneWidth, screenHeight(_wide),&format);
 const auto fail=[&](const char *message)->bool { warning("HD Richard gameplay detail: %s",_status.c_str()); _status=message; warning("HD Richard gameplay: %s",message); return false; };
 const auto finish=[&](bool accept) { for(uint i=0;i<64 && !_dialogPages.empty();++i) closeDialog(accept); };
 const auto capture=[&](const char *name)->bool {
  updateCameraPan(100);
  draw(); Graphics::Surface image; image.copyFrom(*_system->lockScreen()); _system->unlockScreen();
  bool ok=true; if(ConfMan.hasKey("hd_transition_capture")) { Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream()); ok=out && Image::writePNG(*out,image); }
  image.free(); return ok;
 };
 const auto contact=[&](uint targetStage,uint targetRoom)->bool {
  for(uint d=0;d<_doors.size();++d) {
   const RoomDoor door=_doors[d]; if(door.stage!=targetStage || door.room!=targetRoom) continue;
   float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;
   for(const Math::Vector2d &p:door.polygon) { left=MIN(left,p.getX());right=MAX(right,p.getX());top=MIN(top,p.getY());bottom=MAX(bottom,p.getY()); }
   for(int band=0;band<30;++band) for(float x=left-40;x<=right+40;x+=10) for(float z=top-40;z<=bottom+40;z+=10) {
    float ground; if(!floorHeight(_collisionMesh,x,z,band*50,40,40,ground)) continue;
    Math::Vector3d feet(x,ground,z);moveInRoom(_collisionMesh,feet,Math::Vector3d());
    for(uint h=0;h<8;++h) if(facingDoor(_doors,feet,h*float(M_PI/4))==int(d)) { _playerPosition=feet;_playerYaw=h*float(M_PI/4);return true; }
   }
  }
  return false;
 };
 const auto enter=[&](uint targetStage,uint targetRoom)->bool {
  if(!contact(targetStage,targetRoom)) return false;
  useDoor();finish(true); if(_stage!=targetStage || _room!=targetRoom) {useDoor();finish(true);}
  return _stage==targetStage && _room==targetRoom;
 };
 const auto reach=[&](uint event)->bool {
  if(event>=_events.size()) return false; RoomEvent area=_events[event];if(area.areaType==18) area.areaType=17;
  float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;
  for(const Math::Vector2d &p:area.polygon) {left=MIN(left,p.getX());right=MAX(right,p.getX());top=MIN(top,p.getY());bottom=MAX(bottom,p.getY());}
  for(float x=left-100;x<=right+100;x+=10) for(float z=top-100;z<=bottom+100;z+=10) {
   float ground;if(!floorHeight(_collisionMesh,x,z,area.floor*50,40,40,ground)) continue;
   Math::Vector3d feet(x,ground,z);moveInRoom(_collisionMesh,feet,Math::Vector3d());
   for(uint h=0;h<8;++h) if(canReachEvent(area,feet,h*float(M_PI/4))) {_playerPosition=feet;_playerYaw=h*float(M_PI/4);return true;}
  }
  return false;
 };
 const auto approach=[&]()->bool {
  const Math::Vector3d target(-105,0,-300);
  for(uint i=0;i<500;++i) {
   if(insideAutomaticEvent(_events[4],_playerPosition)) return true;
   Math::Vector3d direction=target-_playerPosition;direction.y()=0;_playerYaw=atan2f(direction.x(),direction.z());_keys[0]=true;updatePlayer(100);_keys[0]=false;
  }
  return false;
 };
 if(acquired) {
  if(_stage!=1 || _room!=1 || !_progress.inventory.count(46) || !_progress.campaign.get(3,341) || !_progress.campaign.get(1,163)) return fail("Earned Armor Key route did not reach the Richard replay");
 } else {
  _progress.startChris(); if(!_progress.inventory.addKey(45,4) || !_progress.inventory.addKey(46,7) || !loadRoom()) return fail("Explicit owned-key fixture could not start");
 }
 if(_progress.campaign.get(1,116)) return fail("Richard replay unexpectedly started after the encounter");
 // Only doorway contact stances are controlled; real ADR locks/transfers run.
 if(acquired && (!enter(2,2) || !enter(1,6))) return fail("Earned Armor route did not return through the original west hall/main hall doors");
 if(!enter(2,4) || !enter(2,13) || _storyActors.size() || !approach()) return fail("Original Armor door and collision movement did not reach Richard's automatic region");
 const float initial=_progress.richardClock; _focusPaused=true;updateRichard(33);_focusPaused=false;updateRichard(0);
 if(_progress.richardClock!=initial || _progress.campaign.get(1,116)) return fail("Focus or zero-time advanced the first encounter");
 _progress.poisonClock=7.25f; // Isolated old-actor counter; no venom exposure is granted.
 if(acquired) {if(!updateRichard(33)) return fail("Normal update did not trigger the actual first encounter");}
 else if(!beginRichardEvent(kRichardEncounter,true,true)) return fail("Skipped first encounter failed");
 if(_stage!=2 || _room!=4 || !_progress.campaign.get(0,97) || !_progress.campaign.get(1,116) || _progress.richardClock!=7200 || _progress.poisonClock || _progress.inventory.count(78) || _progress.campaign.get(0,98)) return fail("First scene did not start the source timer and force ADR0 with a fresh actor clock");
 updateRichard(100);if(_progress.richardClock!=7200) return fail("The original east-hall pause was lost");
 if(!enter(2,13) || _storyActors.size()!=2 || !capture("richard-waiting-arrival.png")) return fail("Waiting Richard/Rebecca gameplay actors were not created");
 if(_doors[1].enabled || _events[3].areaType!=18 || !reach(3) || currentInteraction()!=3) return fail("Unresolved Richard quest did not replace the onward door with its source reminder area");
 interact();if(_dialogPages.empty()) return fail("The blocked door did not show the original Serum reminder");finish(true);
 const auto beforePose=_storyActors[0].pose; const float clock=_progress.richardClock;updateRichard(100);
 if(_progress.richardClock!=clock || _storyActors[0].frame<=0 || _storyActors[0].pose==beforePose) return fail("NPC motion or corridor timer pause failed");
 if(!loadBackground(3) || !capture("richard-waiting-npcs.png") || !reach(5) || !beginRichardEvent(kRichardReminder,true,true) || !_progress.campaign.get(0,100) || !capture("richard-reminder-return.png")) return fail("Original reminder interaction failed");
 {
  const bool wide=_wide; _wide=false;initGraphics(kSceneWidth, kSceneHeight,&format);
  const bool image=capture("richard-npcs-full.png");_wide=wide;initGraphics(kSceneWidth, screenHeight(_wide),&format);if(!image) return false;
 }
 if(!enter(2,4) || !enter(1,6)) return fail("Richard corridor did not return to the main hall");
 updateRichard(100);if(_progress.richardClock!=clock-3) return fail("Global timer did not resume outside the two paused rooms");
 const char *prefix="hd-richard-live-verify";
 if(!saveProgress(prefix) || !loadProgress(prefix) || _progress.richardClock!=clock-3) return fail("A normal disk load reset the rescue timer");
 if(!enter(2,2) || !enter(1,1) || !enter(1,0)) return fail("Original mansion doors did not reach the medical room");
 if(_pickups.size()!=1 || _pickups[0].item!=78 || _pickups[0].collectedBit!=128 || !pickupAvailable(_pickups[0],_progress) || !reach(4)) return fail("Story-gated original Serum pickup was unavailable");
 const float pausedClock=_progress.richardClock;
 for(uint mode=0;mode<8;++mode) {
  if(mode==0) _focusPaused=true;
  if(mode==1) _inventoryOpen=true;
  if(mode==2) _boxOpen=true;
  if(mode==3) _examineOpen=true;
  if(mode==4) _filesOpen=true;
  if(mode==5) _saveMenuMode=kSaveMenuLoad;
  if(mode==6) _dialogPages.push_back("pause");
  if(mode==7) _paused=true;
  updateRichard(100);
  if(_progress.richardClock!=pausedClock) return fail("A modal/focus pause advanced the rescue countdown");
  _focusPaused=_inventoryOpen=_boxOpen=_examineOpen=_filesOpen=_paused=false;_saveMenuMode=kSaveMenuNone;_dialogPages.clear();
 }
 const Inventory bag=_progress.inventory;
 while(_progress.inventory.add(34)) {}
 interact();finish(true);
 if(_progress.inventory.count(78) || _progress.campaign.get(3,128)) return fail("Full inventory collected the Serum");
 _progress.inventory=bag; interact();finish(false);
 if(_progress.inventory.count(78) || _progress.campaign.get(3,128)) return fail("Cancelled Serum pickup changed ownership");
 interact();finish(true);
 if(_progress.inventory.count(78)!=1 || !_progress.campaign.get(3,128) || pickupAvailable(_pickups[0],_progress) || !saveProgress(prefix)) return fail("Actual Serum collection or pending-rescue save failed");
 const float savedTimer=_progress.richardClock;
 if(!enter(1,1) || !enter(2,2) || !enter(1,6) || !enter(2,4) || !enter(2,13) || !approach()) return fail("Serum return route failed");
 if(!_storyActors.empty()) return fail("Source rescue entry incorrectly created waiting NPCs");
 const Common::Path game=ConfMan.getPath("path"); ConfMan.setPath("path",game.join("__missing_richard_destination__"));
 const bool missing=beginRichardEvent(kRichardRescue,true,true);ConfMan.setPath("path",game);
 if(missing || _progress.inventory.count(78)!=1 || _progress.campaign.get(0,98) || _progress.campaign.get(3,219)) return fail("Failed rescue preflight consumed Serum or granted success");
 if(acquired) { if(!updateRichard(33)) return fail("Normal update did not trigger the Serum return"); }
 else if(!beginRichardEvent(kRichardRescue,true,true)) return fail("Serum return scene failed");
 if(_stage!=1 || _room!=0 || _progress.inventory.count(78) || !_progress.campaign.get(0,98) || !_progress.campaign.get(3,219) || !_medicalAftermathPending) return fail("Rescue did not consume one Serum and hand off to the medical room");
 if(acquired) { if(!updateRichard(33)) return fail("Medical aftermath did not run through normal updates"); }
 else if(!beginMedicalAftermath(true,true)) return fail("Medical aftermath failed");
 if(_stage!=1 || _room!=1 || !_progress.campaign.get(0,64) || _medicalAftermathPending) return fail("Medical scene did not retain flag0/64 and force its original exit");
 if(!verifyMedicalGameplay()) return fail("Post-rescue Rebecca treatment sequence failed");
 if(!loadProgress(prefix) || _progress.richardClock!=savedTimer || _progress.inventory.count(78)!=1 || _progress.campaign.get(0,98)) return fail("Pre-rescue disk restore lost its clock or Serum");
 // Controlled source-clock updates, not a second invented outcome grant.
 for(uint i=0;i<3000 && _progress.richardClock>0;++i) updateRichard(100);
 if(_progress.richardClock || !_progress.inventory.count(78)) return fail("Carrying Serum prevented the original countdown from expiring");
 if(!enter(1,1) || !enter(2,2) || !enter(1,6) || !enter(2,4) || !enter(2,13) || _storyActors.size()!=1 || !reach(5) || !beginRichardEvent(kRichardDeath,true,true)) return fail("Late return did not create the dead NPC and play its outcome");
 if(!_progress.campaign.get(0,99) || _progress.campaign.get(0,98) || _progress.campaign.get(3,219) || _progress.inventory.count(78)!=1 || !capture("richard-late-return.png") || !saveProgress(prefix) || !loadProgress(prefix) || !_progress.campaign.get(0,99) || _storyActors.size()!=1) return fail("Death outcome or unspent Serum did not survive a disk load");
 if(!_doors[1].enabled || !enter(2,14) || !enter(2,13)) return fail("Resolved Richard outcome did not restore the original onward door and return route");
 for(const char *suffix:{"-a.sav","-b.sav"}) _system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
 _progress=original;if(!loadRoom(stage,room,&position,cut,yaw,&original)) return false;
 _campaignRandom=random;_enemies=enemies;_showInfo=info;_automaticCamera=automatic;
 debug("HD Richard gameplay: PASS: %s, real Armor/Sword locks and ADR room transfers, collision approach, original encounter/reminder/rescue/death and medical aftermath, saved global countdown and two-room pause, NPC original models/motions, full/cancelled/actual Serum128 pickup, missing-destination conservation, carried-Serum expiry and both disk outcomes; source campaign restored",acquired ? "actually earned Armor Key" : "explicit owned-key fixture");
 return true;
}
} }
