/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/config-manager.h"
#include "common/savefile.h"
#include "common/ptr.h"
#include "image/png.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyArtRoom(){
 const auto fail=[&](const char *text){warning("HD Art Room failure: %s",text);warning("HD Art Room detail: %s; ladder %.2f %.2f player %.2f %.2f %.2f push%u climb%u encounter%u",_status.c_str(),_artRoom.position.x(),_artRoom.position.z(),_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),_artRoom.pushing.phase,_artRoom.climbing,_artRoom.encounter);_status=text;return false;};
 const ProgressState original=_progress;const CampaignRandom random=_campaignRandom;const uint stage=_stage,room=_room,cut=_cameraIndex;const Math::Vector3d feet=_playerPosition;const float yaw=_playerYaw;
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;
 const auto capture=[&](const char *name){if(!ConfMan.hasKey("hd_transition_capture"))return true;draw();Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());return out && Image::writePNG(*out,_scene);};
 _progress.startChris();const Math::Vector3d entry(300,0,0);
 if(!loadRoom(1,7,&entry,0,0) || !_artRoom.loaded || _pickups.size()!=1 || _pickups[0].item!=112 || !_enemies.actors.empty())return fail("Art Room original ladder/dagger/initial encounter profile is absent");
 uint pixels=0;
 for(uint view=0;view<_cameras.size();++view){if(!loadBackground(view))return false;Graphics::Surface layer;layer.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;drawArtRoom(layer,RoomProjection(_cameras[view], kSceneWidth, kSceneHeight),depth,flash);for (int y = 0; y < int(kSceneHeight); ++y)for (int x = 0; x < int(kSceneWidth); ++x)pixels+=READ_UINT32(layer.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));layer.free();}
 if(!pixels || !loadBackground(0) || !capture("art-room-ladder-before.png"))return fail("Stepladder/map have no visible original geometry");
 const auto b=artLadderBody();_playerPosition=_artRoom.position+b.center+Math::Vector3d(b.halfX+30,-b.center.y(),0);_playerYaw=-float(M_PI/2);
 _keys[0]=true;uint updates=0;for(;updates<1500 && _artRoom.position.x()>0;++updates)updatePlayer(33);_keys[0]=false;
 for(uint i=0;i<150 && _artRoom.pushing.active();++i)updatePlayer(33);
 if(_artRoom.position.x()>5 || _artRoom.pushing.active())return fail("Original push controls could not move the stepladder toward the statue");
 if(!capture("art-room-ladder-at-statue.png"))return false;
 interact();if(!_artRoom.climbing)return fail("Enter did not start the original climbing clips");
 const float held=_artRoom.clock;_focusPaused=true;updateArtRoom(100);_focusPaused=false;if(_artRoom.clock!=held)return fail("Ladder climbed while unfocused");
 for(uint i=0;i<300 && _artRoom.climbing;++i)updateArtRoom(33);
 if(!_artRoom.onLadder || _artRoom.climbing || _playerPosition.y()<94)return fail("Climbing did not reach the statue level");
 if(!capture("art-room-statue-climbed.png"))return false;
 // Special map and defensive dagger must remain collectable with a full bag.
 while(_progress.inventory.add(34)){}
 interact();if(!_pendingArtMap || _dialogPages.empty())return fail("Statue map is not reachable from the moved stepladder");
 closeDialog(false);if(_progress.campaign.get(3,464))return fail("Cancel consumed the map");
 interact();closeDialog(true);if(!_progress.campaign.get(3,464))return fail("Statue map was not acquired with a full bag");
 uint revealed=0;for(const auto &r:_mapData.rooms)if((r.acquisitionMask&1) && _progress.campaign.get(7,r.flag))++revealed;
 if(!revealed)return fail("Map pickup did not reveal its source first-floor outlines");
 interact();for(uint i=0;i<300 && _artRoom.climbing;++i)updateArtRoom(33);if(_artRoom.onLadder || _playerPosition.y()>10)return fail("Ladder descent did not restore the supported floor");
 const auto &dagger=_pickups[0];_playerPosition=dagger.position-Math::Vector3d(0,100,-35);_playerYaw=float(M_PI);
 if(!floorHeight(_artRoom.baseCollision,_playerPosition.x(),_playerPosition.z(),0,40,40,_playerPosition.y()))return fail("Dagger has no supported alcove stance");
 interact();if(!_pendingPickup)return fail("Alcove defensive dagger cannot be inspected");closeDialog(false);if(_progress.defensiveDaggers || _progress.campaign.get(3,82))return fail("Cancelling took the dagger");
 interact();closeDialog(true);if(_progress.defensiveDaggers!=1 || !_progress.campaign.get(3,82) || _progress.inventory.count(112))return fail("Dagger did not enter the separate defensive inventory");
 if(updateArtRoom(33) && _artRoom.encounter)return fail("Dagger collection skipped the original alcove-exit trigger");
 const auto &event=_events[1];Math::Vector3d trigger;for(const auto &p:event.polygon)trigger+=Math::Vector3d(p.getX()*.25f,0,p.getY()*.25f);_playerPosition=trigger;
 if(!updateArtRoom(33) || !_artRoom.encounter || _enemies.actors.size()!=1 || _enemies.actors[0].persistentId!=140)return fail("Leaving the inspected alcove did not start its original zombie event");
 const uint phase=_artRoom.encounter;const float clock=_artRoom.clock;_inventoryOpen=true;updateArtRoom(100);_inventoryOpen=false;if(_artRoom.encounter!=phase || _artRoom.clock!=clock)return fail("Alcove event bypassed modal pause");
 for(uint i=0;i<2000 && _artRoom.encounter;++i)updateArtRoom(33);
 if(_artRoom.encounter || !_progress.campaign.get(1,46) || _enemies.actors[0].controller!=1 || !_progress.zombieAlerted(140))return fail("Alcove zombie sequence did not hand off to live pursuit");
 if(!capture("art-room-alcove-zombie.png"))return false;
 const char *prefix="openre-art-room-verify";
 if(!saveProgress(prefix) || !loadProgress(prefix) || _progress.defensiveDaggers!=1 || _enemies.actors.size()!=1 || _enemies.actors[0].persistentId!=140 || !_progress.campaign.get(3,464))return fail("Art Room map/dagger/encounter did not persist through disk reload");
 _progress.campaign.set(2,140);if(!loadRoom(1,7,&entry,0,0) || _enemies.actors.size()!=1 || _enemies.actors[0].health)return fail("Defeated alcove zombie respawned alive");
 for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
 if(!loadRoom(stage,room,&feet,cut,yaw,&original))return false;_progress=original;_campaignRandom=random;
 debug("HD Art Room: PASS: original ladder/map %u pixels, %u actual push updates, climb/descent/pause, full-bag map/cancel/reveal, defensive dagger/cancel, original alcove-exit zombie140 sequence/live pursuit and saved return/death",pixels,updates);return true;
}
} }
