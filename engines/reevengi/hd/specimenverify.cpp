/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/beescenequeries.h"
#include "engines/reevengi/hd/beemotionverify.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifySpecimen(){
 const auto fail=[&](const char *message){warning("HD specimen detail: %s; phase%u action%u",_status.c_str(),_specimenRelease.phase,_specimenAction);_status=message;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=false;_automaticCamera=true;_roomMode=true;_gameMenuOpen=false;
 const auto finish=[&](bool accept){for(uint i=0;i<80 && !_dialogPages.empty();++i)closeDialog(accept);};
 const auto reread=[&](uint id){
  _inventoryOpen=true;_examineOpen=false;openFiles();if(!_filesOpen)return false;
  const auto files=collectedFiles();uint found=~0U;for(uint i=0;i<files.size();++i)if(files[i]==id)found=i;
  if(found==~0U)return false;_fileSelection=found;fileMenuKey(Common::KEYCODE_RETURN);
  if(_filesOpen || _inventoryOpen || _dialogPages.empty())return false;finish(true);
  const bool restored=_filesOpen && _inventoryOpen && _dialogPages.empty();fileMenuKey(Common::KEYCODE_ESCAPE);_inventoryOpen=false;return restored;
 };
 const auto stance=[&](uint event){const auto &e=_events[event];Math::Vector3d center;for(const auto &v:e.polygon)center+=Math::Vector3d(v.getX()*.25f,0,v.getY()*.25f);
  for(uint radius:{0U,35U,65U,90U,120U,150U})for(uint heading=0;heading<64;++heading){const float yaw=heading*float(M_PI/32);auto feet=center-Math::Vector3d(sinf(yaw)*radius,0,cosf(yaw)*radius);float floor;
   if(!floorHeight(_collisionMesh,feet.x(),feet.z(),0,40,40,floor))continue;feet.y()=floor;
   if(!canReachEvent(e,feet,yaw))continue;_playerPosition=feet;_playerYaw=yaw;return true;}return false;};
 const auto slot=[&](uint item){for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==item)return i;return ~0U;};
 uint32 inputTime=_system->getMillis();
 const auto key=[&](Common::KeyCode code,bool pressed){Common::Event event;event.type=pressed ? Common::EVENT_KEYDOWN:Common::EVENT_KEYUP;event.kbd.keycode=code;handleInputEvent(event,inputTime);};
 const auto pad=[&](uint action,bool pressed){Common::Event raw;raw.type=pressed ? Common::EVENT_CUSTOM_ENGINE_ACTION_START:Common::EVENT_CUSTOM_ENGINE_ACTION_END;raw.customType=kGamepadActionBase+action;_eventMan->pushEvent(raw);Common::Event event;for(uint i=0;i<64 && pollInputEvent(event);++i)handleInputEvent(event,inputTime);};
 // Match the ordinary main-loop order. The bee must be advanced exactly once,
 // through its room owner, rather than tested by direct hit/capture calls.
 const auto liveTick=[&](uint elapsed){_sound->update(elapsed);updateSpecimen(elapsed);updatePlayer(elapsed);updateEnemies(elapsed);updateGameOver(elapsed);return !_specimenNormal.failed && !_gameOver.active;};
 const auto capture=[&](const char *name)->uint{Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=_cameraIndex;
  const RoomProjection projection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight);
  drawSpecimen(image,projection,depth,flash);drawPickups(image,projection,depth,flash);
  if(_specimenNormal.active && !_specimenNormal.scripted && !specimenBeeCaptured()){
   Common::Array<Math::Vector3d> normals;if(!poseNormals(_playerMesh,_bones,_playerBonePose,normals)){image.free();return 0;}
   drawPlayer(image,_playerMesh,projection,_playerPosition,_playerYaw,depth,&_playerMaterials,&_playerTextures,&_pose,&flash,&normals);drawHandgun(image,projection,depth,flash);
  }
  uint pixels=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)pixels+=READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));
  if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());if(!out || !Image::writePNG(*out,image))pixels=0;}image.free();return pixels;};
 const char *prefix="openre-hd-specimen-verify";
 const Math::Vector3d arrival(250,0,-200);
 uint pixels=0,beePixels=0,stingVertices=0;bool partialReturnVerified=false;
 if(!_sound || !_sound->verifyBeeAudio(_status))return fail("Original bee audio failed native playback verification");
 for(uint fixture=0;fixture<5;++fixture){
  const uint difficulty=fixture<4 ? fixture:0;const bool female=fixture==4;
  const auto startCampaign=[&](){if(female)_progress.startJill(difficulty);else _progress.startChris(difficulty);};
  startCampaign();if(!loadRoom(2,10,&arrival,0,0) || !_specimen.loaded || _specimen.models.size()!=4 || _specimen.beeModel.motions.size()<=31)return fail("Original specimen-room resources did not load");
  if(_specimen.beeModel.motionChannels.size()!=_specimen.beeModel.motions.size() || _specimen.beeModel.signals.empty())return fail("Original bee channel/sequence metadata is absent");
  if(!fixture){
   if(!verifyBeeMotionResources(_specimen.beeModel,_status))return fail("Installed bee model binding/refresh replay refused");
   if(!_roomCollision)return fail("Original specimen room collision resource is missing");
   auto profile=sourceBeePathLineProfile();prepareBeePathLineProfile(profile);
   CollisionLineSceneNotification notification;notification.bound=true; // CE81B0 owns no callbacks.
   RouteActorRegistry unavailableActors; // This floor-only replay never claims actor enumeration.
   BeeSceneQueries query(0x20a,CrowRouteFilter(),_roomCollision->lineScene,profile,notification,unavailableActors,sourceCollisionLineConfig());
   BeeHeightContact contact;contact.normal=Math::Vector3d(2,3,4);
   if(!query.bodyHeight(30,Math::Vector3d(arrival.x(),-30,arrival.z()),contact) || !contact.classification || fabsf(contact.height-arrival.y())>.01f || contact.normal.y()<=0)return fail("Original bee height query did not reach the installed r20a floor");
   debug("HD bee scene: PASS actual r20a SBC floor height%.6f, classification%u, normal(%.4f,%.4f,%.4f); static height-query scope, actor routing/C8 lifetimes remain separate",contact.height,contact.classification,contact.normal.x(),contact.normal.y(),contact.normal.z());
  }
  if(!fixture){uint aux=0,markers=0,signals=0;for(const auto &resource:_specimen.beeModel.motionChannels){aux+=resource.auxiliaryCount;for(const auto &lane:resource.markerRuns){markers+=lane.size();for(const auto &run:lane)if(run.value)debug("HD bee MOT value: %08x duration%d",run.value,run.duration);}}for(uint clip=0;clip<_specimen.beeModel.signals.size();++clip){const auto &list=_specimen.beeModel.signals[clip];signals+=list.size();for(const auto &signal:list)debug("HD bee MSL: clip%u frame%u flags%02x sound%u",clip,signal.frame,signal.flags,signal.sound);}debug("HD bee resources: %u clips, %u auxiliary curves, %u MOT runs, %u MSL cues",_specimen.beeModel.motions.size(),aux,markers,signals);}
  for(uint cut:{0U,2U,3U,4U}){if(!loadBackground(cut))return false;pixels+=capture(Common::String::format("specimen-initial-%u-%u.png",difficulty,cut).c_str());}
  if(!female){
  Common::String letter;Common::Array<Common::String> letterPages;
  if(!difficulty)for(uint id:{1U,2U,4U,7U})if(!originalFileText(id,_progress.campaign,letter))return fail("Existing original file reference expansion regressed");
  if(!originalFileText(8,_progress.campaign,letter) || !messagePages(letter,letterPages) || letterPages.size()!=12 || specimenFileItem(_progress)!=208)return fail("Original full Researcher's Will did not resolve to twelve pages");
  // A missing referenced body must preserve the physical file and ownership.
  const auto fileMessages=_fileMessages;for(uint i=0;i<_fileMessages.size();++i)if(_fileMessages[i].label=="mes37"){_fileMessages.remove_at(i);break;}
  if(!stance(0))return fail("Original file pickup area is unreachable");interact();if(_progress.campaign.get(3,482) || !_dialogPages.empty())return fail("Broken file presentation consumed the Will");_fileMessages=fileMessages;
  while(_progress.inventory.add(34)){}const Inventory fullBag=_progress.inventory;interact();
  if(!_progress.campaign.get(3,482) || _dialogPages.empty() || memcmp(fullBag.slots,_progress.inventory.slots,sizeof(fullBag.slots)))return fail("Actual Researcher's Will read required bag space or failed acquisition");finish(true);
  if(!saveProgress(prefix) || !loadProgress(prefix) || !_progress.campaign.get(3,482) || specimenFileItem(_progress) || !reread(8))return fail("Acquired Will did not persist/reread through the real file menu");finish(true);
  if(!loadRoom(1,6) || !loadRoom(2,10,&arrival,0,0) || specimenFileItem(_progress))return fail("Will respawned after room return");
  }else if(specimenFileItem(_progress))return fail("Fresh Jill incorrectly received the Will before her original story gate");
  startCampaign();if(!loadRoom(2,10,&arrival,0,0))return false;
  if(specimenDisplayItem(_progress,0)!=116 || specimenDisplayItem(_progress,1)!=115 || !stance(3))return fail("Initial specimen and lure locations differ");
  interact();if(_specimenDialog!=1 || _specimenItem!=116)return fail("The insect wall has no original lure pickup prompt");finish(false);
  if(_progress.inventory.count(116) || _progress.campaign.get(3,140) || _progress.campaign.get(1,70))return fail("Cancelled take/switch changed puzzle ownership");
  while(_progress.inventory.add(34)){}if(!stance(2))return false;interact();finish(true);
  if(_progress.inventory.count(115) || _progress.campaign.get(3,139))return fail("Full bag consumed Bee Specimen");
  startCampaign();if(!loadRoom(2,10,&arrival,0,0) || !stance(1))return false;interact();finish(true);
  if(_progress.inventory.count(117)!=1 || !_progress.campaign.get(3,141))return fail("Actual Fishhook pickup failed");
  if(!stance(3))return false;interact();finish(true);
  if(_progress.inventory.count(116)!=1 || _progress.campaign.get(1,70))return fail("Lure pickup or wrong-switch result failed");
  if(!stance(2))return false;interact();finish(true);if(_progress.inventory.count(115)!=1)return fail("Actual Bee Specimen pickup failed");
  _inventoryOpen=true;_inventorySelection=slot(116);combineInventoryItems();_inventorySelection=slot(117);combineInventoryItems();_inventoryOpen=false;
  if(_progress.inventory.count(118)!=1 || _progress.inventory.count(116) || _progress.inventory.count(117))return fail("Owned Fishhook and Lure did not combine through inventory input");
  if(!stance(3))return false;_inventoryOpen=true;_inventorySelection=slot(115);useInventoryItem();finish(true);
  if(_progress.inventory.count(115) || specimenDisplayItem(_progress,0)!=115 || _progress.campaign.get(1,70))return fail("Original Bee Specimen placement failed");
  if(!stance(2))return false;_inventoryOpen=true;_inventorySelection=slot(118);useInventoryItem();finish(true);
  if(_progress.inventory.count(118) || !specimenReady(_progress))return fail("Hooked lure placement failed");
  if(!saveProgress(prefix) || !loadProgress(prefix) || !specimenReady(_progress) || _progress.campaign.get(1,70))return fail("Prepared reversible puzzle did not survive actual disk reload");
  if(!stance(3))return false;interact();closeDialog(false);if(_specimenDialog!=3)return fail("Declining Bee pickup did not expose the original switch choice");finish(true);
  if(!specimenBusy() || _specimenAction!=1)return fail("Correct switch did not start the original case mechanism");
  if(!fixture){const float prior=_specimenTime;_gameplayTime=GameplayTime();updateGameplayFrame(250);
   const float advanced=_specimenTime-prior;if(fabsf(advanced-7.5f)>.04f)return fail("250ms render frame lost specimen animation time");
   debug("HD animation timing: specimen 250ms advances %.3f source units (expected7.5)",advanced);_specimenTime=prior;_gameplayTime=GameplayTime();}
  const float clock=_specimenTime;_focusPaused=true;updateSpecimen(100);_focusPaused=false;if(clock!=_specimenTime)return fail("Mechanism advanced during focus pause");
  if(!fixture && ConfMan.hasKey("hd_verify_animation_wall_clock") && ConfMan.getBool("hd_verify_animation_wall_clock")){
   _gameplayTime=GameplayTime();const uint32 begin=_system->getMillis();uint32 last=begin,peak=0,frames=0;bool middle=false;
   while(_specimenAction==1 && _system->getMillis()-begin<15000){const uint32 now=_system->getMillis();updateGameplayFrame(now-last);last=now;
    const uint32 drawing=_system->getMillis();draw();peak=MAX(peak,_system->getMillis()-drawing);++frames;
    if(!middle && _specimenTime>=60 && _specimenAction==1){middle=true;capture("specimen-wall-clock-midpoint.png");}
    _system->delayMillis(1);
   }
   const uint32 duration=_system->getMillis()-begin;
   if(_specimenAction || !middle || duration<4000 || duration>5000+2*peak)return fail("Real rendered specimen animation missed its original duration");
   debug("HD animation wall clock: specimen original124/30 seconds, %ums active wall, %u rendered frames, peak draw%ums, source completion PASS",duration,frames,peak);
  }else{
   for(uint i=0;i<22;++i)updateSpecimen(100);if(!loadBackground(2))return false;capture(Common::String::format("specimen-case-moving-%u.png",difficulty).c_str());skipSpecimen();
  }
  if(!_progress.campaign.get(1,70) || _progress.campaign.get(1,79) || _events[13].enabled)return fail("Case completion skipped the bee-release gate");
  if(!saveProgress(prefix) || !loadProgress(prefix) || !_progress.campaign.get(1,70) || _progress.campaign.get(1,79))return fail("Solved case did not survive native disk reload");
  if(!stance(3))return false;const uint health=_progress.health,enemyCue8=_sound->beeCueCount(8);interact();if(_specimenAction!=2)return fail("Solved collection did not trigger original bee emergence");
  Common::Array<Math::Vector3d> initialPlayerPose,initialBeePose;Math::Vector3d initialPlayerPosition,initialBeePosition;uint movingPlayer=0,movingBee=0;bool middleCaptured=false;
  for(uint i=0;i<1500 && specimenBusy();++i){
   if(!updateSpecimen(100))return fail("Original bee release rejected a real model/frame update");
   if(_specimenRelease.phase==5 && !_specimenPlayerPose.empty()){
    if(initialPlayerPose.empty()){initialPlayerPose=_specimenPlayerPose;initialBeePose=_specimenBee.pose;initialPlayerPosition=_specimenPlayerTransform.position;initialBeePosition=_specimenBeeTransform.position;}
    else{
     for(uint v=0;v<initialPlayerPose.size();++v)movingPlayer+=(initialPlayerPose[v]-initialPlayerPosition-(_specimenPlayerPose[v]-_specimenPlayerTransform.position)).length()>.01f;
     for(uint v=0;v<initialBeePose.size();++v)movingBee+=(initialBeePose[v]-initialBeePosition-(_specimenBee.pose[v]-_specimenBeeTransform.position)).length()>.01f;
     const float middle=female ? MIN(45.f,float(_motions[25].frames-1)*.5f):45.f;
     if(_motionFrame>=middle && !middleCaptured){beePixels+=capture(Common::String::format("specimen-paired-middle-%u-%u.png",female,difficulty).c_str());middleCaptured=true;}
    }
   }
   if(i==20 || (_specimenRelease.phase==5 && _motionFrame==0))beePixels+=capture(Common::String::format("specimen-bee-%u-%u.png",difficulty,i).c_str());
  }
  if(_specimenRelease.painDelay==0 && _sound->beeCueCount(8)!=enemyCue8+1)return fail("Original delayed bank2/em03 cue8 was not played exactly once");
  if(!movingPlayer || !movingBee || !middleCaptured)return fail("Original paired player/bee skeletal poses did not animate beyond actor translation");stingVertices+=movingPlayer+movingBee;
  if(specimenBusy() || !_specimenRelease.complete || !_progress.campaign.get(1,79) || _progress.health+10!=health || !_events[13].enabled)return fail("Bee sting did not complete with exact damage and crest-area enable");
  if(!stance(13))return false;interact();finish(false);if(_progress.inventory.count(57))return fail("Cancelled Wind Crest pickup changed ownership");
  while(_progress.inventory.add(34)){}interact();finish(true);if(_progress.inventory.count(57) || _progress.campaign.get(3,138))return fail("Full bag consumed Wind Crest");
  _progress.inventory.remove(_progress.inventory.capacity-1);interact();finish(true);
  if(_progress.inventory.count(57)!=1 || !_progress.campaign.get(3,138))return fail("Wind Crest was not acquired through the real puzzle");
  if(!saveProgress(prefix) || !loadProgress(prefix) || _progress.inventory.count(57)!=1 || !_progress.campaign.get(1,79) || _events[13].enabled)return fail("Completed puzzle/reward did not survive native disk reload");
  //4E9FA0(1) selects normal EMS pattern1 after release. Verify the actual
  // living actor before exercising its complete ordinary fight below.
  if(!loadRoom(1,6) || !loadRoom(2,10,&arrival,0,0) || !_progress.campaign.get(1,79) || _progress.campaign.get(2,262) || _events[13].enabled || _progress.inventory.count(57)!=1)return fail("Room return repeated the reward or invented bee defeat");
  if(!_specimenNormal.initialized || !_specimenNormal.active || _specimenNormal.actor.health<=0 || _specimenNormal.actor.health!=_specimenNormal.actor.maxHealth)return fail("Released living bee did not return through its real normal actor owner");
  const auto originalPosition=_specimenNormal.actor.position;const uint beforeAttack=_progress.health;
  bool captured=false,escaped=false,damaged=false,mashed=false;
  for(uint i=0;i<900 && !(captured && escaped && damaged && mashed);++i){
   const uint priorMash=_specimenNormal.playerCapture.capture.mash54;bool sentMash=false;
   if(specimenBeeCaptured()){
    if(_specimenNormal.playerCapture.captureProfile1608!=9)return fail("Live bee used the wrong player capture profile");captured=true;
    sentMash=true;
    if(female){pad(kPadUp,true);pad(kPadUp,false);}else {key(Common::KEYCODE_w,true);key(Common::KEYCODE_w,false);}
   }
   if(!liveTick(100))return fail("Live bee pursuit/capture failed its real scene owner");
   if(sentMash && _specimenNormal.playerMashPressed)return fail("Bee struggle edge leaked past its source input frame");
   mashed|=sentMash && _specimenNormal.playerCapture.capture.mash54>priorMash;
   escaped|=captured && !specimenBeeCaptured();damaged|=_progress.health<beforeAttack;
  }
  if(!captured || !escaped || !damaged || !mashed || !_specimenNormal.playerGameFlagClears || (_specimenNormal.actor.position-originalPosition).length()<10)return fail("Live bee did not pursue, damage, capture and register real struggle input/player flag5 before release");
  const auto pausedPosition=_specimenNormal.actor.position;const float pausedFrame=_specimenNormal.model.slots[0].frame;const uint pausedHealth=_progress.health;
  for(uint mode=0;mode<3;++mode){_focusPaused=mode==0;_gameMenuOpen=mode==1;_inventoryOpen=mode==2;
   if(!liveTick(200) || _specimenNormal.actor.position!=pausedPosition || _specimenNormal.model.slots[0].frame!=pausedFrame || _progress.health!=pausedHealth)return fail("Normal bee advanced during focus/menu/inventory pause");
   _focusPaused=_gameMenuOpen=_inventoryOpen=false;
  }
  if(!fixture){
   _inventoryOpen=true;_inventorySelection=slot(2);useInventoryItem();_inventoryOpen=false;
   if(_progress.equippedWeapon!=2)return fail("Chris could not equip his actual starting knife");
   bool knifeHit=false;
   for(uint i=0;i<900 && !knifeHit;++i){
    if(specimenBeeCaptured()){key(Common::KEYCODE_w,true);key(Common::KEYCODE_w,false);}
    else {const auto relative=_specimenNormal.actor.position-_playerPosition;_playerYaw=atan2f(relative.x(),relative.z());key(Common::KEYCODE_LCTRL,true);key(Common::KEYCODE_DOWN,relative.y()<50.f);key(Common::KEYCODE_SPACE,true);}
    const int32 before=_specimenNormal.actor.health;if(!liveTick(100))return fail("Actual bee knife strike failed its native scene owner");
    if(_specimenNormal.actor.health<before){if(before-_specimenNormal.actor.health!=250)return fail("Actual Chris knife hit did not apply the original bee class1 damage");knifeHit=true;}
   }
   key(Common::KEYCODE_SPACE,false);key(Common::KEYCODE_DOWN,false);key(Common::KEYCODE_LCTRL,false);
   if(!knifeHit || _specimenNormal.actor.health<=0 || _progress.campaign.get(2,262))return fail("Actual native knife could not wound the living bee");
   if(!saveProgress(prefix) || !loadProgress(prefix) || !_specimenNormal.active || _specimenNormal.actor.health!=_specimenNormal.actor.maxHealth || _progress.campaign.get(2,262))return fail("Knife-wounded living bee failed the original fresh-health reload");
   debug("HD bee knife: PASS actual starting knife/equip/attack/contact/queuedclass1/250damage and living reload");
  }
  // A finite native weapon fixture: acquired through the real inventory API,
  // equipped through normal input, then fired through the real player update.
  // No enemy health, hit queue, capture state or defeat flags are granted.
  if(slot(3)==~0U){const uint herb=slot(34);if(herb!=~0U)_progress.inventory.remove(herb);if(!_progress.inventory.addHandgun(15))return fail("Private finite-handgun fixture could not acquire a bag slot");}
  _inventoryOpen=true;_inventorySelection=slot(3);
  if(_progress.equippedWeapon==3){useInventoryItem();if(_progress.equippedWeapon)return fail("Native inventory could not unequip Jill's starting handgun");}
  useInventoryItem();_inventoryOpen=false;
  const uint roundsAtStart=_progress.handgunRounds();if(!roundsAtStart || _progress.equippedWeapon!=3)return fail("Private handgun fixture did not equip through native inventory");
  uint shots=0,hits=0;bool partialChecked=false;
  for(uint i=0;i<1800 && _specimenNormal.actor.health>0 && _progress.health;++i){
   if(specimenBeeCaptured()){key(Common::KEYCODE_w,true);key(Common::KEYCODE_w,false);}
   else {const auto relative=_specimenNormal.actor.position-_playerPosition;_playerYaw=atan2f(relative.x(),relative.z());key(Common::KEYCODE_LCTRL,true);key(Common::KEYCODE_DOWN,relative.y()<50.f);key(Common::KEYCODE_SPACE,true);}
   const int32 oldHP=_specimenNormal.actor.health;const uint rounds=_progress.handgunRounds();
   if(!liveTick(100))return fail("Actual finite-handgun bee fight failed its native owner");
   shots+=_progress.handgunRounds()<rounds;hits+=_specimenNormal.actor.health<oldHP;
   if(!partialChecked && _specimenNormal.actor.health>0 && _specimenNormal.actor.health<_specimenNormal.actor.maxHealth && !specimenBeeCaptured()){
    partialChecked=partialReturnVerified=true;key(Common::KEYCODE_SPACE,false);key(Common::KEYCODE_DOWN,false);key(Common::KEYCODE_LCTRL,false);
    if(_progress.campaign.get(2,262) || !saveProgress(prefix) || !loadProgress(prefix) || !_specimenNormal.active || _specimenNormal.actor.health!=_specimenNormal.actor.maxHealth)return fail("A partial bee hit became a defeat or failed the source fresh-health disk return");
    if(!loadRoom(1,6) || !loadRoom(2,10,&arrival,0,0) || !_specimenNormal.active || _specimenNormal.actor.health!=_specimenNormal.actor.maxHealth || _progress.campaign.get(2,262))return fail("Living damaged bee did not return with fresh source health");
   }
  }
  key(Common::KEYCODE_SPACE,false);key(Common::KEYCODE_DOWN,false);key(Common::KEYCODE_LCTRL,false);
  if(_specimenNormal.actor.health>0 || !_progress.campaign.get(2,262) || !shots || !hits || shots>roundsAtStart || !_progress.health){
   debug("HD bee live failure: sex%u difficulty%u playerHP%u beeHP%d max%d action%u/%u/%u position%.2f,%.2f,%.2f shots%u hits%u rounds%u",female,difficulty,_progress.health,_specimenNormal.actor.health,_specimenNormal.actor.maxHealth,_specimenNormal.actor.primary,_specimenNormal.actor.action,_specimenNormal.actor.phase,_specimenNormal.actor.position.x(),_specimenNormal.actor.position.y(),_specimenNormal.actor.position.z(),shots,hits,_progress.handgunRounds());
   capture("specimen-live-failure.png");return fail("Live bee could not be defeated through actual finite gunfire");
  }
  for(uint i=0;i<150 && _specimenNormal.actor.primary!=3;++i)if(!liveTick(100))return fail("Fatally shot bee failed its actual fall/death transition");
  if(_specimenNormal.actor.primary!=3)return fail("Fatally shot bee remained suspended instead of completing its source fall");
  beePixels+=capture(Common::String::format("specimen-live-defeat-%u-%u.png",female,difficulty).c_str());
  if(!saveProgress(prefix) || !loadProgress(prefix) || !_progress.campaign.get(2,262) || _specimenNormal.active || !loadRoom(1,6) || !loadRoom(2,10,&arrival,0,0) || _specimenNormal.active || !_progress.campaign.get(2,262) || _progress.inventory.count(57)!=1)return fail("Ordinary dead bee/reward failed actual disk and room retention");
  debug("HD bee live: PASS sex%u difficulty%u actual pursuit/capture9/movement escape/damage, inputMash%u, modal pauses, %u finite shots/%u hits, partialFreshReturn%u, source fall/death and disk/revisit",female,difficulty,mashed,shots,hits,partialChecked);
  debug("HD specimen: difficulty%u sex%u real hook/lure/bee collect, two-way runtime recipe, actual placement/switch, original case/paired bee clips/sting10, crest and disk/room persistence PASS",difficulty,female);
 }
 // Original later Jill initializer produces228 only under its real story
 // branch. This isolated state fixture does not play/grant the Barry event.
 _progress.startJill();_progress.campaign.set(0,98);if(specimenFileItem(_progress)!=228 || !loadRoom(2,10,&arrival,0,0) || !stance(0))return fail("Original torn-file branch did not select world228");
 interact();if(!_progress.campaign.get(3,490) || _progress.campaign.get(3,482) || _progress.campaign.get(0,64))return fail("Torn-file read granted the wrong source flags");finish(true);
 Common::String torn;Common::Array<Common::String> tornPages;if(!collectedFileText(28,torn) || !messagePages(torn,tornPages) || tornPages.size()!=5 || !reread(28))return fail("Torn Researcher's Will did not resolve/reread its five pages");finish(true);
 if(!saveProgress(prefix) || !loadProgress(prefix) || !_progress.campaign.get(3,490) || specimenFileItem(_progress))return fail("Torn Will acquisition failed disk retention");
 for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
 if(pixels<50 || beePixels<50)return fail("Original specimen objects or bee cinematic are invisible");
 if(!partialReturnVerified)return fail("No actual nonlethal gun hit exercised living bee disk/room return");
 debug("HD specimen file: PASS full twelve/torn five pages, actual Files input/reread, full bag, failed presentation conservation and disk/room retention; %u paired skeletal vertex changes beyond actor translation",stingVertices);
 debug("HD specimen: PASS both characters/four Chris difficulties, %u object/%u bee/player pixels, original17 areas, wrong/cancel/full/actual inventory combination, placements, switch mechanism, scripted emergence and10damage, crest acquisition, actual normal bee fight/keyboard+controller escape, pauses and live/dead disk/revisit; controlled diagnostic room arrivals/stances, finite weapon fixture and native animation adapter; full campaign remains unfinished",pixels,beePixels);return true;
}
} }
