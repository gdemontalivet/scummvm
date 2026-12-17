/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/opening.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/system.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyReturnCombat(){
 const ProgressState saved=_progress;const CampaignRandom random=_campaignRandom;const uint stage=_stage,room=_room,cut=_cameraIndex;const Math::Vector3d feet=_playerPosition;const float yaw=_playerYaw;
 const auto fail=[&](const char *text)->bool{warning("HD return combat detail: %s",_status.c_str());_status=text;return false;};
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, screenHeight(_wide),&format);
 _progress.startChris();_progress.campaign.set(1,3);_progress.campaign.set(0,3);if(!_progress.collectPickup(3,15,18) || !_progress.equipWeapon(3))return false;
 const Math::Vector3d arrival(-406.190002f,400.240112f,244.433f);if(!loadRoom(1,3,&arrival,0,0) || _enemies.actors.size()!=1)return fail("Original returned-zombie checkpoint unavailable");
 const EnemyScene scene=_enemies;const EnemyModel &model=scene.models[0];
 // Critical death must settle from every installed single-play close-hit
 // reaction, not just the looping walk used by the older headshot replay.
 uint delayedDeaths=0;
 for(uint motion:{14U,15U,83U,84U})for(bool shotgun:{false,true}){
  if(motion>=model.motions.size() || model.motions[motion].frames<2)return fail("Installed interruptible reaction is missing");
  bool delayed=false;
  for(uint seed=1;seed<64 && !delayed;++seed){
   EnemyActor actor=scene.actors[0];actor.health=actor.maxHealth=2600;actor.controller=1;actor.motion=motion;actor.frame=model.motions[motion].frames-2;actor.recoiling=true;
   CampaignRandom rng;rng.seed(seed);uint cursor=0;
   if(!(shotgun ? applyOpeningZombieShotgun(actor,model,200,rng,2500,true,true,cursor,0) : applyOpeningZombieHandgun(actor,model,200,rng,true,2500,true)))return fail("Installed interrupted critical was refused");
   if(!actor.headFallPending)continue;delayed=true;++delayedDeaths;
   debug("HD interrupted critical source: motion%u loop%d frames%u",motion,model.motions[motion].loopFrame,model.motions[motion].frames);
   for(uint tick=0;tick<200 && actor.combatPhase!=3;++tick){Math::Vector3d delta;
    if(!advanceOpeningZombie(actor,model,actor.position,actor.position,true,true,100,rng,delta) || !poseEnemy(model,actor,_status))return fail("Interrupted critical froze before reaching the corpse pose");
   }
   if(actor.combatPhase!=3 || actor.headFallPending || actor.secondaryWeight)return fail("Interrupted critical never settled into an unblended corpse");
   float pelvis=1000;for(uint b=0;b<model.bones.size();++b)if(model.bones[b].animationId==1)pelvis=actor.bonePose[b].getPosition().y();
   if(pelvis>80)return fail("Interrupted critical ended with the corpse standing upright");
  }
  if(!delayed)return fail("Installed critical sweep did not exercise the delayed death path");
 }
 debug("HD interrupted critical deaths: PASS %u installed handgun/Shotgun reactions, advancing timers and grounded corpse poses",delayedDeaths);
 uint attempts=0;
 for(uint controller:{11U,15U})for(uint parameter=controller==11 ? 10 : 0;parameter<=(controller==11 ? 16U : 5U);++parameter){
  EnemyActor actor=scene.actors[0];actor.controller=controller;actor.requestedParameter=parameter;actor.actionInitialized=false;actor.secondaryWeight=0;CampaignRandom rng;bool returned=false;
  for(uint i=0;i<150;++i){Math::Vector3d delta;const float prior=actor.frame;const uint oldMotion=actor.motion;
   if(!advanceOpeningZombie(actor,model,actor.position+Math::Vector3d(0,0,10000),actor.position+Math::Vector3d(0,0,10000),true,true,100,rng,delta)){
    warning("HD return action rejected: model%s controller%u parameter%u motion%u frame%.3f frames%u signals%u initialized%u",model.name.c_str(),controller,parameter,actor.motion,actor.frame,model.motions[actor.motion].frames,model.signals[actor.motion].size(),actor.actionInitialized);return fail("A real returned-zombie attack freezes instead of advancing");}
   if(actor.controller==1){returned=true;break;}
   if(actor.frame==prior && actor.motion==oldMotion)return fail("Returned-zombie action holds an unchanged pose");
  }
  if(!returned)return fail("Returned-zombie action never recovers to pursuit");++attempts;
 }
 debug("HD returned action sweep: PASS %u installed em15 swipe/grab variants",attempts);
 // Captures and inventory clear weapon readiness. The next attack press
 // must never fall through to the resource viewer's debug pause command.
 _knifeInput=KnifeInput();_paused=false;Common::Event attack;attack.type=Common::EVENT_KEYDOWN;attack.kbd.keycode=Common::KEYCODE_SPACE;uint32 last=_system->getMillis();handleInputEvent(attack,last);
 if(_paused)return fail("Space after cleared weapon readiness pauses the entire live encounter");

 const auto capture=[&](const char *name)->bool{if(!ConfMan.hasKey("hd_transition_capture"))return true;draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());const bool ok=out && Image::writePNG(*out,image);image.free();return ok;};
 // Reproduce the user's fully blended walking -> shot -> fall -> wait ->
 // get-up sequence with installed assets. State-only tests missed the stale
 // secondary gait that kept the rendered body upright during a fall.
 uint staggered=0;
 for(bool front:{false,true})for(uint seed=1;seed<=64;++seed){
  EnemyActor actor=scene.actors[0];actor.health=actor.maxHealth=2600;actor.motion=actor.walkMotion;actor.frame=0;
  actor.controller=1;actor.secondaryMotion=actor.walkMotion+100;actor.secondaryWeight=255;actor.ordinaryBlend=255;
  CampaignRandom rng;rng.seed(seed);
  if(!applyOpeningZombieHandgun(actor,model,150,rng,false,40000,false,front) || !poseEnemy(model,actor,_status))return fail("Installed recoil entry rejected");
  if(!actor.recoiling)continue;++staggered;
  if(actor.secondaryWeight)return fail("Recoil retained the walking blend");
  for(uint tick=0;tick<200 && actor.recoiling;++tick){Math::Vector3d delta;
   if(!advanceOpeningZombie(actor,model,actor.position+Math::Vector3d(0,0,1000),actor.position+Math::Vector3d(0,0,1000),true,true,100,rng,delta) || !poseEnemy(model,actor,_status))return fail("Installed stagger froze");
  }
  if(actor.recoiling || actor.controller!=1)return fail("Installed stagger did not recover");
 }
 if(!staggered)return fail("Installed firearm sweep never selected a stagger");
 for(uint orientation=0;orientation<2;++orientation){
  EnemyActor actor=scene.actors[0];actor.health=actor.maxHealth=1400;actor.motion=actor.walkMotion;actor.frame=0;actor.controller=1;
  actor.secondaryMotion=actor.walkMotion+100;actor.secondaryWeight=255;actor.ordinaryBlend=255;
  if(!poseEnemy(model,actor,_status))return false;
  float standing=0;for(uint b=0;b<model.bones.size();++b)if(model.bones[b].animationId==1){Math::Vector3d p;actor.bonePose[b].transform(&p,true);standing=p.y();}
  CampaignRandom rng;actor.health=200;
  if(!applyOpeningZombieHandgun(actor,model,150,rng) || actor.secondaryWeight)return fail("Lethal walking hit retained standing animation");
  // Exercise both authored fall orientations independent of the RNG choice.
  actor.health=1000;actor.motion=orientation ? 19 : 82;actor.downOrientation=orientation;
  Math::Vector3d delta;
  for(uint tick=0;tick<200 && actor.combatPhase==1;++tick){
   if(!advanceOpeningZombie(actor,model,actor.position,actor.position,true,true,100,rng,delta) || !poseEnemy(model,actor,_status))return fail("Installed fall froze");
  }
  float lying=standing;for(uint b=0;b<model.bones.size();++b)if(model.bones[b].animationId==1){Math::Vector3d p;actor.bonePose[b].transform(&p,true);lying=p.y();}
  if(actor.combatPhase!=2 || actor.secondaryWeight || !(lying<standing*0.65f)){debug("HD fall pose: standing%.2f lying%.2f motion%u",standing,lying,actor.motion);return fail("Fall's final rendered pelvis remains standing");}
  const float frame=actor.frame;
  if(!advanceOpeningZombie(actor,model,actor.position,actor.position,true,true,100,rng,delta) || actor.frame!=frame)return fail("Fallen body did not hold its grounded pose");
  if(!applyOpeningZombieHandgun(actor,model,20,rng) || actor.motion!=(orientation ? 10U : 9U) || actor.frame!=0)return fail("Downed hit did not start the matching get-up");
  for(uint tick=0;tick<200 && actor.controller==8;++tick)
   if(!advanceOpeningZombie(actor,model,actor.position,actor.position,true,true,100,rng,delta) || !poseEnemy(model,actor,_status))return fail("Installed get-up froze");
  if(actor.controller!=1 || actor.secondaryWeight)return fail("Get-up did not return to an unblended pursuit entry");
 }
 debug("HD zombie reactions: PASS %u installed close-range staggers, both unblended grounded falls/held poses/downed hits/get-up orientations",staggered);
 // Find a real, supported firing stance. Enemy AI stays live throughout this
 // fight, unlike the older damage-isolation replay.
 EnemyActor &enemy=_enemies.actors[0];bool stance=false;
 for(uint i=0;i<16;++i){const float angle=i*float(M_PI/8);Math::Vector3d point=enemy.position-Math::Vector3d(sinf(angle)*250,0,cosf(angle)*250);float ground;
  if(!floorHeight(_collisionMesh,point.x(),point.z(),enemy.position.y(),40,40,ground))continue;point.y()=ground;
  if(!roomSegmentClear(_collisionMesh,point+Math::Vector3d(0,100,0),enemy.position+Math::Vector3d(0,100,0)))continue;
  _playerPosition=point;_playerYaw=angle;stance=true;break;
 }
 if(!stance)return fail("Returned zombie has no supported live firing stance");
 if(enemy.normalPose.size()!=model.mesh.vertices.size())return fail("Animated zombie vertex normals are absent");
 if(!loadBackground(selectCamera(_cameraRegions,_playerPosition,_cameraIndex)) || !updatePose())return false;
 const float bearing=atan2f((enemy.position-_playerPosition).x(),(enemy.position-_playerPosition).z());
 _playerYaw=bearing+0.5f;_handgun=HandgunState();_knifeInput=KnifeInput();_knifeInput.ready=true;memset(_keys,0,sizeof(_keys));
 for(uint tick=0;tick<12;++tick)if(!updatePlayerHandgun(100))return fail("Installed autoaim draw rejected");
 const float aimedBearing=atan2f((enemy.position-_playerPosition).x(),(enemy.position-_playerPosition).z());
 if(_handgun.aimTarget!=0 || fabsf(atan2f(sinf(_playerYaw-aimedBearing),cosf(_playerYaw-aimedBearing)))>0.02f){debug("HD autoaim detail: target%d phase%u manual%u yaw%.4f bearing%.4f height%u player%.2f,%.2f,%.2f enemy%.2f,%.2f,%.2f",_handgun.aimTarget,_handgun.phase,_handgun.manualAim,_playerYaw,aimedBearing,_handgun.height,_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),enemy.position.x(),enemy.position.y(),enemy.position.z());return fail("Ready weapon did not turn toward the visible live zombie");}
 _keys[2]=true;if(!updatePlayerHandgun(100) || !_handgun.manualAim || _handgun.aimTarget!=-1)return fail("Manual turning did not override autoaim");
 _keys[2]=false;if(!updatePlayerHandgun(100) || !_handgun.manualAim)return fail("Autoaim stole control back while aim was held");
 _knifeInput.ready=false;if(!updatePlayerHandgun(100) || _handgun.manualAim)return fail("Releasing aim did not rearm target acquisition");
 _playerYaw=bearing;_handgun=HandgunState();_knifeInput=KnifeInput();if(!updatePose())return false;
 debug("HD firearm autoaim: PASS installed live target, 0.5-radian turn, manual override, release/reacquire reset");
 // Compare actual rendering, not merely a populated normal cache.
 Graphics::Surface flat,smooth;flat.copyFrom(_background);smooth.copyFrom(_background);Common::Array<float> flatDepth=_roomDepth,smoothDepth=_roomDepth;
 const Common::Array<Math::Vector3d> normalPose=enemy.normalPose;enemy.normalPose.clear();drawEnemies(flat,RoomProjection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight),flatDepth,ActorFlash());enemy.normalPose=normalPose;
 drawEnemies(smooth,RoomProjection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight),smoothDepth,ActorFlash());uint changed=0;
 for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)changed+=READ_UINT32(flat.getBasePtr(x,y))!=READ_UINT32(smooth.getBasePtr(x,y));
 if(ConfMan.hasKey("hd_transition_capture")){
  Common::ScopedPtr<Common::WriteStream> before(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("return-zombie-flat.png")).createWriteStream());
  Common::ScopedPtr<Common::WriteStream> after(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("return-zombie-smooth.png")).createWriteStream());
  if(!before || !after || !Image::writePNG(*before,flat) || !Image::writePNG(*after,smooth)){flat.free();smooth.free();return false;}
 }
 flat.free();smooth.free();
 if(changed<100 || !capture("return-zombie-smooth-light.png"))return fail("Original smooth zombie normals did not affect visible pixels");
 _handgun=HandgunState();_playerDamage=PlayerDamageState();_capture=FrontCaptureState();_knifeInput=KnifeInput();
 const uint initial=enemy.health;uint hits=0,shots=0;bool recovered=false;
 const auto key=[&](Common::KeyCode code,bool down){Common::Event event;event.type=down ? Common::EVENT_KEYDOWN : Common::EVENT_KEYUP;event.kbd.keycode=code;handleInputEvent(event,last);};
 for(uint tick=0;tick<1800 && enemy.combatPhase!=3 && _progress.health;++tick){
  if(_capture.playerHeld && _capture.active()){key(Common::KEYCODE_SPACE,true);key(Common::KEYCODE_SPACE,false);}
  else{
   const Math::Vector3d relative=enemy.position-_playerPosition;_playerYaw=atan2f(relative.x(),relative.z());
   key(Common::KEYCODE_LCTRL,true);KnifeTarget target;
   key(Common::KEYCODE_DOWN,enemy.combatPhase==2);
   // Aim down at a fallen body; a level shot can pass over it. Recovery
   // remains vulnerable according to its original authored frame markers.
   if(crimsonKnifeTarget(model,enemy,target)){key(Common::KEYCODE_SPACE,true);}else key(Common::KEYCODE_SPACE,false);
  }
  const uint hp=enemy.health,rounds=_progress.handgunRounds();updatePlayer(100);updateEnemies(100);
  if(_progress.handgunRounds()<rounds && enemy.health==hp)debug("HD return missed shot: controller%u phase%u motion%u frame%.2f inv%.2f distance%.2f relative%.2f,%.2f yaw%.2f",enemy.controller,enemy.combatPhase,enemy.motion,enemy.frame,enemy.hitInvulnerability,(enemy.position-_playerPosition).length(),enemy.position.x()-_playerPosition.x(),enemy.position.z()-_playerPosition.z(),_playerYaw);
  hits+=enemy.health<hp;shots+=_progress.handgunRounds()<rounds;recovered|=enemy.controller==1 && tick>30;
  if(_paused)return fail("Live fight froze through the preview pause binding");
 }
 key(Common::KEYCODE_SPACE,false);key(Common::KEYCODE_DOWN,false);key(Common::KEYCODE_LCTRL,false);
 if(enemy.health || enemy.combatPhase!=3 || !hits || !shots || !_progress.campaign.get(2,18) || !_progress.health){debug("HD return end: playerHP%u enemyHP%u rounds%u shots%u hits%u controller%u phase%u frame%.2f inv%.2f",_progress.health,enemy.health,_progress.handgunRounds(),shots,hits,enemy.controller,enemy.combatPhase,enemy.frame,enemy.hitInvulnerability);capture("return-zombie-failure.png");return fail("Live returning-zombie fight did not finish with actual finite gun damage");}
 if(!capture("return-zombie-live-defeat.png"))return false;
 debug("HD returned live gun fight: PASS %u -> %u HP, %u shots/%u hit updates, %u normal-lit pixels, recovery observed%u; AI/attack/capture/fall remained live",initial,enemy.health,shots,hits,changed,recovered);
 _progress=saved;if(!loadRoom(stage,room,&feet,cut,yaw,&saved))return false;_campaignRandom=random;
 debug("HD return combat: PASS");return true;
}
} }
