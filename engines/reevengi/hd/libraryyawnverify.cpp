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
bool ProbeEngine::verifyLibraryYawnGameplay() {
 const auto fail=[&](const char *message){
  const auto *n=_yawnScene.get();
  warning("HD library Yawn gameplay detail: %s; %s; r%u%02x cut%u player(%.3f,%.3f,%.3f) hp%u; owner%u op%x boss%u/%u/%u hp%d hits%u intro%u death%u climb%u/%u/%u",message,_status.c_str(),_stage,_room,_cameraIndex,
   _playerPosition.x(),_playerPosition.y(),_playerPosition.z(),_progress.health,n ? n->ownerStage:0,n ? n->lastOperation:0,
   n ? n->control.damage.primary:0,n ? n->control.damage.substate:0,n ? n->control.damage.phase:0,n ? n->control.damage.health:0,n ? n->damageHits:0,
   n ? n->library.tasks[3].phase:0,n ? n->library.tasks[4].phase:0,n ? n->library.climb.primary1430:0,n ? n->library.climb.action1434:0,n ? n->library.climb.phase1438:0);
  _status=message;return false;
 };
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth,kSceneHeight,&format);
 _wide=false;_roomMode=true;_paused=_focusPaused=_gameMenuOpen=false;_automaticCamera=true;
 uint32 inputTime=_system->getMillis();
 const auto key=[&](Common::KeyCode code,bool pressed){Common::Event e;e.type=pressed ? Common::EVENT_KEYDOWN:Common::EVENT_KEYUP;e.kbd.keycode=code;handleInputEvent(e,inputTime);};
 const auto tap=[&](Common::KeyCode code){key(code,true);key(code,false);};
 const auto release=[&](){for(auto code:{Common::KEYCODE_w,Common::KEYCODE_s,Common::KEYCODE_r,Common::KEYCODE_LCTRL,Common::KEYCODE_SPACE})key(code,false);};
 const auto finish=[&](bool accept){for(uint i=0;i<80 && !_dialogPages.empty();++i)closeDialog(accept);};
 bool sawSpecial=false,sawForced35=false,sawDropFlag=false;
 const auto tick=[&](uint elapsed){
  if(_gameMenuOpen)return _yawnScene && !_yawnScene->failed;
  _sound->update(elapsed);updateYawn(elapsed);updateNativeWeather(elapsed);updateRoomAmbience(elapsed);
  if(_yawnScene){const auto &n=*_yawnScene;
   sawSpecial|=n.player.primary1430==2 && n.player.action1434>=31 && n.player.action1434<=34;
   sawForced35|=n.player.primary1430==2 && n.player.action1434==35 && n.player.phase1438 && n.playerClip==21;
   sawDropFlag|=(n.control.commonFlags&2)!=0;
  }
  if(!_focusPaused)updatePlayer(elapsed);updateEnemies(elapsed);updateGameOver(elapsed);
  return _yawnScene && !_yawnScene->failed;
 };
 const auto capture=[&](const Common::String &name){
  draw();
  if(!ConfMan.hasKey("hd_transition_capture"))return false;
  Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
  return out && _scene.getPixels() && Image::writePNG(*out,_scene);
 };
 uint walking=0,totalShots=0,totalHits=0,pixels=0,ladderCases=0,fallCases=0,livingCases=0;
 const auto walk=[&](const Math::Vector3d &target,uint limit){
  for(uint frame=0;frame<limit;++frame){
   auto delta=target-_playerPosition;delta.y()=0;
   if(delta.length()<9){key(Common::KEYCODE_w,false);return true;}
   if(!yawnBusy()){_playerYaw=atan2f(delta.x(),delta.z());key(Common::KEYCODE_w,true);}
   if(!tick(100) || !_progress.health)return false;++walking;
  }
  key(Common::KEYCODE_w,false);return false;
 };
 const char *prefix="openre-hd-library-yawn-verify";
 if(!_sound || !_sound->verifyLibraryAudio(_status))return fail("Library native music/footstep/ceiling/ladder PCM verification failed");
 for(uint character=0;character<2;++character)for(uint difficulty=0;difficulty<4;++difficulty){
  release();_gameOver=GameOverState();
  sawSpecial=sawForced35=sawDropFlag=false;
  if(character)_progress.startJill(difficulty);else _progress.startChris(difficulty);
  // A declared finite late-mansion arrival/loadout fixture. No encounter,
  // movie, climb, damage, health, reward or defeat outcome is granted.
  if(!_progress.inventory.add(6) || !_progress.inventory.add(18,60,255))return fail("Finite library shotgun checkpoint does not fit");
  const Math::Vector3d approach(361.8431701660156f,400,662.0624389648438f);
  if(!loadRoom(2,0x17,&approach,7,float(M_PI/2)))return fail("Original library approach room is absent");
  uint entrance=_doors.size();for(uint i=0;i<_doors.size();++i)if(_doors[i].stage==2 && _doors[i].room==0x16){entrance=i;break;}
  if(entrance==_doors.size())return fail("Original corridor has no library ADR");
  const uint lock=_doors[entrance].key&0x7f;
  if(lock>=_itemRules.doorKeys.size())return fail("Original library key binding is absent");
  const uint keyItem=_itemRules.doorKeys[lock].item;
  if(keyItem && !_progress.inventory.addKey(keyItem,1))return fail("Original library key fixture does not fit");
  bool stance=false;
  for(auto p:_doors[entrance].polygon)for(float dx=-30;dx<=30 && !stance;dx+=10)for(float dz=-30;dz<=30 && !stance;dz+=10){
   float y;if(!floorHeight(_collisionMesh,p.getX()+dx,p.getY()+dz,400,60,60,y))continue;
   Math::Vector3d feet(p.getX()+dx,y,p.getY()+dz);moveInRoom(_collisionMesh,feet,Math::Vector3d());
   for(uint heading=0;heading<8;++heading)if(facingDoor(_doors,feet,heading*float(M_PI/4))==int(entrance)){
    _playerPosition=feet;_playerYaw=heading*float(M_PI/4);stance=true;break;
   }
  }
  if(!stance)return fail("Actual library door has no reachable upper-floor stance");
  useDoor();finish(false);if(_stage!=2 || _room!=0x16){useDoor();finish(true);}
  if(_stage!=2 || _room!=0x16 || !_yawnScene || !_yawnScene->loaded || _yawnScene->scenario!=kYawnSceneLibrary ||
   !_yawnScene->library.room.initialized || _yawnScene->active || _progress.campaign.get(1,179) || _progress.campaign.get(2,584) ||
   _playerPosition.y()<390 || _sound->libraryMusicActive())return fail("Library arrival fabricated an encounter result or lost its upper level");
  // Follow the authored upper walkway. The ordinary CCH selects camera5;
  // the verifier never sets the intro phase or a camera-completion result.
  for(const auto &p:{Math::Vector3d(445,400,390),Math::Vector3d(300,400,300),Math::Vector3d(300,400,125),Math::Vector3d(-450,400,125),Math::Vector3d(-480,400,-180)}){
   for(uint frame=0;frame<1800 && !_yawnScene->library.tasks[3].phase;++frame){
    auto delta=p-_playerPosition;delta.y()=0;if(delta.length()<9)break;
    _playerYaw=atan2f(delta.x(),delta.z());key(Common::KEYCODE_w,true);
    if(!tick(100))return fail("Actual upper library walk refused");++walking;
   }
   key(Common::KEYCODE_w,false);if(_yawnScene->library.tasks[3].phase)break;
  }
  if(!_yawnScene->library.tasks[3].phase)return fail("Walking never reached the source camera5 intro");
  for(uint frame=0;frame<1200 && (_yawnScene->library.tasks[3].phase<5 || yawnBusy());++frame)
   if(!tick(100))return fail("Library intro refused its model/movie/camera owner");
  if(_yawnScene->library.tasks[3].phase!=5 || yawnBusy() || !_yawnScene->active || !_sound->libraryMusicActive() ||
   yawnSourceCut(2)!=17 || yawnSourceCut(3)!=18)return fail("Library intro failed to return control before the ladder");
  const uint frozen=_yawnScene->frameCount;const auto root=_yawnScene->control.position;
  for(uint pause=0;pause<3;++pause){
   _focusPaused=pause==0;_gameMenuOpen=pause==1;_inventoryOpen=pause==2;tick(200);
   if(_yawnScene->frameCount!=frozen || _yawnScene->control.position!=root)return fail("Library scene advanced behind a real pause");
   _focusPaused=_gameMenuOpen=_inventoryOpen=false;
  }
  bool forcedFall=false;
  for(const auto &target:{Math::Vector3d(-480,400,-687),Math::Vector3d(-230,400,-687)}){
   for(uint frame=0;frame<1000;++frame){
    if(sawForced35 || _yawnScene->library.tasks[3].phase>=10){forcedFall=true;break;}
    auto delta=target-_playerPosition;delta.y()=0;if(delta.length()<9)break;
    if(!yawnBusy()){_playerYaw=atan2f(delta.x(),delta.z());key(Common::KEYCODE_w,true);}
    if(!tick(100))return fail("Real upper walkway refused its source player/encounter owner");++walking;
   }
   key(Common::KEYCODE_w,false);if(forcedFall)break;
   auto delta=target-_playerPosition;delta.y()=0;if(delta.length()>=9)return fail("Real upper walkway cannot reach the ladder");
  }
  bool reached=false;
  if(!forcedFall){
   // A real upper-floor hit can reach this stance during hurt recovery.
   // Let the source owner return control before attempting normal input;
   // preserve the separately observed forced-fall path if it starts here.
   for(uint frame=0;frame<600 && !reached;++frame){
    if(sawForced35 || _yawnScene->library.tasks[3].phase>=10){forcedFall=true;break;}
    if(!yawnBusy()){
     for(uint h=0;h<16 && !reached;++h){_playerYaw=h*float(M_PI/8);if(currentInteraction()==0){tap(Common::KEYCODE_RETURN);reached=_yawnScene->library.climbing;}}
     if(!reached){auto delta=Math::Vector3d(-230,400,-687)-_playerPosition;delta.y()=0;if(delta.length()>3){_playerYaw=atan2f(delta.x(),delta.z());key(Common::KEYCODE_w,true);}}
    }
    if(!reached && !tick(33))return fail("Real ladder approach/recovery refused its player owner");
    key(Common::KEYCODE_w,false);
   }
   if(!reached && !forcedFall)return fail("Actual operation7 ladder interaction did not enter the descent owner");
  }
  float minimumY=_playerPosition.y(),maximumY=_playerPosition.y();uint climbChanges=0;
  for(uint frame=0;frame<1600 && (_yawnScene->library.climbing || _yawnScene->library.taskActive[3] || yawnBusy());++frame){
   const auto previous=_playerPosition;
   if(!tick(100))return fail("Real library descent/model/status continuation refused");
   minimumY=MIN(minimumY,_playerPosition.y());maximumY=MAX(maximumY,_playerPosition.y());climbChanges+=previous.y()!=_playerPosition.y();
  }
  if(_yawnScene->library.climbing || _yawnScene->library.taskActive[3] || _playerPosition.y()>1 || !_progress.campaign.get(1,179) || yawnBusy() || !_yawnScene->library.ceilingSounds)return fail("Source lower-floor arrival did not finish the original intro");
  if(forcedFall){
   if(!sawSpecial || !sawForced35 || !sawDropFlag)return fail("A lower-floor fall bypassed the actual special-reaction/forced35 source owners");
   ++fallCases;
  }else{
   if(!_yawnScene->library.descents || !climbChanges || minimumY>1 || maximumY<390 || !_sound->libraryClimbSounds())return fail("Actual operation7 did not physically descend the full ladder");
   ++ladderCases;
  }
  if(!capture(Common::String::format("library-native-arrival-%u-%u.png",character,difficulty)))return fail("Library gameplay image could not be written");
  uint gun=0;while(gun<_progress.inventory.capacity && _progress.inventory.slots[gun].item!=6)++gun;
  if(gun==_progress.inventory.capacity)return fail("Finite library shotgun disappeared");
  _inventoryOpen=true;_inventorySelection=gun;useInventoryItem();_inventoryOpen=false;
  const uint initial=_progress.firearmRounds(6)+_progress.inventory.count(18);uint shots=0,hits=0;bool delayed=false,livingReturn=false;
  for(uint frame=0;frame<4800 && !_yawnScene->library.tasks[4].phase && _progress.health;++frame){
   bool reload=false;
   if(!yawnBusy()){
    const auto delta=_yawnScene->control.position-_playerPosition;_playerYaw=atan2f(delta.x(),delta.z());
    key(Common::KEYCODE_LCTRL,true);key(Common::KEYCODE_SPACE,true);
    if(!_progress.firearmRounds(6) && _progress.inventory.count(18)){key(Common::KEYCODE_r,true);reload=true;}
   }
   const int32 health=_yawnScene->control.damage.health;const uint ammo=_progress.firearmRounds(6)+_progress.inventory.count(18);
   if(!tick(100))return fail("Finite library gunfire refused its live source actor");
   if(reload)key(Common::KEYCODE_r,false);
   shots+=ammo-(_progress.firearmRounds(6)+_progress.inventory.count(18));hits+=_yawnScene->control.damage.health<health;
   if(_progress.campaign.get(2,584) && _yawnScene->control.damage.health==1 && !_yawnScene->library.tasks[4].phase)delayed=true;
   // This diagnostic disk checkpoint bypasses the ordinary typewriter UI.
   // Sample a stable MAIN-floor stance supported by the native loader;
   // combat can also move onto legitimate EXTRA geometry not covered by
   // that loader's present spawn-ground approximation.
   float snapshotFloor=0;
   const bool stableCheckpoint=floorHeight(_collisionMesh,_playerPosition.x(),_playerPosition.z(),_playerPosition.y(),40,40,snapshotFloor) && fabsf(snapshotFloor-_playerPosition.y())<5;
   if(!livingReturn && stableCheckpoint && _yawnScene->control.damage.health>1 && _yawnScene->control.damage.health<_yawnScene->control.maximumHealth && !yawnBusy()){
    release();const uint maximum=_yawnScene->control.maximumHealth;
    if(!saveProgress(prefix) || !loadProgress(prefix) || !_yawnScene || !_yawnScene->active ||
     _yawnScene->control.damage.health!=int32(maximum) || _yawnScene->library.taskActive[3] || !_yawnScene->library.taskActive[4] ||
     _progress.campaign.get(2,584) || !_sound->libraryMusicActive())return fail("Wounded library disk return lost its original living-boss initialization");
    livingReturn=true;
   }
  }
  release();
  if(!_progress.health || !shots || !hits || shots>initial || !delayed || !_progress.campaign.get(2,584) || !_yawnScene->library.tasks[4].phase)return fail("Finite library combat did not reach the actual delayed lethal/death104 path");
  livingCases+=livingReturn;
  for(uint frame=0;frame<2400 && _yawnScene->library.taskActive[4];++frame)if(!tick(100))return fail("Actual library death104 refused");
  if(_yawnScene->library.taskActive[4] || yawnBusy() || yawnSourceCut(11)!=16 || !_yawnScene->library.rewardCreates ||
   _events[5].enabled || !_events[4].enabled || _progress.inventory.count(92) || _progress.inventory.count(52))return fail("Library death did not reveal its earned world book and return control");
  for(uint point:{6U,4U,5U,2U,25U,0U}){
   if(point>=_roomRoutes.points.size() || !walk(_roomRoutes.points[point].position,1000))return fail("Original lower-floor route cannot reach the revealed book");
  }
  const RoomPickup *book=nullptr;for(const auto &p:_pickups)if(p.item==92)book=&p;
  if(!book || !walk(book->position,1000) || currentInteraction()!=4)return fail("Earned book has no reachable source pickup");
  Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=yawnSourceCut(_cameraIndex);
  const RoomProjection projection(_cameras[_cameraIndex],kSceneWidth,kSceneHeight);drawYawn(image,projection,depth,flash);drawPickups(image,projection,depth,flash);
  for(uint y=0;y<kSceneHeight;++y)for(uint x=0;x<kSceneWidth;++x)pixels+=READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));
  if(!capture(Common::String::format("library-native-book-%u-%u.png",character,difficulty)))return fail("Library reward image could not be written");
  tap(Common::KEYCODE_RETURN);finish(true);
  if(!_progress.inventory.count(92) || !_progress.campaign.get(3,364))return fail("Real book interaction failed to collect the world object");
  // Compare the same real world state across actual collection. No actor
  // clock advances and no visibility/collection diagnostic flag is granted.
  Graphics::Surface after;after.copyFrom(_background);depth=_roomDepth;
  drawYawn(after,projection,depth,flash);drawPickups(after,projection,depth,flash);
  uint bookPixels=0;for(uint y=0;y<kSceneHeight;++y)for(uint x=0;x<kSceneWidth;++x)bookPixels+=READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(after.getBasePtr(x,y));
  image.free();after.free();
  if(!bookPixels)return fail("Collecting the earned book removed no visible world-book pixels");
  uint slot=0;while(slot<_progress.inventory.capacity && _progress.inventory.slots[slot].item!=92)++slot;
  if(slot==_progress.inventory.capacity)return fail("Earned book vanished from inventory");
  // Fill only spare bag slots after earning the book: the same-slot medal
  // transformation must work without destroying any other owned item.
  while(_progress.inventory.add(34,1,1)){}
  _inventoryOpen=true;_inventorySelection=slot;tap(Common::KEYCODE_x);
  if(!_examineOpen || _examineModel.bones.size()!=9 || _examineModel.motions.size()!=1)return fail("Earned book lacks its actual examination model");
  tap(Common::KEYCODE_RETURN);if(_itemTransform || _progress.inventory.count(52))return fail("Closed-side examination bypassed the source orientation gate");
  for(uint i=0;i<3;++i)tap(Common::KEYCODE_LEFT);
  tap(Common::KEYCODE_RETURN);
  if(_itemTransform!=92 || _progress.inventory.slots[slot].item!=92 || !_dialogPages.empty())return fail("Original book motion did not begin before the medal notice");
  Graphics::Surface closed,opening;closed.create(kWideWidth,kWideHeight,format);closed.fillRect(closed.getRect(),0);drawItemExamination(closed);
  for(uint i=0;i<7;++i)updateItemTransform(100);
  opening.create(kWideWidth,kWideHeight,format);opening.fillRect(opening.getRect(),0);drawItemExamination(opening);
  uint movingPixels=0;for(uint y=156;y<876;++y)for(uint x=144;x<960;++x)movingPixels+=READ_UINT32(closed.getBasePtr(x,y))!=READ_UINT32(opening.getBasePtr(x,y));
  closed.free();opening.free();
  if(!movingPixels || _progress.inventory.slots[slot].item!=92)return fail("Actual owned book opening had no visible animated mesh frames before completion");
  for(uint i=0;i<100 && _itemTransform;++i)updateItemTransform(100);
  if(_itemTransform || _progress.inventory.slots[slot].item!=52 || !_lastBookNotice || _dialogPages.empty())return fail("Original book opening did not finish with the Wolf medal/notice");
  finish(true);_examineOpen=_inventoryOpen=false;
  // The lower ADR is authored inactive. Leave by the actual ladder, rather
  // than enabling an unproven exit after the fight.
  for(uint point:{0U,25U,2U,5U,4U,6U,13U,14U})if(!walk(_roomRoutes.points[point].position,1000))return fail("Lower library return route cannot reach the ladder");
  if(!walk(Math::Vector3d(-150,0,-699),1000))return fail("Lower ladder stance is unreachable");
  reached=false;
  for(uint h=0;h<16 && !reached;++h){_playerYaw=h*float(M_PI/8);if(currentInteraction()==1){tap(Common::KEYCODE_RETURN);reached=_yawnScene->library.climbing;}}
  if(!reached)return fail("Actual lower operation7 did not start an ascent");
  for(uint frame=0;frame<1600 && _yawnScene->library.climbing;++frame)if(!tick(100))return fail("Actual library ascent refused");
  float exitFloor=0;
  if(_yawnScene->library.climbing || !_yawnScene->library.ascents || yawnBusy() ||
   int(_playerPosition.y()*.02f+.125f)!=8 || !floorHeight(_collisionMesh,_playerPosition.x(),_playerPosition.z(),400,40,40,exitFloor) ||
   fabsf(exitFloor-400)>1 || fabsf(_playerPosition.y()-exitFloor)>5)return fail("Actual ladder did not physically return to the supported upper exit level");
  if(!saveProgress(prefix) || !loadProgress(prefix) || !_progress.campaign.get(2,584) || !_progress.campaign.get(3,364) ||
   !_progress.inventory.count(52) || _progress.inventory.count(92) || !_yawnScene || _yawnScene->active ||
   _sound->libraryMusicActive() || yawnSourceCut(11)!=16)return fail("Completed library/book/medal state failed its actual disk reload");
  if(character && !(_libraryAchievement14&1))return fail("Jill's actual library completion record was not written");
  for(const auto &p:{Math::Vector3d(-480,400,-687),Math::Vector3d(-480,400,125),Math::Vector3d(300,400,125),Math::Vector3d(300,400,300),Math::Vector3d(445,400,390),Math::Vector3d(537.28595f,400,359.52682f)})
   if(!walk(p,1800))return fail("Completed library upper walkway cannot reach its original exit");
  _playerYaw=float(M_PI/2);if(facingDoor(_doors,_playerPosition,_playerYaw)!=1)return fail("Original upper library exit has no reachable stance");
  useDoor();finish(true);if(_stage!=2 || _room!=0x17 || _yawnScene)return fail("Actual upper library ADR failed to return to the corridor");
  totalShots+=shots;totalHits+=hits;
  debug("HD library Yawn gameplay character%u difficulty%u: PASS original upper ADR/walk/intro103, actual %s, finite %u shots/%u hits, delayed lethal/death104, earned LastBook2 opening/Wolf medal/dead disk reload/ladder ascent/upper ADR exit",character,difficulty,forcedFall ? "special reaction/forced35 fall":"ladder descent",shots,hits);
 }
 for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
 if(!pixels || !ladderCases || !livingCases)return fail("Library gameplay lacked actual native pixels, a physical ladder descent or a stable wounded disk return");
 debug("HD library Yawn gameplay: PASS all8 character/difficulty cases, %u walking frames, %u ladder descents/%u natural forced falls/%u stable wounded disk returns, %u finite shots/%u hits and %u original actor/item pixels; no encounter-result grants",walking,ladderCases,fallCases,livingCases,totalShots,totalHits,pixels);
 return true;
}
} }
