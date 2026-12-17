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
bool ProbeEngine::verifyKeeperRoom(){
 const auto original=_progress;const auto random=_campaignRandom;const uint stage=_stage,room=_room,cut=_cameraIndex;const auto position=_playerPosition;const float yaw=_playerYaw;const bool paused=_paused,automatic=_automaticCamera;
 const auto fail=[&](const char *message){warning("HD Keeper room detail: %s; phase%u wait%.2f counter%.2f actors%u frame%.2f",_status.c_str(),_keeper.event.phase,_keeper.event.wait,_keeper.event.counter,_enemies.actors.size(),_keeper.frame);_status=message;warning("HD Keeper room: %s",message);return false;};
 const auto capture=[&](const char *name){draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();bool ok=true;if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());ok=out && Image::writePNG(*out,image);}image.free();return ok;};
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, screenHeight(_wide),&format);
 ProgressState fixture;fixture.startChris();_progress=fixture;_paused=false;_automaticCamera=true;
 const Math::Vector3d arrival(166.260071f,.149521f,-191.17894f);
 if(!loadRoom(1,14,&arrival,0,-float(M_PI/2)) || !_keeper.loaded || _keeper.opened || _keeper.alternate || !_keeper.remapped || _enemies.actors.size()!=1 || _enemies.actors[0].persistentId!=520 || _enemies.actors[0].source!=3 || _enemies.actors[0].health || _enemies.actors[0].motion!=23 || fabsf(_enemies.actors[0].frame-9)>.01f)return fail("Closed Keeper visit did not retain the original source3 floor corpse");
 if(!loadBackground(2) || _cameraIndex!=6 || !capture("keeper-closed.png"))return fail("Closed room camera2->6 or original ido006 rendering failed");
 while(_progress.inventory.add(32)){}const Inventory full=_progress.inventory;
 _playerPosition=Math::Vector3d(140,0,200);_playerYaw=0;
 if(!interactKeeperRoom() || !_progress.campaign.get(3,480) || _dialogPages.empty() || memcmp(_progress.inventory.slots,full.slots,sizeof(full.slots)) || _progress.campaign.get(1,141))return fail("Keeper diary was not readable with a full bag independently of closet trigger");
 closeDialog(false);
 if(keeperBusy() || _dialogPages.size() || !showCollectedFile(7,0))return fail("Collected original diary7 could not be reopened");closeDialog(false);
 _playerPosition=Math::Vector3d(-150,0,140);_playerYaw=-float(M_PI/2);
 if(!canReachEvent(_events[13],_playerPosition,_playerYaw) || !interactKeeperRoom() || !updateKeeperRoom(33) || !keeperBusy() || !_progress.campaign.get(1,141))return fail("Chris original manual AEV13 did not start the closet encounter");
 const KeeperEvent hold=_keeper.event;const uint effects=_sound ? _sound->effectsPlayed():0;
 for(uint mode=0;mode<4;++mode){_paused=mode==0;_focusPaused=mode==1;_inventoryOpen=mode==2;const bool changed=updateKeeperRoom(mode==3 ? 0:100);_paused=false;_focusPaused=false;_inventoryOpen=false;
  if(changed || _keeper.event.phase!=hold.phase || _keeper.event.wait!=hold.wait || (_sound && _sound->effectsPlayed()!=effects))return fail("Keeper owner advanced during pause, focus loss, inventory or zero time");}
 if(saveProgress("hd-keeper-verify"))return fail("Transient Keeper camera/actor sequence was saved");
 uint calls=0;bool unlockedBeforeFinish=false;float deformation=0;const auto closed=_keeper.closedPose;
 const bool wall=ConfMan.hasKey("hd_verify_animation_wall_clock") && ConfMan.getBool("hd_verify_animation_wall_clock");
 const uint32 wallBegin=_system->getMillis();uint32 wallLast=wallBegin,peakDraw=0;bool middle=false;
 _gameplayTime=GameplayTime();
 for(;calls<600 && _keeper.event.active;++calls){
  if(wall){const uint32 now=_system->getMillis();updateGameplayFrame(now-wallLast);wallLast=now;
   const uint32 before=_system->getMillis();draw();peakDraw=MAX(peakDraw,_system->getMillis()-before);_system->delayMillis(1);
  }else{updateKeeperRoom(33);updateEnemies(33);}
  if(!keeperBusy() && _keeper.opening)unlockedBeforeFinish=true;for(uint i=0;i<closed.size();++i)deformation=MAX(deformation,(_keeper.closedPose[i]-closed[i]).length());
  if(!middle && _keeper.opening && _keeper.frame>35){middle=true;if(!capture("keeper-opening.png"))return false;}
  if(wall && _system->getMillis()-wallBegin>20000)return fail("Real rendered Keeper animation failed to finish in source time");
 }
 if(wall){const uint32 duration=_system->getMillis()-wallBegin;
  const uint32 minimum=uint32((61+1+_keeper.motions[1].frames-1)*1000.f/30);
  if(duration+200<minimum || duration>minimum+1500+2*peakDraw)return fail("Real rendered Keeper opening missed its original duration");
  debug("HD animation wall clock: Keeper original61/1 waits and %u-frame clip, %ums wall, peak draw%ums, source release/reward PASS",_keeper.motions[1].frames,duration,peakDraw);
 }
 if(calls==600 || !unlockedBeforeFinish || deformation<1 || !_events[7].enabled || _keeper.remapped || _enemies.actors.size()!=2 || !_progress.campaign.get(3,480))return fail("Original closet opening/release/reward cleanup did not complete");
 uint index=0;while(index<_enemies.actors.size() && _enemies.actors[index].persistentId!=519)++index;if(index==_enemies.actors.size())return fail("Closet enemy519 was not appended");
 auto &actor=_enemies.actors[index];if(!actor.health || (actor.controller!=1 && actor.controller!=11 && actor.controller!=15) || _keeper.controlled)return fail("Closet enemy did not hand off to ordinary pursuit");
 if(!capture("keeper-emerged.png"))return false;
 // The source enemy may already have reached an ordinary attack/capture by
 // the time the object finishes. Reset that completed demonstration only for
 // the isolated firearm fixture, preserving its live HP and actual position.
 _capture=FrontCaptureState();_playerDamage=PlayerDamageState();_progress.health=_progress.maxHealth;
 actor.controller=1;actor.motion=actor.walkMotion;actor.frame=0;actor.secondaryWeight=0;actor.pursuitInitialized=false;actor.actionInitialized=false;actor.actionSignals=0;
 if(!poseEnemy(_enemies.models[actor.model],actor,_status))return false;
 // Real firearm input and room collision query, rather than directly reducing HP.
 _progress.inventory=Inventory();_progress.inventory.capacity=6;if(!_progress.inventory.addHandgun(15) || !_progress.inventory.add(17,90,250) || !_progress.equipWeapon(3))return fail("Keeper weapon fixture failed");
 bool stance=false;
 for(uint a=0;a<32;++a){const float angle=a*float(M_PI/16);Math::Vector3d feet=actor.position-Math::Vector3d(sinf(angle)*180,0,cosf(angle)*180);float ground;
  if(!floorHeight(_collisionMesh,feet.x(),feet.z(),actor.position.y(),40,40,ground))continue;feet.y()=ground;auto resolved=feet;moveInRoom(_collisionMesh,resolved,Math::Vector3d());
  if((resolved-feet).length()>2 || !roomSegmentClear(_collisionMesh,feet+Math::Vector3d(0,100,0),actor.position+Math::Vector3d(0,100,0)))continue;
  _playerPosition=feet;_playerYaw=angle;stance=true;break;
 }
 if(!stance)return fail("Emerged Keeper enemy has no supported ordinary firearm stance");
 _handgun=HandgunState();_knifeInput=KnifeInput();_knifeInput.ready=true;_playerDamage=PlayerDamageState();for(uint n=0;n<8;++n)updatePlayer(100);
 const uint hp=actor.health,ammo=_progress.handgunRounds();_knifeInput.attack=true;updatePlayer(100);_knifeInput.attack=false;
 if(actor.health>=hp || _progress.handgunRounds()+1!=ammo)return fail("Actual handgun fire did not damage the Keeper zombie or consume exactly one round");
 bool reacted=actor.recoiling || actor.combatPhase;
 for(uint n=0;n<3500 && actor.combatPhase!=3;++n){
  const auto delta=actor.position-_playerPosition;const float difference=atan2f(sinf(atan2f(delta.x(),delta.z())-_playerYaw),cosf(atan2f(delta.x(),delta.z())-_playerYaw));const bool turn=fabsf(difference)>.08f;
  _keys[2]=turn && difference>0;_keys[3]=turn && difference<0;
  _knifeInput.height=actor.combatPhase==2 ? 2:1;
  _knifeInput.attack=n%6==0 && !turn && actor.health && (actor.combatPhase==0 || actor.combatPhase==2) && !actor.recoiling && actor.hitInvulnerability<1;
  updatePlayer(turn ? MIN<uint32>(100,MAX<uint32>(1,uint(fabsf(difference)/.002f))):100);
  if(actor.combatPhase || actor.recoiling || actor.waking || actor.controller==8 || actor.hitInvulnerability>=1)updateEnemies(100);
  reacted|=actor.recoiling || actor.combatPhase;
 }
 _keys[2]=_keys[3]=false;_knifeInput=KnifeInput();for(uint n=0;n<40;++n)updatePlayer(100);
 if(!reacted || actor.health || actor.combatPhase!=3 || !_progress.campaign.get(2,519))return fail("Actual player weapon sequence did not defeat persistent Keeper zombie519");
 // The earned Old Key is an ordinary bag pickup: a full bag refuses it
 // without spending its collection flag, and freeing a slot then succeeds.
 _playerDamage=PlayerDamageState();_capture=FrontCaptureState();_knife=KnifeState();_handgun=HandgunState();
 while(_progress.inventory.add(32)){} _playerPosition=Math::Vector3d(-150,0,205);_playerYaw=-float(M_PI/2);
 interact();if(_dialogPages.empty())return fail("Open closet Old Key has no actual interaction");closeDialog(true);
 if(_progress.inventory.count(44) || _progress.campaign.get(3,342))return fail("Full bag consumed the Keeper Old Key reward");
 bool removed=false;for(uint n=0;n<_progress.inventory.capacity;++n)if(_progress.inventory.slots[n].item==32){removed=_progress.inventory.remove(n);break;}
 if(!removed)return fail("Keeper reward fixture could not free a slot");
 interact();if(_dialogPages.empty())return fail("Freed slot did not permit Keeper reward interaction");closeDialog(true);
 if(_progress.inventory.count(44)!=1 || !_progress.campaign.get(3,342))return fail("Actual closet interaction did not award the Old Key");
 const char *prefix="hd-keeper-verify";
 if(!saveProgress(prefix) || !loadProgress(prefix) || !_keeper.staticOpen || !_progress.campaign.get(3,480) || !_progress.campaign.get(2,519) || _progress.inventory.count(44)!=1)return fail("Keeper open ido025/diary/defeat did not survive save reload");
 if(!capture("keeper-revisit-open025.png"))return false;
 for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
 // Character alternate route: AEV13 stays disabled; event100's AEV14
 // crossing enables the original automatic AEV4 instead.
 fixture.startJill();_progress=fixture;
 if(!loadRoom(1,14,&arrival,0,-float(M_PI/2)) || !_keeper.alternate || _events[13].enabled || _events[4].enabled)return fail("Jill did not select alternate Keeper initializer");
 _playerPosition=Math::Vector3d(60,0,140);updateKeeperRoom(33);
 if(_keeper.gatePending || !_events[4].enabled || !_events[12].enabled || _keeper.opened)return fail("Jill AEV14 gate did not enable AEV4 independently of diary");
 _playerPosition=Math::Vector3d(0,0,140);if(!updateKeeperRoom(33) || !keeperBusy())return fail("Jill automatic AEV4 did not start event101");
 for(uint n=0;n<600 && _keeper.event.active;++n){updateKeeperRoom(33);updateEnemies(33);}if(_keeper.event.active)return fail("Jill alternate encounter did not finish");
 // Jill's original alternative reward is a defensive Battery Pack and
 // remains collectible in a full bag; it is not Chris's Old Key.
 _playerDamage=PlayerDamageState();_capture=FrontCaptureState();_knife=KnifeState();_handgun=HandgunState();_knifeInput=KnifeInput();_progress.health=_progress.maxHealth;memset(_keys,0,sizeof(_keys));
 while(_progress.inventory.add(32)){}const Inventory jillBag=_progress.inventory;
 _playerPosition=Math::Vector3d(-150,0,205);_playerYaw=-float(M_PI/2);interact();
 if(_dialogPages.empty())return fail("Jill open closet Battery Pack has no interaction");closeDialog(true);
 if(_progress.defensiveBatteries!=1 || !_progress.campaign.get(3,367) || _progress.campaign.get(3,342) || memcmp(jillBag.slots,_progress.inventory.slots,sizeof(jillBag.slots)))return fail("Jill defensive reward did not bypass the full ordinary bag");
 if(!saveProgress(prefix) || !loadProgress(prefix) || _progress.character!=1 || _progress.defensiveBatteries!=1 || !_progress.campaign.get(3,367) || !_keeper.staticOpen)return fail("Jill Battery Pack and open closet did not survive disk reload");
 for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
 if(!loadRoom(stage,room,&position,cut,yaw,&original))return false;_progress=original;_campaignRandom=random;_paused=paused;_automaticCamera=automatic;
 debug("HD Keeper room: PASS: original closed source3/em12 corpse23 frame9; full-bag FileMes7/col480; Chris AEV13 and Jill AEV14->4; modal/focus/zero-time ownership, transient save refusal; source61/1/70/10 clocks, original ido006 motion1 deformation%.3f; real handgun damage/reaction/animated defeat519, full-bag Old Key refusal/free-slot collection, full-bag Jill defensive Battery Pack and both saved rewards/open ido025; native ordinary pursuit/lighting and source5/4 camera adapter remain bounded",deformation);
 return true;
}
} }
