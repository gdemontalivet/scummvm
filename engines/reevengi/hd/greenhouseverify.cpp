/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/savefile.h"
#include "common/debug.h"
#include "common/system.h"
#include "engines/util.h"
#include "engines/reevengi/hd/render.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyGreenhouse(){
 const auto fail=[&](const char *text){warning("HD greenhouse detail: %s",_status.c_str());_status=text;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=false;_gameMenuOpen=false;_automaticCamera=true;_roomMode=true;
 const auto finish=[&](bool accept){for(uint i=0;i<20 && !_dialogPages.empty();++i)closeDialog(accept);};
 const auto stance=[&](uint index){const auto &area=_events[index];Math::Vector3d center;float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;
  for(const auto &v:area.polygon){center+=Math::Vector3d(v.getX()*.25f,0,v.getY()*.25f);left=MIN(left,v.getX());right=MAX(right,v.getX());top=MIN(top,v.getY());bottom=MAX(bottom,v.getY());}
  for(float x=left-70;x<=right+70;x+=10)for(float z=top-70;z<=bottom+70;z+=10){float y;if(!floorHeight(_collisionMesh,x,z,area.floor*50,40,40,y))continue;_playerPosition=Math::Vector3d(x,y,z);_playerYaw=atan2f(center.x()-x,center.z()-z);if(canReachEvent(area,_playerPosition,_playerYaw) && (index!=7 || currentInteraction()==7))return true;}return false;
 };
 const auto capture=[&](const char *name)->bool{if(!ConfMan.hasKey("hd_transition_capture"))return true;Graphics::Surface frame;frame.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=_cameraIndex;const RoomProjection projection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight);drawGreenhouse(frame,projection,depth,flash);drawPickups(frame,projection,depth,flash);if(_greenhouse.waterFrame>=0)drawGreenhouseWater(_greenhouse.water,_greenhouse.waterMode,_greenhouse.waterFrame,frame,projection,depth);Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());bool ok=out && Image::writePNG(*out,frame);frame.free();return ok;};
 const auto pump=[&](uint selection){if(!stance(2))return false;interact();if(_greenhouse.dialog!=1)return false;closeDialog(true);if(_greenhouse.dialog!=2)return false;
  // Cancel the original three-way choice without turning either valve.
  const auto flags=_progress.campaign;greenhouseKey(Common::KEYCODE_ESCAPE);if(_greenhouse.dialog || greenhouseBusy() || memcmp(flags.words,_progress.campaign.words,sizeof(flags.words)))return false;
  interact();closeDialog(true);if(_greenhouse.dialog!=2)return false;_greenhouse.selection=selection;_dialogRevealAll=true;greenhouseKey(Common::KEYCODE_RETURN);
  if(!greenhouseBusy() || _sound->greenhousePumpActive())return false;
  const float frame=_greenhouse.frame;const auto feet=_playerPosition;_focusPaused=true;_sound->pause(true);if(updateGreenhouse(100) || _greenhouse.frame!=frame || updatePlayer(100) || (_playerPosition-feet).length()>.001f)return false;_focusPaused=false;_sound->pause(false);
  for(uint i=0;i<25;++i)if(!updateGreenhouse(100))return false;
  if(!_greenhouse.waterStarted || !_sound->greenhousePumpActive() || _greenhouse.waterFrame<0)return false;
  const auto waterFrame=_greenhouse.waterFrame;const auto rng=_campaignRandom;_inventoryOpen=true;if(updateGreenhouse(100) || _greenhouse.waterFrame!=waterFrame || memcmp(&rng,&_campaignRandom,sizeof(rng)))return false;_inventoryOpen=false;
  Graphics::Surface water,base;base.copyFrom(_background);auto depth=_roomDepth;RoomProjection projection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight);ActorFlash flash;drawGreenhouse(base,projection,depth,flash);drawPickups(base,projection,depth,flash);water.copyFrom(base);const auto originalDepth=depth;
  drawGreenhouseWater(_greenhouse.water,_greenhouse.waterMode,_greenhouse.waterFrame,water,projection,depth);uint visibleWater=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)visibleWater+=READ_UINT32(water.getBasePtr(x,y))!=READ_UINT32(base.getBasePtr(x,y));
  water.free();base.free();if(visibleWater<20 || depth!=originalDepth)return false;
  if(!capture(Common::String::format("greenhouse-water-%u.png",_greenhouse.waterMode).c_str()))return false;
  debug("HD greenhouse water: mode%u %u changing pixels, unchanged depth, delayed original pump sound, inventory/focus pause",_greenhouse.waterMode,visibleWater);
  for(uint i=0;i<150 && greenhouseBusy();++i)updateGreenhouse(100);if(greenhouseBusy() || _sound->greenhousePumpActive())return false;finish(true);return true;};
 Math::Vector3d attackFeet;bool attackFeetFound=false;
 const auto attack=[&]()->bool{
  attackFeetFound=false;const auto entry=_playerPosition;const uint health=_progress.health;const auto random=_campaignRandom;
  for(uint i=0;i<60;++i)updateGreenhouse(100);
  if(_progress.health!=health || memcmp(&random,&_campaignRandom,sizeof(random)))return false;
  auto sample=_greenhouse;const uint clips[9]={21,21,0,23,23,23,21,0,0};
  for(uint i=0;i<9;++i){sample.sections[i].motion=clips[i];sample.sections[i].frame=10;}
  if(!poseGreenhouse(sample,_progress,_status))return false;
  Math::Vector3d localTorso;bool torso=false;for(uint b=0;b<_bones.size();++b)if(_bones[b].animationId==0){_playerBonePose[b].transform(&localTorso,true);torso=true;break;}if(!torso)return false;
  // The room has no RTP nodes. Plan a diagnostic floor walk with the same
  // native capsule, so the entrance partition is not crossed by teleport.
  struct Node{Math::Vector3d feet;int parent=-1,x=0,z=0;};Common::Array<Node> nodes;Common::Array<int> grid;grid.resize(61*61);for(auto &v:grid)v=-1;
  Node start;start.feet=entry;nodes.push_back(start);grid[30*61+30]=0;int goal=-1;float nearest=1e9f;
  for(uint at=0;at<nodes.size() && goal<0;++at){const Node current=nodes[at];
   for(uint part:{0U,1U,3U,4U,5U,6U})if(greenhousePlayerClose(part,current.feet,false))for(const auto &tip:sample.parts[part].tips){const float d=(current.feet+Math::Vector3d(0,localTorso.y(),0)-tip).length();nearest=MIN(nearest,d);if(d<40){goal=at;attackFeet=current.feet;attackFeetFound=true;break;}}
   for(int dx=-1;dx<=1;++dx)for(int dz=-1;dz<=1;++dz){if((!dx && !dz) || abs(current.x+dx)>30 || abs(current.z+dz)>30)continue;
    const uint slot=(current.z+dz+30)*61+current.x+dx+30;if(grid[slot]>=0)continue;
    Node next;next.x=current.x+dx;next.z=current.z+dz;next.parent=at;const auto desired=entry+Math::Vector3d(next.x*20,0,next.z*20);next.feet=current.feet;moveInRoom(_collisionMesh,next.feet,desired-current.feet);
    if((next.feet-desired).length()>1)continue;grid[slot]=nodes.size();nodes.push_back(next);
   }
  }
  if(!attackFeetFound){debug("HD greenhouse reach diagnostic: %u capsule cells, nearest source joint%.2f, torso%.2f",nodes.size(),nearest,localTorso.y());_status="No source tendril reaches the native collision/player body";return false;}
  Common::Array<Math::Vector3d> reverse,path;for(int n=goal;n>=0;n=nodes[n].parent)reverse.push_back(nodes[n].feet);for(uint i=reverse.size();i>0;--i)path.push_back(reverse[i-1]);
  uint point=0,steps=0;
  for(;steps<1000 && _progress.health==health;++steps){
   while(point+1<path.size() && (path[point]-_playerPosition).length()<4)++point;
   const auto delta=path[point]-_playerPosition;_playerYaw=atan2f(delta.x(),delta.z());_keys[0]=delta.length()>3;updatePlayer(33);_keys[0]=false;updateGreenhouse(33);
  }
  if(_progress.health>=health || _playerDamage.reaction<0){debug("HD greenhouse attack diagnostic: goal%.2f,%.2f feet%.2f,%.2f, torso%.2f, steps%u",attackFeet.x(),attackFeet.z(),_playerPosition.x(),_playerPosition.z(),localTorso.y(),steps);return false;}
  if(health-_progress.health!=(_progress.supplyDifficulty==3 ? 10U:20U))return false;
  if(!capture("greenhouse-attack.png"))return false;
  const auto plant=_greenhouse.sections[0];const auto rng=_campaignRandom;_focusPaused=true;if(updateGreenhouse(100) || _greenhouse.sections[0].frame!=plant.frame || memcmp(&rng,&_campaignRandom,sizeof(rng)))return false;_focusPaused=false;
  _inventoryOpen=true;if(updateGreenhouse(100) || _greenhouse.sections[0].frame!=plant.frame)return false;_inventoryOpen=false;
  _playerPosition=entry;for(uint i=0;i<200;++i){updatePlayer(33);updateGreenhouse(33);}if(_playerDamage.reaction>=0)return false;
  debug("HD greenhouse attack: actual collision walk%u steps, source tendril/marker contact damage%u, far/menu/focus refusal, native hurt/recovery",steps,health-_progress.health);return true;
 };
 uint visible=0;
 for(uint character=0;character<2;++character)for(uint difficulty=0;difficulty<4;++difficulty){
  if(character)_progress.startJill(difficulty);else _progress.startChris(difficulty);Math::Vector3d source(0,0,0);
  // A real r114 floor point, selected from the resource on first load.
  source=Math::Vector3d(99.6279907f,0,487.249481f);if(!loadRoom(1,20,&source))return false;
  int chemical=-1;for(uint i=0;i<_pickups.size();++i)if(_pickups[i].item==76)chemical=i;
  if(chemical<0 || _pickups[chemical].collectedBit!=136 || !stance(12))return fail("Original chemical placement or interaction is absent");
  interact();if(_pendingWorldPickup!=chemical)return fail("Chemical did not open normal pickup confirmation");finish(false);if(_progress.campaign.get(3,136))return fail("Declining consumed chemical");
  const auto bag=_progress.inventory;while(_progress.inventory.add(34)){}interact();finish(true);if(_progress.campaign.get(3,136))return fail("Full bag consumed chemical");_progress.inventory=bag;
  interact();finish(true);if(_progress.inventory.count(76)!=1)return fail("Chemical could not be collected");
  Math::Vector3d entry(300,0,-100);if(!loadRoom(1,12,&entry))return false;
  if(!_greenhouse.loaded || _greenhouse.parts.size()!=9 || _pickups.size()!=6 || _events[8].enabled)return fail("Original greenhouse plant/props/reward gate are absent");
  const auto pose=_greenhouse.parts[0].pose;if(!updateGreenhouse(100))return fail("Plant idle animation did not update");bool animated=false;for(uint v=0;v<pose.size();++v)animated|=(pose[v]-_greenhouse.parts[0].pose[v]).length()>.001f;if(!animated)return fail("Original plant animation stayed static");
  if(difficulty==0){for(uint cut=0;cut<_cameras.size();++cut){if(!loadBackground(cut))return false;Graphics::Surface a,b;a.copyFrom(_background);b.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=cut;drawGreenhouse(a,RoomProjection(_cameras[cut], kSceneWidth, kSceneHeight),depth,flash);for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)visible+=READ_UINT32(a.getBasePtr(x,y))!=READ_UINT32(b.getBasePtr(x,y));a.free();b.free();if(!capture(Common::String::format("greenhouse-before-%u.png",cut).c_str()))return false;}if(!visible)return fail("Original animated plant/props are invisible");}
  if(!attack())return fail("Living plant did not attack during the actual floor approach");
  if(!pump(0) || _progress.campaign.get(1,103))return fail("Water alone bypassed chemical requirement");
  if(difficulty==0 && (!pump(1) || _progress.campaign.get(1,102)))return fail("Green water alone harmed the herbs");
  if(!stance(3))return fail("Pump chemical-use area is unreachable");_inventoryOpen=true;for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==76)_inventorySelection=i;useInventoryItem();if(_greenhouse.dialog!=4)return fail("Selected chemical did not open pump use confirmation");finish(false);if(!_progress.inventory.count(76))return fail("Cancel used chemical");
  _inventoryOpen=true;useInventoryItem();finish(true);if(_progress.inventory.count(76) || !_progress.campaign.get(1,101))return fail("Pump did not consume chemical exactly once");
  if(difficulty==1){if(!pump(1) || !_progress.campaign.get(1,102) || _progress.campaign.get(1,103) || _events[8].enabled)return fail("Green valve did not poison only herbs");}
  if(!pump(0) || !_progress.campaign.get(1,103) || !_events[8].enabled)return fail("Red valve did not release plant barrier/reward");
  if(_progress.campaign.get(1,102)){
   uint refused=0;for(uint area:{0U,1U,4U,5U,6U}){if(!stance(area))return fail("Poisoned herb inspection is unreachable");interact();if(_pendingPickup || _dialogPages.empty())return fail("Poisoned herb remained collectible or lost inspection");finish(true);++refused;}
   if(!loadBackground(2))return false;Graphics::Surface dark,normal;dark.copyFrom(_background);normal.copyFrom(_background);auto a=_roomDepth,b=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=_cameraIndex;RoomProjection projection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight);
   drawPickups(dark,projection,a,flash);const auto shade=_greenhouse.herbShade;_greenhouse.herbShade=1;drawPickups(normal,projection,b,flash);_greenhouse.herbShade=shade;
   uint changed=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)changed+=READ_UINT32(dark.getBasePtr(x,y))!=READ_UINT32(normal.getBasePtr(x,y));dark.free();normal.free();if(changed<50 || a!=b)return fail("Poisoned herbs vanished or did not visibly darken");
   if(!capture("greenhouse-poisoned-herbs.png"))return false;debug("HD greenhouse herbs: %u poisoned inspections refused pickup, %u darkened pixels, unchanged geometry/depth",refused,changed);
  }else{
   if(!stance(0))return fail("Surviving herb is unreachable");const uint before=_progress.inventory.count(34);interact();finish(false);if(_progress.inventory.count(34)!=before || _progress.campaign.get(3,194))return fail("Cancelled herb pickup was consumed");
   const auto herbBag=_progress.inventory;while(_progress.inventory.add(34)){}interact();finish(true);if(_progress.campaign.get(3,194))return fail("Full bag consumed a surviving herb");_progress.inventory=herbBag;
   interact();finish(true);if(_progress.inventory.count(34)!=before+1 || !_progress.campaign.get(3,194))return fail("Surviving herb pickup failed");
   const uint health=_progress.health;for(uint slot=0;slot<_progress.inventory.capacity;++slot)if(_progress.inventory.slots[slot].item==34){_inventorySelection=slot;_inventoryOpen=true;useInventoryItem();_inventoryOpen=false;break;}
   if(_progress.health<=health || _progress.inventory.count(34)!=before)return fail("Collected greenhouse herb did not heal through native inventory");
  }
  if(difficulty==0 && attackFeetFound){const auto player=_playerPosition;const uint health=_progress.health;_playerPosition=attackFeet;for(uint i=0;i<150;++i)updateGreenhouse(33);_playerPosition=player;if(_progress.health!=health)return fail("Dead plant still attacked");}
  if(difficulty==0){if(!loadBackground(5) || !capture("greenhouse-after-red.png"))return false;}
  if(!stance(7))return fail("Death Mask wall examination is unreachable after killing plant");interact();if(!_pendingPickup){const auto *n=itemMessage(126);debug("HD greenhouse mask index%d dialog%u pickup%d msg%s notice%s",currentInteraction(),_greenhouse.dialog,_pendingWorldPickup,n ? n->text.c_str():"NULL",_notice.c_str());return fail("Mask did not open normal take confirmation");};finish(false);if(_progress.campaign.get(3,199))return fail("Declining consumed Death Mask");const auto maskBag=_progress.inventory;while(_progress.inventory.add(34)){}interact();finish(true);if(_progress.campaign.get(3,199))return fail("Full bag consumed Death Mask");_progress.inventory=maskBag;interact();finish(true);if(_progress.inventory.count(126)!=1 || !_progress.campaign.get(3,199))return fail("Death Mask could not be collected");
  const char *prefix="hd-greenhouse-verify";if(!saveProgress(prefix) || !loadProgress(prefix))return false;for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
  if(!_progress.campaign.get(1,101) || !_progress.campaign.get(1,103) || !_progress.campaign.get(3,199) || _progress.inventory.count(76) || _progress.inventory.count(126)!=1)return fail("Disk reload lost puzzle progress or duplicated items");
  if(!loadRoom(1,20,&source))return false;for(const auto &p:_pickups)if(p.item==76 && pickupAvailable(p,_progress))return fail("Collected chemical respawned");
  debug("HD greenhouse: character%u difficulty%u live source chemical/cancel/full/take, water-only refusal, selected use/cancel/consume, valve consequences, Death Mask and disk reload PASS",character,difficulty);
 }
 debug("HD greenhouse: PASS Chris/Jill all4 difficulties; %u visible source plant/prop pixels. Native fixture tests, not whole-campaign traversal.",visible);return true;
}
} }
