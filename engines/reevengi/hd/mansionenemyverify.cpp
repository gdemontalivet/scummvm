/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/opening.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "common/system.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyMansionEncounters() {
 const auto saved=_progress;const auto rng=_campaignRandom;const uint stage=_stage,room=_room,cut=_cameraIndex;const auto feet=_playerPosition;const float yaw=_playerYaw;
 const auto fail=[&](const char *message){warning("HD mansion encounters: %s; %s",message,_status.c_str());_status=message;return false;};
 const auto arrival=[&](uint roomStage,uint number){return roomStage==1 ?
  (number==9 ? Math::Vector3d(246,-1.87594f,136):Math::Vector3d(399.0812988f,.111853f,25.517305f)) :
  number==4 ? Math::Vector3d(100,0,-300):Math::Vector3d(14.88666f,0,74.77986f);};
 uint profiles=0,actors=0;
 for(uint difficulty=0;difficulty<4;++difficulty)for(uint variant=0;variant<7;++variant){
  _progress.startChris();_progress.supplyDifficulty=difficulty;const bool easy=difficulty==0 || difficulty==3;
  uint areaStage=1,areaRoom=10,expected=1;
  if(variant==1){_progress.campaign.set(1,142);_progress.campaign.set(1,172);expected=2;}
  if(variant==2 || variant==3 || variant==4){areaStage=2;areaRoom=4;expected=easy ? 0:2;
   if(variant==3)_progress.campaign.set(0,98);
   if(variant==4){_progress.campaign.set(1,7);expected=easy ? 1:3;}
  }
  if(variant==5){areaStage=2;areaRoom=8;_progress.campaign.set(1,150);expected=easy ? 0:1;}
  if(variant==6){areaRoom=9;_progress.campaign.set(1,37);_progress.campaign.set(1,36);expected=1;}
  const auto entry=arrival(areaStage,areaRoom);
  if(!loadRoom(areaStage,areaRoom,&entry) || _enemies.actors.size()!=expected)return fail("Original mansion encounter count differs");
  for(const auto &actor:_enemies.actors){
   const auto &model=_enemies.models[actor.model];const auto &spawn=_enemySpawns.spawns[actor.source];
   if(!ordinaryZombieProfile(areaStage,areaRoom,actor.persistentId,model.name) || actor.position!=spawn.position ||
      actor.yaw!=spawn.angles.y() || actor.activationFlags!=spawn.flags || actor.pose.empty() || actor.normalPose.size()!=actor.pose.size())return fail("Original mansion placement/model/pose differs");
   if(areaRoom==10 && actor.persistentId!=521 && actor.persistentId!=129)return fail("Migrating corridor identity differs");
   EnemyActor moving=actor;CampaignRandom random=_campaignRandom;Math::Vector3d delta;
   if(!advanceOpeningZombie(moving,model,moving.position+Math::Vector3d(sinf(moving.yaw)*300,0,cosf(moving.yaw)*300),moving.position,true,true,33,random,delta))return fail("Restored original actor refuses its ordinary controller");
   ++actors;
  }
  ++profiles;
 }
 const auto supportedStance=[&](const EnemyActor &enemy)->bool {
  for(uint heading=0;heading<32;++heading)for(float range:{180.f,250.f,120.f}){
   const float angle=heading*float(M_PI/16);auto point=enemy.position-Math::Vector3d(sinf(angle)*range,0,cosf(angle)*range);float floor;
   if(!floorHeight(_collisionMesh,point.x(),point.z(),enemy.position.y(),40,40,floor))continue;point.y()=floor;
   if(!roomSegmentClear(_collisionMesh,point+Math::Vector3d(0,100,0),enemy.position+Math::Vector3d(0,100,0)))continue;
   _playerPosition=point;_playerYaw=angle;return true;
  }
  return false;
 };
 // Exercise the actual supply-room door, whose original open event
 // establishes the r208 encounter gate. Failed or cancelled travel must not.
 _progress.startChris();_progress.supplyDifficulty=1;
 const Math::Vector3d stair(-140.072617f,.001486f,-405.881683f);
 if(!loadRoom(2,7,&stair,3,0))return false;
 int door=-1;for(uint n=0;n<_doors.size();++n)if(_doors[n].enabled && _doors[n].stage==2 && _doors[n].room==8)door=n;
 if(door<0)return fail("Original stair/supply-room door is absent");
 const RoomDoor supplyDoor=_doors[door];float left=100000,right=-100000,top=100000,bottom=-100000;
 for(const auto &point:supplyDoor.polygon){left=MIN(left,point.getX());right=MAX(right,point.getX());top=MIN(top,point.getY());bottom=MAX(bottom,point.getY());}
 bool facing=false;uint floors=0;
 for(float x=left-55;x<=right+55 && !facing;x+=10)for(float z=top-55;z<=bottom+55 && !facing;z+=10){float ground;
  if(!floorHeight(_collisionMesh,x,z,supplyDoor.floor*50.f+2,40,40,ground))continue;++floors;
  Math::Vector3d point(x,ground,z);moveInRoom(_collisionMesh,point,Math::Vector3d(0,0,0));
  for(uint h=0;h<8 && !facing;++h){const float angle=h*float(M_PI/4);if(facingDoor(_doors,point,angle)==door){_playerPosition=point;_playerYaw=angle;facing=true;}}
 }
 if(!facing){warning("HD mansion doorway: door%d floor%d height%u bounds%.1f/%.1f/%.1f/%.1f %u floor samples",door,supplyDoor.floor,supplyDoor.height,left,right,top,bottom,floors);return fail("Original stair/supply-room door cannot be reached");}
 useDoor();if(_stage!=2 || _room!=7 || _progress.campaign.get(1,150))return fail("Locked supply-room door consumed the encounter gate");
 while(!_dialogPages.empty())closeDialog(false);
 // Isolate traversal from the independently tested Sword Key unlock prompt.
 _progress.campaign.set(4,supplyDoor.page);
 useDoor();if(_stage!=2 || _room!=8 || !_progress.campaign.get(1,150) || _enemies.actors.size()!=1)return fail("Actual supply-room doorway did not enable the original enemy gate");
 uint battles=0,totalShots=0;
 for(uint battle=0;battle<4;++battle){
  _progress.startChris();_progress.supplyDifficulty=battle==1 || battle==3 ? 1:0;
  const uint roomStage=battle==1 || battle==3 ? 2:1,roomNumber=battle==0 ? 10:battle==1 ? 4:battle==2 ? 9:8;
  if(battle==2)_progress.campaign.set(1,37);
  if(battle==3)_progress.campaign.set(1,150);
  const auto entry=arrival(roomStage,roomNumber);
  if(!loadRoom(roomStage,roomNumber,&entry))return false;
  if(battle==2){
   if(!_enemies.actors.empty())return fail("Bathroom spawned its return zombie before contact");
   const RoomEvent *trigger=nullptr;for(const auto &event:_events)if(event.type==1 && event.number==12)trigger=&event;
   if(!trigger)return fail("Bathroom contact12 is absent");
   Math::Vector3d center;for(const auto &point:trigger->polygon)center+=Math::Vector3d(point.getX(),0,point.getY())/float(trigger->polygon.size());
   float floor;if(!floorHeight(_collisionMesh,center.x(),center.z(),0,40,40,floor))return fail("Bathroom trigger has no floor");center.y()=floor;_playerPosition=center;
   _focusPaused=true;updateEnemies(33);_focusPaused=false;if(_progress.campaign.get(1,36))return fail("Bathroom trigger advanced during focus pause");
   if(!updateEnemies(33) || !_progress.campaign.get(1,36) || _enemies.actors.size()!=1 || _enemies.actors[0].persistentId!=132)return fail("Actual bathroom contact did not release actor132");
   for(uint tick=0;tick<500 && (_bathroomAmbush.phase<3 || _bathroomAmbush.entry);++tick)updateEnemies(33);
   if(_bathroomAmbush.phase!=3 || _bathroomAmbush.entry || _enemies.actors.size()!=1)return fail("Bathroom original door/entry sequence did not complete exactly once");
  }
  if(_enemies.actors.empty())return fail("Restored fight fixture has no original zombie");
  for(uint n=1;n<_enemies.actors.size();++n)_enemies.actors[n].frozen=true;
  auto &enemy=_enemies.actors[0];const uint id=enemy.persistentId,health=enemy.health;
  // Inspect the restored bodies in an authored walking camera, with the
  // existing room light and foreground depth. Keep the clearest witness.
  uint pixels=0;Graphics::Surface witness;
  for(uint view=0;view<_cameras.size();++view){bool walking=false;for(const auto &region:_cameraRegions)walking|=region.enabled && region.cut==view;if(!walking)continue;
   if(!loadBackground(view))return false;Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;ActorFlash light;light.roomLights=&_roomGeometry;light.roomCut=view;
   drawEnemies(image,RoomProjection(_cameras[view], kSceneWidth, kSceneHeight),depth,light);uint changed=0;
   for(int y=0;y<image.h;++y)for(int x=0;x<image.w;++x)changed+=READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));
   if(changed>pixels){pixels=changed;witness.copyFrom(image);}image.free();
  }
  if(pixels<30){witness.free();return fail("Restored original actors are invisible in walking views");}
  if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("mansion-enemy-r%u%02x.png",roomStage,roomNumber))).createWriteStream());if(!out || !Image::writePNG(*out,witness)){witness.free();return false;}}
  witness.free();debug("HD mansion enemy witness: r%u%02x %u lit/depth pixels",roomStage,roomNumber,pixels);
  if(!supportedStance(enemy))return fail("Restored actor has no supported firing stance");
  // Finite owned-weapon fixture; source actor HP/AI/spawn/RNG are untouched.
  _progress.inventory=Inventory();if(!_progress.inventory.add(6))return false;_progress.inventory.slots[0].ammunition=6;if(!_progress.equipWeapon(6))return false;
  _knifeInput=KnifeInput();_handgun=HandgunState();_playerDamage=PlayerDamageState();_capture=FrontCaptureState();memset(_keys,0,sizeof(_keys));_paused=false;
  uint shots=0,hits=0;bool moved=false;const auto start=enemy.position;
  for(uint tick=0;tick<2000 && enemy.combatPhase!=3 && _progress.health;++tick){
   const auto toward=enemy.position-_playerPosition;const float difference=atan2f(sinf(atan2f(toward.x(),toward.z())-_playerYaw),cosf(atan2f(toward.x(),toward.z())-_playerYaw));
   const bool turn=fabsf(difference)>.08f;_keys[2]=turn && difference>0;_keys[3]=turn && difference<0;
   _knifeInput.ready=!turn;_knifeInput.height=enemy.combatPhase==2 ? 2:1;KnifeTarget target;
   _knifeInput.attack=!turn && crimsonKnifeTarget(_enemies.models[enemy.model],enemy,target);
   const uint before=enemy.health,rounds=_progress.firearmRounds(6);updatePlayer(33);updateEnemies(33);
   hits+=enemy.health<before;shots+=_progress.firearmRounds(6)<rounds;moved|=(enemy.position-start).length()>.01f;
  }
  if(enemy.health || enemy.combatPhase!=3 || !_progress.campaign.get(2,id) || !shots || shots>6 || !moved){
   warning("HD mansion battle: r%u%02x actor%u HP%u/%u controller%u phase%u motion%u frame%.2f shots%u hits%u player%u",roomStage,roomNumber,id,enemy.health,health,enemy.controller,enemy.combatPhase,enemy.motion,enemy.frame,shots,hits,_progress.health);
   return fail("Restored original encounter did not complete a finite live Shotgun fight");
  }
  // Reload the actual room through disk state; defeated identities must win.
  const char *prefix="openre-hd-mansion-enemy-verify";auto &manager=*_system->getSavefileManager();
  for(const char *suffix:{"-a.sav","-b.sav"})manager.removeSavefile(Common::String(prefix)+suffix);
  _knifeInput=KnifeInput();_handgun=HandgunState();_playerDamage=PlayerDamageState();_capture=FrontCaptureState();memset(_keys,0,sizeof(_keys));
  if(!saveProgress(prefix) || !loadProgress(prefix) || !_progress.campaign.get(2,id))return fail("Restored enemy death did not survive disk reload");
  bool corpse=false;for(const auto &actor:_enemies.actors)if(actor.persistentId==id)corpse=!actor.health && actor.combatPhase==3;
  if(!corpse)return fail("Restored enemy respawned alive after disk reload");
  for(const char *suffix:{"-a.sav","-b.sav"})manager.removeSavefile(Common::String(prefix)+suffix);
  debug("HD mansion battle: PASS r%u%02x actor%u originalHP%u %u hits/%u shells, live AI/fall and disk corpse",roomStage,roomNumber,id,health,hits,shots);
  totalShots+=shots;++battles;
 }
 if(!loadRoom(stage,room,&feet,cut,yaw,&saved))return false;_progress=saved;_campaignRandom=rng;
 debug("HD mansion encounters: PASS %u original difficulty/story profiles/%u placed actors, bath contact/pause/no duplication, %u live finite battles/%u shells and saved corpses; broader scripted ambushes remain separate",profiles,actors,battles,totalShots);
 return true;
}
} }
