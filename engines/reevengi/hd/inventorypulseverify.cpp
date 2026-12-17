/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/opening.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyInventoryPulse(){
 const ProgressState saved=_progress;const InventoryPulse pulse=_inventoryPulse;const CampaignRandom random=_campaignRandom;
 const auto fail=[&](const char *text)->bool{_status=text;return false;};
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth,kSceneHeight,&format);
 const auto capture=[&](const char *name,const Graphics::Surface &surface)->bool{if(!ConfMan.hasKey("hd_transition_capture"))return true;Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());return out && Image::writePNG(*out,surface);};
 _progress.startChris();_inventoryOpen=true;_inventoryMenu=_inventoryHeader=-1;_focusPaused=false;
 if(!_inventoryPulseData.loaded() || _inventoryPulseData.samples[9]!=-23 || _inventoryPulseData.samples[5*50+17]!=-12.899999618530273f)return fail("Installed original ECG tables differ");
 if(!resetInventoryPulse(_inventoryPulse,_inventoryPulseData,0))return false;
 const Math::Vector3d feet=_playerPosition;const CampaignRandom gameplay=_campaignRandom;const uint health=_progress.health;
 Graphics::Surface first,second;first.create(kSceneWidth,kSceneHeight,format);second.create(kSceneWidth,kSceneHeight,format);drawInventory(first);
 for(uint tick=0;tick<10;++tick){updateInventoryPulse(100);updatePlayer(100);updateEnemies(100);}
 drawInventory(second);uint changed=0,outside=0;
 for(uint y=0;y<kSceneHeight;++y)for(uint x=0;x<kSceneWidth;++x)if(READ_UINT32(first.getBasePtr(x,y))!=READ_UINT32(second.getBasePtr(x,y))){++changed;outside+=x<196 || x>=550 || y<312 || y>=526;}
 if(changed<100 || outside || _playerPosition!=feet || _progress.health!=health || memcmp(gameplay.words,_campaignRandom.words,sizeof(gameplay.words)))return fail("Idle inventory ECG did not animate independently inside its graph");
 if(!capture("inventory-ecg-fine-0.png",first) || !capture("inventory-ecg-fine-1.png",second))return false;
 // Main rendering callback uses the inventory-only path while its clock runs.
 draw();Graphics::Surface live;live.copyFrom(*_system->lockScreen());_system->unlockScreen();uint mismatch=0;for(uint y=0;y<kSceneHeight;++y)for(uint x=0;x<kSceneWidth;++x)mismatch+=READ_UINT32(live.getBasePtr(x,y))!=READ_UINT32(second.getBasePtr(x,y));live.free();if(mismatch)return fail("Live inventory draw differs from animated panel");
 const InventoryPulse stopped=_inventoryPulse;_focusPaused=true;updateInventoryPulse(100);_focusPaused=false;if(_inventoryPulse.sample!=stopped.sample || _inventoryPulse.clock!=stopped.clock)return fail("ECG advanced while application was unfocused");
 _inventoryOpen=false;updateInventoryPulse(100);_inventoryOpen=true;if(_inventoryPulse.sample!=stopped.sample)return fail("Closed inventory advanced ECG");
 uint conditions=0;
 for(uint hp:{1049U,699U,349U}){_progress.health=hp;const uint row=inventoryHealthRow(hp,1400);resetInventoryPulse(_inventoryPulse,_inventoryPulseData,row);drawInventory(first);for(uint tick=0;tick<10;++tick)updateInventoryPulse(100);drawInventory(second);uint pixels=0;for(uint y=312;y<526;++y)for(uint x=196;x<550;++x)pixels+=READ_UINT32(first.getBasePtr(x,y))!=READ_UINT32(second.getBasePtr(x,y));if(pixels<50 || _inventoryPulse.sample!=30)return fail("A damaged-health ECG profile does not animate");if(!capture(Common::String::format("inventory-ecg-health-%u.png",hp).c_str(),second))return false;++conditions;}
 _progress.health=1400;_progress.poisonFlags=1;resetInventoryPulse(_inventoryPulse,_inventoryPulseData,0);updateInventoryPulse(34);if(_inventoryPulse.sample!=1 || inventoryHealthRow(1400,1400,1)!=3)return fail("Poison label incorrectly replaces health rhythm");drawInventory(second);if(!capture("inventory-ecg-poison.png",second))return false;
 _progress.poisonFlags=0;_progress.health=349;resetInventoryPulse(_inventoryPulse,_inventoryPulseData,5);updateInventoryPulse(100);const uint32 old=_inventoryPulse.colors[0];_progress.health=1400;updateInventoryPulse(34);if(_inventoryPulse.colors[0]!=_inventoryPulseData.colors[0] || _inventoryPulse.colors[1]!=old)return fail("Health recovery does not update new ECG samples while preserving history");
 // The lower panel is equipment, independent of bag cursor and description.
 const auto panel=[&](Graphics::Surface &surface)->uint32{uint32 hash=0;for(uint y=1176;y<1424;++y)for(uint x=1399;x<1851;++x)hash=hash*33+READ_UINT32(surface.getBasePtr(x,y));return hash;};
 for(uint character=0;character<2;++character){
  if(character)_progress.startJill();else _progress.startChris();
  for(uint item:{3U,6U,33U,45U,27U})if(!_progress.inventory.count(item) && !_progress.inventory.add(item))return fail("Cannot prepare equipment panel fixture");
  for(const auto &slot:_progress.inventory.slots)if(!loadInventoryIcon(slot.item))return false;
  _inventorySelection=0;_inventoryMenu=_inventoryHeader=-1;_inventoryNotice.clear();_progress.equipWeapon(0);drawInventory(first);const uint32 empty=panel(first);
  if(!capture(character ? "inventory-jill-unequipped.png" : "inventory-chris-unequipped.png",first))return false;
  for(uint weapon:character ? Common::Array<uint>{1U,3U,6U} : Common::Array<uint>{2U,3U,6U}){
   for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==weapon)_inventorySelection=i;
   useInventoryItem();if(_progress.equippedWeapon!=weapon)return fail("Inventory action did not equip the selected weapon");drawInventory(second);const uint32 equipped=panel(second);
   if(equipped==empty)return fail("Equipped weapon is absent from the lower inventory panel");
   for(uint selection=0;selection<_progress.inventory.capacity;++selection){_inventorySelection=selection;drawInventory(second);if(panel(second)!=equipped)return fail("Selecting another item changed the equipment panel");}
   if(!capture(Common::String::format("inventory-%s-equipped-%u.png",character ? "jill":"chris",weapon).c_str(),second))return false;
   for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==weapon)_inventorySelection=i;
   useInventoryItem();if(_progress.equippedWeapon)return fail("Inventory action did not unequip the weapon");
   for(uint selection=0;selection<_progress.inventory.capacity;++selection){_inventorySelection=selection;drawInventory(second);if(panel(second)!=empty)return fail("Unequipped panel displays a weapon or another selected object");}
  }
 }
 first.free();second.free();_inventoryOpen=false;_progress=saved;_inventoryPulse=pulse;_campaignRandom=random;
 debug("HD inventory ECG: PASS original six profiles, %u changing Fine pixels and %u damaged-health profiles, health recovery/history, poison label, idle redraw, focus/closed pause, gameplay and RNG conservation; Chris/Jill equipped-only lower panel, all bag selections and equip/unequip actions",changed,conditions);return true;
}
} }
