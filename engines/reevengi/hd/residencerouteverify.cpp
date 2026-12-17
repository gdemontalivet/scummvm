/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "residencebath.h"
#include "cabinitems.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/hashmap.h"
#include "common/fs.h"
#include "common/system.h"
#include "image/png.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyResidenceRoute(){
 const auto fail=[&](const char*m){warning("HD Residence route detail: %s",_status.c_str());_status=m;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();_wide=ConfMan.getBool("hd_verify_residence_bath_only");initGraphics(kSceneWidth, screenHeight(_wide),&format);_paused=_focusPaused=_gameMenuOpen=false;_automaticCamera=_automaticMotion=true;
 uint walks=0;
 const auto walk=[&](uint target,bool pickup=false){
  if(pickup?(target>=_events.size()||!_events[target].enabled):(target>=_doors.size()||!_doors[target].enabled))return false;
  const auto polygon=pickup?_events[target].polygon:_doors[target].polygon;Math::Vector3d center;for(const auto&p:polygon)center+=Math::Vector3d(p.getX()*.25f,0,p.getY()*.25f);
  const auto heading=[&](const Math::Vector3d&p){return atan2f(center.x()-p.x(),center.z()-p.z());};
  const auto reached=[&](const Math::Vector3d&p){return pickup?canReachWorldPickup(_stage,_room,_events[target],p,heading(p)):facingDoor(_doors,p,heading(p))==int(target);};
  struct Node{Math::Vector3d p;int x=0,z=0,parent=-1;};Common::Array<Node> nodes;Common::HashMap<uint,int> seen;
  const auto origin=_playerPosition;const auto key=[](int x,int z,float y){return uint(((int(floorf(y/20))+256)*321+x+160)*321+z+160);};
  Node start;start.p=origin;nodes.push_back(start);seen[key(0,0,origin.y())]=0;int end=-1;
  for(uint at=0;at<nodes.size()&&end<0;++at){const auto current=nodes[at];if(reached(current.p)){end=at;break;}
   for(int dx=-1;dx<=1;++dx)for(int dz=-1;dz<=1;++dz){if((!dx&&!dz)||abs(current.x+dx)>160||abs(current.z+dz)>160)continue;
    Node n;n.x=current.x+dx;n.z=current.z+dz;n.parent=at;const float x=origin.x()+n.x*20,z=origin.z()+n.z*20;
    n.p=current.p;moveInRoom(_collisionMesh,n.p,Math::Vector3d(x-n.p.x(),0,z-n.p.z()));
    if(reached(n.p)){end=nodes.size();nodes.push_back(n);break;}
    if(fabsf(n.p.x()-x)>1||fabsf(n.p.z()-z)>1)continue;
    const uint slot=key(n.x,n.z,n.p.y());if(seen.contains(slot))continue;seen[slot]=nodes.size();nodes.push_back(n);
   }
  }
  if(end<0){float near=1e20f;Math::Vector3d closest;for(const auto&n:nodes){const auto d=n.p-center;const float distance=d.x()*d.x()+d.z()*d.z();if(distance<near){near=distance;closest=n.p;}}
   debug("HD Residence route no path r%u%02x ADR%u: %u cells, origin%.2f,%.2f,%.2f closest%.2f,%.2f,%.2f",_stage,_room,target,nodes.size(),origin.x(),origin.y(),origin.z(),closest.x(),closest.y(),closest.z());return false;}
  Common::Array<Math::Vector3d> reverse,path;for(int n=end;n>=0;n=nodes[n].parent)reverse.push_back(nodes[n].p);for(uint n=reverse.size();n>0;--n)path.push_back(reverse[n-1]);uint point=0;
  for(uint tick=0;tick<6000;++tick){if(reached(_playerPosition)){_keys[0]=false;_playerYaw=heading(_playerPosition);updatePose();debug("HD Residence route r%u%02x ADR%u: %u actual walking ticks",_stage,_room,target,tick);return true;}
   while(point+1<path.size()&&(path[point]-_playerPosition).length()<5)++point;
   const auto delta=path[point]-_playerPosition;_playerYaw=atan2f(delta.x(),delta.z());_keys[0]=true;updateGameplayStep(33);_keys[0]=false;++walks;
   if(!_progress.health){debug("HD Residence route died r%u%02x",_stage,_room);return false;}
  }
  debug("HD Residence route stalled r%u%02x ADR%u at%.2f,%.2f,%.2f point%u/%u",_stage,_room,target,_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),point,path.size());return false;
 };
 const auto travel=[&](uint index,uint stage,uint room){if(!walk(index))return false;useDoor();return _stage==stage&&_room==room;};
 const auto dismiss=[&](bool yes){for(uint n=0;n<30&&!_dialogPages.empty();++n){_dialogRevealAll=true;closeDialog(yes);}};
 const auto capture=[&](uint ch,const char*suffix){if(!ConfMan.hasKey("hd_transition_capture"))return true;draw();Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("residence-key-%u-%s.png",ch,suffix))).createWriteStream());if(!out||!Image::writePNG(*out,_scene))return false;
  if(_wide){auto*display=_system->lockScreen();Common::ScopedPtr<Common::WriteStream> screenOut(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("residence-key-%u-%s-display.png",ch,suffix))).createWriteStream());const bool ok=display&&screenOut&&Image::writePNG(*screenOut,*display);_system->unlockScreen();if(!ok)return false;}return true;};
 for(uint ch=0;ch<2;++ch){
  // Real private checkpoint earned by the published pool traversal proof,
  // copied into this run's isolated SaveFileManager. No campaign-bit fixture.
  const auto prefix=Common::String::format("residence-route-start-%u",ch);
  if(!loadProgress(prefix.c_str())||_progress.character!=ch||_stage!=3||_room!=2||!_progress.campaign.get(1,44)||!_progress.campaign.get(1,361))return fail("Earned waterfall checkpoint did not restore");
  if(!travel(0,3,4))return fail("Cannot walk from waterfall lift to Residence path doorway");
  if(!travel(1,4,0))return fail("Cannot walk through garden path into Residence");
  if(!walk(1))return fail("Cannot approach original locked001 door");useDoor();
  if(_stage!=4||_room!=0||_progress.campaign.get(4,27)||_progress.inventory.count(49)||_dialogPages.empty())return fail("001 door opened without its source key");dismiss(true);
  if(!travel(2,4,5))return fail("Residence entrance cannot reach inner corridor");
  if(!travel(2,4,6))return fail("Inner corridor cannot reach lower-route access room");
  if(!travel(2,4,7))return fail("Lower-route room cannot reach001 Key room");
  const RoomPickup*key=nullptr;for(const auto&p:_pickups)if(p.item==49)key=&p;
  bool model=false;for(const auto&m:_pickupModels)model|=m.item==49&&!m.mesh.vertices.empty();
  if(!key||key->collectedBit!=366||key->event!=6||key->sourceFlags!=0x18||!pickupAvailable(*key,_progress)||!model||!_itemRules.get(49))return fail("Original001 Key item/model/AEV/definition is not bound");
  if(!walk(6,true)||currentInteraction()!=6)return fail("001 Key cannot be approached on the actual room floor");
  if(!capture(ch,"before"))return false;
  const auto bag=_progress.inventory;const uint hp=_progress.health,equipped=_progress.equippedWeapon;const auto random=_campaignRandom;
  interact();if(_dialogPages.empty()||!_pendingPickup)return fail("001 Key has no ordinary pickup confirmation");dismiss(false);
  if(_progress.inventory.count(49)||_progress.campaign.get(3,366)||memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots)))return fail("Declining001 Key changed ownership");
  while(_progress.inventory.add(6,1,1)){}const auto full=_progress.inventory;interact();dismiss(true);
  if(_progress.inventory.count(49)||_progress.campaign.get(3,366)||memcmp(full.slots,_progress.inventory.slots,sizeof(full.slots)))return fail("Full bag lost or consumed001 Key");
  _progress.inventory=bag;interact();dismiss(true);
  if(_progress.inventory.count(49)!=1||!_progress.campaign.get(3,366)||pickupAvailable(*key,_progress)||_progress.health!=hp||_progress.equippedWeapon!=equipped||memcmp(random.words,_campaignRandom.words,sizeof(random.words)))return fail("Normal001 Key collection failed conservation/persistence");
  for(const auto&slot:_progress.inventory.slots)if(slot.item==49&&slot.uses!=1)return fail("001 Key lost its original single-use count");
  if(!capture(ch,"collected"))return false;
  const auto keyPrefix=Common::String::format("residence-key-owned-%u",ch);
  if(!saveProgress(keyPrefix.c_str())||!loadProgress(keyPrefix.c_str())||_progress.inventory.count(49)!=1||!_progress.campaign.get(3,366))return fail("Owned001 Key did not survive actual disk restore");
  for(const auto&p:_pickups)if(p.item==49&&pickupAvailable(p,_progress))return fail("Saved001 Key respawned");
  if(!travel(0,4,6)||!travel(0,4,5)||!travel(0,4,0))return fail("Cannot walk back from001 Key room to Residence entrance");
  if(!walk(1))return fail("Cannot approach001 door with its owned key");useDoor();dismiss(true);
  if(!_progress.campaign.get(4,27)||_progress.inventory.count(49))return fail("Source001 Key did not unlock its original page27 door and discard after consent");
  useDoor();if(_stage!=4||_room!=1)return fail("Unlocked001 doorway did not enter its original room");
  if(!capture(ch,"001-entered"))return false;
  if(!travel(2,4,2))return fail("Room001 cannot reach its bathroom doorway");
  bool controlKey=false;for(const auto&p:_pickups)controlKey|=p.item==110&&pickupAvailable(p,_progress);
  if(controlKey)return fail("Control Room Key was granted before its bathtub sequence");
  if(ConfMan.getBool("hd_verify_residence_bath_only")){
   if(!_residenceBath||_residenceBath->failed()||!_residenceBath->dormant()||_enemies.actors.size()!=1||_enemies.actors[0].persistentId!=530||!_enemies.actors[0].frozen||_progress.campaign.get(2,530)||_events[0].enabled||!_events[1].enabled)return fail("Residence corpse/AEV initializer differs");
   // Constructor matrix uses the real installed EMS/model/health pipeline.
   // These are isolated constructor fixtures, not campaign progression grants.
   for(uint profile=0;profile<4;++profile)for(uint pattern=0;pattern<4;++pattern){
    ProgressState fixture;if(ch)fixture.startJill(profile);else fixture.startChris(profile);
    EnemyScene scene;CampaignRandom rng;
    if(!prepareEnemies(4,2,_enemySpawns,fixture,scene,rng,pattern)||scene.actors.size()!=1||scene.models.size()!=1)return fail("Residence source enemy constructor matrix failed");
    const auto&a=scene.actors[0];
    if(a.source!=pattern||a.persistentId!=530||scene.models[0].name!="em11"||a.pose.empty()||a.frozen!=(pattern<2)||!a.health||fixture.campaign.get(2,530)||a.position!=_enemySpawns.spawns[pattern].position)return fail("Residence corpse/standing EMS identity/pose/ownership differs");
   }
   const auto answer=[&](bool yes){uint32 last=0;for(uint n=0;n<30&&!_dialogPages.empty();++n){_dialogRevealAll=true;Common::Event event;event.type=Common::EVENT_KEYDOWN;event.kbd.keycode=yes?Common::KEYCODE_RETURN:Common::KEYCODE_ESCAPE;handleInputEvent(event,last);}};
   if(!walk(1,true))return fail("Cannot walk to the real Residence drain AEV1");
   if(!capture(ch,"bath-before"))return false;
   const auto originalBag=_progress.inventory;const auto originalRandom=_campaignRandom;const uint health=_progress.health;
   interact();updateGameplayStep(33);if(!residenceBathBusy()||_dialogPages.empty())return fail("Drain interaction did not request its source question");answer(false);updateGameplayStep(33);
   if(residenceBathBusy()||_progress.campaign.get(1,166)||_progress.inventory.count(110)||_events[0].enabled||memcmp(originalBag.slots,_progress.inventory.slots,sizeof(originalBag.slots))||memcmp(originalRandom.words,_campaignRandom.words,sizeof(originalRandom.words)))return fail("Declining Residence drain changed progression");
   interact();updateGameplayStep(33);answer(true);
   bool reveal=false,pause=false;uint ticks=0;float lowest=10000;uint lowestCrop=1000;
   while(residenceBathBusy()&&ticks++<600){
    const float corpseClock=_progress.corpses.clock;
    updateGameplayStep(33);if(residenceBathBusy()&&_progress.corpses.clock!=corpseClock)return fail("Residence drain advanced dormant corpse deadlines while gameplay was locked");lowest=MIN(lowest,_residenceBath->cropY());lowestCrop=MIN(lowestCrop,_cameraPan.top());
    if(_residenceBath->failed())return fail("Source Residence drain refused a live owner");
    if(!pause&&_playerScript){
     const auto feet=_playerPosition;const float frame=_motionFrame,y=_residenceBath->cropY();
     _paused=true;updateGameplayStep(100);_paused=false;_focusPaused=true;updateGameplayStep(100);_focusPaused=false;_gameMenuOpen=true;updateGameplayStep(100);_gameMenuOpen=false;updateGameplayStep(0);
     if(_playerPosition!=feet||_motionFrame!=frame||_residenceBath->cropY()!=y)return fail("Residence drain advanced during pause/focus/menu/zero time");
     uint32 last=0;for(auto key:{Common::KEYCODE_i,Common::KEYCODE_m,Common::KEYCODE_SPACE}){Common::Event input;input.type=Common::EVENT_KEYDOWN;input.kbd.keycode=key;handleInputEvent(input,last);}
     if(_inventoryOpen||_mapOpen||_knifeInput.attack)return fail("Residence drain admitted inventory/map/attack input");
     if(saveProgress("residence-bath-busy"))return fail("Active Residence drain could be saved");useDoor();if(_room!=2)return fail("Active drain permitted a room transition");pause=true;
    }
    if(!_dialogPages.empty()){
     if(!_events[0].enabled||_progress.campaign.get(1,166)||_pickups.empty())return fail("Source drain message/reveal ordering differs");
     for(uint n=0;n<24;++n)updateGameplayStep(33);
     if(_residenceBath->fade()!=1||_progress.campaign.get(1,166)||_residenceBath->failed())return fail("Drain reveal fade did not finish behind its actual message wait");
     if(!capture(ch,"bath-revealed"))return false;reveal=true;dismiss(true);
    }
   }
   if(residenceBathBusy()||!reveal||!pause||!_progress.campaign.get(1,166)||_progress.campaign.get(3,340)||_progress.inventory.count(110)||fabsf(lowest-72)>.001f||lowestCrop!=uint(roundf(72.f*float(kSceneHeight-kWideHeight)/180.f))||_progress.health!=health||memcmp(originalBag.slots,_progress.inventory.slots,sizeof(originalBag.slots)))return fail("Source drain did not complete through actual18-unit pan/key reveal/message");
   for(uint n=0;n<24;++n)updateGameplayStep(33);
   const auto drainedPrefix=Common::String::format("residence-bath-drained-%u",ch);
   if(!saveProgress(drainedPrefix.c_str())||!loadProgress(drainedPrefix.c_str())||!_progress.campaign.get(1,166)||!_residenceBath||!_residenceBath->dormant()||_pickups.size()!=1||_pickups[0].item!=110||!_events[0].enabled||_events[1].enabled)return fail("Actual drained/uncollected bathroom disk return differs");
   if(!walk(0,true))return fail("Revealed Control Room Key cannot be approached on foot");
   const auto bag=_progress.inventory;const auto random=_campaignRandom;
   interact();dismiss(false);if(_progress.inventory.count(110)||_progress.campaign.get(3,340))return fail("Declining Control Room Key consumed it");
   while(_progress.inventory.add(6,1,1)){}const auto full=_progress.inventory;interact();dismiss(true);
   if(_progress.inventory.count(110)||_progress.campaign.get(3,340)||memcmp(full.slots,_progress.inventory.slots,sizeof(full.slots)))return fail("Full bag lost Control Room Key");
   _progress.inventory=bag;interact();dismiss(true);
   if(_progress.inventory.count(110)!=1||!_progress.campaign.get(3,340)||memcmp(random.words,_campaignRandom.words,sizeof(random.words)))return fail("Actual Control Room Key collection failed");
   for(const auto&slot:_progress.inventory.slots)if(slot.item==110&&slot.uses!=1)return fail("Control Room Key single-use metadata differs");
   const auto decision=_itemRules.door(13,42,_progress);if(decision.action!=kDoorUnlock||decision.item!=110||_progress.campaign.get(4,42))return fail("Owned Control Room Key does not admit its original basement lock");
   for(uint n=0;n<300&&_residenceBath->dormant();++n)updateGameplayStep(33);
   if(_residenceBath->dormant()||_enemies.actors[0].frozen||_enemies.actors[0].motion!=10||_progress.campaign.get(2,530)||!_enemies.actors[0].health)return fail("Actual collection did not wake its source corpse through get-up10");
   if(!capture(ch,"bath-waking"))return false;
   for(uint n=0;n<70&&_enemies.actors[0].controller==8;++n)updateGameplayStep(33);
   if(_enemies.actors[0].controller==8||_enemies.actors[0].motion==23)return fail("Residence corpse remained in its dead/get-up pose");
   const auto ownedPrefix=Common::String::format("residence-control-owned-%u",ch);
   if(!saveProgress(ownedPrefix.c_str())||!loadProgress(ownedPrefix.c_str())||_progress.inventory.count(110)!=1||!_progress.campaign.get(3,340)||_residenceBath->dormant()||!_enemies.actors.size())return fail("Owned Control Room Key/standing source revisit did not restore");
   for(const auto&p:_pickups)if(p.item==110&&pickupAvailable(p,_progress))return fail("Collected Control Room Key respawned");
   if(!travel(0,4,1))return fail("Cannot leave the Residence bathroom with the real key");
   if(!travel(2,4,2)||_progress.poisonFlags)return fail("Cannot return naturally to the collected-key bathroom encounter");
   const uint beforeContact=_progress.health;uint contactTicks=0;
   for(;contactTicks<1200&&_progress.health==beforeContact;++contactTicks)updateGameplayStep(33);
   if(_progress.health>=beforeContact||!_progress.health)return fail("Standing Residence zombie did not produce an actual nonfatal player contact");
   debug("HD Residence bath gameplay contact profile%u: natural actor530 attack in%u ticks, HP%u->%u",ch,contactTicks,beforeContact,_progress.health);
   debug("HD Residence bath gameplay profile%u: actual drain/cancel/pause/pan/key/capacity/save/wake/standing revisit/door return PASS, %u drain ticks",ch,ticks);
  }
  debug("HD Residence route profile%u: genuine001 Key collected, saved and used to enter001/bathroom on foot",ch);
 }
 if(ConfMan.getBool("hd_verify_residence_bath_only"))debug("HD Residence bath gameplay: PASS genuine C/J drain/controller/crop/key/save/corpse wake and bathroom return; lower shelves and basement control route remain separate");
 debug("HD Residence route: PASS %u walking ticks from earned waterfall checkpoints to real001 Key collection/save/unlock/room001/bathroom; other Residence scenario tasks remain separate",walks);return true;
}
} }
