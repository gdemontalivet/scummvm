/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/debug.h"
#include "common/system.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyDogPressure(){
 const auto fail=[&](const char*message){warning("HD dog pressure detail: %s",_status.c_str());_status=message;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);
 _wide=false;_roomMode=true;_customRoom=false;_paused=_focusPaused=_gameMenuOpen=false;_automaticCamera=false;
 uint responseFailures=0,responseCases=0;
 uint cases=0,hits=0,knifeCases=0,safeKnifeCases=0,pauseChecks=0,retreats=0,knifeHits=0;
 for(uint character=0;character<2;++character)for(uint index:{0U,1U})for(uint seed:{0x300U,0x5a17U,0x19U}){
  if(character)_progress.startJill();else _progress.startChris();_progress.supplyDifficulty=1;_campaignRandom.seed(seed);
  const Math::Vector3d arrival(-180.67f,100,-608);if(!loadRoom(3,0,&arrival)||_enemies.actors.size()!=3)return fail("Courtyard combat did not initialize");
  for(uint i=0;i<3;++i)_enemies.actors[i].frozen=i!=index;
  const auto start=_enemies.actors[index].position;bool placed=false;
  for(uint h=0;h<32&&!placed;++h){const float angle=h*float(M_PI)/16;auto point=start+Math::Vector3d(sinf(angle)*180,0,cosf(angle)*180);float y;
   if(!floorHeight(_collisionMesh,point.x(),point.z(),start.y(),40,40,y))continue;point.y()=y;
   if(!roomSegmentClear(_collisionMesh,start+Math::Vector3d(0,50,0),point+Math::Vector3d(0,90,0)))continue;
   _playerPosition=point;_playerYaw=angle+float(M_PI);placed=true;
  }
  if(!placed)return fail("No supported courtyard combat approach");
  _playerDamage=PlayerDamageState();_dogGraze=DogGraze();_knifeInput=KnifeInput();
  const auto initialEnemies=_enemies;const auto initialProgress=_progress;const auto initialRandom=_campaignRandom;const auto initialFeet=_playerPosition;const float initialYaw=_playerYaw;

  // First replay retains original placements. The second is an explicit
  // crowded-pack fixture: only positions/headings change to floor-supported
  // nearby points; all three original HP/models/controllers remain live.
  for(uint pack=0;pack<2;++pack){
   _enemies=initialEnemies;_progress=initialProgress;_campaignRandom=initialRandom;_playerPosition=initialFeet;_playerYaw=initialYaw;
   _playerDamage=PlayerDamageState();_dogGraze=DogGraze();_knife=KnifeState();_knifeInput=KnifeInput();_handgun=HandgunState();_motionIndex=0;_motionFrame=0;memset(_keys,0,sizeof(_keys));
   for(uint n=0;n<3;++n){auto &dog=_enemies.actors[n];dog.frozen=false;
    if(pack){bool supported=false;
     for(uint h=0;h<32 && !supported;++h){const float angle=(h+n*10)*float(M_PI)/16;auto point=_playerPosition+Math::Vector3d(sinf(angle)*160,0,cosf(angle)*160);float y;
      if(!floorHeight(_collisionMesh,point.x(),point.z(),_playerPosition.y(),40,40,y))continue;point.y()=y;
      if(!roomSegmentClear(_collisionMesh,point+Math::Vector3d(0,50,0),_playerPosition+Math::Vector3d(0,90,0)))continue;
      dog.position=point;dog.yaw=angle+float(M_PI);supported=true;
     }
     if(!supported || !poseEnemy(_enemies.models[dog.model],dog,_status))return fail("No supported live pack fixture");
    }
   }
   if(!_progress.equipWeapon(character ? 1:2) || !updatePose())return false;
   uint32 lastInput=0;const auto key=[&](Common::KeyCode code,bool down){Common::Event event;event.type=down ? Common::EVENT_KEYDOWN:Common::EVENT_KEYUP;event.kbd.keycode=code;handleInputEvent(event,lastInput);};
   key(Common::KEYCODE_LCTRL,true); // Real held input: no per-frame re-injection.
   uint firstBite=0,recovered=0,stroke=0,secondBite=0,priorHealth=_progress.health;bool held=true,pauseTested=false;
   for(uint tick=1;tick<=600 && _progress.health && !stroke && !secondBite;++tick){
    updatePlayer(33);
    if(_progress.health<priorHealth){
     if(!firstBite){firstBite=tick;held=_knifeInput.ready;key(Common::KEYCODE_SPACE,true);}else secondBite=tick;
     priorHealth=_progress.health;
    }
    if(firstBite && _playerDamage.reaction<0 && !recovered)recovered=tick;
    if(firstBite && _knife.phase==KnifeState::kSwing && _knife.hitChecked)stroke=tick;
    if(recovered && !pauseTested){const auto response=_dogGraze;const uint hp=_progress.health;
     for(uint mode=0;mode<3;++mode){_focusPaused=mode==0;_gameMenuOpen=mode==1;_inventoryOpen=mode==2;updatePlayer(100);updateEnemies(100);}
     _focusPaused=_gameMenuOpen=_inventoryOpen=false;
     if(_dogGraze.responseMs!=response.responseMs || _dogGraze.recovering!=response.recovering || _progress.health!=hp)return fail("Paused player response window expired");pauseTested=true;
    }
    updateEnemies(33);
   }
   uint alerted=0;for(const auto &dog:_enemies.actors)alerted+=dog.dog.released;
   debug("HD dog response group: char%u variant%u seed%x pack%u alerted%u held%u first%u recovery%u stroke%u repeat%u hp%u",character,index,seed,pack,alerted,held,firstBite,recovered,stroke,secondBite,_progress.health);
   key(Common::KEYCODE_SPACE,false);key(Common::KEYCODE_LCTRL,false);
   if(_knifeInput.ready || _knifeInput.attack)return fail("Released response inputs remained held");
   if(!held || !firstBite || !stroke || secondBite || (pack && alerted!=3))++responseFailures;++responseCases;
  }
  _enemies=initialEnemies;_progress=initialProgress;_campaignRandom=initialRandom;_playerPosition=initialFeet;_playerYaw=initialYaw;
  _playerDamage=PlayerDamageState();_dogGraze=DogGraze();_knife=KnifeState();_knifeInput=KnifeInput();_handgun=HandgunState();_motionIndex=0;_motionFrame=0;if(!updatePose())return false;
  const uint stepsBefore=_sound->dogStepsPlayed(),voicesBefore=_sound->dogVoicesPlayed();
  const uint hp=_progress.health;uint first=0,visits[12]={},sub[8]={};float nearest=1e6f;
  for(uint tick=0;tick<450&&_progress.health;++tick){
   updatePlayer(33);updateEnemies(33);const auto&a=_enemies.actors[index];if(a.controller<12)++visits[a.controller];if(a.controller==5&&a.dog.substate<8)++sub[a.dog.substate];
   nearest=MIN(nearest,(a.position-_playerPosition).length());if(_progress.health<hp&&!first)first=tick+1;
   if(_dogGraze.pending&&pauseChecks==character&&index==0&&seed==0x300){const uint before=_progress.health;const float frame=a.frame;_focusPaused=true;updatePlayer(100);updateEnemies(100);_focusPaused=false;
    if(_progress.health!=before||!_dogGraze.pending||_enemies.actors[index].frame!=frame)return fail("Queued dog contact or animation advanced during focus pause");++pauseChecks;}
  }
  const auto&a=_enemies.actors[index];
  debug("HD dog pressure case: char%u variant%u seed%x hp%u->%u first%u nearest%.3f controller%u/%u motion%u/%.3f visits5/6/7=%u/%u/%u roam1/2/3/4=%u/%u/%u/%u",character,index,seed,hp,_progress.health,first,nearest,a.controller,a.dog.substate,a.motion,a.frame,visits[5],visits[6],visits[7],sub[1],sub[2],sub[3],sub[4]);
  if(!first||first>180||hp-_progress.health<160)return fail("An active dog did not maintain close-range attack pressure");
  if(_sound->dogStepsPlayed()==stepsBefore || _sound->dogVoicesPlayed()==voicesBefore)return fail("Natural dog locomotion/attacks produced no footfalls or voices");
  debug("HD dog motion audio: char%u variant%u seed%x steps%u voices%u",character,index,seed,_sound->dogStepsPlayed()-stepsBefore,_sound->dogVoicesPlayed()-voicesBefore);
  hits+=(hp-_progress.health)/80;++cases;
  _enemies=initialEnemies;_progress=initialProgress;_campaignRandom=initialRandom;_playerPosition=initialFeet;_playerYaw=initialYaw;
  _playerDamage=PlayerDamageState();_dogGraze=DogGraze();_knife=KnifeState();_knifeInput=KnifeInput();_handgun=HandgunState();_motionIndex=0;_motionFrame=0;
  if(!_progress.equipWeapon(character?1:2)||!updatePose())return fail("Cannot prepare the owned knife replay");
  uint swings=0;
  for(uint tick=0;tick<600&&_progress.health&&_enemies.actors[index].health;++tick){
   _knifeInput.ready=_knifeInput.attack=true;_knifeInput.height=1;
   updatePlayer(33);swings+=_knife.actionEntry;updateEnemies(33);
  }
  debug("HD dog pressure knife: char%u variant%u seed%x player%u->%u dog%u->%u swings%u",character,index,seed,hp,_progress.health,initialEnemies.actors[index].health,_enemies.actors[index].health,swings);
  if(_progress.health==hp)++safeKnifeCases;++knifeCases;
  if(seed==0x300){
   // Isolate the real owned knife/swing/contact path against the unchanged
   // source spawn. Holding still must be risky because dogs attack, not
   // because one character's knife is silently rejected by the scene.
   _enemies=initialEnemies;_progress=initialProgress;_campaignRandom=initialRandom;_playerPosition=initialFeet;_playerYaw=initialYaw;
   _playerDamage=PlayerDamageState();_dogGraze=DogGraze();_knife=KnifeState();_knifeInput=KnifeInput();_handgun=HandgunState();_motionIndex=0;_motionFrame=0;
   if(!_progress.equipWeapon(character?1:2))return false;
   bool melee=false;const auto source=_enemies.actors[index].position;
   for(uint h=0;h<32&&!melee;++h){const float angle=h*float(M_PI)/16;auto point=source+Math::Vector3d(sinf(angle)*85,0,cosf(angle)*85);float y;
    if(!floorHeight(_collisionMesh,point.x(),point.z(),source.y(),40,40,y))continue;point.y()=y;
    if(!roomSegmentClear(_collisionMesh,source+Math::Vector3d(0,60,0),point+Math::Vector3d(0,100,0)))continue;
    _playerPosition=point;_playerYaw=angle+float(M_PI);melee=true;
   }
   if(!melee)return fail("No supported on-floor knife contact stance");
   const uint targetHP=_enemies.actors[index].health;
   for(uint tick=0;tick<180&&_enemies.actors[index].health==targetHP;++tick){_knifeInput.ready=_knifeInput.attack=true;_knifeInput.height=1;updatePlayer(33);}
   if(targetHP-_enemies.actors[index].health!=(character?108U:180U))return fail("Owned character knife did not register its real swing against the dog");++knifeHits;
  }
  if(index==1&&seed==0x300){
   _enemies=initialEnemies;_progress=initialProgress;_campaignRandom=initialRandom;_playerDamage=PlayerDamageState();_dogGraze=DogGraze();_knife=KnifeState();_knifeInput=KnifeInput();_handgun=HandgunState();_motionIndex=0;_motionFrame=0;
   bool route=false;const auto enemy=_enemies.actors[index].position;
   for(uint h=0;h<32&&!route;++h){const float angle=h*float(M_PI)/16;const Math::Vector3d direction(sinf(angle),0,cosf(angle));auto from=enemy+direction*200,to=enemy+direction*400;float y,z;
    if(!floorHeight(_collisionMesh,from.x(),from.z(),enemy.y(),40,40,y)||!floorHeight(_collisionMesh,to.x(),to.z(),enemy.y(),40,40,z))continue;from.y()=y;to.y()=z;
    if(!roomSegmentClear(_collisionMesh,from+Math::Vector3d(0,90,0),to+Math::Vector3d(0,90,0)))continue;
    _playerPosition=from;_playerYaw=angle;route=true;
   }
   if(!route||!updatePose())return fail("No supported retreat route for live dog combat");
   const auto from=_playerPosition;_keys[0]=true;_running=true;
   for(uint tick=0;tick<30;++tick){updatePlayer(33);updateEnemies(33);}
   _keys[0]=false;_running=false;
   debug("HD dog pressure retreat: char%u moved%.3f health%u/%u separation%.3f",character,(_playerPosition-from).length(),_progress.health,hp,(_enemies.actors[index].position-_playerPosition).length());
   if(_progress.health!=hp||(_playerPosition-from).length()<80)return fail("Retreating from a real dog did not remain a viable response");++retreats;
  }
 }
 debug("HD dog response: %u actual held-input recovery replays (half crowded-pack fixtures)",responseCases);
 if(responseFailures){debug("HD dog response failures: %u/%u",responseFailures,responseCases);return fail("Courtyard dog bites interrupt the first post-hit knife stroke");}
 if(safeKnifeCases)return fail("Standing still holding the knife remained a damage-free strategy");
 debug("HD dog pressure: PASS %u natural-AI courtyard cases, %u accepted80-HP attacks, %u real held-knife replays, %u owned knife contacts, %u queued-contact pauses and %u live retreats; natural pressure uses no attack-state/frame/HP injection",cases,hits,knifeCases,knifeHits,pauseChecks,retreats);return true;
}
} }
