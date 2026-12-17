/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/saveio.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyStorageRoute() {
 const auto fail=[&](const char *text){debug("HD storage route detail: %s",_status.c_str());_status=text;return false;};
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth,kSceneHeight,&format);_wide=false;
 // Owned Sword Key/gun fixture. Acquisition is covered by opening/storage-key
 // replays; this test follows storage, room returns and the newly bound actors.
 _progress.startChris();if(!_progress.inventory.addKey(45,3) || !_progress.collectPickup(3,15,18) || !_progress.equipWeapon(3) || !_progress.inventory.add(17,60,255))return fail("Cannot prepare owned-key/gun route fixture");
 const Math::Vector3d arrivals[]={Math::Vector3d(-96.1977463f,.117798f,187.222336f),Math::Vector3d(40.2122765f,0,-192.410294f)};
 const auto menuCapture=[&](const Common::String &name,uint height)->uint32{Graphics::Surface image;image.create(kSceneWidth,height,format);drawItemBox(image);uint32 hash=0;for(int y=0;y<image.h;++y)for(int x=0;x<image.w;++x)hash=hash*33+READ_UINT32(image.getBasePtr(x,y));if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());if(!out || !Image::writePNG(*out,image)){image.free();return 0;}}image.free();return hash;};
 const auto settled=[&](){for(uint i=0;i<4;++i)updateItemBox(100);};
 const auto packed=[&](){bool empty=false;for(uint i=0;i<_progress.inventory.capacity;++i){if(!_progress.inventory.slots[i].item)empty=true;else if(empty)return false;}empty=false;for(const auto &slot:_progress.itemBox.slots){if(!slot.item)empty=true;else if(empty)return false;}return true;};
 uint boxPixels=0;
 for(uint pass=0;pass<2;++pass){const uint room=pass ? 24 : 0;
  if(!loadRoom(1,room,&arrivals[pass],pass ? 1 : 0,0) || !_itemBoxScene.loaded || !_sound->verifyStorageMusic(_status))return false;
  uint visible=0;
  for(uint cut=0;cut<_cameras.size();++cut){bool used=false;for(const auto &region:_cameraRegions)used|=region.enabled && region.cut==cut;if(!used)continue;
   if(!loadBackground(cut))return false;Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=cut;
   drawWorldItemBox(image,RoomProjection(_cameras[cut],kSceneWidth,kSceneHeight),depth,flash);
   uint pixels=0;for(int y=0;y<image.h;++y)for(int x=0;x<image.w;++x)pixels+=READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));visible+=pixels;
   if(pixels && ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("storage-chest-r1%02x-%u.png",room,cut))).createWriteStream());if(!out || !Image::writePNG(*out,image)){image.free();return fail("Cannot capture storage chest");}}
   image.free();
  }
  if(visible<50)return fail("Original storage chest is missing from authored views");boxPixels+=visible;
  // Search a floor-supported stance in the original interaction region.
  bool reached=false;const auto &box=_itemBoxScene;
  for(uint heading=0;heading<32 && !reached;++heading)for(uint distance:{65U,90U,120U}){
   const float angle=heading*float(M_PI/16);Math::Vector3d point=box.position-Math::Vector3d(sinf(angle)*distance,0,cosf(angle)*distance);float floor;
   if(!floorHeight(_collisionMesh,point.x(),point.z(),0,40,40,floor))continue;point.y()=floor;_playerPosition=point;_playerYaw=angle;reached=currentItemBox()==1 && currentInteraction()==1;if(reached)break;
  }
  if(!reached)return fail("Visible chest has no reachable operation8 interaction");
  const Math::Vector3d feet=_playerPosition;const uint soundStart=_sound->effectsPlayed();
  const auto worldCapture=[&](const char *phase)->uint32{
   Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=_cameraIndex;
   drawWorldItemBox(image,RoomProjection(_cameras[_cameraIndex],kSceneWidth,kSceneHeight),depth,flash);uint32 hash=0;
   for(int y=0;y<image.h;++y)for(int x=0;x<image.w;++x)hash=hash*33+READ_UINT32(image.getBasePtr(x,y));
   if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("storage-lid-r1%02x-%s.png",room,phase))).createWriteStream());if(!out || !Image::writePNG(*out,image)){image.free();return 0;}}
   image.free();return hash;
  };
  // Use a walking camera that actually sees the chest for raster comparisons.
  uint bestCut=0,bestPixels=0;
  for(uint cut=0;cut<_cameras.size();++cut){
   if(!loadBackground(cut))return false;Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=cut;
   drawWorldItemBox(image,RoomProjection(_cameras[cut],kSceneWidth,kSceneHeight),depth,flash);uint pixels=0;for(int y=0;y<image.h;++y)for(int x=0;x<image.w;++x)pixels+=READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));image.free();if(pixels>bestPixels){bestPixels=pixels;bestCut=cut;}
  }
  if(!loadBackground(bestCut))return false;
  const uint32 closed=worldCapture("closed");
  interact();if(!_boxOpen || !packed())return fail("Chest did not open with packed slots through normal interaction");
  const float stoppedFrame=_itemBoxScene.frame;_focusPaused=true;updateItemBox(100);_focusPaused=false;
  if(!_itemBoxScene.opening || _itemBoxScene.frame!=stoppedFrame)return fail("Chest opening advanced without focus");
  _keys[0]=true;updatePlayer(100);_keys[0]=false;
  if(_playerPosition!=feet)return fail("Player moved during chest opening");
  _gameMenuOpen=true;updateItemBox(100);_gameMenuOpen=false;if(_itemBoxScene.frame!=stoppedFrame)return fail("Chest opening advanced behind pause menu");
  for(uint tick=0;tick<3;++tick)updateItemBox(100);
  if(_sound->effectsPlayed()!=soundStart)return fail("Chest opening sound fired before its authored delay");
  updateItemBox(100);
  if(_sound->effectsPlayed()!=soundStart+1)return fail("Chest opening sound did not fire at the authored delay");
  for(uint tick=0;tick<6;++tick)updateItemBox(100);
  const uint32 middleLid=worldCapture("middle");
  // The live draw must still show the room while the lid moves.
  draw();Graphics::Surface live;live.copyFrom(*_system->lockScreen());_system->unlockScreen();
  if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("storage-lid-r1%02x-live.png",room))).createWriteStream());if(!out || !Image::writePNG(*out,live)){live.free();return false;}}live.free();
  for(uint tick=0;tick<14;++tick)updateItemBox(100);
  const uint32 opened=worldCapture("opened");
  if(_itemBoxScene.opening || !closed || !middleLid || !opened || closed==middleLid || middleLid==opened || _sound->effectsPlayed()!=soundStart+1)return fail("Original chest opening did not produce distinct visible poses and one sound");
  if(!pass){
   const ProgressState saved=_progress;
   uint32 navigationLast=_system->getMillis();
   const auto keyboard=[&](Common::KeyCode code,bool repeated=false){
    for(auto type:{Common::EVENT_KEYDOWN,Common::EVENT_KEYUP}){
     Common::Event event;event.type=type;event.kbd.keycode=code;event.kbdRepeat=type==Common::EVENT_KEYDOWN && repeated;
     _eventMan->pushEvent(event);Common::Event translated;
     while(pollInputEvent(translated))handleInputEvent(translated,navigationLast);
    }
   };
   // Follow the live keyboard handler and controller translator, rather than
   // only asserting the pure helper's output. Empty cells stay selectable.
   for(uint character=0;character<2;++character){
    if(character)_progress.startJill();else _progress.startChris();
    _boxTop=_boxSelection=_bagSelection=0;_boxPane=false;
    for(uint input=0;input<3;++input){
     _bagSelection=0;_boxPane=false;_inventoryOpen=false;_boxOpen=true;
     _gamepad=GamepadInput();_gamepad.context(kPadMenuContext);
     const auto direction=[&](Common::KeyCode code){
      if(!input){keyboard(code);return;}
      uint action=code==Common::KEYCODE_UP ? kPadUp : code==Common::KEYCODE_DOWN ? kPadDown : code==Common::KEYCODE_LEFT ? kPadLeft : kPadRight;
      if(input==2)action+=kPadStickUp;
      Common::Event raw;raw.customType=kGamepadActionBase+action;
      raw.type=input==2 ? Common::EVENT_CUSTOM_BACKEND_ACTION_AXIS : Common::EVENT_CUSTOM_ENGINE_ACTION_START;raw.joystick.position=30000;
      _gamepad.feed(raw,false,false,_system->getMillis());Common::Event event;while(_gamepad.poll(event))handleInputEvent(event,navigationLast);
      raw.type=input==2 ? Common::EVENT_CUSTOM_BACKEND_ACTION_AXIS : Common::EVENT_CUSTOM_ENGINE_ACTION_END;raw.joystick.position=0;
      _gamepad.feed(raw,false,false,_system->getMillis());while(_gamepad.poll(event))handleInputEvent(event,navigationLast);
     };
     for(uint row=0;row<_progress.inventory.capacity/2;++row){
      if(_bagSelection!=row*2 || _boxPane)return fail("Chest grid lost its left-column row");
      direction(Common::KEYCODE_RIGHT);if(_bagSelection!=row*2+1 || _boxPane)return fail("Right did not select the adjacent bag column");
      direction(Common::KEYCODE_LEFT);if(_bagSelection!=row*2 || _boxPane)return fail("Left did not return within the bag row");
      direction(Common::KEYCODE_DOWN);
     }
     const uint bottom=_progress.inventory.capacity-2;if(_bagSelection!=bottom)return fail("Down wrapped past the last bag row");
     direction(Common::KEYCODE_LEFT);if(!_boxPane)return fail("Left column did not enter the item-box list");
     direction(Common::KEYCODE_DOWN);if(_boxSelection!=1)return fail("Item-box Down did not advance one list row");
     direction(Common::KEYCODE_UP);if(_boxSelection)return fail("Item-box Up did not return one list row");
     direction(Common::KEYCODE_RIGHT);if(_boxPane || _bagSelection!=bottom)return fail("Returning to bag lost selection");
     for(uint row=1;row<_progress.inventory.capacity/2;++row)direction(Common::KEYCODE_UP);
     if(_bagSelection)return fail("Up did not preserve the left column");
    }
    _boxOpen=false;_inventoryOpen=true;_inventorySelection=0;_inventoryHeader=_inventoryMenu=_combineSource=-1;
    keyboard(Common::KEYCODE_RIGHT);keyboard(Common::KEYCODE_DOWN,true);
    if(_inventorySelection!=3)return fail("Inventory keyboard arrows or autorepeat move in the wrong direction");
    keyboard(Common::KEYCODE_LEFT);keyboard(Common::KEYCODE_UP);
    if(_inventorySelection)return fail("Inventory Left/Up did not preserve the selected column");
    keyboard(Common::KEYCODE_UP);if(_inventoryHeader!=0)return fail("Top-row Up lost inventory header access");
    keyboard(Common::KEYCODE_DOWN);if(_inventoryHeader!=-1)return fail("Inventory header Down did not return to bag");
    keyboard(Common::KEYCODE_RETURN,true);if(_inventoryMenu!=-1)return fail("Autorepeat confirmed an inventory action");
    _inventoryOpen=false;_boxOpen=true;
    if(!menuCapture(character ? "storage-original-jill-600.png" : "storage-original-chris-600.png",kSceneHeight))return false;
    if(!menuCapture(character ? "storage-original-jill-450.png" : "storage-original-chris-450.png",kWideHeight))return false;
   }
   _progress=saved;_boxPane=true;_boxSelection=_boxTop=0;_bagSelection=0;
   for(uint i=0;i<12;++i){_progress.itemBox.slots[i]=InventorySlot();_progress.itemBox.slots[i].item=17;_progress.itemBox.slots[i].quantity=15;}
   if(!loadItemBoxIcons())return false;
   for(uint i=0;i<7;++i)keyboard(Common::KEYCODE_DOWN,true);
   if(_boxSelection!=7 || _boxTop!=2)return fail("Six-row storage window did not follow selection");
   const uint count=_progress.itemBox.count(17);keyboard(Common::KEYCODE_RETURN,true);
   if(_progress.itemBox.count(17)!=count || _boxTransferItem)return fail("Autorepeat transferred an item");
   if(!menuCapture("storage-original-list-scroll.png",kSceneHeight))return false;
   _focusPaused=true;keyboard(Common::KEYCODE_DOWN,true);_focusPaused=false;
   if(_boxSelection!=7)return fail("Unfocused chest accepted navigation");
   keyboard(Common::KEYCODE_PAGEUP);if(_boxSelection || _boxTop)return fail("Page Up failed to return the list to its first row");
   keyboard(Common::KEYCODE_TAB);if(_boxPane || _bagSelection)return fail("Tab failed to preserve bag selection");
   keyboard(Common::KEYCODE_TAB);if(!_boxPane || _boxSelection)return fail("Tab failed to preserve storage selection");
   _progress=saved;_boxPane=false;_boxSelection=_boxTop=_bagSelection=0;_gamepad=GamepadInput();
   if(!loadItemBoxIcons())return false;
  }
  for(uint height:{kWideHeight,kSceneHeight})if(!menuCapture(Common::String::format("storage-menu-r1%02x-before-%u.png",room,height),height))return fail("Cannot capture original-art chest menu");
  int gun=-1;for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==3)gun=i;
  if(gun<0)return fail("Owned handgun disappeared before storage");
  _boxPane=false;_bagSelection=gun;itemBoxKey(Common::KEYCODE_RETURN);
  if(_progress.inventory.count(3) || _progress.itemBox.count(3)!=1 || _progress.equippedWeapon || !packed() || _boxTransferItem!=3)return fail("Storing the equipped gun lost its box state or left a slot gap");
  const uint32 from=menuCapture(Common::String::format("storage-menu-r1%02x-transfer-start.png",room),kSceneHeight);
  const uint held=_boxTransferMs;_focusPaused=true;updateItemBox(100);_focusPaused=false;if(_boxTransferMs!=held)return fail("Chest transfer advanced without focus");
  itemBoxKey(Common::KEYCODE_RETURN);if(_progress.itemBox.count(3)!=1)return fail("Held confirm duplicated a transfer");
  updateItemBox(100);updateItemBox(60);const uint32 middle=menuCapture(Common::String::format("storage-menu-r1%02x-transfer-middle.png",room),kSceneHeight);
  settled();const uint32 done=menuCapture(Common::String::format("storage-menu-r1%02x-transfer-done.png",room),kSceneHeight);
  if(!from || !middle || !done || from==middle || middle==done || _boxTransferItem)return fail("Chest icon did not visibly travel to its destination");
  _boxPane=true;_boxSelection=0;for(uint i=0;i<ItemBox::kSlots;++i)if(_progress.itemBox.slots[i].item==3)_boxSelection=i;
  const Inventory bagBefore=_progress.inventory;while(_progress.inventory.add(34)){};itemBoxKey(Common::KEYCODE_RETURN);
  if(_boxTransferItem || _progress.itemBox.count(3)!=1 || _progress.inventory.count(3) || _boxNotice.empty())return fail("Full bag lost a stored item or started a false transfer");_progress.inventory=bagBefore;
  itemBoxKey(Common::KEYCODE_RETURN);settled();if(!packed())return fail("Retrieving left gaps in the item box");itemBoxKey(Common::KEYCODE_ESCAPE);
  if(worldCapture("closed-again")!=closed || _sound->effectsPlayed()<soundStart+2)return fail("Closing storage did not restore its closed pose and sound");
  if(_boxOpen || _progress.inventory.count(3)!=1 || _progress.itemBox.count(3) || _progress.handgunRounds()!=15 || !_progress.equipWeapon(3))return fail("Retrieving the gun lost loaded ammunition");
  const Inventory skipBag=_progress.inventory;const ItemBox skipBox=_progress.itemBox;
  openItemBox();if(!_boxOpen || !_itemBoxScene.opening)return fail("Reopening storage omitted its lid animation");
  itemBoxKey(Common::KEYCODE_RETURN);
  if(!_boxOpen || _itemBoxScene.opening || memcmp(&skipBag,&_progress.inventory,sizeof(skipBag)) || memcmp(&skipBox,&_progress.itemBox,sizeof(skipBox)))return fail("Skipping chest opening transferred an item or failed to enter storage");
  itemBoxKey(Common::KEYCODE_ESCAPE);
  if(_boxOpen || worldCapture("reopened-closed")!=closed)return fail("Reopened chest did not close cleanly");
 }
 // Slot packing is a UI boundary: transaction/examination indices stay stable
 // until their action completes, then selection and combine-source follow items.
 const ProgressState beforePacking=_progress;_progress.inventory.remove(0);_inventorySelection=3;_combineSource=2;_inventoryOpen=true;_inventoryHeader=_inventoryMenu=-1;
 Graphics::Surface packedScreen;packedScreen.create(kSceneWidth,kSceneHeight,format);drawInventory(packedScreen);packedScreen.free();
 if(!packed() || _inventorySelection!=2 || _combineSource!=1 || !_progress.inventory.count(3) || _progress.equippedWeapon!=3)return fail("Inventory UI packing left holes or moved the selected/combine/equipped identity");
 _progress=beforePacking;_inventoryOpen=false;_combineSource=-1;_inventorySelection=0;
 const Math::Vector3d stair(-140.072617f,.001486f,-405.881683f);
 if(!loadRoom(2,7,&stair,3,0) || _enemies.actors.size()!=2)return fail("Source stairwell spawns did not create both ordinary zombies");
 const EnemyScene initial=_enemies;
 for(uint i=0;i<2;++i){const auto &actor=_enemies.actors[i];const auto &spawn=_enemySpawns.spawns[i];
  if(actor.persistentId!=522+i || actor.source!=i || actor.position!=spawn.position || actor.yaw!=spawn.angles.y() || actor.activationFlags!=spawn.flags || _enemies.models[actor.model].name!=(i ? "em11" : "em10"))return fail("Stairwell identity, placement or model differs from source");
 }
 uint enemyPixels=0;
 for(uint cut=0;cut<_cameras.size();++cut){bool used=false;for(const auto &region:_cameraRegions)used|=region.enabled && region.cut==cut;if(!used)continue;
  if(!loadBackground(cut))return false;Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=cut;
  drawEnemies(image,RoomProjection(_cameras[cut],kSceneWidth,kSceneHeight),depth,flash);uint pixels=0;
  for(int y=0;y<image.h;++y)for(int x=0;x<image.w;++x)pixels+=READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));enemyPixels+=pixels;
  if(pixels && ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("storage-stair-zombies-%u.png",cut))).createWriteStream());if(!out || !Image::writePNG(*out,image)){image.free();return false;}}
  image.free();
 }
 if(enemyPixels<100)return fail("Stairwell zombies are not visible against original room depth");
 auto &enemy=_enemies.actors[0];bool stance=false;
 for(uint heading=0;heading<16;++heading){const float angle=heading*float(M_PI/8);Math::Vector3d point=enemy.position-Math::Vector3d(sinf(angle)*250,0,cosf(angle)*250);float floor;
  if(!floorHeight(_collisionMesh,point.x(),point.z(),enemy.position.y(),40,40,floor))continue;point.y()=floor;
  if(!roomSegmentClear(_collisionMesh,point+Math::Vector3d(0,100,0),enemy.position+Math::Vector3d(0,100,0)))continue;
  _playerPosition=point;_playerYaw=angle;stance=true;break;
 }
 if(!stance || !selectWeaponBank(3))return fail("Stairwell zombie has no supported shooting stance");
 _handgun=HandgunState();_playerDamage=PlayerDamageState();_capture=FrontCaptureState();_knifeInput=KnifeInput();_paused=false;
 uint shots=0,hits=0;const uint steps=_sound->enemyStepsPlayed();uint32 last=_system->getMillis();
 const auto key=[&](Common::KeyCode code,bool down){Common::Event e;e.type=down ? Common::EVENT_KEYDOWN : Common::EVENT_KEYUP;e.kbd.keycode=code;handleInputEvent(e,last);};
 for(uint tick=0;tick<1800 && enemy.combatPhase!=3 && _progress.health;++tick){
  if(_capture.playerHeld && _capture.active()){key(Common::KEYCODE_SPACE,true);key(Common::KEYCODE_SPACE,false);}
  else{const auto relative=enemy.position-_playerPosition;_playerYaw=atan2f(relative.x(),relative.z());key(Common::KEYCODE_LCTRL,true);key(Common::KEYCODE_SPACE,true);}
  const uint hp=enemy.health,rounds=_progress.handgunRounds();updatePlayer(100);updateEnemies(100);hits+=enemy.health<hp;shots+=_progress.handgunRounds()<rounds;
 }
 key(Common::KEYCODE_SPACE,false);key(Common::KEYCODE_LCTRL,false);
 if(enemy.health || enemy.combatPhase!=3 || !_progress.campaign.get(2,522) || !shots || !hits || _sound->enemyStepsPlayed()<=steps)return fail("Stairwell zombie did not move, sound, accept handgun damage and reach saved defeat");
 Common::Array<byte> save;ProgressState loaded;if(!encodeProgress(_progress,save,_status) || !decodeProgress(save,loaded,_status))return false;
 _progress=loaded;if(!loadRoom(2,7,&stair,3,0) || _enemies.actors.size()!=2 || _enemies.actors[0].health || _enemies.actors[0].combatPhase!=3 || _enemies.actors[1].health==0 || !_progress.inventory.count(3) || !_progress.inventory.count(45))return fail("Storage-route return/save lost a weapon, key or zombie defeat state");

 const Math::Vector3d closet(166.260071f,.149521f,-191.17894f);
 if(!loadRoom(1,14,&closet,0,-float(M_PI/2)) || _pickups.size()!=2 || _pickups[0].item!=17 || _pickups[0].collectedBit!=330)return fail("Original closet ammunition binding is absent");
 const RoomPickup ammo=_pickups[0];bool reachable=false;
 for(uint heading=0;heading<32 && !reachable;++heading){const float angle=heading*float(M_PI/16);Math::Vector3d feet=ammo.position-Math::Vector3d(sinf(angle)*70,0,cosf(angle)*70);float floor;
  if(!floorHeight(_collisionMesh,feet.x(),feet.z(),0,40,40,floor))continue;feet.y()=floor;_playerPosition=feet;_playerYaw=angle;reachable=currentInteraction()==int(ammo.event);
 }
 if(!reachable)return fail("Original closet ammunition region is unreachable");
 const uint reserve=_progress.inventory.count(17);interact();if(!_pendingPickup)return fail("Closet ammunition did not offer pickup");closeDialog(false);
 if(_progress.inventory.count(17)!=reserve || !pickupAvailable(ammo,_progress))return fail("Refused ammunition changed progress");
 interact();closeDialog(true);
 if(_progress.inventory.count(17)!=reserve+15 || pickupAvailable(ammo,_progress))return fail("Confirmed ammunition did not grant15 rounds");
 if(!loadRoom(1,14,&closet,0,-float(M_PI/2)) || pickupAvailable(_pickups[0],_progress))return fail("Collected closet ammunition reappeared");

 for(uint difficulty:{1U,2U}) {
  // Difficulty selection is a fresh-game fixture: prior corpse positions persist.
  _progress.startChris();_progress.supplyDifficulty=difficulty;
  if(!loadRoom(2,7,&stair,3,0) || _enemies.actors.size()!=3)return fail("Stairwell difficulty did not select all three source zombies");
  const uint sources[3]={0,difficulty==2 ? 4U : 1U,difficulty==2 ? 5U : 2U};
  for(uint i=0;i<3;++i)if(_enemies.actors[i].source!=sources[i] || _enemies.actors[i].persistentId!=522+i || _enemies.actors[i].position!=_enemySpawns.spawns[sources[i]].position)return fail("Stairwell difficulty actor source or position differs");
 }
 debug("HD storage route: PASS: animated original chest lid/delayed sound/focus/menu pause/closed return, original-art paper/rollers/headers/gold cursor, six-row scrolling, keyboard repeat/confirmation/focus, keyboard/D-pad/stick6/8-slot navigation, both original chest models/%u pixels, sg31 theme, normal deposit/retrieve/loaded gun, two stairwell zombies/%u pixels, %u shots/%u hit updates, steps, key/weapon retention, saved defeat/return and source15-round pickup/cancel/revisit, Normal/Hard three-actor source patterns",boxPixels,enemyPixels,shots,hits);
 return true;
}
} }
