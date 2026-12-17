/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "poolnative.h"
#include "playerscript.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/hashmap.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyPoolTraversal(){
 const auto fail=[&](const char*m){warning("HD pool traversal detail: %s",_status.c_str());_status=m;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=_focusPaused=_gameMenuOpen=false;
 _automaticCamera=_automaticMotion=true;
 const auto capture=[&](const Common::String&name){if(!ConfMan.hasKey("hd_transition_capture"))return true;draw();Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());return out&&Image::writePNG(*out,_scene);};
 uint climbs=0,walkTicks=0;
 const auto climb=[&](uint i,uint profile){
  if(currentPoolLadder()!=int(i)||currentInteraction()!=int(i))return false;
  const uint hp=_progress.health,equipped=_progress.equippedWeapon;const auto bag=_progress.inventory;const auto random=_campaignRandom;
  const float initialY=_playerPosition.y();const uint beforeSounds=_poolNative->_ladderSounds;
  interact();if(!poolBusy()||!_poolNative->_climbing||!playerScriptOwned()||_playerScript->equipmentVisible)return false;
  uint tick=0;uint lastPhase=~0U;
  for(;tick<1600&&poolBusy();++tick){
   if(tick==10){const auto clock=_playerScript->motion.clockSteps;const auto position=_playerPosition;const auto state=_poolNative->_climb;
    _focusPaused=true;updateGameplayStep(100);_focusPaused=false;_inventoryOpen=true;updateGameplayStep(100);_inventoryOpen=false;_gameMenuOpen=true;updateGameplayStep(100);_gameMenuOpen=false;updateGameplayStep(0);
    if(clock!=_playerScript->motion.clockSteps||position!=_playerPosition||state.phase1438!=_poolNative->_climb.phase1438)return false;
    ProgressState rejected;if(writeProgress(_progress,"pool-ladder-must-refuse",rejected)||loadRoom(3,2))return false;_status.clear();
   }
   updateGameplayStep(33);if(_poolNative->_failed)return false;
   if(poolBusy()&&lastPhase!=_poolNative->_climb.phase1438){lastPhase=_poolNative->_climb.phase1438;
    if(profile<2&&(lastPhase==1||lastPhase==3||lastPhase==6)&&!capture(Common::String::format("pool-ladder-p%u-a%u-phase%u.png",profile,i,lastPhase)))return false;}
  }
  if(poolBusy()||playerScriptOwned()||_progress.health!=hp||_progress.equippedWeapon!=equipped||memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots))||memcmp(random.words,_campaignRandom.words,sizeof(random.words)))return false;
  const float expected=i==0||i==2?200:500;
  if(fabsf(_playerPosition.y()-expected)>.5f||_poolNative->_ladderSounds<=beforeSounds||(_nativePlayer.life.query&0x40)||!(_nativePlayer.life.query&12))return false;
  float ground;if(!floorHeight(_collisionMesh,_playerPosition.x(),_playerPosition.z(),_playerPosition.y(),1,1,ground)||fabsf(ground-_playerPosition.y())>.1f)return false;
  ++climbs;debug("HD pool traversal ladder%u profile%u: %.3f->%.3f %u ticks, source sounds%u",i,profile,initialY,_playerPosition.y(),tick,_poolNative->_ladderSounds-beforeSounds);return true;
 };
 const auto freezeLift=[&](){
  const auto owner=_poolNative;if(!owner||!owner->_platformActive||!_playerScript)return false;
  const uint ticks=owner->_platformTicks;const auto feet=_playerPosition,body=owner->_platformPosition;
  const auto clock=_playerScript->motion.clockSteps;const float curve=owner->_platformTask.curve.clock;
  _focusPaused=true;updateGameplayStep(100);_focusPaused=false;_inventoryOpen=true;updateGameplayStep(100);_inventoryOpen=false;
  _gameMenuOpen=true;updateGameplayStep(100);_gameMenuOpen=false;_mapOpen=true;updateGameplayStep(100);_mapOpen=false;updateGameplayStep(0);
  ProgressState rejected;if(writeProgress(_progress,"pool-lift-must-refuse",rejected)||loadRoom(3,0))return false;_status.clear();
  return ticks==owner->_platformTicks&&feet==_playerPosition&&body==owner->_platformPosition&&clock==_playerScript->motion.clockSteps&&curve==owner->_platformTask.curve.clock;
 };
 // Resource/collision fixtures cover each original AEV and both characters.
 for(uint profile=0;profile<4;++profile){const uint character=profile&1;
  if(character)_progress.startJill();else _progress.startChris();
  const uint weapon=profile<2?(character?1:2):6;if(!_progress.inventory.count(weapon)&&!_progress.inventory.add(weapon))return false;if(!_progress.equipWeapon(weapon))return false;
  _progress.campaign.set(1,44);const Math::Vector3d entry(1700,500,-800);
  if(!loadRoom(3,1,&entry,1,3.14159274f))return fail("Pool resources could not load");
  if(_poolNative->_baseCollision.triangles.size()!=235||_collisionMesh.triangles.size()!=227||_poolNative->enemyCollision().triangles.size()!=235)return fail("Pool player/enemy attribute views do not preserve original categories");
  for(uint i=0;i<4;++i){const auto&a=_events[i];Math::Vector3d center;for(const auto&p:a.polygon)center+=Math::Vector3d(p.getX()*.25f,0,p.getY()*.25f);
   bool found=false;for(int x=-120;x<=120&&!found;x+=10)for(int z=-120;z<=120&&!found;z+=10){float y;if(!floorHeight(_collisionMesh,center.x()+x,center.z()+z,a.floor*50,20,20,y))continue;
    for(uint h=0;h<16;++h){_playerPosition=Math::Vector3d(center.x()+x,y,center.z()+z);_playerYaw=h*float(M_PI)/8;if(currentPoolLadder()==int(i)){found=true;break;}}}
   if(!found)return fail("An authored ladder cannot be reached on the collision floor");
   if(!climb(i,profile))return fail("Source ladder model/action/control/floor handoff failed");
  }
 }
 // Walk across the actual room. Only the carried Crank/start doorway are
 // fixtures; water and ladder state must be earned through ordinary Use.
 for(uint character=0;character<2;++character){
  if(character)_progress.startJill();else _progress.startChris();
  if(!_progress.inventory.add(60))return false;const Math::Vector3d entry(1704.6666259765625f,500,-333.6502380371094f);
  if(!loadRoom(3,1,&entry,1,0))return fail("Original entrance into courtyard failed");
  const auto walk=[&](uint target,bool door,bool execute=true){
   RoomEvent area;if(door){const auto&d=_doors[target];area.enabled=d.enabled;area.floor=d.floor;area.height=d.height;area.areaType=17;area.polygon=d.polygon;}else area=_events[target];
   Math::Vector3d center;for(const auto&p:area.polygon)center+=Math::Vector3d(p.getX()*.25f,0,p.getY()*.25f);
   const float heading=door?atan2f(center.x()-_playerPosition.x(),center.z()-_playerPosition.z()):target<4?float(_events[target].value)*1.5707963705f:3.14159274f;
   const auto reached=[&](const Math::Vector3d&p){return door?facingDoor(_doors,p,heading)==int(target):target<4?_poolNative->ladderAt(p,heading)==int(target):canReachEvent(_events[target],p,heading);};
   struct Node{Math::Vector3d p;int x=0,z=0,parent=-1;};Common::Array<Node> nodes;Common::HashMap<uint,int> seen;
   const auto origin=_playerPosition;const auto key=[](int x,int z){return uint((x+120)*241+z+120);};Node start;start.p=origin;nodes.push_back(start);seen[key(0,0)]=0;int end=-1;
   for(uint at=0;at<nodes.size()&&end<0;++at){const auto current=nodes[at];if(reached(current.p)){end=at;break;}
    for(int dx=-1;dx<=1;++dx)for(int dz=-1;dz<=1;++dz){if((!dx&&!dz)||abs(current.x+dx)>120||abs(current.z+dz)>120)continue;
     Node n;n.x=current.x+dx;n.z=current.z+dz;n.parent=at;const uint slot=key(n.x,n.z);if(seen.contains(slot))continue;
     const float x=origin.x()+n.x*20,z=origin.z()+n.z*20;n.p=current.p;moveInRoom(_collisionMesh,n.p,Math::Vector3d(x-n.p.x(),0,z-n.p.z()));
     if(reached(n.p)){end=nodes.size();nodes.push_back(n);break;}
     if(fabsf(n.p.x()-x)>1||fabsf(n.p.z()-z)>1)continue;seen[slot]=nodes.size();nodes.push_back(n);
    }
   }
   if(end<0){if(!execute)return false;float minY=1e6f,maxY=-1e6f,near=1e20f;Math::Vector3d closest;for(const auto&n:nodes){minY=MIN(minY,n.p.y());maxY=MAX(maxY,n.p.y());const auto d=n.p-center;const float distance=d.x()*d.x()+d.z()*d.z();if(distance<near){near=distance;closest=n.p;}}debug("HD pool walk extent y%.2f..%.2f closest %.2f,%.2f,%.2f",minY,maxY,closest.x(),closest.y(),closest.z());debug("HD pool walk no route: target%u door%u %u cells from%.2f,%.2f,%.2f",target,door,nodes.size(),origin.x(),origin.y(),origin.z());return false;}
   if(!execute)return true;
   Common::Array<Math::Vector3d> reverse,path;for(int n=end;n>=0;n=nodes[n].parent)reverse.push_back(nodes[n].p);for(uint n=reverse.size();n>0;--n)path.push_back(reverse[n-1]);uint point=0;
   for(uint tick=0;tick<3500;++tick){if(reached(_playerPosition)){_keys[0]=false;_playerYaw=heading;updatePose();debug("HD pool walk: target%u door%u %u ticks feet%.2f,%.2f,%.2f",target,door,tick,_playerPosition.x(),_playerPosition.y(),_playerPosition.z());return true;}
    while(point+1<path.size()&&(path[point]-_playerPosition).length()<5)++point;
    const auto toward=path[point]-_playerPosition;_playerYaw=atan2f(toward.x(),toward.z());_keys[0]=true;updateGameplayStep(33);_keys[0]=false;++walkTicks;
   }return false;
  };
  if(walk(5,false,false))return fail("Filled pool permitted a walking bypass to the lift");
  if(_progress.campaign.get(1,44)||currentPoolLadder()>=0||!walk(4,false))return fail("Filled pool/crank approach is not reachable normally");
  uint slot=0;while(slot<_progress.inventory.capacity&&_progress.inventory.slots[slot].item!=60)++slot;
  _inventoryOpen=true;_inventorySelection=slot;useInventoryItem();if(!poolBusy())return fail("Carried Crank Use did not start drain");
  for(uint i=0;i<1600&&poolBusy();++i)updateGameplayStep(33);for(uint i=0;i<20&&!_dialogPages.empty();++i)closeDialog(true);
  if(poolBusy()||!_progress.campaign.get(1,44))return fail("Actual source action/drain movie did not enable ladders");
  if(!walk(0,false)||!climb(0,10+character))return fail("Could not walk from Crank and descend into pool");
  const auto lowPrefix=Common::String::format("pool-floor-route-%u",character);if(!saveProgress(lowPrefix.c_str())||!loadProgress(lowPrefix.c_str()))return fail("Pool bottom save/reload failed");
  if(!walk(3,false)||!climb(3,10+character)||!walk(5,false))return fail("Could not cross pool, ascend and reach the lift");
  if(currentPoolPlatform()!=5)return fail("Lift source AEV5 did not select its actual platform");
  if(!capture(Common::String::format("pool-lift-ready-%u.png",character)))return false;
  const auto platform=_poolNative;interact();if(!poolBusy()||!platform->_platformActive)return fail("Actual lift interaction did not start source104");
  for(uint n=0;n<300&&poolBusy();++n){updateGameplayStep(33);
   if(n==10&&!freezeLift())return fail("Lift did not preserve its owner/clock under pause/menu/save/door gates");
   if(n==20&&!capture(Common::String::format("pool-lift-moving-%u.png",character)))return false;
   if(platform->_failed||(_poolNative&&_poolNative->_failed))return fail("Original lift/task/ADR owner refused");}
  if(_stage!=3||_room!=2||!_progress.campaign.get(1,361)||platform->_platformActive||platform->_platformTicks<40||!platform->_platformPosts)return fail("Physical source lift did not reach waterfall courtyard");
  if(_progress.inventory.count(60)!=1||!_progress.campaign.get(1,44))return fail("Traversal consumed Crank or lost drain state");
  if(poolBusy()||playerScriptOwned()||!_poolNative->_waterfall||_poolNative->_platformTask.event!=108||_poolNative->_platformTicks<40)return fail("Waterfall arrival lift did not finish its actual floor query");
  if(!capture(Common::String::format("waterfall-lift-arrived-%u.png",character)))return false;
  const auto courtyardPrefix=Common::String::format("waterfall-lift-route-%u",character);
  if(!saveProgress(courtyardPrefix.c_str())||!loadProgress(courtyardPrefix.c_str())||poolBusy()||!_poolNative->_waterfall)return fail("Waterfall save replayed the room arrival lift");
  const uint hp=_progress.health,equipped=_progress.equippedWeapon;const auto bag=_progress.inventory;
  _playerYaw=0;_keys[0]=true;for(uint n=0;n<25;++n)updateGameplayStep(33);_keys[0]=false;
  if(!walk(4,false)||currentPoolPlatform()!=4)return fail("Normal waterfall return cannot reach the actual lift AEV");
  const auto back=_poolNative;interact();if(!poolBusy()||!back->_platformActive)return fail("Return lift did not start original r302106");
  for(uint n=0;n<300&&poolBusy();++n){updateGameplayStep(33);if(n==10&&!freezeLift())return fail("Return lift pause/save gates failed");if(back->_failed||(_poolNative&&_poolNative->_failed))return fail("Return/arrival shared lift controller failed");}
  if(poolBusy()||_stage!=3||_room!=1||_progress.campaign.get(1,361)||!_progress.campaign.get(1,44)||playerScriptOwned()||_poolNative->_platformTask.event!=100)return fail("Return lift did not restore the actual r301 bank");
  if(_progress.health!=hp||_progress.equippedWeapon!=equipped||memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots)))return fail("Round-trip lift changed HP/equipment/inventory");
  if(!capture(Common::String::format("pool-lift-returned-%u.png",character)))return false;
  if(!walk(2,false)||!climb(2,10+character)||!walk(1,false)||!climb(1,10+character)||!walk(4,false))return fail("Could not walk/climb back across the drained pool");
  slot=0;while(slot<_progress.inventory.capacity&&_progress.inventory.slots[slot].item!=60)++slot;
  _inventoryOpen=true;_inventorySelection=slot;useInventoryItem();if(!poolBusy())return fail("Actual Crank Use did not refill the pool after return");
  for(uint n=0;n<1600&&poolBusy();++n)updateGameplayStep(33);for(uint n=0;n<20&&!_dialogPages.empty();++n)closeDialog(true);
  if(poolBusy()||_progress.campaign.get(1,44)||currentPoolLadder()>=0||walk(5,false,false))return fail("Refilled pool did not restore its real crossing barrier");
  if(!walk(0,true))return fail("Refilled pool cannot return to mansion courtyard doorway");useDoor();
  if(_stage!=3||_room!=0||_progress.inventory.count(60)!=1)return fail("Pool round trip did not return to mansion courtyard with Crank");
  debug("HD pool walking profile%u: earned drain, four natural ladders, lower-floor/waterfall disk saves, source lift round trip, earned refill and mansion courtyard return PASS",character);
 }
 debug("HD pool traversal: PASS %u actual climbs, %u walking ticks; all four source AEVs, C/J knife/Shotgun, one current model owner, actual sounds, pause/door/save locks, equipped item/HP/RNG conservation, earned drain, pool-floor/waterfall disk restore, source r301/r302 lift round trip, refill and mansion courtyard return",climbs,walkTicks);return true;
}
} }
