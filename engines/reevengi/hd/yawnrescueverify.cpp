/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "common/debug.h"
#include "common/config-manager.h"
#include "engines/util.h"
#include <cmath>
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyYawnRescue(){
 const auto fail=[&](const char*message){warning("HD Yawn rescue detail: %s; %s; r%u%02x player%u poison%u roleFlag%u returnFlag%u",message,_status.c_str(),_stage,_room,_playerCharacter,_progress.poisonFlags,_progress.campaign.get(1,41),_progress.campaign.get(1,42));_status=message;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=_focusPaused=_gameMenuOpen=false;
 const auto serumContact=[&]()->bool{
 bool serumStance=false;
 for(float x=_collisionMesh.minimum.x();x<=_collisionMesh.maximum.x()&&!serumStance;x+=20)for(float z=_collisionMesh.minimum.z();z<=_collisionMesh.maximum.z()&&!serumStance;z+=20){
  float y;if(!floorHeight(_collisionMesh,x,z,0,40,40,y))continue;Math::Vector3d p(x,y,z);moveInRoom(_collisionMesh,p,Math::Vector3d());
  for(uint h=0;h<16;++h){_playerPosition=p;_playerYaw=h*float(M_PI/8);if(currentInteraction()==4){serumStance=true;break;}}
 }
 return serumStance;
 };
 // Explicit private post-fight arrival, matching the user's earned Richard
 // rescue and special-poison branch. This does not claim a fresh playthrough
 // earned those outcomes, and does not read or modify a user's disk save.
 _progress.startChris();
 for(uint bit:{64U,65U,67U,68U,97U,98U})_progress.campaign.set(0,bit);
 _progress.campaign.set(1,9);_progress.campaign.set(1,48);
 // Explicit already-unlocked mansion route, as in the user's disk checkpoint.
 for(uint bit:{1U,28U,35U})_progress.campaign.set(4,bit);
 _progress.campaign.set(2,30);_progress.campaign.set(3,219);_progress.campaign.set(4,9);
 _progress.health=501;_progress.poisonFlags=4;
 const auto beforeAssets=_progress;
 if(!loadPlayer(3))return fail("Original playable Rebecca resources did not load");
 for(uint motion:{0U,0x200U}){_motionIndex=motion;_motionFrame=0;if(!updatePose()||_pose.empty()||_playerBonePose.empty()||!_playerJointRows.count)return fail("Rebecca's actual model/common/weapon pose did not publish");}
 if(_playerCharacter!=3||_progress.health!=beforeAssets.health||_progress.poisonFlags!=beforeAssets.poisonFlags||memcmp(_progress.inventory.slots,beforeAssets.inventory.slots,sizeof(beforeAssets.inventory.slots))||memcmp(_progress.campaign.words,beforeAssets.campaign.words,sizeof(beforeAssets.campaign.words)))return fail("Rebecca resource preflight changed campaign/player authority");
 debug("HD Yawn rescue: actual pl03 player model, installed pl01 common/offset/weapon resources and CPU/joint-row publication PASS; no player/story handoff granted");

 // Separate, explicit in-progress rescue checkpoint for the original
 // stock129 UI. The actual poisoned exit below still has to earn its handoff.
 _progress.campaign.set(1,41);_progress.campaign.set(3,128);
 if(!beginRebeccaRescuePlayer(_progress))return fail("Source Rebecca checkpoint transfer refused");
 const Math::Vector3d medicalSpawn(-96.1977463f,.117798f,187.222336f);
 if(!loadRoom(1,0,&medicalSpawn,0,0)||_pickups.size()!=1||_pickups[0].item!=78||_pickups[0].collectedBit!=129||!pickupAvailable(_pickups[0],_progress))return fail("The rescue's separate original Serum129 did not bind to the medical room");
 if(!serumContact())return fail("The actual rescue Serum area has no reachable facing stance");
 const auto finish=[&](bool accept){for(uint page=0;page<32&&!_dialogPages.empty();++page)closeDialog(accept);};
 const auto bag=_progress.inventory;while(_progress.inventory.add(34)){}
 interact();finish(true);if(_progress.inventory.count(78)||_progress.campaign.get(3,129))return fail("A full bag collected the rescue Serum");
 _progress.inventory=bag;interact();finish(false);if(_progress.inventory.count(78)||_progress.campaign.get(3,129))return fail("Cancelled rescue Serum was collected");
 interact();finish(true);if(_progress.inventory.count(78)!=1||!_progress.campaign.get(3,129)||_progress.health!=850||_progress.poisonFlags||_progress.campaign.get(0,69)||_progress.campaign.get(1,42))return fail("Rescue Serum acquisition changed healing, treatment or the unearned return outcome");
 if(_playerCharacter!=3||!_progress.rescuePlayer.active||_progress.rescuePlayer.health!=501)return fail("Actual medical room lost Rebecca or the protected poisoned Chris state");
 const auto walkingStart=_playerPosition;_keys[0]=true;for(uint frame=0;frame<12;++frame)updateGameplayStep(33);_keys[0]=false;
 if(_progress.rescueClock>=7200||_progress.health!=850||(_playerPosition-walkingStart).length()<1)return fail("Current Rebecca could not walk with the actual independent deadline");
 const float deadline=_progress.rescueClock;_inventoryOpen=true;updateGameplayStep(100);_inventoryOpen=false;
 if(_progress.rescueClock!=deadline)return fail("Rebecca deadline advanced behind the real inventory pause");
 const char*prefix="openre-hd-rebecca-state-verify";
 if(!saveProgress(prefix)||!loadProgress(prefix)||_playerCharacter!=3||!_progress.rescuePlayer.active||_progress.health!=850||_progress.rescuePlayer.health!=501||_progress.rescueClock!=deadline||_progress.inventory.count(78)!=1)return fail("Incoming disk state lost the actual Rebecca player, protected Chris bag or deadline");
 debug("HD Yawn rescue: actual Rebecca movement, modal deadline pause and incoming version25 disk state PASS; protected Chris HP501 remains separate");
 debug("HD Yawn rescue: actual separate Serum129/full bag/cancel/accepted UI PASS after Richard's stock128 was already consumed; no cure or treatment granted");
 _progress=beforeAssets;
 const Math::Vector3d start(-23.6f,0,-658.3f);
 if(!loadRoom(2,0x10,&start,0,0))return fail("Post-fight actual attic failed to load");
 uint exit=_doors.size();for(uint i=0;i<_doors.size();++i)if(_doors[i].stage==2&&_doors[i].room==0x0e){exit=i;break;}
 if(exit==_doors.size())return fail("Original attic landing ADR is absent");
 bool stance=false;
 for(const auto&p:_doors[exit].polygon)for(float dx=-30;dx<=30&&!stance;dx+=10)for(float dz=-30;dz<=30&&!stance;dz+=10){
  float y;if(!floorHeight(_collisionMesh,p.getX()+dx,p.getY()+dz,0,100,100,y))continue;
  Math::Vector3d feet(p.getX()+dx,y,p.getY()+dz);moveInRoom(_collisionMesh,feet,Math::Vector3d());
  for(uint heading=0;heading<16;++heading)if(facingDoor(_doors,feet,heading*float(M_PI/8))==int(exit)){_playerPosition=feet;_playerYaw=heading*float(M_PI/8);stance=true;break;}
 }
 if(!stance)return fail("Actual attic exit has no reachable floor/facing stance");
 useDoor();for(uint page=0;page<16&&!_dialogPages.empty();++page)closeDialog(true);
 if(_stage==2&&_room==0x10){useDoor();for(uint page=0;page<16&&!_dialogPages.empty();++page)closeDialog(true);}
 if(_stage!=2||_room!=0x0e)return fail("Actual post-fight doorway did not enter the attic landing");
 const Common::Path game=ConfMan.getPath("path");ConfMan.setPath("path",game.join("__missing_rescue__"));
 const bool missing=beginYawnRescue();ConfMan.setPath("path",game);
 if(missing||_progress.campaign.get(1,41)||_playerCharacter!=0||_progress.health!=501)return fail("Missing rescue assets changed Chris or granted a story handoff");
 for(uint frame=0;frame<120&&!_progress.campaign.get(1,41);++frame)updateGameplayFrame(33);
 if(!_progress.campaign.get(1,41)||_playerCharacter!=3||_stage!=2||_room!=13||!_progress.rescuePlayer.active)return fail("Poisoned Chris exited the real attic but Rebecca's original ADR0 rescue never started");
 if(_progress.campaign.get(0,69))return fail("Rescue consumed the remaining ordinary medical treatment");
 debug("HD Yawn rescue entry: PASS original collapse movie and ADR0 transfer to Rebecca in r20d, preserved Chris and unused ordinary treatment");
 // Only contact stances are controlled for this door-contract replay. The
 // installed ADRs, locks, incoming player resources and story handoffs run.
 const auto enter=[&](uint stage,uint room)->bool{
  bool contact=false;
  for(uint d=0;d<_doors.size()&&!contact;++d){const auto door=_doors[d];if(door.stage!=stage||door.room!=room)continue;
   for(const auto&p:door.polygon)for(int band=0;band<30&&!contact;++band)for(float dx=-40;dx<=40&&!contact;dx+=10)for(float dz=-40;dz<=40&&!contact;dz+=10){
    float y;if(!floorHeight(_collisionMesh,p.getX()+dx,p.getY()+dz,band*50,40,40,y))continue;Math::Vector3d feet(p.getX()+dx,y,p.getY()+dz);moveInRoom(_collisionMesh,feet,Math::Vector3d());
    for(uint h=0;h<16;++h)if(facingDoor(_doors,feet,h*float(M_PI/8))==int(d)){_playerPosition=feet;_playerYaw=h*float(M_PI/8);contact=true;break;}
   }
  }
  if(!contact)return false;
  useDoor();finish(true);if(_stage!=stage||_room!=room){useDoor();finish(true);}
  if(_stage!=stage||_room!=room)return false;
  return true;
 };
 for(const auto&target:{Math::Vector2d(2,4),Math::Vector2d(1,6),Math::Vector2d(2,2),Math::Vector2d(1,1),Math::Vector2d(1,0)}){
  if(!enter(uint(target.getX()),uint(target.getY()))||_playerCharacter!=3||!_progress.rescuePlayer.active)return fail("Original outbound Serum door route lost Rebecca or refused an already-unlocked door");
  updateGameplayFrame(33);
 }
 if(!serumContact()||_pickups.size()!=1||_pickups[0].collectedBit!=129)return fail("Actual rescue route did not reach the separate medical Serum");
 interact();finish(true);
 if(_progress.inventory.count(78)!=1||!_progress.campaign.get(3,129)||!_progress.rescuePlayer.active)return fail("Rebecca could not collect her actual rescue Serum");
 for(const auto&target:{Math::Vector2d(1,1),Math::Vector2d(2,2),Math::Vector2d(1,6),Math::Vector2d(2,4),Math::Vector2d(2,13)}){
  if(!enter(uint(target.getX()),uint(target.getY()))||_playerCharacter!=3||!_progress.rescuePlayer.active)return fail("Original return Serum door route lost the temporary player");
  updateGameplayFrame(33);
 }
 const char*returnPrefix="openre-hd-rebecca-return-verify";
 if(!saveProgress(returnPrefix))return fail("Could not save the actual pre-return Rebecca checkpoint");
 if(!enter(2,14)||_playerCharacter!=0||_progress.rescuePlayer.active||_progress.health!=501||_progress.poisonFlags!=4||!_progress.campaign.get(0,36)||_progress.campaign.get(1,42))return fail("Original r20d exit did not restore the still-poisoned protected Chris before treatment");
 updateGameplayFrame(33);
 if(!_progress.campaign.get(1,42)||!_progress.campaign.get(0,42)||_progress.health!=501||_progress.poisonFlags||_progress.inventory.count(78)||_progress.campaign.get(0,69)||memcmp(_progress.inventory.slots,beforeAssets.inventory.slots,sizeof(beforeAssets.inventory.slots))||_storyActors.size()!=1||_storyActors[0].npc!=3||_storyActors[0].motion!=8||!_events[2].enabled)return fail("Original cure/thanks/NPC did not restore only Chris's source poison and original bag");
 bool talked=false;
 for(const auto&p:_events[2].polygon)for(float dx=-40;dx<=40&&!talked;dx+=10)for(float dz=-40;dz<=40&&!talked;dz+=10){
  float y;if(!floorHeight(_collisionMesh,p.getX()+dx,p.getY()+dz,0,40,40,y))continue;
  Math::Vector3d feet(p.getX()+dx,y,p.getY()+dz);moveInRoom(_collisionMesh,feet,Math::Vector3d());
  for(uint h=0;h<16;++h){_playerPosition=feet;_playerYaw=h*float(M_PI/8);if(currentInteraction()!=2)continue;interact();talked=!_dialogPages.empty();finish(true);break;}
 }
 if(!talked||_progress.inventory.count(69))return fail("Post-rescue Rebecca did not repeat original RoomMes1 through the actual AEV2 interaction");
 debug("HD Yawn rescue success: PASS actual outbound/return ADR contracts, collected Serum129, original e20e_02/e20e_03, HP501 and original bag restored, live NPC profile8; controlled doorway contacts");
 if(!loadProgress(returnPrefix)||_playerCharacter!=3||!_progress.rescuePlayer.active)return fail("Timeout replay did not restore the pre-return temporary player");
 _progress.rescueClock=1;updateGameplayFrame(100);
 if(_progress.rescueClock||!_progress.health||!_progress.rescuePlayer.active)return fail("Deadline zero killed Rebecca before the original return event");
 if(!enter(2,14)||_playerCharacter!=0||_progress.health!=501)return fail("Expired rescue did not restore Chris at the original return door");
 updateGameplayFrame(33);
 if(!_progress.campaign.get(1,42)||_progress.health||_progress.campaign.get(0,69)||_progress.rescuePlayer.active)return fail("Original expired e20e_04 event did not kill Chris without spending a treatment");
 for(uint frame=0;frame<300&&!_gameOver.active;++frame)updateGameplayFrame(33);
 if(!_gameOver.active)return fail("Original rescue timeout did not enter the ordinary game-over owner");
 debug("HD Yawn rescue: PASS private post-fight checkpoint: source collapse/switch/Serum/return/cure/timeout and game over; normal Rebecca movement, pause and disk load verified; doorway contacts controlled");
 return true;
}
} }
