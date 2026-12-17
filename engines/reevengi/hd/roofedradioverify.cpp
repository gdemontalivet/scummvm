/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cinematic.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/events.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyRoofedRadio(){
 // Private diagnostic only. The existing cinematic verifier must exercise
 // actual full/skip/pause input; interactive playback cannot inject these.
 if(!ConfMan.getBool("hd_probe_headless")){_status="Roofed radio replay requires headless verification input";return false;}
 struct ConfigurationRestore {
  bool hadSkip,skip,hadPath;Common::Path path;
  ConfigurationRestore():hadSkip(ConfMan.hasKey("hd_verify_roofed_radio_skip",Common::ConfigManager::kTransientDomain)),
   skip(hadSkip?ConfMan.getBool("hd_verify_roofed_radio_skip",Common::ConfigManager::kTransientDomain):false),
   hadPath(ConfMan.hasKey("path",Common::ConfigManager::kTransientDomain)),
   path(hadPath?ConfMan.getPath("path",Common::ConfigManager::kTransientDomain):Common::Path()){}
  void restorePath()const{if(hadPath)ConfMan.setPath("path",path,Common::ConfigManager::kTransientDomain);else ConfMan.removeKey("path",Common::ConfigManager::kTransientDomain);}
  ~ConfigurationRestore(){restorePath();if(hadSkip)ConfMan.setBool("hd_verify_roofed_radio_skip",skip,Common::ConfigManager::kTransientDomain);else ConfMan.removeKey("hd_verify_roofed_radio_skip",Common::ConfigManager::kTransientDomain);}
 } configuration;
 struct PrivateSaveCleanup {
  Common::SaveFileManager *manager;
  explicit PrivateSaveCleanup(Common::SaveFileManager *m):manager(m){}
  ~PrivateSaveCleanup(){for(const char *name:{"openre-hd-roofed-radio-failure-verify","openre-hd-roofed-radio-full-verify","openre-hd-roofed-radio-skip-verify"})for(const char *suffix:{"-a.sav","-b.sav"})manager->removeSavefile(Common::String(name)+suffix);}
 } saves(_system->getSavefileManager());
 const Common::Path game=ConfMan.getPath("path");
 const auto fail=[&](const char *message){
  const auto *n=_roofedPassage.get();
  warning("HD roofed radio detail: %s; %s; r%u%02x cut%u feet(%.3f,%.3f,%.3f) hp%u flags69=%u/175=%u/335=%u/130=%u previous%08x callback1=%u area3=%u tasks105=%u/%u/active%u tasks106=%u/%u/active%u prepared%u completed%u count%u",message,_status.c_str(),_stage,_room,_cameraIndex,_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),_progress.health,_progress.campaign.get(3,69),_progress.campaign.get(1,175),_progress.campaign.get(3,335),_progress.campaign.get(0,130),n?n->sourcePrevious:0,n?n->callbacks[1]:0,_events.size()>3?_events[3].enabled:0,n?n->tasks[5].callback:0,n?n->tasks[5].phase:0,n?n->active[5]:0,n?n->tasks[6].callback:0,n?n->tasks[6].phase:0,n?n->active[6]:0,n?n->scenePrepared:0,n?n->sceneCompleted:0,n?n->sceneCompletions:0);
  _status=message;return false;
 };
 const auto equalProgress=[&](const ProgressState &a,const ProgressState &b){Common::Array<byte> x,y;return encodeProgress(a,x,_status)&&encodeProgress(b,y,_status)&&x==y;};
 const auto capture=[&](const Common::String &name){
  if(!ConfMan.hasKey("hd_transition_capture") || ConfMan.get("hd_transition_capture").empty())return true;
  draw();Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());return out&&Image::writePNG(*out,_scene);
 };
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);
 _wide=false;_roomMode=true;_automaticCamera=true;_automaticMotion=true;_paused=_focusPaused=_gameMenuOpen=false;_showInfo=false;
 const auto key=[&](Common::KeyCode code,bool down){uint32 input=_system->getMillis();Common::Event e;e.type=down?Common::EVENT_KEYDOWN:Common::EVENT_KEYUP;e.kbd.keycode=code;handleInputEvent(e,input);};
 // Locate only an authored, supported contact for the declared starting
 // checkpoint's ADR4. No destination, progression result or lock is patched.
 const auto startAtOriginalDoor=[&](){
  _progress.startJill(1);
  // Explicit later-story checkpoint. These are input preconditions, not
  // acquisition outcomes of the radio replay. Do not set335/130 or dog defeat.
  _progress.campaign.set(3,69);_progress.campaign.set(1,175);
  // Authored reciprocal ADR arrival, already exercised by the continuous
  // early-route replays. The doorway polygon center has no floor support.
  const Math::Vector3d initial(-384.613037109375f,.1118530035f,-377.1609191894531f);
  if(!loadRoom(1,0x0a,&initial,4,-float(M_PI/2)) || _doors.size()<=4)return false;
  const RoomDoor &door=_doors[4];
  if(!door.enabled || door.stage!=1 || door.room!=0x1a || door.cut!=0 || door.key!=128 || door.page || _itemRules.door(door.key,door.page,_progress).action!=kDoorOpen)return false;
  return facingDoor(_doors,_playerPosition,_playerYaw)==4 && !_progress.campaign.get(3,335)&&!_progress.campaign.get(0,130)&&!_progress.inventory.count(79);
 };
 const auto acceptedEntry=[&](){
  useDoor();return _stage==1&&_room==0x1a&&_roofedPassage&&_roofedPassage->loaded&&!_roofedPassage->failed&&
   _roofedPassage->sourcePrevious==0x0001000aU&&_roofedPassage->callbacks[1]==106&&_events.size()==8&&_events[3].enabled&&_events[3].type==0&&_events[3].number==1&&_events[3].areaType==0&&
   !_roofedPassage->scenePrepared&&!_roofedPassage->sceneCompletions&&!_progress.campaign.get(3,335)&&!_progress.campaign.get(0,130)&&_enemies.actors.empty();
 };
 // Walk from the real ADR arrival to the original automatic quad. Holding
 // forward uses production updatePlayer/collision/camera. Only steering yaw
 // is supplied by the existing source route graph, as in openingverify.
 const auto walkToRadioContact=[&](uint &steps,float &distance){
  if(!_roofedPassage || _events.size()!=8 || insideAutomaticEvent(_events[3],_playerPosition))return false;
  const RoomEvent area=_events[3];Math::Vector3d goal;bool found=false;float best=1.0e20f;
  for(float x=-260;x<=160;x+=10)for(float z=-105;z<=-65;z+=10){float y;if(!floorHeight(_collisionMesh,x,z,0,40,40,y))continue;Math::Vector3d p(x,y,z),supported=p;moveInRoom(_collisionMesh,supported,Math::Vector3d());if(!insideAutomaticEvent(area,p)||(supported-p).length()>.1f)continue;
   const float dx=x-_playerPosition.x(),dz=z+85;const float score=dx*dx+dz*dz;if(score<best){best=score;goal=p;found=true;}}
  if(!found)return false;RouteState route;steps=0;distance=0;uint stagnant=0;
  for(uint i=0;i<1600;++i){
   if(insideAutomaticEvent(area,_playerPosition))return steps>0&&distance>100;
   if(!_roofedPassage || _roofedPassage->failed || roofedPassageBusy() || _progress.campaign.get(0,130) || _progress.campaign.get(3,335))return false;
   Math::Vector3d waypoint;if(!routeWaypoint(_roomRoutes,_collisionMesh,_playerPosition,goal,route,waypoint))return false;
   const Math::Vector3d toward=waypoint-_playerPosition;if(toward.length()<.001f)return false;_playerYaw=atan2f(toward.x(),toward.z());
   // Same main-loop order: automatic room owner first, then player movement.
   _sound->update(100);updateRoofedPassage(100);const auto before=_playerPosition;key(Common::KEYCODE_w,true);updatePlayer(100);key(Common::KEYCODE_w,false);updateEnemies(100);updateCorpseMemory(100);
   const float moved=(_playerPosition-before).length();if(moved>50)return false;distance+=moved;++steps;stagnant=moved<.01f?stagnant+1:0;if(stagnant>40)return false;
   if(_stage!=1 || _room!=0x1a || !_progress.health)return false;
  }
  return false;
 };
 uint full=0,skipped=0,failureProofs=0,totalSteps=0;float walked=0;
 for(uint mode=0;mode<3;++mode){
  const bool skip=mode==2;ConfMan.setBool("hd_verify_roofed_radio_skip",skip,Common::ConfigManager::kTransientDomain);
  if(!startAtOriginalDoor())return fail("Later Jill checkpoint has no supported original r10a ADR4 contact");
  const ProgressState departure=_progress;const CampaignRandom rng=_campaignRandom;const auto feet=_playerPosition;const float yaw=_playerYaw;const uint cut=_cameraIndex;
  if(mode==0){
   // Actual door ingress with missing destination resources must not publish
   // a partial room, change inventory/story or consume shared campaign RNG.
   ConfMan.setPath("path",game.join("openre-missing-roofed-radio-resources"),Common::ConfigManager::kTransientDomain);useDoor();configuration.restorePath();
   if(_stage!=1 || _room!=0x0a || _cameraIndex!=cut || (_playerPosition-feet).length()>.001f || _playerYaw!=yaw || !equalProgress(departure,_progress) || memcmp(&rng,&_campaignRandom,sizeof(rng)))return fail("Failed radio-route destination loading published progress or room state");
   ++failureProofs;
  }
  if(!acceptedEntry())return fail("Original r10a ADR4 did not publish the eligible Jill passage/radio callback");
  uint steps=0;float distance=0;if(!walkToRadioContact(steps,distance))return fail("Actual passage walking/collision route did not reach original automatic AEV3");totalSteps+=steps;walked+=distance;
  if(!insideAutomaticEvent(_events[3],_playerPosition) || _progress.campaign.get(3,335) || _progress.campaign.get(0,130))return fail("Radio acquisition preceded its original automatic contact");
  const auto contactFeet=_playerPosition;const float contactYaw=_playerYaw;const uint returnCut=_cameraIndex;
  // Native106 forwards into queued105; it must not itself award the radio.
  _sound->update(100);updateRoofedPassage(100);
  if(!_roofedPassage || _roofedPassage->failed || _events[3].enabled || !_roofedPassage->active[5] || _roofedPassage->active[6] || _roofedPassage->scenePrepared || _roofedPassage->sceneCompletions || _progress.campaign.get(3,335) || _progress.campaign.get(0,130))return fail("Automatic106 did not forward once into uncompleted105");
  const ProgressState beforeScene=_progress;const Inventory inventory=beforeScene.inventory;const ItemBox box=beforeScene.itemBox;
  const char *prefix=mode==0?"openre-hd-roofed-radio-failure-verify":skip?"openre-hd-roofed-radio-skip-verify":"openre-hd-roofed-radio-full-verify";
  if(saveProgress(prefix) || !equalProgress(beforeScene,_progress))return fail("Pending original radio scene was saved or altered campaign progress");
  if(mode==0){
   // Preflight has already succeeded on ingress. Fail the actual bridge's
   // independent playback acquisition, after106 queued105 and before105's
   // SceneRequest. No task, completion/status bit or outcome is injected.
   ConfMan.setPath("path",game.join("openre-missing-roofed-radio-resources"),Common::ConfigManager::kTransientDomain);updateRoofedPassage(100);configuration.restorePath();
   if(!_roofedPassage || !_roofedPassage->failed || !_roofedPassage->scenePrepared || _roofedPassage->sceneCompleted || _roofedPassage->sceneCompletions || !equalProgress(beforeScene,_progress) || memcmp(&inventory,&_progress.inventory,sizeof(inventory)) || memcmp(&box,&_progress.itemBox,sizeof(box)))return fail("Failed actual radio playback fabricated completion or changed story/inventory");
   ++failureProofs;debug("HD roofed radio: PASS missing ingress and actual SceneRequest failure conservation; no335/130/79 outcomes");continue;
  }
  // This invokes the live bridge and the existing cinematic's own full vs
  // explicit-skip/focus verification. No diagnostic-only completion override.
  updateRoofedPassage(100);
  if(!_roofedPassage || _roofedPassage->failed || !_roofedPassage->scenePrepared || !_roofedPassage->sceneCompleted || _roofedPassage->sceneCompletions!=1 || _roofedPassage->active[5] || _roofedPassage->active[6] || roofedPassageBusy() || !_progress.campaign.get(3,335) || !_progress.campaign.get(0,130) || _events[3].enabled || _cameraIndex!=returnCut || _roofedPassage->sceneReturnCamera!=returnCut || (_playerPosition-contactFeet).length()>.001f || _playerYaw!=contactYaw || _progress.health!=beforeScene.health)return fail("Real radio movie did not complete once with original camera/player/story handoff");
  ProgressState expected=beforeScene;expected.campaign.set(3,335);expected.campaign.set(0,130);
  if(!equalProgress(expected,_progress) || memcmp(&inventory,&_progress.inventory,sizeof(inventory)) || memcmp(&box,&_progress.itemBox,sizeof(box)) || _progress.inventory.count(79))return fail("Radio scene changed unrelated progress or granted a nonexistent inventory gift");
  if(!capture(skip?"roofed-radio-skip-return.png":"roofed-radio-full-return.png"))return fail("Radio return capture failed");
  if(!saveProgress(prefix) || !loadProgress(prefix) || !_roofedPassage || _roofedPassage->failed || !_progress.campaign.get(3,335) || !_progress.campaign.get(0,130) || _roofedPassage->callbacks[1] || _events[3].enabled || _roofedPassage->scenePrepared || _roofedPassage->sceneCompletions || memcmp(&inventory,&_progress.inventory,sizeof(inventory)) || memcmp(&box,&_progress.itemBox,sizeof(box)))return fail("Private disk reload lost radio state or re-registered its contact");
  const ProgressState restored=_progress;
  for(uint i=0;i<8;++i){_sound->update(100);updateRoofedPassage(100);}
  if(!_roofedPassage || _roofedPassage->failed || _roofedPassage->sceneCompletions || _roofedPassage->active[5] || _roofedPassage->active[6] || _events[3].enabled || !equalProgress(restored,_progress))return fail("Acquired radio replayed or changed durable progress after actual reload");
  if(skip)++skipped;else++full;
  debug("HD roofed radio %s: PASS real r10a ADR4, %u ordinary walking steps/%.2f units to source AEV3, actual106->105/full cinematic bridge, camera/controller handoff,335/130-only acquisition and private disk replay suppression",skip?"skipped":"full",steps,distance);
 }
 if(full!=1 || skipped!=1 || failureProofs!=2)return fail("Radio verifier omitted an actual completion/failure branch");
 debug("HD roofed radio: PASS full%u skip%u resource failures%u, %u normal walking steps/%.2f units. Declared Helmet/dog-seen checkpoint only; no radio outcome fixture, no inventory grant, no user save access.",full,skipped,failureProofs,totalSteps,walked);
 return true;
}
} }
