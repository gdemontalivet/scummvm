/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::updateCourtyardDogs(uint32 elapsed){
 if(!_courtyardDogsPending||!elapsed||_stage!=3||_room!=0||_events.size()<3||!insideAutomaticEvent(_events[2],_playerPosition))return false;
 if(_system->getMillis()<_courtyardDogRetryAfter)return false;
 // Source62b4f0 event103 requests scene slot1, then spawns EMS0 and
 // writes1/165 only after actual scene completion. No pickup/kill grants.
 if(!playCinematicScene("e300_01",ConfMan.getBool("hd_probe_headless"))||shouldQuit()||!loadBackground(0)){
  _notice=Common::String("Courtyard encounter could not start: ")+_status;_noticeUntil=_courtyardDogRetryAfter=_system->getMillis()+5000;return false;
 }
 EnemyScene next;CampaignRandom random=_campaignRandom;
 if(!prepareEnemies(3,0,_enemySpawns,_progress,next,random,0))return false;
 _enemies=next;_campaignRandom=random;_progress.campaign.set(1,165);
 _events[2].enabled=false;_courtyardDogsPending=false;_richardPlayed=true;
 debug("HD outdoor encounters: original courtyard scene completed, three-source dog pattern released and1/165 written");return true;
}

bool ProbeEngine::verifyOutdoorEncounters(){
 const auto fail=[&](const char*text){warning("HD outdoor encounters detail: %s",_status.c_str());_status=text;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);
 _wide=false;_roomMode=true;_customRoom=false;_paused=_focusPaused=_gameMenuOpen=false;_automaticCamera=true;
 const auto enter=[&](uint room,uint stage=3){
  Common::File file;ArcIndex archive;SceneMesh mesh;const auto stem=Common::String::format("r%u%02x",stage,room),folder=Common::String::format("st%02u",stage);
  if(!file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/room/"+folder+"/"+stem+".arc")))||!archive.load(file,_status))return false;
  for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path=="room\\sbc\\"+folder+"\\"+stem+"\\"+stem){Common::Array<byte> bytes;if(!archive.readEntry(file,i,bytes,_status)||!decodeCollisionMesh(bytes,mesh,_status))return false;}
  for(const auto&t:mesh.triangles){const auto point=(mesh.vertices[t.vertex[0]]+mesh.vertices[t.vertex[1]]+mesh.vertices[t.vertex[2]])/3;float y;
   if(floorHeight(mesh,point.x(),point.z(),point.y(),40,40,y)){Math::Vector3d feet(point.x(),y,point.z());return loadRoom(stage,room,&feet);}}
  return false;
 };
 const auto visible=[&](uint character){
  const auto actors=_enemies.actors;uint seen=0;
  for(const auto&actor:actors){_enemies.actors.clear();_enemies.actors.push_back(actor);bool found=false;
   for(uint cut=0;cut<_cameras.size()&&!found;++cut){bool used=false;for(const auto&r:_cameraRegions)used|=r.enabled&&r.cut==cut;if(!used)continue;
    if(!loadBackground(cut))return false;Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=cut;
    drawEnemies(image,RoomProjection(_cameras[cut], kSceneWidth, kSceneHeight),depth,flash);uint pixels=0;for(int y=0;y<image.h;++y)for(int x=0;x<image.w;++x)pixels+=READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));
    if(pixels>30){found=true;++seen;if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("outdoor-c%u-r3%02x-enemy%u.png",character,_room,actor.persistentId))).createWriteStream());if(!out||!Image::writePNG(*out,image)){image.free();return false;}}}
    image.free();
   }
  }_enemies.actors=actors;return seen==actors.size();
 };
 const auto approach=[&](const EnemyActor&a){
  for(float range:{300.f,180.f,100.f})for(uint h=0;h<32;++h){const float yaw=h*float(M_PI)/16;auto point=a.position+Math::Vector3d(sinf(yaw)*range,0,cosf(yaw)*range);float y;
   if(!floorHeight(_collisionMesh,point.x(),point.z(),a.position.y(),40,40,y))continue;point.y()=y;
   if(!crimsonIdleDetects(a.position,a.yaw,point,a.activationFlags))continue;
   if(!roomSegmentClear(_collisionMesh,point+Math::Vector3d(0,70,0),a.position+Math::Vector3d(0,70,0)))continue;
   _playerPosition=point;_playerYaw=yaw+float(M_PI);return loadBackground(selectCamera(_cameraRegions,point,_cameraIndex));
  }return false;
 };
 uint profiles=0,actors=0;
 for(uint character=0;character<2;++character)for(uint difficulty=0;difficulty<4;++difficulty){
  if(character)_progress.startJill();else _progress.startChris();_progress.supplyDifficulty=difficulty;
  if(!enter(0)||_courtyardDogsPending||_enemies.actors.size()!=3)return fail("Courtyard revisit did not load its three original dogs");
  for(uint i=0;i<3;++i){const auto&a=_enemies.actors[i];const auto&m=_enemies.models[a.model];const auto&s=_enemySpawns.spawns[a.source];
   if(a.persistentId!=531+i||!a.dog.active||a.position!=s.position||a.dog.type!=(i?0U:1U)||m.name!=(i?"em00":"em002")||a.pose.empty()||!a.health||(!i&&!a.chainPoints.empty()))return fail("Courtyard dog identity, variant, placement, health or collar differs");
   KnifeTarget target;if(!dogWeaponTarget(m,a,target))return fail("Courtyard dog has no actual weapon target");++actors;
  }
  if(!difficulty&&!visible(character))return fail("An original courtyard dog is invisible");
  if(!difficulty)for(uint index:{0U,1U}){
   if(!approach(_enemies.actors[index]))return fail("Courtyard dog has no supported nearby approach");
   // The original strict300-unit notice boundary is independent of the
   // balcony whistle. Pick a nearer supported point for this live replay.
   const auto target=_enemies.actors[index].position;bool close=false;
   for(uint h=0;h<32&&!close;++h){const float angle=h*float(M_PI)/16;auto point=target+Math::Vector3d(sinf(angle)*180,0,cosf(angle)*180);float y;
    if(floorHeight(_collisionMesh,point.x(),point.z(),target.y(),40,40,y)){point.y()=y;if(roomSegmentClear(_collisionMesh,target+Math::Vector3d(0,25,0),point+Math::Vector3d(0,100,0))){_playerPosition=point;close=true;}}}
   if(!close)return fail("Courtyard dog notice boundary is unreachable");
   bool moving=false;for(uint tick=0;tick<300&&!moving&&_progress.health;++tick){updateEnemies(33);moving=(_enemies.actors[index].position-target).length()>1;}
   if(!moving)return fail("Courtyard dog stayed inert near the player");
  }
  _progress.campaign.set(2,531);const auto entry=_playerPosition;
  if(!loadRoom(3,0,&entry)||_enemies.actors.size()!=2||_enemies.actors[0].persistentId!=532)return fail("A defeated courtyard dog respawned on re-entry");
  if(!enter(0x13)||!_enemies.actors.empty())return fail("Forest zombie appeared before the cabin encounter");
  _progress.campaign.set(3,96);if(!enter(0x13)||!_enemies.actors.empty())return fail("Crank pickup incorrectly replaced cabin completion");
  // Explicit story fixture; the ordinary cabin owner must establish this
  // itself. This probe does not claim a playable Lisa fight or grant the bit.
  _progress.campaign.set(1,45);
  if(!enter(0x13)||_enemies.actors.size()!=1)return fail("Completed cabin state did not release the original forest zombie");
  const auto a=_enemies.actors[0];const auto&m=_enemies.models[a.model];
  if(a.source!=0||a.persistentId!=429||a.position!=_enemySpawns.spawns[0].position||!ordinaryZombieProfile(3,0x13,429,m.name)||a.pose.empty())return fail("Forest zombie identity, original placement or variant differs");
  KnifeTarget target;if(!crimsonKnifeTarget(m,a,target))return fail("Forest zombie has no actual weapon target");
  if(!difficulty){
   if(!visible(character)||!approach(a))return fail("Forest zombie is invisible or has no on-floor approach");
   const auto before=_enemies.actors[0].position;bool moving=false;
   for(uint tick=0;tick<400&&!moving&&_progress.health;++tick){updateEnemies(33);moving=(_enemies.actors[0].position-before).length()>1;}
   if(!moving){const auto&stopped=_enemies.actors[0];debug("HD outdoor forest stop: controller%u motion%u frame%.3f health%u frozen%u player(%.2f %.2f %.2f) actor(%.2f %.2f %.2f)",stopped.controller,stopped.motion,stopped.frame,stopped.health,stopped.frozen,_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),stopped.position.x(),stopped.position.y(),stopped.position.z());return fail("Forest zombie remained inert instead of pursuing the player");}
  }
  const char*prefix="openre-outdoor-encounters-verify";
  if(!saveProgress(prefix)||!loadProgress(prefix)||_enemies.actors.size()!=1||_enemies.actors[0].persistentId!=429)return fail("Forest encounter state did not survive save/reload");
  for(const char*suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
  ++actors;++profiles;
 }
 _progress.startChris();if(!enter(0x1b,1)||!enter(0)||_courtyardDogsPending||_enemies.actors.size()!=3||_progress.campaign.get(1,165))return fail("Chris's first exit without a radio did not load the dogs directly");
 // The e300_01 radio scene is Jill's. Both original radio acquisition
 // identities reach it; Chris's ordinary entry does not grant either bit.
 for(uint radio:{219U,335U}){
  _progress.startJill();_progress.campaign.set(3,radio);
  if(!enter(0x1b,1))return fail("Cannot prepare original mansion exit context");
  if(!enter(0)||!_courtyardDogsPending||!_enemies.actors.empty()||_progress.campaign.get(1,165)||!_events[2].enabled)return fail("First courtyard approach did not defer dogs to its original trigger");
  const auto&area=_events[2];bool found=false;float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;
  for(const auto&p:area.polygon){left=MIN(left,p.getX());right=MAX(right,p.getX());top=MIN(top,p.getY());bottom=MAX(bottom,p.getY());}
  for(float x=left;x<=right&&!found;x+=10)for(float z=top;z<=bottom&&!found;z+=10)for(int band=-10;band<30&&!found;++band){float y;if(!floorHeight(_collisionMesh,x,z,band*50,40,40,y))continue;
   _playerPosition=Math::Vector3d(x,y,z);found=insideAutomaticEvent(area,_playerPosition);}
  if(!found)return fail("Original courtyard dog trigger is unreachable");
  _focusPaused=true;updateEnemies(33);_focusPaused=false;if(!_enemies.actors.empty()||_progress.campaign.get(1,165))return fail("Courtyard trigger advanced while paused");
  updateEnemies(33);
  if(_courtyardDogsPending||!_progress.campaign.get(1,165)||_enemies.actors.size()!=3)return fail("Original courtyard scene did not release three dogs");
 }
 debug("HD outdoor encounters: PASS %u character/difficulty profiles, %u original actors, Chris direct entry and both Jill radio identities/scenes/AEV gating, all dog variants visible, weapon targets, dog and forest pursuit, cabin/crank gates, killed-dog re-entry and forest save/reload; Lisa fight remains a separate unfinished owner",profiles,actors);return true;
}
} }
