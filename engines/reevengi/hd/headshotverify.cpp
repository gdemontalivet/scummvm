/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyHeadshot(){
 const bool wide=_wide;_wide=false;const ProgressState saved=_progress;const CampaignRandom random=_campaignRandom;const uint stage=_stage,room=_room,cut=_cameraIndex;const Math::Vector3d feet=_playerPosition;const float yaw=_playerYaw;
 const auto fail=[&](const char *text)->bool{warning("HD headshot detail: %s",_status.c_str());_status=text;return false;};
 const auto capture=[&](const char *name)->bool{if(!ConfMan.hasKey("hd_transition_capture"))return true;draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());const bool ok=out && Image::writePNG(*out,image);image.free();return ok;};
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);
 _progress.startChris();_progress.campaign.set(1,3);_progress.campaign.set(0,3);if(!_progress.collectPickup(3,15,18) || !_progress.equipWeapon(3))return false;
 const Math::Vector3d arrival(-406.190002f,400.240112f,244.433f);if(!loadRoom(1,3,&arrival,0,0) || _enemies.actors.size()!=1)return fail("Headshot encounter unavailable");
 EnemyActor &enemy=_enemies.actors[0];const EnemyModel &model=_enemies.models[enemy.model];
 uint heads=0,stumps=0;for(const auto &triangle:model.mesh.triangles){heads+=triangle.part==1;stumps+=triangle.part==2;}
 if(!heads || !stumps)return fail("Original intact head and replacement neck mesh are absent");
 bool stance=false;uint aim=1;KnifeTarget target;if(!crimsonKnifeTarget(model,enemy,target))return false;
 for(uint distance:{80U,100U,140U,200U,300U}){
  for(uint side=0;side<16 && !stance;++side){const float angle=side*float(M_PI/8);Math::Vector3d p=enemy.position-Math::Vector3d(sinf(angle)*distance,0,cosf(angle)*distance);float floor;
   if(!floorHeight(_collisionMesh,p.x(),p.z(),enemy.position.y(),40,40,floor))continue;p.y()=floor;
   if(!roomSegmentClear(_collisionMesh,p+Math::Vector3d(0,100,0),enemy.position+Math::Vector3d(0,100,0)))continue;
   Math::Vector3d head;bool found=false;for(uint b=0;b<model.bones.size();++b)if(model.bones[b].animationId==4){enemy.bonePose[b].transform(&head,true);found=true;}
   if(!found)return false;head*=enemy.scale;const float s=sinf(enemy.yaw),c=cosf(enemy.yaw);KnifeCapsule point;point.bottom=enemy.position+Math::Vector3d(head.x()*c+head.z()*s,head.y(),head.z()*c-head.x()*s);
   for(uint height:{1U,0U})if(handgunVolumeContact(height,p,angle,point) && handgunVolumeContact(height,p,angle,target.capsules[0])){_playerPosition=p;_playerYaw=angle;aim=height;stance=true;break;}
  }
  if(stance)break;
 }
 if(!stance)return fail("No original firing volume reaches the animated head");
 if(!selectWeaponBank(3) || !loadBackground(selectCamera(_cameraRegions,_playerPosition,_cameraIndex)) || !updatePose())return false;
 const ProgressState armed=_progress;const EnemyScene alive=_enemies;const CampaignRandom startRandom=_campaignRandom;
 _handgun=HandgunState();_playerDamage=PlayerDamageState();_capture=FrontCaptureState();_knifeInput=KnifeInput();memset(_keys,0,sizeof(_keys));_paused=false;
 // A real miss must spend a round but cannot advance the hit counter.
 _progress.handgunCriticalCounter=5;_playerYaw+=float(M_PI);_knifeInput.ready=true;_knifeInput.attack=true;_knifeInput.height=aim;
 for(uint tick=0;tick<100 && _progress.handgunRounds()==15;++tick)updatePlayer(100);
 if(_progress.handgunRounds()!=14 || _progress.handgunCriticalCounter!=5 || enemy.health!=alive.actors[0].health)return fail("Miss advanced critical hit counter or damaged target");
 _progress=armed;_campaignRandom=startRandom;_enemies=alive;_playerYaw-=float(M_PI);_handgun=HandgunState();_progress.handgunCriticalCounter=1;
 if(!capture("headshot-before.png"))return false;
 for(uint tick=0;tick<100 && _enemies.actors[0].health;++tick)updatePlayer(100);
 EnemyActor &dead=_enemies.actors[0];
 if(dead.health || !dead.headDestroyed || _progress.handgunRounds()!=14 || !_progress.zombieHeadDestroyed(18) || _progress.handgunCriticalCounter<12)return fail("Critical gun contact did not destroy head in one finite shot");
 _knifeInput=KnifeInput();
 if(!capture("headshot-burst.png"))return false;
 for(uint tick=0;tick<200 && dead.combatPhase!=3;++tick)updateEnemies(100);
 if(dead.combatPhase!=3 || dead.headFallPending || !capture("headshot-corpse.png"))return fail("Headshot fall did not settle into permanent corpse");
 // Search authored gameplay cuts for an unoccluded view of the corpse's head.
 uint pixels=0,bestCut=_cameraIndex;bool views[256]={};for(const auto &region:_cameraRegions)if(region.enabled)views[region.cut]=true;
 for(uint view=0;view<_cameras.size();++view)if(views[view]){
  if(!loadBackground(view))return false;
  Graphics::Surface intact,broken;intact.copyFrom(_background);broken.copyFrom(_background);Common::Array<float> a=_roomDepth,b=_roomDepth;
  dead.headDestroyed=false;drawEnemies(intact,RoomProjection(_cameras[view], kSceneWidth, kSceneHeight),a,ActorFlash());dead.headDestroyed=true;drawEnemies(broken,RoomProjection(_cameras[view], kSceneWidth, kSceneHeight),b,ActorFlash());uint changed=0;
  for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)changed+=READ_UINT32(intact.getBasePtr(x,y))!=READ_UINT32(broken.getBasePtr(x,y));intact.free();broken.free();
  if(changed>pixels){pixels=changed;bestCut=view;}
 }
 if(pixels<50 || !loadBackground(bestCut) || !capture("headshot-visible-corpse.png"))return fail("Head-part switch did not alter enough visible corpse pixels");
 const char *prefix="openre-hd-headshot-verify";rememberRoomEnemies(_progress);if(!saveProgress(prefix))return false;
 const uint counter=_progress.handgunCriticalCounter;const ProgressState killed=_progress;
 RoomDoor dining;for(const auto &door:_doors)if(door.stage==1 && door.room==5)dining=door;
 if(dining.room!=5 || !loadRoom(1,5,&dining.destination,dining.cut,dining.yaw,&killed))return fail("Headshot dining-door departure failed");
 RoomDoor corridor;for(const auto &door:_doors)if(door.stage==1 && door.room==3)corridor=door;
 if(corridor.room!=3 || !loadRoom(1,3,&corridor.destination,corridor.cut,corridor.yaw,&killed) || _enemies.actors.size()!=1 || !_enemies.actors[0].headDestroyed || _enemies.actors[0].health)return fail("Headshot was lost after leaving and returning");
 _progress.startChris();if(!loadProgress(prefix) || !_progress.zombieHeadDestroyed(18) || _progress.handgunCriticalCounter!=counter || _enemies.actors.empty() || !_enemies.actors[0].headDestroyed)return fail("Headshot/counter did not survive saved-game load");
 _saveFileMan->removeSavefile(Common::String(prefix)+"-a.sav");_saveFileMan->removeSavefile(Common::String(prefix)+"-b.sav");
 _progress=saved;if(!loadRoom(stage,room,&feet,cut,yaw,&saved))return false;_campaignRandom=random;_wide=wide;
 debug("HD headshot: PASS real miss preserves counter; one original gun shot kills, %u head/%u stump triangles, %u changed corpse pixels; finite ammo, delayed fall, room return and native save/load",heads,stumps,pixels);return true;
}
} }
