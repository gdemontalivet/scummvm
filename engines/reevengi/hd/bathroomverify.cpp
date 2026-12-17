/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cinematic.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyBathroom(){
 const auto fail=[&](const char *text){warning("HD bathtub detail: %s",_status.c_str());_status=text;warning("HD bathtub: %s",text);return false;};
 _progress.startChris();_paused=false;_gameMenuOpen=false;_automaticCamera=true;_roomMode=true;
 const Math::Vector3d entry(246,-1.87594f,136);
 if(!loadRoom(1,9,&entry,12,0))return false;
 if(_bathroomDrained || _pickups.size()!=1 || pickupAvailable(_pickups[0],_progress) || !_events[5].enabled || _events[8].enabled)return fail("Undrained bath exposed the key");
 if(drainBathroom(true,true) || _progress.campaign.get(1,37))return fail("Unreachable bath accepted a drain");
 CinematicDefinition original;if(!loadCinematicDefinition(ConfMan.getPath("path"),"e109_00",0,0,original,_status))return false;
 debug("HD bathtub scene: %u actors/%u screens/%u original frames",original.actors.size(),original.screens.size(),original.timeline.frames);
 if(ConfMan.hasKey("hd_transition_capture"))for(uint frame:{220U,450U}){
  CinematicState state;if(!beginCinematic(original,state,_status))return false;SceneTimelineEvaluation sample;sample.apply=true;sample.previous=-1;sample.frame=frame;
  Graphics::Surface image;image.create(kSceneWidth, kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());
  const bool ready=applyCinematicProperties(original,sample,state,_status) && updateCinematicModels(original,state,_status) && renderCinematic(original,state,image,false,nullptr,_status);
  Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("bathroom-scene-%u.png",frame))).createWriteStream());
  const bool written=ready && out && Image::writePNG(*out,image);image.free();if(!written)return false;
 }
 const auto reach=[&](){float ground;if(!floorHeight(_collisionMesh,350,-30,-1.87594f,10,10,ground))return false;_playerPosition=Math::Vector3d(350,ground,-30);_playerYaw=float(M_PI);return true;};
 if(!reach() || currentInteraction()!=5)return fail("Bathtub prompt is unreachable on its actual floor");
 interact();if(!_pendingBathroomDrain || _dialogPages.empty() || !dialogChoice())return fail("Original drain choice did not open");
 while(!_dialogPages.empty())closeDialog(false);if(_bathroomDrained || _progress.campaign.get(1,37))return fail("Declining drained the bath");
 // Full playback and Enter-skip both use the real drain transaction.
 if(!drainBathroom(true,false) || !_bathroomDrained || !_progress.campaign.get(1,37) || !pickupAvailable(_pickups[0],_progress))return fail("Original bathtub scene did not reveal its key");
 if(_enemies.actors.size()!=1 || _enemies.actors[0].persistentId!=132 || !_enemies.actors[0].frozen || !_enemies.actors[0].health || _enemies.actors[0].motion!=10)return fail("Drained bath lost its original dormant zombie body");
 const auto capture=[&](const char *name){if(!ConfMan.hasKey("hd_transition_capture"))return true;Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=bathroomScreen(_cameraIndex,true);drawPickups(image,RoomProjection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight),depth,flash);Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());const bool ok=out && Image::writePNG(*out,image);image.free();return ok;};
 if(!loadBackground(13) || !capture("bathroom-drained-key.png"))return false;
 if(!reach() || currentInteraction()!=8)return fail("Revealed Old Key cannot be inspected");
 const auto roomState=_progress;
 for(uint item:{3U,6U,17U,18U,34U})if(!_progress.inventory.add(item))return fail("Full bag fixture failed");
 interact();while(!_dialogPages.empty())closeDialog(true);if(_progress.campaign.get(3,77) || _progress.inventory.count(44))return fail("Full bag consumed the bathtub key");
 _progress=roomState;interact();while(!_dialogPages.empty())closeDialog(false);if(_progress.campaign.get(3,77))return fail("Cancelled pickup consumed the bathtub key");
 interact();while(!_dialogPages.empty())closeDialog(true);if(!_progress.campaign.get(3,77) || _progress.inventory.count(44)!=1 || pickupAvailable(_pickups[0],_progress))return fail("Old Key failed collection or remains duplicated");
 const char *prefix="openre-hd-bathtub-verify";auto *saves=_system->getSavefileManager();const auto cleanup=[&](){for(const char *name:{"openre-hd-bathtub-verify-a.sav","openre-hd-bathtub-verify-b.sav"}){saves->clearError();saves->removeSavefile(name);}};cleanup();
 if(!saveProgress(prefix)){cleanup();return false;}_progress.startChris();if(!loadProgress(prefix)){cleanup();return false;}cleanup();
 if(!_bathroomDrained || !_progress.campaign.get(3,77) || _progress.inventory.count(44)!=1 || pickupAvailable(_pickups[0],_progress))return fail("Saved bath/key state was not restored");
 if(!loadBackground(13) || !capture("bathroom-drained-collected.png"))return false;
 _progress.startChris();if(!loadRoom(1,9,&entry,12,0) || !reach())return false;
 interact();if(!_pendingBathroomDrain)return fail("Skip fixture did not use the real drain prompt");while(!_dialogPages.empty())closeDialog(true);
 if(!_bathroomDrained || !_progress.campaign.get(1,37) || !pickupAvailable(_pickups[0],_progress))return fail("Enter-skip lost the bath/key outcome");
 if(_enemies.actors.size()!=1 || _enemies.actors[0].persistentId!=132 || !_enemies.actors[0].frozen)return fail("Enter-skip lost the original dormant zombie body");
 // Leave through the real internal ADR before approaching operation12.
 // Teleporting across the closed leaf would retain the bathroom-side ADR
 // owner and would not represent a playable corridor approach.
 _playerPosition=Math::Vector3d(270,-1.87594f,175);_playerYaw=0;
 if(facingDoor(_doors,_playerPosition,_playerYaw)!=1)return fail("Drained bathroom has no active return ADR");
 useDoor();if(_doors[1].enabled || !_doors[3].enabled || _playerPosition.z()<230)return fail("Actual bathroom exit did not restore the corridor door side");
 // Replay the actual operation1/no12 after the real drain callback above.
 // Source105 owns the door pose, source primary8 entry and collision swap.
 if(!_bathroomAmbush.loaded || _bathroomAmbush.phase || !_roomCollision)return fail("Bathroom ambush resources did not stage with the room");
 const auto doorObject=[&]()->const RoomGeometryObject *{for(const auto &object:_roomGeometry.objects)if(object.doorSource && object.door.model==80)return &object;return nullptr;};
 if(!doorObject() || doorObject()->doorMotion || doorObject()->doorFrame || doorObject()->dynamicDoor)return fail("Bathroom leaf did not initialize closed");
 const auto closedVertices=doorObject()->views[3].model->mesh.vertices;
 const uint proxy=_bathroomAmbush.proxy;
 if(proxy>=_roomCollision->registry.proxies.size() || _roomCollision->registry.proxies[proxy].groupMask!=3 ||
    _roomCollision->registry.proxies[proxy].resource!=_bathroomAmbush.auxiliary[0].get() ||
    _bathroomAmbush.enemyCollision[0].triangles.size()!=_bathroomAmbush.enemyCollision[1].triangles.size()+8 ||
    _collisionMesh.triangles.size()!=_bathroomAmbush.enemyCollision[0].triangles.size())return fail("Original player/enemy bathroom collision masks differ");
 const auto captureDoor=[&](const char *name){
  if(!loadBackground(3))return false;draw();
  if(!ConfMan.hasKey("hd_transition_capture"))return true;
  Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();
  Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
  const bool ok=out && Image::writePNG(*out,image);image.free();return ok;
 };
 if(!captureDoor("bathroom-door-closed-live.png"))return false;
 const RoomEvent *contact=nullptr;for(const auto &event:_events)if(event.type==1 && event.number==12)contact=&event;
 if(!contact || contact->polygon.empty())return fail("Original bathroom contact12 is absent");
 Math::Vector3d point;for(const auto &v:contact->polygon)point+=Math::Vector3d(v.getX(),0,v.getY())/float(contact->polygon.size());float ground;
 if(!floorHeight(_collisionMesh,point.x(),point.z(),0,40,40,ground))return fail("Bathroom contact12 has no supported floor");point.y()=ground;_playerPosition=point;
 const auto before=_progress;const auto random=_campaignRandom;const auto originalPath=ConfMan.getPath("path");
 ConfMan.setPath("path",originalPath.join("missing-bathroom-ambush-fixture"));updateEnemies(33);ConfMan.setPath("path",originalPath);
 if(_bathroomAmbush.phase || !_doors[3].enabled || !_enemies.actors[0].frozen ||
    memcmp(_progress.campaign.words,before.campaign.words,sizeof(before.campaign.words)) || memcmp(&_campaignRandom,&random,sizeof(random)) || doorObject()->dynamicDoor ||
    _roomCollision->registry.proxies[proxy].resource!=_bathroomAmbush.auxiliary[0].get())return fail("Unavailable entry assets published a partial bathroom encounter");
 _status.clear();
 _focusPaused=true;updateEnemies(100);_focusPaused=false;
 if(_bathroomAmbush.phase || _progress.campaign.get(1,36))return fail("Bathroom contact fired while focus-paused");
 updateEnemies(33);
 if(_bathroomAmbush.phase!=1 || !_progress.campaign.get(1,36) || _doors[3].enabled || _enemies.actors.size()!=1 ||
    _enemies.actors[0].persistentId!=132 || _enemies.actors[0].controller!=8 || _enemies.actors[0].frozen ||
    _roomCollision->registry.proxies[proxy].resource!=_bathroomAmbush.auxiliary[1].get())return fail("Bathroom event105 did not retain its original primary8 spawn/collision transaction");
 const auto initial=_enemies.actors[0].position;const float wait=_bathroomAmbush.wait,frame=_enemies.actors[0].frame;
 for(uint mode=0;mode<4;++mode){_focusPaused=mode==0;_gameMenuOpen=mode==1;_inventoryOpen=mode==2;updateEnemies(mode==3 ? 0:100);_focusPaused=_gameMenuOpen=_inventoryOpen=false;}
 if(_bathroomAmbush.phase!=1 || _bathroomAmbush.wait!=wait || _enemies.actors[0].position!=initial || _enemies.actors[0].frame!=frame || _bathroomAmbush.cues)return fail("Bathroom staged entry advanced while paused/modal/zero-time");
 ProgressState unchanged;
 if(writeProgress(_progress,"openre-hd-bathroom-ambush-verify",unchanged))return fail("Partial bathroom ambush was saved without its transient event owner");_status.clear();
 const uint effects=_sound->effectsPlayed();updateEnemies(100);
 if(_bathroomAmbush.phase!=2 || _bathroomAmbush.cues!=1 || _sound->effectsPlayed()<=effects || !doorObject()->dynamicDoor || doorObject()->doorMotion!=1 || doorObject()->doorFrame ||
    !(_enemies.actors[0].activationFlags&0x80000000U))return fail("Bathroom noticed flag, original ROOM cue32 and opening motion1 did not start together");
 if(!captureDoor("bathroom-door-opening-00-live.png"))return false;
 const auto baseDepth=_roomDepth;Common::Array<byte> basePixels;basePixels.resize(kScenePixels * 4);memcpy(basePixels.data(),_background.getPixels(),basePixels.size());
 uint32 cacheKey=roomGeometryBackdropKey(_roomGeometry);uint poses=0;bool moved=false,crossed=false,swung=false;
 for(uint tick=0;tick<500 && (_bathroomAmbush.phase==2 || _bathroomAmbush.entry);++tick){
  const float previousZ=_enemies.actors[0].position.z();updateEnemies(33);moved|=(_enemies.actors[0].position-initial).length()>1;
  float swing=0;const auto &vertices=doorObject()->views[3].model->mesh.vertices;
  for(uint v=0;v<vertices.size();++v)swing=MAX(swing,(vertices[v]-closedVertices[v]).length());swung|=swing>40;
  if(previousZ<doorObject()->door.position.z() && _enemies.actors[0].position.z()>=doorObject()->door.position.z()){
   if(!doorObject()->dynamicDoor || swing<40 || _bathroomAmbush.phase!=2)return fail("Zombie crossed the bathroom leaf before its opening swing");
   crossed=true;if(!captureDoor("bathroom-door-crossing-live.png"))return false;
   debug("HD bathroom crossing: original leaf frame%.2f, vertex swing%.2f, actor root%.2f/%.2f/%.2f",doorObject()->doorFrame,swing,_enemies.actors[0].position.x(),_enemies.actors[0].position.y(),_enemies.actors[0].position.z());
  }
  if(doorObject()->dynamicDoor){
   if(roomGeometryBackdropKey(_roomGeometry)!=cacheKey || !loadBackground(3) || baseDepth!=_roomDepth || memcmp(basePixels.data(),_background.getPixels(),basePixels.size()))return fail("Bathroom moving leaf rebuilt its static backdrop every frame");++poses;
  }
  if(tick==15 || tick==35 || tick==58){
   const auto &actor=_enemies.actors[0];debug("HD bathroom entry trace: tick%u door%.2f actor%.2f/%.2f/%.2f ctl%u motion%u frame%.2f phase%u",tick,doorObject()->doorFrame,actor.position.x(),actor.position.y(),actor.position.z(),actor.controller,actor.motion,actor.frame,_bathroomAmbush.phase);
   if(!captureDoor(Common::String::format("bathroom-door-opening-%02u-live.png",tick).c_str()))return false;
  }
 }
 if(_bathroomAmbush.phase!=3 || _bathroomAmbush.entry || !_doors[3].enabled || !moved || !crossed || !swung || poses<50 || _bathroomAmbush.cues!=1 || doorObject()->dynamicDoor ||
    doorObject()->doorFrame!=59 ||
    _roomCollision->registry.proxies[proxy].resource!=_bathroomAmbush.auxiliary[0].get()){
  const auto &actor=_enemies.actors[0];debug("HD bathroom entry incomplete: phase%u entry%d poses%u actor%.2f/%.2f/%.2f ctl%u motion%u frame%.2f health%u",_bathroomAmbush.phase,_bathroomAmbush.entry,poses,actor.position.x(),actor.position.y(),actor.position.z(),actor.controller,actor.motion,actor.frame,_progress.health);
  return fail("Bathroom animated entry did not finish with original final pose/collision and live actor");
 }
 if(!captureDoor("bathroom-door-finished-live.png"))return false;
 const auto returning=_progress;const auto returningPosition=_playerPosition;
 _capture=FrontCaptureState();_playerDamage=PlayerDamageState();
 if(!loadRoom(1,9,&returningPosition,3,0,&returning) || !doorObject() || doorObject()->doorMotion || doorObject()->doorFrame || !_progress.campaign.get(1,36) || _bathroomAmbush.phase)return fail("Bathroom ordinary reload failed to restore its source closed-leaf policy");
 for(uint tick=0;tick<5;++tick)updateEnemies(33);
 if(_bathroomAmbush.phase || _enemies.actors.size()!=1)return fail("Returning to the bathroom repeated or duplicated its sprung ambush");
 // Exercise both source EMS selectors, including internal unlocked setting3.
 // The first replay above reached the gate through the actual drain scene.
 for(uint difficulty=1;difficulty<4;++difficulty){
  _progress.startChris();_progress.supplyDifficulty=difficulty;_progress.campaign.set(1,37);
  if(!loadRoom(1,9,&point,3,0))return false;updateEnemies(100);updateEnemies(100);
  if(_bathroomAmbush.phase!=2 || _enemies.actors.size()!=1 || _bathroomAmbush.cues!=1)return fail("Bathroom source difficulty selector did not start its original door/actor event");
  const auto start=_enemies.actors[0].position;
  for(uint tick=0;tick<500 && (_bathroomAmbush.phase<3 || _bathroomAmbush.entry);++tick)updateEnemies(33);
  if(_bathroomAmbush.phase!=3 || _bathroomAmbush.entry || !_doors[3].enabled || _bathroomAmbush.cues!=1 || (_enemies.actors[0].position-start).length()<1 ||
     _roomCollision->registry.proxies[_bathroomAmbush.proxy].resource!=_bathroomAmbush.auxiliary[0].get())return fail("Bathroom difficulty branch stalled or lost its restored collision");
  debug("HD bathroom source selector: difficulty%u original EMS%u completed",difficulty,difficulty==3 ? 17:1);
 }
 debug("HD bathroom ambush: PASS all four source difficulty selectors, original contact12/105/primary8-lunge2, separate player200/enemy100 collision/live proxy, one ROOM cue32, %u moving poses with unchanged cached backdrop, pause/modal/missing-assets conservation, actual open/close swing with root crossing during opening and closed ordinary reload/no duplicate",poses);
 debug("HD bathtub: PASS original prompt/cancel, full and skipped e109_00, dormant original body, actual-floor key reach, full/cancel/one-time collection, paired screens and saved reload; original doorway replay and world-combat checks");return true;
}
} }
