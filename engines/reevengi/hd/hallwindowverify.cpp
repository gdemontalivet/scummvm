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
bool ProbeEngine::verifyHallWindows(){
 const auto saved=_progress;const auto rng=_campaignRandom;const uint stage=_stage,room=_room,cut=_cameraIndex;const auto feet=_playerPosition;const float yaw=_playerYaw;
 const auto fail=[&](const char *text){warning("HD hallway replay: %s; %s",text,_status.c_str());_status=text;return false;};
 const Math::Vector3d arrival(100,0,-300);
 _progress.startChris();if(!loadRoom(2,4,&arrival) || !_hallWindows.loaded || _hallWindows.gateEnabled[0] || _hallWindows.gateEnabled[1])return fail("Initial story enabled an unearned ambush");
 if(!_sound->verifyHallwayAudio(_status))return false;
 uint poses=0;
 for(uint model:{82U,104U}){
  const RoomGeometryScene original=_roomGeometry;
  const auto unmodified=original.objects[model==82 ? 0:1].views[0].model->mesh.vertices;
  for(uint motion=0;motion<4;++motion){
   const auto clip=original.objects[model==82 ? 0:1].doorMotions[motion];debug("HD hallway door: ido%03u clip%u frames%u loop%d",model,motion,clip.frames,clip.loopFrame);
   uint key=0;
   for(uint frame=0;frame<clip.frames;++frame){
    if(!poseRoomDoorGeometry(_roomGeometry,model,motion,frame,true,_status))return false;
    const uint current=roomGeometryBackdropKey(_roomGeometry);if(frame && current!=key)return fail("Moving door invalidates the backdrop every frame");key=current;
    const auto &mesh=_roomGeometry.objects[model==82 ? 0:1].views[0].model->mesh;
    if(mesh.vertices.size()!=mesh.normals.size() || mesh.tangents.size()!=mesh.vertices.size())return fail("Door animation lost its normal/tangent pose");
    ++poses;
   }
   if(original.objects[model==82 ? 0:1].views[0].model->mesh.vertices!=unmodified)return fail("Door posing mutated another scene's shared model");
  }
  _roomGeometry=original;
 }
 // A moving leaf changes its vertices, never the backdrop beneath it.
 // Repeated warmed lookups must preserve that cached colour/depth exactly.
 const auto closed=_roomGeometry;
 if(!poseRoomDoorGeometry(_roomGeometry,82,2,0,true,_status) || !loadBackground(5))return false;
 Common::Array<byte> cached;cached.resize(kScenePixels * 4);memcpy(cached.data(),_background.getPixels(),cached.size());const auto cachedDepth=_roomDepth;
 Graphics::Surface warm;warm.copyFrom(_background);const uint32 began=_system->getMillis();
 for(uint frame=1;frame<=20;++frame){
  if(!poseRoomDoorGeometry(_roomGeometry,82,2,frame,true,_status) || !loadBackground(5) || cachedDepth!=_roomDepth || memcmp(cached.data(),_background.getPixels(),cached.size()))return fail("Moving leaf rebuilt or contaminated its cached backdrop");
  auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=5;
  if(!renderRoomGeometry(_roomGeometry,5,true,warm,RoomProjection(_cameras[5], kSceneWidth, kSceneHeight),depth,_status,&flash))return false;
 }
 debug("HD hallway warm object pass: 20 poses/draws with exact cached backdrop, %u ms total",_system->getMillis()-began);warm.free();_roomGeometry=closed;if(!loadBackground(5))return false;
 const auto contact=[&](uint number){
  for(const auto &event:_events)if(event.type==1 && event.number==number){
   Math::Vector3d point;for(const auto &p:event.polygon)point+=Math::Vector3d(p.getX(),0,p.getY())/float(event.polygon.size());float floor;
   if(!floorHeight(_collisionMesh,point.x(),point.z(),0,40,40,floor))return false;point.y()=floor;_playerPosition=point;return insideAutomaticEvent(event,point);
  }
  return false;
 };
 uint gates=0;
 for(uint slot=0;slot<2;++slot){
  _progress.startChris();if(slot)_progress.campaign.set(0,98);else _progress.campaign.set(4,16);
  _campaignRandom.seed(7);
  if(slot)for(uint seed=0;seed<100;++seed){CampaignRandom candidate;candidate.seed(seed);auto probe=candidate;if(float(probe.next())*2.3283064365386963e-10f<.16f){_campaignRandom=candidate;break;}}
  if(!loadRoom(2,4,&arrival) || !_hallWindows.gateEnabled[slot] || !contact(slot ? 11:10))return fail("Original live gate/automatic contact is unreachable");
  for(uint tick=0;tick<1600 && !_hallWindows.spawned;++tick)updateEnemies(33);
  if(_hallWindows.spawned!=1 || !_progress.campaign.get(1,slot ? 7:8))return fail("Story-gated random task did not release an original actor");
  debug("HD hallway trigger: task%u actual contact%u/source random released one actor",slot ? 103:102,slot ? 11:10);++gates;
 }
 uint fights=0,totalShots=0;
 for(uint event:{104U,105U,109U,110U}){
  const uint slot=event<109 ? 0:1,id=slot ? 20:523;
  _progress.startChris();_progress.campaign.set(slot ? 0:4,slot ? 98:16);_campaignRandom.seed(91+event);
  if(!loadRoom(2,4,&arrival))return false;
  // Isolate each original branch for full model/host/combat checks. The
  // two preceding replays exercise the actual unmodified random gates.
  _hallWindows.gateEnabled[0]=_hallWindows.gateEnabled[1]=false;
  HallWindowEvent task;task.event=event;_hallWindows.tasks.push_back(task);
  const auto game=ConfMan.getPath("path");const auto beforeRandom=_campaignRandom;const auto beforeFlags=_progress.campaign;
  ConfMan.setPath("path",game.join("missing-hallway-fixture"));updateEnemies(100);ConfMan.setPath("path",game);
  if(_progress.campaign.words[0]!=beforeFlags.words[0] || _hallWindows.spawned || !_enemies.actors.empty())return fail("Missing ambush assets published a partial event");
  // Slot snapshots use complete bank arrays below; native RNG is compared
  // through its complete serialized value rather than a guessed seed.
  if(memcmp(_progress.campaign.words,beforeFlags.words,sizeof(beforeFlags.words)) || memcmp(&_campaignRandom,&beforeRandom,sizeof(beforeRandom)))return fail("Missing-resource retry changed flags/RNG");
  const uint effects=_sound->effectsPlayed();updateEnemies(100);
  if(_hallWindows.spawned!=1 || _enemies.actors.size()!=1 || _enemies.actors[0].persistentId!=id || !_hallWindows.emerging[slot] || _doors[slot ? 0:1].enabled)return fail("Actual event failed its original spawn/door transaction");
  const auto initial=_enemies.actors[0].position;
  _focusPaused=true;const auto paused=_enemies.actors[0].position;const uint pausedCues=_hallWindows.cues;
  updateEnemies(100);_focusPaused=false;if(paused!=_enemies.actors[0].position || pausedCues!=_hallWindows.cues)return fail("Focus loss advanced an ambush");
  bool moving=false;uint changed=0;
  for(uint tick=0;tick<700 && (_hallWindows.moving[slot] || _hallWindows.emerging[slot] || !_doors[slot ? 0:1].enabled);++tick){
   updateEnemies(33);moving|=(_enemies.actors[0].position-initial).length()>1;
   if(tick==25){
    const uint view=slot ? 2:5;if(!loadBackground(view))return false;
    Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=view;
    if(!renderRoomGeometry(_roomGeometry,view,true,image,RoomProjection(_cameras[view], kSceneWidth, kSceneHeight),depth,_status,&flash))return false;
    drawEnemies(image,RoomProjection(_cameras[view], kSceneWidth, kSceneHeight),depth,flash);
    for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)changed+=READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));
    if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("hallway-entry-%u.png",event))).createWriteStream());if(!out || !Image::writePNG(*out,image)){image.free();return false;}}
    image.free();
   }
  }
  auto &enemy=_enemies.actors[0];
  if(_hallWindows.moving[slot] || _hallWindows.emerging[slot] || !_doors[slot ? 0:1].enabled || !moving || _hallWindows.auxiliaryMask!=9 || _sound->effectsPlayed()<=effects || !changed){
   warning("HD hallway detail: event%u ctl%u motion%u frame%.2f at%.1f/%.1f/%.1f moved%d door%d moving%d emerging%d mask%u cues%u pixels%u",event,enemy.controller,enemy.motion,enemy.frame,enemy.position.x(),enemy.position.y(),enemy.position.z(),moving,_doors[slot ? 0:1].enabled,_hallWindows.moving[slot],_hallWindows.emerging[slot],_hallWindows.auxiliaryMask,_hallWindows.cues,changed);
   return fail("Original animated emergence did not reach live pursuit with restored doors/collision/audio");
  }
  bool stance=false;for(uint heading=0;heading<32 && !stance;++heading)for(float range:{180.f,250.f,120.f}){
   const float angle=heading*float(M_PI/16);auto point=enemy.position-Math::Vector3d(sinf(angle)*range,0,cosf(angle)*range);float floor;
   if(!floorHeight(_collisionMesh,point.x(),point.z(),enemy.position.y(),40,40,floor))continue;point.y()=floor;
   if(!roomSegmentClear(_collisionMesh,point+Math::Vector3d(0,100,0),enemy.position+Math::Vector3d(0,100,0)))continue;_playerPosition=point;_playerYaw=angle;stance=true;break;
  }
  if(!stance)return fail("Emerged zombie has no supported clear firing stance");
  _progress.inventory=Inventory();if(!_progress.inventory.add(6))return false;_progress.inventory.slots[0].ammunition=6;if(!_progress.equipWeapon(6))return false;
  _knifeInput=KnifeInput();_handgun=HandgunState();_playerDamage=PlayerDamageState();_capture=FrontCaptureState();memset(_keys,0,sizeof(_keys));
  uint shots=0;const uint hp=enemy.health;
  for(uint tick=0;tick<2200 && enemy.combatPhase!=3 && _progress.health;++tick){
   const auto toward=enemy.position-_playerPosition;const float difference=atan2f(sinf(atan2f(toward.x(),toward.z())-_playerYaw),cosf(atan2f(toward.x(),toward.z())-_playerYaw));const bool turn=fabsf(difference)>.08f;
   _keys[2]=turn && difference>0;_keys[3]=turn && difference<0;_knifeInput.ready=!turn;_knifeInput.height=enemy.combatPhase==2 ? 2:1;KnifeTarget target;_knifeInput.attack=!turn && crimsonKnifeTarget(_enemies.models[enemy.model],enemy,target);
   const uint rounds=_progress.firearmRounds(6);updatePlayer(33);updateEnemies(33);shots+=_progress.firearmRounds(6)<rounds;
  }
  if(enemy.health || enemy.combatPhase!=3 || !_progress.campaign.get(2,id) || !shots || shots>6){warning("HD hallway combat detail: event%u HP%u/%u controller%u phase%u protection%.2f shots%u player%u",event,enemy.health,hp,enemy.controller,enemy.combatPhase,enemy.hitInvulnerability,shots,_progress.health);return fail("Emerged zombie did not finish a finite live Shotgun fight");}
  _knifeInput=KnifeInput();_handgun=HandgunState();_playerDamage=PlayerDamageState();_capture=FrontCaptureState();memset(_keys,0,sizeof(_keys));
  const char *prefix="openre-hd-hallway-verify";auto &manager=*_system->getSavefileManager();for(const char *s:{"-a.sav","-b.sav"})manager.removeSavefile(Common::String(prefix)+s);
  if(!saveProgress(prefix) || !loadProgress(prefix) || !_progress.campaign.get(2,id) || _hallWindows.gateEnabled[slot])return fail("Saved ambush defeat restarted its gate");
  bool corpse=false;for(const auto &a:_enemies.actors)if(a.persistentId==id)corpse=!a.health && a.combatPhase==3;if(!corpse)return fail("Saved ambush returned alive");
  for(const char *s:{"-a.sav","-b.sav"})manager.removeSavefile(Common::String(prefix)+s);
  debug("HD hallway fight: event%u/global%u originalHP%u %u finite shells, original entry/door/collision/audio and disk corpse PASS",event,id,hp,shots);totalShots+=shots;++fights;
 }
 if(!loadRoom(stage,room,&feet,cut,yaw,&saved))return false;_progress=saved;_campaignRandom=rng;
 debug("HD hallway replay: PASS %u original door poses, stable dynamic cache keys/shared-scene conservation, %u actual story/contact/random triggers, %u live finite fights/%u shells, focus/resource conservation and saved defeats",poses,gates,fights,totalShots);return true;
}
} }
