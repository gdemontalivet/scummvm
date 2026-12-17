/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cabinitems.h"
#include "common/debug.h"
#include "common/hashmap.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyCabinGameplay(){
 const auto fail=[&](const char*message){warning("HD Cabin gameplay detail: %s",_status.c_str());_status=message;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=false;_gameMenuOpen=false;
 const auto finish=[&](bool yes){for(uint i=0;i<30&&!_dialogPages.empty();++i)closeDialog(yes);};
 // Explicit room fixtures on the actual collision floor. This checks the live
 // interaction owners. The separate walk below covers the real ledge route;
 // neither check supplies the missing Lisa encounter.
 const auto stance=[&](uint index){const auto&a=_events[index];Math::Vector3d center;for(const auto&v:a.polygon)center+=Math::Vector3d(v.getX()*.25f,0,v.getY()*.25f);
  for(int x=-100;x<=100;x+=10){for(int z=-100;z<=100;z+=10){float y;const float px=center.x()+x,pz=center.z()+z;if(!floorHeight(_collisionMesh,px,pz,a.floor*50.f,30,30,y))continue;
   _playerPosition=Math::Vector3d(px,y,pz);_playerYaw=atan2f(-float(x),-float(z));if(currentInteraction()==int(index))return true;}}return false;};
 for(uint character=0;character<2;++character)for(uint difficulty=0;difficulty<4;++difficulty){
  if(character)_progress.startJill();else _progress.startChris();_progress.supplyDifficulty=difficulty;
  Math::Vector3d entry(-150,100,-220);if(!loadRoom(3,0x14,&entry))return fail("Cabin world resources could not load");
  uint found=0;for(const auto&p:_pickups)if(p.item==60||p.item==229||p.item==304){++found;bool model=false;for(const auto&m:_pickupModels)if(m.item==p.item&&!m.mesh.vertices.empty())model=true;if(!model)return fail("A Cabin item has no decoded world model");}
  if(found!=3)return fail("Cabin live item bindings are incomplete");
  while(_progress.inventory.add(6,1,1)){}const Inventory full=_progress.inventory;
  if(!stance(6))return fail("Crank cannot be selected on its actual collision floor");
  interact();if(!_pendingPickup||_pendingWorldPickup<0)return fail("Crank did not open the normal pickup question");finish(false);
  if(_progress.campaign.get(3,96)||_progress.inventory.count(60))return fail("Cancelling granted the Crank");
  interact();finish(true);if(_progress.campaign.get(3,96)||_progress.inventory.count(60)||memcmp(full.slots,_progress.inventory.slots,sizeof(full.slots)))return fail("Full bag lost an item or consumed the Crank");
  if(!stance(0))return fail("Cabin family picture cannot be reached");interact();
  if(_dialogPages.size()<5||!_dialogPages[0].contains("A family picture")||!_progress.campaign.get(3,502)||_events[0].enabled)return fail("World family picture did not acquire FileMes29");finish(true);
  if(memcmp(full.slots,_progress.inventory.slots,sizeof(full.slots))||_inventoryOpen||_filesOpen)return fail("World file changed the full bag or failed to return to gameplay");
  if(!stance(11))return fail("Courtyard map cannot be reached");const auto before=_progress.campaign;interact();if(_cabinMapPhase!=1||!dialogChoice())return fail("World map did not ask original question56");finish(false);
  if(_cabinMapPhase||memcmp(before.words,_progress.campaign.words,sizeof(before.words)))return fail("Cancelling the map changed campaign state");
  interact();finish(true);if(!_mapOpen||_cabinMapPhase!=2||_progress.campaign.get(3,468))return fail("Map was collected without entering the actual map interface");
  mapKey(Common::KEYCODE_ESCAPE);if(_cabinMapPhase!=3||_dialogPages.empty())return fail("Map did not return through original notice57");finish(true);
  if(!_progress.campaign.get(3,468)||_events[11].enabled||memcmp(full.slots,_progress.inventory.slots,sizeof(full.slots)))return fail("Map did not collect independently of the full bag");
  for(const auto&r:_mapData.rooms)if((r.acquisitionMask&16)&&!_progress.campaign.get(7,r.flag))return fail("World map omitted a Courtyard room");
  uint freed=Inventory::kMaxSlots;for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==6){freed=i;break;}
  if(freed==Inventory::kMaxSlots||!_progress.inventory.remove(freed)||!stance(6))return fail("Could not retry Crank after freeing one bag slot");
  interact();finish(true);if(_progress.inventory.count(60)!=1||!_progress.campaign.get(3,96)||_events[6].enabled)return fail("Accepted Crank did not use normal inventory collection");
  if(_progress.campaign.get(1,45))return fail("World pickups fabricated Lisa encounter completion");
  const auto bag=_progress.inventory;const auto flags=_progress.campaign;
  const auto prefix=Common::String::format("cabin-items-private-%u-%u",character,difficulty);
  const RoomDoor exit=_doors[0];
  if(!saveProgress(prefix.c_str())||!loadRoom(exit.stage,exit.room,&exit.destination,exit.cut,exit.yaw)||!loadProgress(prefix.c_str()))return fail("Cabin pickup room return/disk restore failed");
  if(_stage!=3||_room!=0x14||memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots)))return fail("Cabin disk restore changed inventory or room");
  for(uint bit:{96U,468U,502U})if(!_progress.campaign.get(3,bit)||!flags.get(3,bit))return fail("Cabin collection flags were lost on restore");
  for(const auto&p:_pickups)if((p.item==60||p.item==229||p.item==304)&&(pickupAvailable(p,_progress)||_events[p.event].enabled))return fail("Collected Cabin item respawned on room return");
  debug("HD Cabin live items: character%u difficulty%u PASS",character,difficulty);
 }
 if(!verifyCabinWalking())return false;
 debug("HD Cabin gameplay: PASS eight profiles; actual world models/interactions, Crank cancel/full-bag/retry, bag-independent FileMes29/map GUI, room reload and private disk save/restore. Eight item profiles plus normal-door C/J walking, original6/7 ledge roots, return/re-entry and private disk restore; Lisa encounter and pool progression remain unverified");_status.clear();return true;
}

bool ProbeEngine::verifyCabinWalking(bool encounter){
 const auto fail=[&](const char*message){warning("HD Cabin walking detail: %s",_status.c_str());_status=message;return false;};
 _automaticCamera=_automaticMotion=true;_focusPaused=false;_running=false;
 const auto finish=[&](){for(uint i=0;i<30&&!_dialogPages.empty();++i)closeDialog(true);};
 for(uint character=0;character<2;++character)for(uint difficulty=0;difficulty<4;++difficulty){
  if(character)_progress.startJill();else _progress.startChris();_progress.supplyDifficulty=difficulty;
  const Math::Vector3d roomFixture(-150,100,-220);
  if(!loadRoom(3,0x14,&roomFixture)||_doors.empty())return fail("Cannot read original Cabin exit metadata");
  const RoomDoor outside=_doors[0];
  if(!loadRoom(outside.stage,outside.room,&outside.destination,outside.cut,outside.yaw))return fail("Cannot start at original winding-path arrival");
  int entrance=-1;Math::Vector3d center;
  for(uint i=0;i<_doors.size();++i)if(_doors[i].stage==3&&_doors[i].room==0x14){entrance=i;for(const auto&p:_doors[i].polygon)center+=Math::Vector3d(p.getX()*.25f,0,p.getY()*.25f);break;}
  if(entrance<0)return fail("Original winding path has no Cabin door");
  _playerYaw=atan2f(center.x()-_playerPosition.x(),center.z()-_playerPosition.z());
  if(facingDoor(_doors,_playerPosition,_playerYaw)!=entrance)return fail("Actual path arrival cannot reach its Cabin door");
  useDoor();if(_stage!=3||_room!=0x14)return fail("Normal door action failed to enter the Cabin");
  const Math::Vector3d entry=_playerPosition;uint totalTicks=0;
  for(uint id:{6U,7U}){Math::Vector3d root;if(rootTranslationDelta(_motions[id],0,_motions[id].frames-1,root))debug("HD Cabin ledge motion%u %u frames root%.3f,%.3f,%.3f",id,_motions[id].frames,root.x(),root.y(),root.z());}
  const auto walk=[&](uint target){
   const bool doorTarget=target==~0U,encounterTarget=target==5;RoomEvent area;
   if(doorTarget){const auto&door=_doors[0];area.enabled=door.enabled;area.floor=door.floor;area.height=door.height;area.areaType=17;area.polygon=door.polygon;}else area=_events[target];if(encounterTarget)area.enabled=true;Math::Vector3d goal;for(const auto&p:area.polygon)goal+=Math::Vector3d(p.getX()*.25f,0,p.getY()*.25f);
   struct Node{Math::Vector3d feet;int x=0,z=0,parent=-1;uint climb=0;};Common::Array<Node> nodes;Common::HashMap<uint,int> seen;
   const Math::Vector3d origin=_playerPosition;
   const auto key=[](int x,int z,float y){return uint(((int(floorf(y/20))+8)*141+z+70)*141+x+70);};
   const auto facing=[&](const Math::Vector3d&p){Math::Vector3d nearest=goal;float best=1e20f;
    for(uint i=0;i<area.polygon.size();++i){const auto&a=area.polygon[i],b=area.polygon[(i+1)%area.polygon.size()];const auto edge=b-a;const float length=edge.getX()*edge.getX()+edge.getY()*edge.getY();if(length<=0)continue;
     const float t=CLIP(((p.x()-a.getX())*edge.getX()+(p.z()-a.getY())*edge.getY())/length,0.f,1.f);const Math::Vector3d q(a.getX()+edge.getX()*t,p.y(),a.getY()+edge.getY()*t);const float distance=(q-p).length();if(distance<best){best=distance;nearest=q;}}
    return atan2f(nearest.x()-p.x(),nearest.z()-p.z());};
   const auto reached=[&](const Math::Vector3d&p){return encounterTarget?insideAutomaticEvent(area,p):doorTarget?facingDoor(_doors,p,facing(p))==0:canReachWorldPickup(_stage,_room,area,p,facing(p));};
   Node initial;initial.feet=origin;nodes.push_back(initial);seen[key(0,0,origin.y())]=0;int end=-1;
   for(uint at=0;at<nodes.size()&&end<0;++at){const Node current=nodes[at];if(reached(current.feet)){end=at;break;}
    for(float heading:{-1.5707963705062866f,1.5707963705062866f}){CabinLedge climb;if(!findCabinLedge(_collisionMesh,_motions,current.feet,heading,climb))continue;
     Node next;next.feet=climb.landing;next.x=int(roundf((next.feet.x()-origin.x())/20));next.z=int(roundf((next.feet.z()-origin.z())/20));next.parent=at;next.climb=climb.motion;
     const uint slot=key(next.x,next.z,next.feet.y());if(!seen.contains(slot)){seen[slot]=nodes.size();nodes.push_back(next);}}
    for(int dx=-1;dx<=1&&end<0;++dx)for(int dz=-1;dz<=1&&end<0;++dz){if((!dx&&!dz)||abs(current.x+dx)>70||abs(current.z+dz)>70)continue;
     Node next;next.x=current.x+dx;next.z=current.z+dz;next.parent=at;next.feet=current.feet;
     const float x=origin.x()+next.x*20,z=origin.z()+next.z*20;
     moveInRoom(_collisionMesh,next.feet,Math::Vector3d(x-current.feet.x(),0,z-current.feet.z()));
     if(reached(next.feet)){end=nodes.size();nodes.push_back(next);break;}
     if(fabsf(next.feet.x()-x)>1||fabsf(next.feet.z()-z)>1||next.feet.y()< -160||next.feet.y()>=480)continue;
     const uint slot=key(next.x,next.z,next.feet.y());if(seen.contains(slot))continue;seen[slot]=nodes.size();nodes.push_back(next);
    }
   }
   if(end<0){debug("HD Cabin walking: target%u no route, %u reached cells from%.2f,%.2f,%.2f",target,nodes.size(),origin.x(),origin.y(),origin.z());
    if(ConfMan.hasKey("hd_transition_capture")){Common::String data="{\"cells\":[";for(uint i=0;i<nodes.size();++i){const auto&p=nodes[i].feet;data+=Common::String::format("%s[%.5f,%.5f,%.5f]",i?",":"",p.x(),p.y(),p.z());}data+="],\"vertices\":[";for(uint i=0;i<_collisionMesh.vertices.size();++i){const auto&p=_collisionMesh.vertices[i];data+=Common::String::format("%s[%.5f,%.5f,%.5f]",i?",":"",p.x(),p.y(),p.z());}data+="],\"triangles\":[";for(uint i=0;i<_collisionMesh.triangles.size();++i){const auto&t=_collisionMesh.triangles[i];data+=Common::String::format("%s[%u,%u,%u,%u]",i?",":"",t.vertex[0],t.vertex[1],t.vertex[2],t.collisionFlags);}data+="]}";Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("cabin-walk-grid.json")).createWriteStream());if(out)out->writeString(data);}
    return false;}

   Common::Array<Node> reverse,path;for(int n=end;n>=0;n=nodes[n].parent)reverse.push_back(nodes[n]);for(uint n=reverse.size();n>0;--n)path.push_back(reverse[n-1]);uint point=0;
   for(uint tick=0;tick<3000;++tick){
    if(reached(_playerPosition)){_keys[0]=false;_playerYaw=facing(_playerPosition);debug("HD Cabin walking: character%u target%u %u waypoints/%u player ticks, cut%u feet%.2f,%.2f,%.2f",character,target,path.size(),tick,_cameraIndex,_playerPosition.x(),_playerPosition.y(),_playerPosition.z());return encounterTarget?insideAutomaticEvent(area,_playerPosition):doorTarget?facingDoor(_doors,_playerPosition,_playerYaw)==0:currentInteraction()==int(target);}
    while(point+1<path.size()&&(path[point].feet-_playerPosition).length()<5)++point;
    if(path[point].climb){
     _playerYaw=path[point].climb==7?-1.5707963705062866f:1.5707963705062866f;interact();if(!cabinLedgeBusy())return false;
     const auto pausedFeet=_playerPosition;const float pausedFrame=_motionFrame;_focusPaused=true;updatePlayer(100);_focusPaused=false;
     if(_playerPosition!=pausedFeet||_motionFrame!=pausedFrame)return false;
     const uint health=_progress.health;const auto flags=_progress.campaign;ProgressState rejected;
     if(writeProgress(_progress,"cabin-climb-must-refuse",rejected))return false;_status.clear();
     for(uint n=0;n<200&&cabinLedgeBusy();++n){updatePlayer(33);++totalTicks;
      if(cabinLedgeBusy()&&(!_nativePlayer.playerState1A40Known||_nativePlayer.playerState1A40!=(_cabinLedge.motion==6?9U:10U)))return false;
      if(n==30&&difficulty==0&&ConfMan.hasKey("hd_transition_capture")){draw();const auto name=Common::String::format("cabin-ledge-%u-%u.png",character,path[point].climb);Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());if(!out||!Image::writePNG(*out,_scene))return false;}
      if(n==20){const auto feet=_playerPosition;const float frame=_motionFrame;_inventoryOpen=true;updatePlayer(100);_inventoryOpen=false;
       _focusPaused=true;updatePlayer(100);_focusPaused=false;updatePlayer(0);if(feet!=_playerPosition||frame!=_motionFrame)return false;}}

     if(cabinLedgeBusy()||_progress.health!=health||memcmp(flags.words,_progress.campaign.words,sizeof(flags.words))||(_playerPosition-path[point].feet).length()>8)return false;
     debug("HD Cabin walking: real ledge motion%u landed%.2f,%.2f,%.2f",path[point].climb,_playerPosition.x(),_playerPosition.y(),_playerPosition.z());
     ++point;if(point>=path.size())point=path.size()-1;continue;
    }
    const auto delta=path[point].feet-_playerPosition;_playerYaw=atan2f(delta.x(),delta.z());_keys[0]=true;if(encounter&&_progress.campaign.get(1,45))updateGameplayStep(33);else updatePlayer(33);_keys[0]=false;++totalTicks;
   }
   debug("HD Cabin walking: target%u stuck at%.2f,%.2f,%.2f point%u/%u",target,_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),point,path.size());return false;
  };
  if(!walk(0))return fail("Family picture cannot be reached by normal walking from the original entrance");interact();finish();
  if(!_progress.campaign.get(3,502))return fail("Walking to the picture did not acquire the diary");
  if(!walk(11))return fail("Courtyard map cannot be reached by normal walking");interact();finish();if(!_mapOpen)return fail("Walking map pickup did not open its map interface");mapKey(Common::KEYCODE_ESCAPE);finish();
  if(!_progress.campaign.get(3,468))return fail("Walking map pickup did not complete");
  if(!walk(6))return fail("Crank cannot be reached by normal walking");interact();finish();
  if(_progress.inventory.count(60)!=1||!_progress.campaign.get(3,96))return fail("Walking Crank pickup did not reach normal inventory");
  if(encounter){
   if(!walk(5))return fail("Actual return from Crank cannot enter original AEV5");
   updateGameplayStep(33);if(!cabinEncounterBusy())return fail("Normal walking from Crank did not trigger Cabin encounter");
   const auto scene=_cabinEncounter;const auto bag=_progress.inventory;const uint hp=_progress.health;
   for(uint n=0;n<1500&&cabinEncounterBusy();++n){if(scene->failed)return fail("Walked Cabin intro refused");updateGameplayStep(33);}
   if(cabinEncounterBusy()||!_progress.campaign.get(1,45)||_progress.health!=hp||memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots)))return fail("Walked Cabin intro failed its control/inventory/health handoff");
  }
  if(!walk(~0U))return fail("Could not climb back and walk to the Cabin exit");useDoor();
  if(_stage!=outside.stage||_room!=outside.room)return fail("Walking return door did not reach the original path");
  const auto prefix=Common::String::format("cabin-walk-private-%u-%u",character,difficulty);if(!saveProgress(prefix.c_str())||!loadProgress(prefix.c_str()))return fail("Walked route did not survive private disk save/restore");
  center=Math::Vector3d();for(const auto&p:_doors[entrance].polygon)center+=Math::Vector3d(p.getX()*.25f,0,p.getY()*.25f);_playerYaw=atan2f(center.x()-_playerPosition.x(),center.z()-_playerPosition.z());useDoor();
  if(_stage!=3||_room!=0x14||_progress.inventory.count(60)!=1)return fail("Walking route could not re-enter with the Crank intact");
  for(const auto&p:_pickups)if((p.item==60||p.item==229||p.item==304)&&(pickupAvailable(p,_progress)||_events[p.event].enabled))return fail("A walked pickup respawned on normal door re-entry");
  debug("HD Cabin walking: PASS character%u difficulty%u original entrance%.2f,%.2f,%.2f to all three pickups with%u actual player ticks",character,difficulty,entry.x(),entry.y(),entry.z(),totalTicks);
 }
 return true;
}
} }
