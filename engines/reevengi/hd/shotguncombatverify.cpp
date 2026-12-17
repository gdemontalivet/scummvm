/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "common/system.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyShotgunCombat(){
 const auto fail=[&](const char *message){warning("HD Shotgun combat detail: %s",_status.c_str());_status=message;return false;};
 // Establish the real pickup, replacement, lethal trap and safe return before
 // any isolated combat fixtures. This replay ends with the working gun on rack.
 if(!verifyShotgunTrap())return false;
 const Math::Vector3d rackEntry(104.881668f,0,260.582977f);
 if(!loadRoom(1,0x16,&rackEntry,0,0))return false;
 bool reachable=false;
 Math::Vector3d center;for(const auto &v:_events[1].polygon)center+=Math::Vector3d(v.getX()*.25f,0,v.getY()*.25f);
 for(uint angle=0;angle<32 && !reachable;++angle)for(uint radius:{0U,35U,65U,90U}){
  const float yaw=angle*float(M_PI/16);auto feet=center-Math::Vector3d(sinf(yaw)*radius,0,cosf(yaw)*radius);float floor;
  if(!floorHeight(_collisionMesh,feet.x(),feet.z(),0,40,40,floor))continue;feet.y()=floor;
  if(!canReachEvent(_events[1],feet,yaw))continue;_playerPosition=feet;_playerYaw=yaw;reachable=true;break;
 }
 if(!reachable)return fail("Returned Shotgun cannot be reached");
 interact();while(!_dialogPages.empty())closeDialog(true);for(uint i=0;i<100 && shotgunBusy();++i)updateShotgunRoom(100);
 if(_progress.inventory.count(6)!=1 || _progress.firearmRounds(6)!=6)return fail("Actual returned-rack pickup lost its six shells");
 _progress.campaign.set(1,3);_progress.campaign.set(0,3);
 const Math::Vector3d arrival(-406.190002f,400.240112f,244.433f);
 if(!loadRoom(1,3,&arrival,0,0) || _enemies.actors.size()!=1)return fail("Shotgun contact room is unavailable");
 uint gun=~0U;for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==6)gun=i;
 _inventoryOpen=true;_inventorySelection=gun;useInventoryItem();_inventoryOpen=false;
 if(_progress.equippedWeapon!=6 || !updatePlayer(100) || _activeWeaponBank!=6 || _shotgunModel.bones.size()!=2 || _shotgunMotions.size()!=82)return fail("Inventory did not equip original Shotgun model/player bank");
 if(_shotgunMotions[52].frames!=70 || _shotgunWeaponMotions[2].frames!=70)return fail("Shotgun reload animation differs from original");
 const auto capture=[&](const char *name)->bool{
  if(!ConfMan.hasKey("hd_transition_capture"))return true;draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();
  Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());const bool ok=out && Image::writePNG(*out,image);image.free();return ok;
 };
 const EnemyScene encounter=_enemies;
 // Export bounded native decisions for comparison with the original class4
 // function in the private local oracle. No game assets enter the source tree.
 if(ConfMan.hasKey("hd_transition_capture")){
  Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("shotgun-class4-native-oracle.csv")).createWriteStream());if(!out)return false;
  const EnemyActor &original=encounter.actors[0];const EnemyModel &model=encounter.models[original.model];uint cases=0;
  for(uint difficulty:{0U,3U})for(float height:{140.f,140.001f,180.f,180.001f})for(float distance:{10000.f,10001.f,40000.f,40001.f,90000.f,90001.f,160000.f,160001.f})for(uint initial=0;initial<32;++initial)for(bool head:{false,true}){
   EnemyActor actor=original;actor.health=actor.maxHealth=3000;actor.controller=1;actor.motion=5;actor.frame=0;actor.frozen=false;actor.waking=false;actor.combatPhase=0;actor.hitInvulnerability=0;CampaignRandom random;uint cursor=initial;
   if(!applyOpeningZombieShotgun(actor,model,height,random,distance,head,true,cursor,difficulty))return fail("Native Shotgun oracle case refused");
   out->writeString(Common::String::format("%u,%.9g,%.9g,%u,%u,%u,%u,%u\n",difficulty,height,distance,initial,head,actor.health,actor.headDestroyed,cursor));++cases;
  }
  if(out->err())return fail("Cannot export native Shotgun oracle cases");debug("HD Shotgun native oracle: exported%u original-model cases",cases);
 }
 _enemies.actors.clear();
	// Exercise the production attachment/draw path against the same body/depth.
	// Four neutral cameras distinguish a missing gun from ordinary occlusion.
	const auto held=[&](const char *name,bool visible)->bool {
		uint pixels=0;Graphics::Surface best;
		for(uint view=0;view<4;++view){
			RoomCamera camera={};const float angle=_playerYaw+float(M_PI/4+view*M_PI/2);
			const auto eye=_playerPosition+Math::Vector3d(sinf(angle)*330,200,cosf(angle)*330),target=_playerPosition+Math::Vector3d(0,110,0);
			for(uint j=0;j<3;++j){camera.position[j]=eye.getData()[j];camera.target[j]=target.getData()[j];}camera.fovY=45;
			RoomProjection projection(camera, kSceneWidth, kSceneHeight);projection.setLinearSampling(true);
			Graphics::Surface body,armed;body.create(kSceneWidth, kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());body.fillRect(body.getRect(),body.format.RGBToColor(48,48,48));
			Common::Array<float> depth;depth.resize(kScenePixels);for(auto &z:depth)z=1;
			drawPlayer(body,_playerMesh,projection,_playerPosition,_playerYaw,depth,&_playerMaterials,&_playerTextures,&_pose);
			armed.copyFrom(body);drawHandgun(armed,projection,depth,ActorFlash());
			uint changed=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)changed+=READ_UINT32(body.getBasePtr(x,y))!=READ_UINT32(armed.getBasePtr(x,y));
			if(!view || changed>pixels){pixels=changed;best.copyFrom(armed);}
			// A fully foreground depth buffer must still hide the held model.
			armed.copyFrom(body);for(auto &z:depth)z=0;drawHandgun(armed,projection,depth,ActorFlash());
			bool occluded=true;for (uint y = 0; y < kSceneHeight && occluded; ++y)occluded=!memcmp(body.getBasePtr(0,y),armed.getBasePtr(0,y),kScenePitch);
			body.free();armed.free();if(!occluded){best.free();return false;}
		}
		bool captured=true;
		if(ConfMan.hasKey("hd_transition_capture")){
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("held-%s.png",name))).createWriteStream());
			captured=out && Image::writePNG(*out,best);
		}
		best.free();debug("HD held Shotgun: %s %u visible pixels, expected%s",name,pixels,visible ? " visible":" absent");
		return captured && (visible ? pixels>=20 : pixels==0);
	};
 // Exercise lowered Shotgun drawing through actual running loops too.
 const auto runFeet=_playerPosition;const uint runStage=_stage,runRoom=_room,runCut=_cameraIndex;const float runYaw=_playerYaw;
 const Math::Vector3d hall(57.8f,200,147);if(!loadRoom(1,6,&hall,0,0) || !held("shotgun-lowered",true))return fail("Lowered Shotgun is missing");
 _running=true;_keys[0]=true;uint runningPoses=0,runLoops=0;const uint runMotion=playerLocomotionMotion(_progress.health,_progress.maxHealth,_progress.poisonFlags,1,true);
 for(uint i=0;i<240;++i){const auto feet=_playerPosition;const uint previous=_motionIndex;const float frame=_motionFrame;updatePlayer(33);
  if((_playerPosition-feet).length()<.1f)_playerYaw+=float(M_PI/4);
  if(_motionIndex==runMotion){++runningPoses;if(previous==runMotion && _motionFrame<frame)++runLoops;if(i%32==0 && !held(Common::String::format("shotgun-running-%03u",i).c_str(),true))return fail("Shotgun disappeared during a running stride");}
 }
 _keys[0]=false;_running=false;
 if(runningPoses<80 || runLoops<2 || !held("shotgun-running",true))return fail("Long Shotgun running lost its source loops or attachment");
 debug("HD held Shotgun running: %u moving run poses/%u source loop boundaries, production attachment visible",runningPoses,runLoops);
 if(!loadRoom(runStage,runRoom,&runFeet,runCut,runYaw))return false;_enemies.actors.clear();
 // Isolate every installed aiming/fire pose from AI. Normal gameplay receives
 // no fixture ammunition or invented encounter placement.
 for(uint height=0;height<3;++height){
  _handgun=HandgunState();_knifeInput=KnifeInput();_knifeInput.ready=true;_knifeInput.height=height;
  for(uint i=0;i<10;++i)if(!updatePlayer(100))return fail("Shotgun draw/aim did not advance");
  if(_handgun.phase!=HandgunState::kReady || _motionIndex!=0x221+height || _handgunPose.size()!=_shotgunModel.mesh.vertices.size())return fail("Shotgun aim has no attached weapon pose");
  const auto prior=_handgun;const uint rounds=_progress.firearmRounds(6);const auto rng=_campaignRandom;
  _inventoryOpen=true;const bool menu=updatePlayer(100);_inventoryOpen=false;_focusPaused=true;const bool focus=updatePlayer(100);_focusPaused=false;
  if(menu || focus || _handgun.frame!=prior.frame || _progress.firearmRounds(6)!=rounds)return fail("Paused Shotgun advanced animation or ammunition");
  _knifeInput.attack=true;if(!updatePlayer(34) || _progress.firearmRounds(6)!=rounds-1 || _handgun.phase!=HandgunState::kFire || memcmp(rng.words,_campaignRandom.words,sizeof(rng.words)))return fail("Shotgun miss did not spend exactly one shell without target RNG");
  if(!capture(Common::String::format("shotgun-fire-%u.png",height).c_str()))return false;
  // Controlled neutral-background camera proves the held model is visible;
  // ordinary room captures can legitimately hide the barrel behind scenery.
  RoomCamera camera={};camera.position[0]=260;camera.position[1]=200;camera.position[2]=260;camera.target[1]=120;camera.fovY=45;
  Graphics::Surface held,unarmed;held.create(kSceneWidth, kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());held.fillRect(Common::Rect(kSceneWidth, kSceneHeight),held.format.RGBToColor(48,48,48));
  Common::Array<float> depth;depth.resize(kScenePixels);for(auto &z:depth)z=1;RoomProjection projection(camera, kSceneWidth, kSceneHeight);projection.setLinearSampling(true);
  drawPlayer(held,_playerMesh,projection,Math::Vector3d(),0,depth,&_playerMaterials,&_playerTextures,&_pose);unarmed.copyFrom(held);
  drawPlayer(held,_shotgunModel.mesh,projection,Math::Vector3d(),0,depth,&_shotgunModel.materials,&_shotgunModel.textures,&_handgunPose);
  uint gunPixels=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)gunPixels+=READ_UINT32(held.getBasePtr(x,y))!=READ_UINT32(unarmed.getBasePtr(x,y));
  if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("shotgun-held-fixture-%u.png",height))).createWriteStream());if(!out || !Image::writePNG(*out,held)){held.free();unarmed.free();return false;}}
  held.free();unarmed.free();if(gunPixels<20)return fail("Shotgun held mesh is invisible behind the player");
  debug("HD Shotgun held fixture: aim%u visible weapon%u pixels",height,gunPixels);

  _knifeInput=KnifeInput();for(uint i=0;i<40;++i)updatePlayer(100);
 }
 if(_progress.firearmRounds(6)!=3)return fail("Shotgun animation spent extra shells");
 // Fixture reserve exercises the same actual inventory-combine and R key as
 // pickups; only this replay adds it. The source item6 recipe must agree.
 const ItemDefinition *definition=_itemRules.get(6);
 if(!definition || definition->recipes.size()!=1 || definition->recipes[0].other!=18 || definition->recipes[0].limit!=6 || !_progress.inventory.add(18,10,255))return fail("Original Shotgun shell recipe is absent");
 uint ammo=~0U;for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==18)ammo=i;
 _inventoryOpen=true;_combineSource=gun;_inventorySelection=ammo;combineInventoryItems();_inventoryOpen=false;
 if(_progress.firearmRounds(6)!=6 || _progress.inventory.count(18)!=7)return fail("Inventory Shotgun/shell combination lost ammunition");
 _progress.inventory.slots[gun].ammunition=0;_handgun=HandgunState();_knifeInput=KnifeInput();_knifeInput.ready=true;
 for(uint i=0;i<10;++i)updatePlayer(100);
 Common::Event key;key.type=Common::EVENT_KEYDOWN;key.kbd.keycode=Common::KEYCODE_r;uint32 clock=_system->getMillis();handleInputEvent(key,clock);
 if(!_handgunReload || !updatePlayer(34) || _handgun.phase!=HandgunState::kReload || _progress.firearmRounds(6)!=6 || _progress.inventory.count(18)!=1)return fail("R did not refill six Shotgun shells from reserve");
 key.type=Common::EVENT_KEYUP;handleInputEvent(key,clock);
 for(uint i=0;i<35;++i)updatePlayer(100);if(!capture("shotgun-reloaded.png"))return false;
 _knifeInput=KnifeInput();for(uint i=0;i<40;++i)updatePlayer(100);
 _enemies=encounter;EnemyActor &enemy=_enemies.actors[0];const EnemyModel &model=_enemies.models[enemy.model];
 enemy.controller=1;enemy.motion=5;enemy.frame=0;enemy.frozen=false;enemy.waking=false;enemy.combatPhase=0;enemy.hitInvulnerability=0;enemy.health=enemy.maxHealth=2600;
 bool stance=false;for(uint a=0;a<32 && !stance;++a){
  const float yaw=a*float(M_PI/16);auto feet=enemy.position-Math::Vector3d(sinf(yaw)*180,0,cosf(yaw)*180);float floor;
  if(!floorHeight(_collisionMesh,feet.x(),feet.z(),enemy.position.y(),40,40,floor))continue;feet.y()=floor;
  if(!roomSegmentClear(_collisionMesh,feet+Math::Vector3d(0,100,0),enemy.position+Math::Vector3d(0,100,0)))continue;
  _playerPosition=feet;_playerYaw=yaw;stance=true;
 }
 if(!stance || !poseEnemy(model,enemy,_status))return fail("Installed zombie has no Shotgun firing stance");
 _handgun=HandgunState();_knifeInput=KnifeInput();_knifeInput.ready=true;
 for(uint i=0;i<10;++i)updatePlayer(100);
 _progress.shotgunHeadCounter=1;const uint counter=_progress.handgunCriticalCounter;_knifeInput.attack=true;
 if(!updatePlayer(34) || enemy.health!=1600 || _progress.firearmRounds(6)!=5 || _progress.handgunCriticalCounter!=counter)return fail("Live Shotgun hit did not apply1000 without spending handgun critical counter");
 if(!capture("shotgun-zombie-hit.png"))return false;
 _knifeInput=KnifeInput();for(uint i=0;i<40;++i)updatePlayer(100);
 enemy.health=600;enemy.combatPhase=0;enemy.hitInvulnerability=0;enemy.controller=1;enemy.motion=5;enemy.frame=0;
 if(!poseEnemy(model,enemy,_status) || !updatePose())return false;
 const auto random=_campaignRandom;const uint before=enemy.health;
 if(applyHandgunContact(1,_playerPosition,_playerYaw+float(M_PI),_playerBonePose) || enemy.health!=before || memcmp(random.words,_campaignRandom.words,sizeof(random.words)))return fail("Shotgun damaged a target behind Chris");
 // Controlled blocker belongs to the ACTUAL weapon query registry. Adding
 // render/floor mesh triangles no longer supplies weapon obstruction data.
 if(!_roomCollision)return fail("Shotgun wall fixture lost the owned scene");
 const CollisionStaticRegistry unblocked=_roomCollision->registry;
 const Math::Vector3d middle=(_playerPosition+enemy.position)*.5f,side(cosf(_playerYaw)*1000,0,-sinf(_playerYaw)*1000);
 SbcCollision blocker;blocker.mesh.vertices.push_back(middle-side+Math::Vector3d(0,-1000,0));
 blocker.mesh.vertices.push_back(middle+Math::Vector3d(0,2000,0));blocker.mesh.vertices.push_back(middle+side+Math::Vector3d(0,-1000,0));
 SceneTriangle wall;wall.vertex[0]=0;wall.vertex[1]=1;wall.vertex[2]=2;
 wall.surfaceNormal=Math::Vector3d(-sinf(_playerYaw),0,-cosf(_playerYaw));blocker.mesh.triangles.push_back(wall);
 blocker.mesh.minimum=blocker.mesh.maximum=blocker.mesh.vertices[0];
 for(const auto &v:blocker.mesh.vertices)for(uint axis=0;axis<3;++axis){blocker.mesh.minimum.getData()[axis]=MIN(blocker.mesh.minimum.getData()[axis],v.getData()[axis]);blocker.mesh.maximum.getData()[axis]=MAX(blocker.mesh.maximum.getData()[axis],v.getData()[axis]);}
 blocker.objectBounds={blocker.mesh.minimum,blocker.mesh.maximum};blocker.trees[0].bounds=blocker.objectBounds;blocker.trees[0].nodes.resize(1);
 blocker.trees[0].nodes[0].flags=0x10;blocker.trees[0].nodes[0].bounds[0]=blocker.objectBounds;
 CollisionPair pair;pair.face[1]=65535;pair.category=0x400;blocker.pairs.push_back(pair);
 CollisionStaticProxy proxy;proxy.identity=0x7ffffe01;proxy.objectIdentity=0x7ffffe02;proxy.resource=&blocker;
 proxy.enabled=proxy.objectEnabled=true;proxy.groupMask=2;proxy.bucketMask=1;uint handle;
 if(!addCollisionProxy(_roomCollision->registry,proxy,0,handle)){_roomCollision->registry=unblocked;return fail("Shotgun source-profile blocker registration failed");}
 const bool through=applyHandgunContact(1,_playerPosition,_playerYaw,_playerBonePose);_roomCollision->registry=unblocked;
 if(through || enemy.health!=before || memcmp(random.words,_campaignRandom.words,sizeof(random.words)))return fail("Shotgun damaged target through wall or consumed blocked-hit RNG");
 if(!applyHandgunContact(1,_playerPosition,_playerYaw,_playerBonePose) || enemy.health || !_progress.campaign.get(2,18))return fail("Shotgun did not defeat the original zombie and retain its identity");
 _knifeInput=KnifeInput();_handgun=HandgunState();_motionIndex=0;_motionFrame=0;updatePose();
 _progress.openingZombie=OpeningZombieMemory();_progress.inventory.slots[gun].ammunition=2;
 if(!_progress.storeItem(gun))return fail("Shotgun could not enter ItemBox");uint box=~0U;for(uint i=0;i<ItemBox::kSlots;++i)if(_progress.itemBox.slots[i].item==6)box=i;
 if(box==~0U || _progress.itemBox.slots[box].ammunition!=2 || !_progress.retrieveItem(box) || _progress.firearmRounds(6)!=2)return fail("ItemBox changed Shotgun ammunition");
 for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==6)gun=i;
 if(!placeRackGun(_progress,gun) || _progress.shotgunRackRounds!=2)return fail("Part-used Shotgun could not be returned to rack");
 const char *prefix="openre-hd-shotgun-combat-verify";auto *saves=_system->getSavefileManager();
 for(const char *name:{"openre-hd-shotgun-combat-verify-a.sav","openre-hd-shotgun-combat-verify-b.sav"}){saves->clearError();saves->removeSavefile(name);}
 if(!saveProgress(prefix))return fail("Shotgun checkpoint could not be saved");_progress.startChris();
 if(!loadProgress(prefix) || _progress.shotgunRackRounds!=2 || !takeRackGun(_progress,6) || _progress.firearmRounds(6)!=2 || !_progress.campaign.get(2,18))return fail("Disk reload lost Shotgun shells or defeated zombie");
 for(const char *name:{"openre-hd-shotgun-combat-verify-a.sav","openre-hd-shotgun-combat-verify-b.sav"}){saves->clearError();saves->removeSavefile(name);}
 if(!_sound->verifyFirearmAudio(_status))return false;
 debug("HD Shotgun combat: PASS: actual rack/trap acquisition, inventory equip, original two-bone weapon/reload and82 player clips, three aim/fire heights, one-shell misses, pause, shell recipe/combine and R reload, original1000 zombie damage/death, wall/behind rejection, untouched handgun counter, two-shell ItemBox/rack and disk persistence, original audio PCM/mixer; isolated combat/reserve fixtures do not grant gameplay objects");return true;
}
} }
