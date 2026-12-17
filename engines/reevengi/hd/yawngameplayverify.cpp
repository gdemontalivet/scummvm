/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"

namespace Reevengi { namespace HD {
bool ProbeEngine::verifyYawnGameplay(){
 const auto fail=[&](const char *message){
  const auto *n=_yawnScene.get();
  warning("HD Yawn gameplay detail: %s; %s; player %.3f %.3f %.3f hp%u; entry%u owner%u op%x action%u/%u/%u hp%d hits%u contacts%u",message,_status.c_str(),
   _playerPosition.x(),_playerPosition.y(),_playerPosition.z(),_progress.health,n ? n->entry.phase:0,n ? n->ownerStage:0,n ? n->lastOperation:0,
   n ? n->control.damage.primary:0,n ? n->control.damage.substate:0,n ? n->control.damage.phase:0,n ? n->control.damage.health:0,n ? n->damageHits:0,n ? n->contacts:0);
  _status=message;return false;
 };
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);
 _wide=false;_roomMode=true;_paused=_focusPaused=false;_automaticCamera=true;_gameMenuOpen=false;
 const auto finish=[&](bool accept){for(uint i=0;i<80 && !_dialogPages.empty();++i)closeDialog(accept);};
 uint32 inputTime=_system->getMillis();
 const auto key=[&](Common::KeyCode code,bool pressed){Common::Event event;event.type=pressed ? Common::EVENT_KEYDOWN:Common::EVENT_KEYUP;event.kbd.keycode=code;handleInputEvent(event,inputTime);};
 const auto release=[&](){for(auto code:{Common::KEYCODE_w,Common::KEYCODE_s,Common::KEYCODE_r,Common::KEYCODE_LCTRL,Common::KEYCODE_SPACE,Common::KEYCODE_UP,Common::KEYCODE_DOWN})key(code,false);};
 // Preserve the ordinary frame ordering: enemy queue before the player and
 // its weapon; a weapon packet is consumed by the following boss frame.
 const auto tick=[&](uint elapsed){
  if(_gameMenuOpen)return _yawnScene && !_yawnScene->failed;
  _sound->update(elapsed);updateYawn(elapsed);updateNativeWeather(elapsed);updateRoomAmbience(elapsed);
  if(!_focusPaused)updatePlayer(elapsed);updateEnemies(elapsed);updateGameOver(elapsed);
  return _yawnScene && !_yawnScene->failed;
 };
 const auto capture=[&](const Common::String &name){
  Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;
  ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=_cameraIndex;
  drawYawn(image,RoomProjection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight),depth,flash);
  uint pixels=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)pixels+=READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));
  if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());if(!out || !Image::writePNG(*out,image))pixels=0;}
  image.free();return pixels;
 };
 const char *prefix="openre-hd-yawn-gameplay-verify";
 uint totalShots=0,totalHits=0,totalPixels=0,walks=0;
 if(!_sound || !_sound->verifyYawnAudio(_status) || !_sound->verifyAtticMusic(_status))return fail("Original attic effects/music failed native playback");
 for(uint difficulty=0;difficulty<4;++difficulty){
  release();_gameOver=GameOverState();_progress.startChris(difficulty);
  // A declared late-mansion loadout checkpoint. These finite owned objects
  // do not grant any Yawn intro, damage, capture, health or defeat state.
  if(!_progress.inventory.addKey(47,1) || !_progress.inventory.add(6) || !_progress.inventory.add(18,36,999))return fail("Private Shield/finite-shotgun fixture could not fit the bag");
  const Math::Vector3d corridor(207.430374f,99.56337f,202.69359f);
  if(!loadRoom(2,14,&corridor,2,-float(M_PI/2)) || _doors.size()!=4 || _doors[1].room!=16)return fail("Original attic approach/Shield door is absent");
  const auto door=_doors[1];bool reachable=false;
  for(auto point:door.polygon)for(float dx=-30;dx<=30 && !reachable;dx+=10)for(float dz=-30;dz<=30 && !reachable;dz+=10){
   float ground;if(!floorHeight(_collisionMesh,point.getX()+dx,point.getY()+dz,100,50,50,ground))continue;
   Math::Vector3d feet(point.getX()+dx,ground,point.getY()+dz);moveInRoom(_collisionMesh,feet,Math::Vector3d());
   for(uint heading=0;heading<8;++heading)if(facingDoor(_doors,feet,heading*float(M_PI/4))==1){_playerPosition=feet;_playerYaw=heading*float(M_PI/4);reachable=true;break;}
  }
  if(!reachable)return fail("Original Shield door has no reachable stance");
  useDoor();finish(false);if(!_progress.campaign.get(4,9))return fail("Owned Shield Key did not unlock the actual door");
  useDoor();finish(true);
  if(_stage!=2 || _room!=16 || !_yawnScene || !_yawnScene->loaded || !_yawnScene->entryQueued ||
   _progress.campaign.get(1,9) || _progress.campaign.get(2,30) || _yawnScene->active || _sound->atticMusicActive())return fail("Arrival fabricated the intro/music or failed to prepare its real owner");
  if(_roomRoutes.points.size()!=24)return fail("Original attic route resource differs");
  for(uint point:{0U,1U,2U,3U,17U,4U}){
   const auto target=_roomRoutes.points[point].position;
   for(uint frame=0;frame<1600 && !_yawnScene->entry.phase;++frame){
    auto delta=target-_playerPosition;delta.y()=0;if(delta.length()<8)break;
    _playerYaw=atan2f(delta.x(),delta.z());key(Common::KEYCODE_w,true);
    const auto before=_playerPosition;if(!tick(100))return fail("Walking into the original attic camera trigger refused");++walks;
    if((_playerPosition-before).length()<.001f && !_yawnScene->entry.phase)return fail("Actual attic approach movement is obstructed");
   }
   key(Common::KEYCODE_w,false);if(_yawnScene->entry.phase)break;
  }
  if(!_yawnScene->entry.phase || !_progress.campaign.get(1,9))return fail("Normal movement never triggered camera2's actual intro");
  const uint introPhase=_yawnScene->entry.phase;const float introTime=_yawnScene->entry.remaining;
  _focusPaused=true;tick(100);_focusPaused=false;
  if(_yawnScene->entry.phase!=introPhase || _yawnScene->entry.remaining!=introTime)return fail("Original intro advanced while focus-paused");
  uint movingBoss=0,movingPlayer=0;Common::Array<Math::Vector3d> priorBoss,priorPlayer;
  for(uint frame=0;frame<1200 && _yawnScene->entryQueued;++frame){
   const uint weatherTicks=_yawnScene->weatherTicks,weatherAge=_lightningClock.strikeAgeMs(),claps=_sound->thunderSoundsPlayed();
   if(!tick(100))return fail("Original attic intro refused its real camera/model/queue owner");
   if(!_yawnScene->weatherBound && (_yawnScene->weatherTicks!=weatherTicks || _lightningClock.strikeAgeMs()!=weatherAge || _sound->thunderSoundsPlayed()!=claps))return fail("Actual attic weather clock/claps started before source task52");
   if(!priorBoss.empty() && priorBoss.size()==_yawnScene->actor.pose.size())for(uint v=0;v<priorBoss.size();++v)movingBoss+=(priorBoss[v]-_yawnScene->actor.pose[v]).length()>.01f;
   if(!priorPlayer.empty() && priorPlayer.size()==_yawnScene->playerPose.size())for(uint v=0;v<priorPlayer.size();++v)movingPlayer+=(priorPlayer[v]-_yawnScene->playerPose[v]).length()>.01f;
   priorBoss=_yawnScene->actor.pose;priorPlayer=_yawnScene->playerPose;
  }
  if(_yawnScene->entryQueued || !_yawnScene->entry.removed || !_yawnScene->active || !_yawnScene->weatherBound ||
   !_yawnScene->aftermathQueued || !_yawnScene->weatherTicks || yawnBusy() || !movingBoss || !movingPlayer || !_sound->atticMusicActive())return fail("Actual intro did not animate both models and return player control/music/task52/104");
  // Explicit weather-global fixtures exercise the actual source66a470 gates;
  // no actor/campaign/health state is granted to obtain an encounter result.
  const uint word2c=_yawnScene->global2c,word30=_yawnScene->global30,word34=_yawnScene->global34;
  for(uint gate=0;gate<3;++gate){
   if(!gate)_yawnScene->global2c|=1U<<15;else if(gate==1)_yawnScene->global30|=1U<<9;else _yawnScene->global34|=1U<<9;
   const uint age=_lightningClock.strikeAgeMs(),ticks=_yawnScene->weatherTicks,claps=_sound->thunderSoundsPlayed();
   if(!tick(100) || age!=_lightningClock.strikeAgeMs() || ticks!=_yawnScene->weatherTicks || claps!=_sound->thunderSoundsPlayed())return fail("Actual source weather globals failed to freeze clock/claps");
   _yawnScene->global2c=word2c;_yawnScene->global30=word30;_yawnScene->global34=word34;
  }
  totalPixels+=capture(Common::String::format("yawn-native-intro-%u.png",difficulty));
  const auto position=_yawnScene->control.position;const float modelFrame=_yawnScene->motion.model.slots[0].frame;const uint count=_yawnScene->frameCount,health=_progress.health;
  for(uint mode=0;mode<3;++mode){
   _focusPaused=mode==0;_gameMenuOpen=mode==1;_inventoryOpen=mode==2;tick(200);
   if(_yawnScene->frameCount!=count || _yawnScene->control.position!=position || _yawnScene->motion.model.slots[0].frame!=modelFrame || _progress.health!=health)return fail("Attic owner advanced behind focus/menu/inventory pause");
   _focusPaused=_gameMenuOpen=_inventoryOpen=false;
  }
  const uint healthBeforeFight=_progress.health,painBeforeFight=_sound->playerCombatSoundsPlayed();
  bool contactWitness=false;
  if(!difficulty){
   // Let a normal source-selected attack land before the shotgun can stun
   // it. Approach with actual held movement; release it during recovery.
   for(uint frame=0;frame<1200 && _progress.health && !contactWitness;++frame){
    if(!yawnBusy()){auto delta=_yawnScene->control.position-_playerPosition;_playerYaw=atan2f(delta.x(),delta.z());key(Common::KEYCODE_w,true);}
    if(!tick(100))return fail("Naturally selected Yawn attack refused its actual scene owner");
    if(_yawnScene->contacts && _yawnScene->queuedContacts && _progress.health<healthBeforeFight && yawnBusy()){
     key(Common::KEYCODE_w,false);
     if(_keys[0])return fail("Releasing real held movement during Yawn damage left the player walking");
     contactWitness=true;
    }
   }
   key(Common::KEYCODE_w,false);
   for(uint frame=0;frame<300 && _progress.health && yawnBusy();++frame)if(!tick(100))return fail("Actual Yawn damage recovery refused its model/control owner");
   if(!contactWitness || !_progress.health || yawnBusy() || _sound->playerCombatSoundsPlayed()<=painBeforeFight){
    warning("HD Yawn contact witness: accepted%u HP%u/%u pain%u/%u player%u/%u/%u modelOwned%u suspended%u busy%u keysW%u legacyReaction%d frame%.6g clip%u modelframe%.6g contacts%u queued%u",contactWitness,_progress.health,healthBeforeFight,_sound->playerCombatSoundsPlayed(),painBeforeFight,_yawnScene->player.primary1430,_yawnScene->player.action1434,_yawnScene->player.phase1438,_yawnScene->playerModelOwned,_yawnScene->playerSuspended,yawnBusy(),_keys[0],_playerDamage.reaction,_playerDamage.frame,_yawnScene->playerClip,_yawnScene->playerMotion.model.slots[0].frame,_yawnScene->contacts,_yawnScene->queuedContacts);
    return fail("Original Yawn attack did not deliver damage/pain and return control");
   }
  }
  uint gun=0;while(gun<_progress.inventory.capacity && _progress.inventory.slots[gun].item!=6)++gun;
  if(gun==_progress.inventory.capacity)return fail("Finite shotgun disappeared before the encounter");
  _inventoryOpen=true;_inventorySelection=gun;useInventoryItem();_inventoryOpen=false;
  if(_progress.equippedWeapon!=6)return fail("Actual inventory could not equip the finite shotgun");
  const uint initialRounds=_progress.firearmRounds(6)+_progress.inventory.count(18);
  uint shots=0,hits=0;bool partialReturn=false;
  for(uint frame=0;frame<3600 && !_progress.campaign.get(2,30) && _progress.health;++frame){
   bool reload=false;
   if(!yawnBusy()){
    auto delta=_yawnScene->control.position-_playerPosition;_playerYaw=atan2f(delta.x(),delta.z());
    key(Common::KEYCODE_LCTRL,true);key(Common::KEYCODE_SPACE,true);
    if(!_progress.firearmRounds(6) && _progress.inventory.count(18)){key(Common::KEYCODE_r,true);reload=true;}
   }
   const int32 before=_yawnScene->control.damage.health;const uint ammunition=_progress.firearmRounds(6)+_progress.inventory.count(18);
   if(!tick(100))return fail("Actual finite shotgun fight refused its live source owner");
   if(reload)key(Common::KEYCODE_r,false);
   shots+=ammunition-(_progress.firearmRounds(6)+_progress.inventory.count(18));hits+=_yawnScene->control.damage.health<before;
   if(!partialReturn && _yawnScene->control.damage.health>0 && _yawnScene->control.damage.health<_yawnScene->control.maximumHealth && !yawnBusy()){
    release();const uint maximum=_yawnScene->control.maximumHealth;
    if(!saveProgress(prefix) || !loadProgress(prefix) || !_yawnScene || !_yawnScene->active || _yawnScene->control.damage.health!=int32(maximum) ||
     _yawnScene->entryQueued || _progress.campaign.get(2,30) || !_sound->atticMusicActive())return fail("A wounded live Yawn lost music, became defeated or replayed its intro on actual disk return");
    partialReturn=true;
   }
  }
  release();
  if(!_progress.health || !_progress.campaign.get(2,30) || !shots || !hits || shots>initialRounds || !partialReturn)return fail("Finite player gunfire did not reach the original living-boss defeat/return path");
  if(!difficulty && (!contactWitness || _progress.health>=healthBeforeFight || _sound->playerCombatSoundsPlayed()<=painBeforeFight))return fail("Real first-attic attacks did not reach contact/queued damage/player pain audio");
  const bool retainedAfterFlag=_yawnScene->active;const auto identity=_yawnScene->capturer.identity;uint outroFrames=0;
  for(;outroFrames<2000 && !_yawnScene->aftermathComplete;++outroFrames)if(!tick(100))return fail("Original retreat/event104 refused its real owner");
  //104 hides and suspends the still-registered actor. Its campaign bit omits
  //creation on the NEXT room load; the cutscene does not delete it early.
  if(!retainedAfterFlag || !_yawnScene->retreated || !_yawnScene->active || !_yawnScene->aftermathComplete ||
   !_yawnScene->suspended || _yawnScene->aftermathQueued || yawnBusy() || !outroFrames || _yawnScene->playerSuspended ||
   _yawnScene->capturer.identity.low!=identity.low || _yawnScene->capturer.identity.high!=identity.high ||
   _yawnScene->control.position!=Math::Vector3d(9999.900390625f,9999.900390625f,9999.900390625f) ||
   _yawnScene->effectSpawns!=1 || _yawnScene->effectReleases!=1 || _yawnScene->retreatEffectActive || !_yawnScene->motionAudioRequests)return fail("First-attic retreat lost its actor/effect/audio ownership or failed to return control after104");
  const float hiddenFrame=_yawnScene->motion.model.slots[0].frame;
  for(uint frame=0;frame<10;++frame)if(!tick(100) || !_yawnScene->active || !_yawnScene->suspended ||
   _yawnScene->motion.model.slots[0].frame!=hiddenFrame || _yawnScene->control.position!=Math::Vector3d(9999.900390625f,9999.900390625f,9999.900390625f))return fail("Retained hidden boss resumed animation or invalid sound after104");
  if(!saveProgress(prefix) || !loadProgress(prefix) || !_progress.campaign.get(2,30) || !_progress.campaign.get(1,9) ||
   !_yawnScene || _yawnScene->active || _yawnScene->entryQueued || _sound->atticMusicActive())return fail("Completed native attic encounter did not survive disk reload with silent music");
  totalShots+=shots;totalHits+=hits;
  debug("HD Yawn gameplay difficulty%u: PASS actual Shield door/walk/camera2/entry101, animated player%u/boss%u, source queues/pause, %u finite shots/%u hits, living fresh-health disk return and actual retreat104/dead reload",difficulty,movingPlayer,movingBoss,shots,hits);
 }
 for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
 if(!totalPixels)return fail("The original native boss produced no visible room pixels");
 debug("HD Yawn gameplay: PASS all4 Chris difficulties, %u normal walking frames, %u finite shots/%u hits and %u native boss pixels; no intro/defeat or boss-health grants",walks,totalShots,totalHits,totalPixels);return true;
}
} }
