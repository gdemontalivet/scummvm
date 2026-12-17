/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "common/debug.h"
#include "common/ptr.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyWorldAudit(){
 uint rooms=0,profiles=0,sets=0,spots=0,placements=0,emsRooms=0,crowRooms=0;bool cryptSpots=false;uint shadowUnits=0,shadowSamples=0;bool cryptShadows=false,stairShadow=false;
 for(uint stage=1;stage<=9;++stage)for(uint room=0;room<=255;++room){
  const auto name=Common::String::format("r%u%02x",stage,room);const auto path=ConfMan.getPath("path").join(Common::String::format("nativePC/arc/room/st%02u/%s.arc",stage,name.c_str()));
  if(!Common::FSNode(path).exists())continue;Common::File file;ArcIndex arc;Common::Array<RoomCamera> cameras;Common::Array<byte> filter,bo;bool foundFilter=false;EnemySpawns enemies;
  if(!file.open(Common::FSNode(path)) || !arc.load(file,_status))return false;
  for(uint i=0;i<arc.entries().size();++i){const auto &e=arc.entries()[i];Common::Array<byte> bytes;
   if(e.path=="room\\cci\\"+name && e.type==0x53a2970e){if(!arc.readEntry(file,i,bytes,_status) || !decodeCameras(bytes,cameras,_status))return false;}
   if(e.path=="scheduler\\filter\\"+name && e.type==0x4c0db839){if(!arc.readEntry(file,i,filter,_status))return false;foundFilter=true;}
   if(e.path=="scheduler\\bo\\"+name && e.type==0x4c0db839){if(!arc.readEntry(file,i,bo,_status))return false;}
   if(e.type==0x73e3831e){if(!arc.readEntry(file,i,bytes,_status) || !decodeEnemySpawns(bytes,enemies,_status))return false;++emsRooms;placements+=enemies.spawns.size();}
  }
  bool crow=false;for(const auto &p:enemies.patterns)for(uint i=0;i<p.count;++i)if(p.resources[enemies.spawns[p.first+i].index]==10)crow=true;if(crow)++crowRooms;
  if(cameras.empty() || !foundFilter){_status="World audit lacks original camera/filter metadata: "+name;return false;}
  SceneTimeline timeline;RoomGeometryScene lights;if(!decodeSceneTimeline(filter,timeline,_status) || !decodeRoomLights(timeline,cameras.size(),lights.lights,_status))return false;
  SceneTimeline shadowTimeline=timeline;if(stage==1 && room==0x12 && !decodeSceneTimeline(bo,shadowTimeline,_status))return false;
  Common::Array<Common::Array<RoomGeometryShadow>> shadows;if(!decodeRoomShadows(shadowTimeline,cameras.size(),shadows,_status))return false;
  const uint unitCount=shadows.empty() ? 0 : shadows[0].size();shadowUnits+=unitCount;
  if(stage==1 && room==0x0b)cryptShadows=unitCount==2;
  if(stage==1 && room==0x12)stairShadow=unitCount==1;
  for(const auto &view:shadows)for(const auto &shadow:view){if(!shadow.unsupported.empty()){_status="Unsupported original room shadow property: "+name;return false;}
   for(const auto &property:shadow.properties)if(!property.value.assigned){_status="Unassigned installed room shadow property: "+name;return false;}
   ++shadowSamples;
  }
  uint originalSpots=0;for(const auto &t:timeline.tracks)if(t.kind==2 && t.hashOrIndex==0x6a2ec243)++originalSpots;
  const uint parsedSpots=lights.lights.empty() ? 0 : [&](){uint n=0;for(const auto &l:lights.lights[0])n+=l.kind==0x6a2ec243;return n;}();
  if(parsedSpots!=originalSpots){_status="Installed spotlight tracks were skipped: "+name;return false;}spots+=parsedSpots;
  if(stage==1 && room==0x0b)cryptSpots=parsedSpots==2;
  for(uint cut=0;cut<lights.lights.size();++cut){RoomDiffuseLighting prepared;if(!prepareRoomDiffuseLighting(lights,cut,0x13,prepared,_status))return false;
   for(const auto &n:{Math::Vector3d(1,0,0),Math::Vector3d(-1,0,0),Math::Vector3d(0,1,0),Math::Vector3d(0,-1,0),Math::Vector3d(0,0,1),Math::Vector3d(0,0,-1)}){
    const auto color=sampleRoomDiffuseLighting(prepared,Math::Vector3d(252,180,-354),n);for(uint a=0;a<3;++a)if(!(color.getData()[a]>=0 && color.getData()[a]<100000)){_status="Nonfinite installed room light sample: "+name;return false;}
   }++sets;
  }++profiles;++rooms;
  debug("HD world audit: %s cameras%u lights%u spot%u EMS%u crow%u",name.c_str(),cameras.size(),lights.lights.empty() ? 0 : lights.lights[0].size(),parsedSpots,enemies.spawns.size(),crow);
 }
 if(rooms!=118 || profiles!=118 || emsRooms!=78 || placements!=683 || crowRooms!=4 || !cryptSpots || !cryptShadows || !stairShadow || shadowUnits!=119){_status="Installed world-audit coverage differs";return false;}
 debug("HD world shadows: %u original controllers/%u camera samples, both crypt passes and stair-hall BO; authored properties only, no live shadow-map rendering",shadowUnits,shadowSamples);
 debug("HD world audit: PASS %u original rooms/filter profiles, %u camera light sets, %u real spotlights including both crypt tracks, %u EMS rooms/%u placement records/four crow rooms. Metadata/light samples only; active campaign selectors/encounters and rendered parity remain separate.",rooms,sets,spots,emsRooms,placements);return true;
}
} }

namespace Reevengi { namespace HD {
bool ProbeEngine::verifyWorldEncounter() {
 if(!verifyHallWindows() || !verifyMansionEncounters())return false;
 const ProgressState saved=_progress;const CampaignRandom random=_campaignRandom;const uint stage=_stage,room=_room,cut=_cameraIndex;const auto feet=_playerPosition;const float yaw=_playerYaw;
 const auto fail=[&](const char *text){warning("HD world encounter detail: %s",_status.c_str());_status=text;return false;};
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, screenHeight(_wide),&format);
 // Owned-gun fixture: this checks the original room encounter, not campaign
 // acquisition or route access to this room.
 _progress.startChris();if(!_progress.collectPickup(3,15,18) || !_progress.equipWeapon(3) || !_progress.inventory.add(17,30,255))return fail("Cannot prepare owned-gun encounter fixture");
 const Math::Vector3d arrival(97.9496002f,0,-338.2453003f);
 if(!loadRoom(2,0x13,&arrival) || _enemies.actors.size()!=2)return fail("Original r213 EMS0 encounter did not create two zombies");
 const EnemyScene initial=_enemies;
 for(uint i=0;i<2;++i){const auto &actor=_enemies.actors[i];const auto &model=_enemies.models[actor.model];const auto &spawn=_enemySpawns.spawns[i];
  if(actor.source!=i || actor.persistentId!=26+i || model.name!=(i ? "em10" : "em11") || actor.position!=spawn.position || actor.yaw!=spawn.angles.y() || actor.activationFlags!=spawn.flags || actor.controller!=(i ? 1U : 0U) || actor.normalPose.size()!=model.mesh.vertices.size())return fail("Original r213 identities, variants, poses or controllers differ");
 }
 uint pixels=0;
 for(uint view=0;view<_cameras.size();++view){bool used=false;for(const auto &region:_cameraRegions)used |= region.enabled && region.cut==view;if(!used)continue;
  if(!loadBackground(view))return false;Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=view;
  drawEnemies(image,RoomProjection(_cameras[view], kSceneWidth, kSceneHeight),depth,flash);
  for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)pixels+=READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));
  if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("world-r213-enemies-%u.png",view))).createWriteStream());if(!out || !Image::writePNG(*out,image)){image.free();return false;}}
  image.free();
 }
 if(pixels<100)return fail("Original r213 zombies are absent from enabled views");
 _handgun=HandgunState();_playerDamage=PlayerDamageState();_capture=FrontCaptureState();_knifeInput=KnifeInput();_paused=false;
 uint32 last=_system->getMillis();const auto key=[&](Common::KeyCode code,bool down){Common::Event event;event.type=down ? Common::EVENT_KEYDOWN : Common::EVENT_KEYUP;event.kbd.keycode=code;handleInputEvent(event,last);};
 uint shots=0,hits=0;const uint steps=_sound->enemyStepsPlayed();bool moved=false;
 for(uint target=0;target<2;++target){auto &enemy=_enemies.actors[target];bool stance=false;
  for(uint heading=0;heading<16;++heading){const float angle=heading*float(M_PI/8);Math::Vector3d point=enemy.position-Math::Vector3d(sinf(angle)*250,0,cosf(angle)*250);float floor;
   if(!floorHeight(_collisionMesh,point.x(),point.z(),enemy.position.y(),40,40,floor))continue;point.y()=floor;
   if(!roomSegmentClear(_collisionMesh,point+Math::Vector3d(0,100,0),enemy.position+Math::Vector3d(0,100,0)))continue;
   _playerPosition=point;_playerYaw=angle;stance=true;break;
  }
  if(!stance)return fail("Original r213 zombie has no supported firing stance");
  if(!loadBackground(selectCamera(_cameraRegions,_playerPosition,_cameraIndex)) || !updatePose())return false;
  for(uint tick=0;tick<1800 && enemy.combatPhase!=3 && _progress.health;++tick){
   if(_capture.playerHeld && _capture.active()){key(Common::KEYCODE_SPACE,true);key(Common::KEYCODE_SPACE,false);}
   else{const auto relative=enemy.position-_playerPosition;_playerYaw=atan2f(relative.x(),relative.z());key(Common::KEYCODE_LCTRL,true);
    // A live player aims down at a prone body; the bot must do so too.
    // The original corpse-death RNG now also changes later knockdown rolls.
    key(Common::KEYCODE_DOWN,enemy.combatPhase==2);
    if(!_progress.handgunRounds() && _progress.inventory.count(17)){key(Common::KEYCODE_SPACE,true);}
    else{KnifeTarget candidate;if(crimsonKnifeTarget(_enemies.models[enemy.model],enemy,candidate))key(Common::KEYCODE_SPACE,true);else key(Common::KEYCODE_SPACE,false);}
   }
   uint health=0;for(const auto &actor:_enemies.actors)health+=actor.health;const uint rounds=_progress.handgunRounds();updatePlayer(100);updateEnemies(100);
   uint after=0;for(uint i=0;i<_enemies.actors.size();++i){const auto &actor=_enemies.actors[i];after+=actor.health;moved |= (actor.position-initial.actors[i].position).length()>1;}
   hits+=after<health;shots+=_progress.handgunRounds()<rounds;
  }
  key(Common::KEYCODE_SPACE,false);key(Common::KEYCODE_DOWN,false);key(Common::KEYCODE_LCTRL,false);
  if(enemy.health || enemy.combatPhase!=3 || !_progress.campaign.get(2,enemy.persistentId) || !_progress.health){debug("HD world r213 fight failed: target%u playerHP%u enemyHP%u controller%u phase%u motion%u frame%.3f shots%u hits%u",target,_progress.health,enemy.health,enemy.controller,enemy.combatPhase,enemy.motion,enemy.frame,shots,hits);return fail("Live original r213 encounter did not accept finite gun damage and reach defeat");}
 }
 if(!shots || !hits || !moved || _sound->enemyStepsPlayed()<=steps)return fail("Live r213 encounter lacked gun contact, pursuit or original footstep calls");
 debug("HD world r213: two original EMS0 zombies/IDs26/27, %u visible lit pixels; live movement/footsteps, %u shots/%u hit updates; source defeat flags",pixels,shots,hits);
 const char *prefix="hd-world-encounter-verify";
 if(!saveProgress(prefix) || !loadProgress(prefix) || _enemies.actors.size()!=2)return fail("r213 encounter checkpoint did not reload");
 for(const auto &actor:_enemies.actors)if(actor.health || !_progress.campaign.get(2,actor.persistentId))return fail("Defeated r213 zombie returned alive after save/load");
 for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
 _progress=saved;if(!loadRoom(stage,room,&feet,cut,yaw,&saved))return false;_campaignRandom=random;
 debug("HD world encounter: PASS source r213 placements, variants, source controls, lit/depth views, live gun fight, original walking sounds and saved defeat identities");return true;
}
} }
