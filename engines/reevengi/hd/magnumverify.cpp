/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/weaponvisibility.h"
#include "common/debug.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/endian.h"
#include "common/system.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyMagnum(){
 const auto fail=[&](const char *text){warning("HD Magnum detail: %s",_status.c_str());_status=text;return false;};
 // Obtain the real reward through the already-owned Wind/button/socket route.
 if(!verifyCrestTombs())return false;const auto earned=_progress;
 const auto select=[&](uint item){for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==item){_inventorySelection=i;return true;}return false;};
 const auto held=[&](uint character,const char *stage){
  uint pixels=0;Graphics::Surface best;
  for(uint view=0;view<4;++view){RoomCamera camera={};const float a=_playerYaw+float(M_PI/4+view*M_PI/2);
   const auto eye=_playerPosition+Math::Vector3d(sinf(a)*330,200,cosf(a)*330),target=_playerPosition+Math::Vector3d(0,110,0);
   for(uint axis=0;axis<3;++axis){camera.position[axis]=eye.getData()[axis];camera.target[axis]=target.getData()[axis];}camera.fovY=45;
   Graphics::Surface base;base.create(kSceneWidth, kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());base.fillRect(base.getRect(),base.format.RGBToColor(30,30,30));Common::Array<float> depth;depth.resize(kScenePixels);for(auto &v:depth)v=1;
   RoomProjection projection(camera, kSceneWidth, kSceneHeight);ActorFlash light;drawPlayer(base,_playerMesh,projection,_playerPosition,_playerYaw,depth,&_playerMaterials,&_playerTextures,&_pose,&light);
   Graphics::Surface gun;gun.copyFrom(base);drawHandgun(gun,projection,depth,light);uint count=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)count+=READ_UINT32(gun.getBasePtr(x,y))!=READ_UINT32(base.getBasePtr(x,y));
   if(count>pixels){pixels=count;best.copyFrom(gun);}gun.free();base.free();
  }
  if(pixels && ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("magnum-%u-%s.png",character,stage))).createWriteStream());if(!out || !Image::writePNG(*out,best)){best.free();return false;}}
  best.free();return pixels>10;
 };
 uint shots=0;
 for(uint character=0;character<2;++character){
  _progress=earned;
  if(!character){_progress.startChris();_progress.inventory.add(11);for(auto &slot:_progress.inventory.slots)if(slot.item==11)slot.ammunition=6;}
  _progress.campaign.set(1,3);_progress.campaign.set(0,3); // Original contact-room story admission fixture.
  _paused=_focusPaused=_gameMenuOpen=_inventoryOpen=_examineOpen=false;_automaticCamera=false;
  const Math::Vector3d arrival(-406.190002f,400.240112f,244.433f);
  if(!loadRoom(1,3,&arrival,0,0) || _enemies.actors.size()!=1 || !select(11))return fail("Original zombie contact room is unavailable");
  _inventoryOpen=true;useInventoryItem();_inventoryOpen=false;updatePlayer(100);
  if(_progress.equippedWeapon!=11 || _activeWeaponBank!=11 || _magnum.character!=character || _magnum.model.bones.size()!=2)return fail("Inventory failed to select the actual Magnum weapon bank");
  if(!held(character,"equipped"))return fail("Equipped Magnum is invisible");
  const auto position=_playerPosition;_keys[0]=true;_running=true;for(uint t=0;t<12;++t)updatePlayer(33);_keys[0]=false;_running=false;
  if((_playerPosition-position).length()<1 || !held(character,"running"))return fail("Running lost the equipped Magnum");
  _inventoryOpen=true;useInventoryItem();_inventoryOpen=false;if(_progress.equippedWeapon || held(character,"unequipped"))return fail("Unequip action did not clear the Magnum");
  _inventoryOpen=true;useInventoryItem();_inventoryOpen=false;updatePlayer(100);
  const auto contactProgress=_progress;
  auto &actor=_enemies.actors[0];const uint initial=actor.health;
  bool stance=false;
  for(uint heading=0;heading<32 && !stance;++heading){const float angle=heading*float(M_PI/16);auto feet=actor.position-Math::Vector3d(sinf(angle)*240,0,cosf(angle)*240);float floor;
   if(!floorHeight(_collisionMesh,feet.x(),feet.z(),actor.position.y(),80,80,floor))continue;feet.y()=floor;
   KnifeTarget target;if(!crimsonKnifeTarget(_enemies.models[actor.model],actor,target))return false;
   Math::Vector3d root;if(!prepareWeaponVisibilityOrigin(feet,2,_bones,_playerBonePose,root))return false;
   Common::Array<KnifeTarget> targets;targets.push_back(target);Common::Array<uint> selected;
   if(selectHandgunTargets(1,feet,angle,root,_collisionMesh,targets,selected) && !selected.empty()){_playerPosition=feet;_playerYaw=angle;stance=true;}
  }
  if(!stance)return fail("Original zombie has no reachable Magnum stance");
  const uint critical=_progress.handgunCriticalCounter;_knifeInput=KnifeInput();_knifeInput.ready=true;_knifeInput.attack=true;
  for(uint t=0;t<180 && _progress.firearmRounds(11)==6;++t)updatePlayer(33);
  if(_progress.firearmRounds(11)!=5 || actor.health || !_progress.campaign.get(2,actor.persistentId) || _progress.handgunCriticalCounter!=critical)return fail("Real Magnum shot did not kill the unmodified normal zombie or spent the handgun counter");++shots;
  debug("HD Magnum contact: character%u original zombie HP%u ->%u using one owned round; class3 persistent death",character,initial,actor.health);
  _knifeInput.attack=false;_knifeInput.ready=false;for(uint t=0;t<150;++t)updatePlayer(33);
  if(!_progress.inventory.add(25,8,255))return false;
  // Combining uses only item25; reload consumes the matching owned rounds.
  if(!select(11))return false;const uint gun=_inventorySelection;if(!select(25))return false;const uint ammo=_inventorySelection;
  _inventoryOpen=true;_combineSource=gun;_inventorySelection=ammo;combineInventoryItems();_inventoryOpen=false;
  if(_progress.firearmRounds(11)!=6 || _progress.inventory.count(25)!=7)return fail("Inventory combination did not conserve Magnum rounds");
  // Remove the owned reserve into the box, then exercise six shots and empty-trigger latching.
  if(!select(25) || !_progress.storeItem(_inventorySelection))return false;
  _knifeInput.ready=_knifeInput.attack=true;for(uint t=0;t<500 && _progress.firearmRounds(11);++t)updatePlayer(33);
  if(_progress.firearmRounds(11) || _progress.inventory.count(25))return fail("Six-shot cylinder did not empty");shots+=6;
  const auto rng=_campaignRandom;for(uint t=0;t<50;++t)updatePlayer(33);if(_progress.firearmRounds(11) || memcmp(&rng,&_campaignRandom,sizeof(rng)))return fail("Empty trigger emitted damage/RNG");
  bool restored=false;for(uint i=0;i<ItemBox::kSlots;++i)if(_progress.itemBox.slots[i].item==25){restored=_progress.retrieveItem(i);break;}if(!restored)return false;
  _knifeInput.attack=false;_handgunReload=true;for(uint t=0;t<160 && _progress.firearmRounds(11)==0;++t)updatePlayer(33);
  if(_progress.firearmRounds(11)!=6 || _progress.inventory.count(25)!=1 || _handgun.phase!=HandgunState::kReload)return fail("Live Magnum reload did not consume six matching rounds");
  const auto before=_handgun;const auto cylinderBefore=_magnum.reloadFrame;_focusPaused=true;updatePlayer(100);_focusPaused=false;if(_handgun.frame!=before.frame || _magnum.reloadFrame!=cylinderBefore)return fail("Paused reload advanced");
  _handgunReload=false;_knifeInput.ready=false;bool independent=false;for(uint t=0;t<150;++t){updatePlayer(33);independent|=_handgun.phase!=HandgunState::kReload && _magnum.reloading && _magnum.reloadFrame>=70;}
  if(!independent || _magnum.reloading)return fail("Original cylinder animation did not finish independently of player stow");
  if(_handgun.phase!=HandgunState::kLowered || !held(character,"reloaded"))return fail("Reload did not recover to the visible equipped gun");
  if(!saveProgress("openre-hd-magnum-private") || !loadProgress("openre-hd-magnum-private") || _progress.equippedWeapon!=11 || _progress.firearmRounds(11)!=6 || _activeWeaponBank!=11 || !held(character,"restored"))return fail("Equipped Magnum and cylinder did not survive real save/reentry");
  // Controlled placement fixture: retain the actual original model and HP,
  // and put three source-family bodies in one clear, floor-supported firing lane.
  _progress=contactProgress;
  const Math::Vector3d corridor(100,0,-300);if(!loadRoom(2,4,&corridor,0,0))return false;Common::Array<EnemyActor> originals;
  // The three actors come from different authored EMS patterns. This is a
  // weapon contact fixture, not a claim that they spawn together in this story state.
  for(uint pattern=0;pattern<_enemySpawns.patterns.size() && originals.size()<3;++pattern){EnemyScene authored;
   if(!prepareEnemies(2,4,_enemySpawns,_progress,authored,_campaignRandom,pattern))return false;
   for(const auto &a:authored.actors){bool duplicate=false;for(const auto &old:originals)duplicate|=a.persistentId==old.persistentId;
    if(duplicate || a.model>=authored.models.size() || !ordinaryZombieProfile(2,4,a.persistentId,authored.models[a.model].name) || !a.health)continue;
    auto copy=a;copy.frozen=copy.waking=false;copy.controller=1;copy.combatPhase=0;copy.motion=5;copy.frame=0;copy.hitInvulnerability=0;
    _enemies.models.push_back(authored.models[a.model]);copy.model=_enemies.models.size()-1;
    if(!poseEnemy(_enemies.models[copy.model],copy,_status))return false;originals.push_back(copy);if(originals.size()==3)break;
   }
  }
  if(originals.size()!=3)return fail("Three original ordinary profiles are unavailable for the placement fixture");
  const EnemyActor prototype=originals[0];bool aligned=false;
  for(uint heading=0;heading<64 && !aligned;++heading){const float angle=heading*float(M_PI/32);const Math::Vector3d forward(sinf(angle),0,cosf(angle));
   auto feet=prototype.position-forward*180;float floor;if(!floorHeight(_collisionMesh,feet.x(),feet.z(),prototype.position.y(),40,40,floor))continue;feet.y()=floor;
   _enemies.actors.clear();Common::Array<KnifeTarget> targets;
   bool floors=true;for(uint i=0;i<3;++i){auto copy=originals[i];copy.position=prototype.position+forward*(i*60.f);float y;
    if(!floorHeight(_collisionMesh,copy.position.x(),copy.position.z(),copy.position.y(),40,40,y)){floors=false;break;}copy.position.y()=y;_enemies.actors.push_back(copy);
    KnifeTarget target;if(!crimsonKnifeTarget(_enemies.models[copy.model],copy,target))return false;target.actor=i;targets.push_back(target);_progress.campaign.set(2,copy.persistentId,false);
   }if(!floors)continue;
   Math::Vector3d root;if(!prepareWeaponVisibilityOrigin(feet,2,_bones,_playerBonePose,root))return false;
   WeaponSceneVisibility visibility(_roomCollision->lineScene,sourceCollisionLineConfig());Common::Array<uint> selected;
   if(selectHandgunTargets(1,feet,angle,root,visibility,targets,selected) && selected.size()==3 && selected[0]==0 && selected[1]==1 && selected[2]==2 && magnumPenetrates(targets[0],targets[1],root) && magnumPenetrates(targets[1],targets[2],root)){
    _playerPosition=feet;_playerYaw=angle;aligned=true;
   }
  }
  if(!aligned)return fail("Original corridor has no clear three-body penetration fixture");
  _knifeInput=KnifeInput();_knifeInput.ready=_knifeInput.attack=true;
  for(uint t=0;t<180 && _progress.firearmRounds(11)==6;++t)updatePlayer(33);
  if(_progress.firearmRounds(11)!=5)return fail("Penetration spent more than one round");
  for(uint i=0;i<3;++i)if(_enemies.actors[i].health || !_progress.campaign.get(2,_enemies.actors[i].persistentId) || (i && _enemies.actors[i].headDestroyed))return fail("Magnum penetration lost a lined body or gave secondary head destruction");++shots;
  _knifeInput=KnifeInput();
  debug("HD Magnum penetration: character%u, three original bodies/HP in floor-supported visible lane, one round, secondary flags1 PASS",character);
  debug("HD Magnum profile: character%u; actual equip/unequip/running, original kill, six shots/empty, both reload routes, pause and private save PASS",character);
 }
 if(!_sound->verifyFirearmAudio(_status,11))return false;
 debug("HD Magnum: PASS earned crest reward plus two character combat profiles, %u real shots, original class3 resources, visibility, ammo25, manual/empty reload, pause and native save persistence",shots);return true;
}
} }
