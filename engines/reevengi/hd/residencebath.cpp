/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "residencebath.h"
#include "engine.h"
#include "playerscript.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
bool ResidenceBathOwner::start(uint event){
 if(event<100||event>104)return false;
 if(_queued[event-100]&&!_tasks[event-100].removed)return false;
 if(!initializeResidence402Task(event,_tasks[event-100],this))return false;
 _queued[event-100]=true;return true;
}
bool ResidenceBathOwner::load(const ProgressState &progress){
 auto&e=_e;
 if(e._stage!=4||e._room!=2||e._events.size()!=4||e._doors.size()!=1||e._cameras.size()!=2)return false;
 const auto &area=e._events[0];
 if(area.type!=4||area.number||area.areaType!=17||area.polygon.size()!=4||e._events[1].type||e._events[1].number!=1||e._events[1].areaType!=17)return false;
 const auto *definition=e._itemRules.get(110);
 if(!definition||definition->name!=343||definition->description!=344||definition->flags!=1||definition->examineType!=1)return false;
 _key.item=110;_key.quantity=1;_key.collectedBit=340;_key.event=0;_key.sourceFlags=0x18;
 _key.position=Math::Vector3d(0,area.floor+24.5f,-20.700000762939453f);_key.yaw=-1.3089969158172607f;
 for(const auto&p:area.polygon)_key.position+=Math::Vector3d(p.getX()*.25f,0,p.getY()*.25f);
 Common::Array<RoomPickup> models;models.push_back(_key);
 if(!e.loadPickupModels(models)||!e._sound||!e._sound->prepareResidenceBathAudio(e._status))return false;
 for(uint index:{0U,1U})if(!findMessageById(e._roomMessages,index))return false;
 // Both real cuts were loaded by the ordinary room prefetch. The camera
 // manager's scroll baseline is the SCR OffsetY, not the CCI camera eye Y.
 _cameraPosition=Math::Vector3d(0,e._cutScreen.offsetY,0);
 _loading=&progress;const bool ready=initializeResidence402Room(_room,this);_loading=nullptr;
 if(!ready)return false;
 if(progress.character==1&&!progress.campaign.get(1,178)&&!start(102))return false;
 return true;
}
bool ResidenceBathOwner::publishKey(){
 auto&e=_e;if((_loading?*_loading:e._progress).campaign.get(3,340))return true;
 for(const auto&p:e._pickups)if(p.item==110||p.collectedBit==340)return false;
 e._pickups.push_back(_key);e._events[0].enabled=true;e._staticRaster.clear();return true;
}
bool ResidenceBathOwner::spawn(uint pattern){
 auto&e=_e;const auto &progress=_loading?*_loading:e._progress;EnemyScene scene;auto random=e._campaignRandom;
 if(!e.prepareEnemies(4,2,e._enemySpawns,progress,scene,random,pattern))return false;
 if(scene.actors.size()>1)return false;
 _dormant=false;
 if(!scene.actors.empty()){
  auto &actor=scene.actors[0];if(actor.persistentId!=530||actor.model>=scene.models.size()||scene.models[actor.model].name!="em11")return false;
  _dormant=e._enemySpawns.spawns[actor.source].setting==9 && !progress.campaign.get(2,530);
 }
 e._enemies=scene;e._campaignRandom=random;return true;
}
bool ResidenceBathOwner::wake(){
 auto&e=_e;
 if(!_dormant)return true;
 for(auto &actor:e._enemies.actors)if(actor.persistentId==530){
  if(!(actor.activationFlags&0x100))return true;
  if(actor.hitInvulnerability!=0)return true; //5EFCD0's equality-to-zero SSE branch.
  if(actor.model>=e._enemies.models.size()||actor.source>=e._enemySpawns.spawns.size())return false;
  auto next=actor;auto random=e._campaignRandom;const auto &model=e._enemies.models[actor.model];
  // Source5EFAA0 restores the ordinary body through the same original
  // health/RNG setup used at construction, then5EF930 clears dormancy.
  next.turnRate=6.2831854820251465f/(270+random.nextByte());next.behavior=random.nextByte();
  if(!initializeCrimsonHealth(e._enemySpawns.spawns[next.source].hpSetting,random,next,e._progress.supplyDifficulty))return false;
  random.nextByte();
  next.frozen=false;next.activationFlags&=~(0x100U|0x2000U);next.controller=8;next.motion=10;next.frame=0;next.combatPhase=0;
  next.recoiling=next.waking=next.actionInitialized=next.pursuitInitialized=false;next.hitInvulnerability=next.downTimer=0;
  next.ordinaryBlend=next.swayClock=next.attackCooldown=next.visibilityGrace=0;next.scale=1.05f;next.secondaryWeight=next.tertiaryWeight=0;next.downOrientation=1;
  if(next.motion>=model.motions.size()||!model.motions[next.motion].frames||!poseEnemy(model,next,e._status))return false;
  for(auto&r:e._progress.corpses.records)if(r.id==530)r.flags&=~0x2000U;
  actor=next;e._campaignRandom=random;_dormant=false;
  debug("HD Residence bath: source100 released actor530 through ordinary get-up10; actual HP%u",actor.health);return true;
 }
 return true;
}
bool ResidenceBathOwner::call(const Residence402Call&r,Residence402Reply&o){
 auto&e=_e;const auto &progress=_loading?*_loading:e._progress;
 switch(r.operation){
 case kBathSharedDispatch:return r.a>=100&&r.a<=104;
 case kBathPauseWords:o.a=e._nativeControl.word30;o.b=e._nativeControl.word34;return true;
 case kBathCampaignRead:o.a=progress.campaign.get(r.a,r.b);return true;
 case kBathCampaignSet:return !_loading&&e._progress.campaign.set(r.a,r.b);
 case kBathRoomWordRead:if(r.a>1)return false;o.a=_word[r.a];return true;
 case kBathRoomWordWrite:if(r.a>1)return false;_word[r.a]=r.b;return true;
 case kBathIdentity:return r.a==530&&r.b==1;
 case kBathCameraMode:if(r.a>1)return false;_mode=r.a;return true;
 case kBathCurrentCut:o.a=e._cameraIndex;return true;
 case kBathAevEnabled:if(r.a>=e._events.size()||r.b>1)return false;e._events[r.a].enabled=r.b;return true;
 case kBathRegister:if(r.a!=1||r.b!=101)return false;_callback=r.b;return true;
 case kBathSpawn:{
  const bool initial=r.a==1&&!r.b&&!r.c&&!r.d,returned=r.a==3&&r.b==2&&r.c==2&&!r.d;
  if(!initial&&!returned)return false;const uint pattern=(progress.supplyDifficulty==0||progress.supplyDifficulty==3)?r.a:progress.supplyDifficulty==2?r.c:r.b;
  if(!spawn(pattern))return false;o.actor=e._enemies.actors.empty()?nullptr:&e._enemies.actors[0];return true;
 }
 case kBathBindEnemy:return r.a==1&&!e._enemies.actors.empty()&&r.actor==&e._enemies.actors[0];
 case kBathPickup:if(r.a!=110||r.b!=1||r.c!=340||r.d||r.e!=0x18||!publishKey())return false;o.actor=&_key;return true;
 case kBathBindItem:return !r.a&&r.actor==&_key;
 case kBathQueue:case kBathStartTask:
  if(r.a!=15)return false;
  if(r.b==64){_pending64=true;return true;} //Retain the original unhandled dispatch64 request; do not manufacture completion/music.
  return start(r.b);
 case kBathRemove:return r.sourceEvent>=100&&r.sourceEvent<=104;
 case kBathRandom:o.a=e._campaignRandom.next();return true;
 case kBathEnemy:if(r.a!=1)return false;for(auto&a:e._enemies.actors)if(a.persistentId==530){o.actor=&a;break;}return true;
 case kBathEnemyBits:for(auto&a:e._enemies.actors)if(r.actor==&a&&r.a==0x1444){a.activationFlags|=r.b;return true;}return false;
 case kBathContextSet:if(r.a>=32)return false;_context|=1U<<r.a;return true;
 case kBathContextClear:if(r.a>=32)return false;_context&=~(1U<<r.a);return true;
 case kBathContextTest:if(r.a>=32)return false;o.a=(_context&(1U<<r.a))!=0;return true;
 case kBathGlobalBit:{if(r.b>=32||r.c>1)return false;auto*word=r.a==0x30?&e._nativeControl.word30:r.a==0x2c?&e._nativeControl.word2C:nullptr;if(!word)return false;if(r.c)*word|=1U<<r.b;else *word&=~(1U<<r.b);return true;}
 case kBathPresentation:return false; //No source668 presentation bits are admitted by this room owner.
 case kBathMessage:{
  const auto*m=findMessageById(e._roomMessages,r.a);if(!m||r.b||!e.showMessage(m->text,r.a==0))return false;
  _message=true;_question=r.a==0;return true;
 }
 case kBathMessageSettled:o.a=!_message&&e._dialogPages.empty();return true;
 case kBathChoice:o.a=_answer;return true;
 case kBathSelectCamera:if(r.b||r.c||r.a>=2||!e.loadBackground(r.a))return false;_cameraPosition=Math::Vector3d(0,e._cutScreen.offsetY,0);return true;
 case kBathCameraNotify:if(r.a>1)return false;_cameraNotifications+=r.a;return true;
 case kBathCameraSettled:o.a=e._background.getPixels()!=nullptr&&e._cameraIndex<2;return true;
 case kBathPlayer:o.actor=&e;return true;
 case kBathPlayerResume:{
  if(r.actor!=&e||r.a!=10)return false;
  const uint idle=playerLocomotionMotion(e._progress.health,e._progress.maxHealth,e._progress.poisonFlags,0,false);
  if(!e.assignPlayerScript(idle,0,0x11,10))return false;
  auto&f=e._playerScript->fields;f.primary1430=1;f.action1434=0;f.phase1438=1;f.parameter143C=0;f.queryFF4=(f.queryFF4|12)&~0x40U;e._nativePlayer.life.query=f.queryFF4;_playerResumed=true;return true;
 }
 case kBathSound:return e._sound&&e._sound->cabinEncounterSound(r.a,r.b,e._status);
 case kBathCameraPosition:o.p=_cameraPosition;return true;
 case kBathCameraPositionWrite:if(r.x!=2.9000000953674316f)return false;_cameraPosition=r.p;return true;
 case kBathFade:if(r.x!=20||r.a>1)return false;_fadeFrom=_fade;_fadeTo=r.a?1:0;_fadeClock=0;return true;
 case kBathMusic:return r.a==0x5c71c;
 case kBathSoundWord:return (r.a==0x5c8d4||r.a==0x5c8d0)&&r.b==1;
 default:return false;
 }
}
bool ResidenceBathOwner::interact(){
 auto&e=_e;
 if(busy())return true;
 if(!_callback||e._progress.campaign.get(1,166)||!e._events[1].enabled||!canReachEvent(e._events[1],e._playerPosition,e._playerYaw))return false;
 // The native current-model bridge binds at zero blend before the
 // source's later Resume10 transition. It retains the existing player,
 // motion and position; no second player/model clock is constructed.
 if(!e.assignPlayerScript(e._motionIndex,uint(e._motionFrame),0x11,0))return false;
 _playerResumed=false;
 if(!start(_callback)){e.releasePlayerScript();return false;}e._events[1].enabled=false;
 memset(e._keys,0,sizeof(e._keys));e._knifeInput=KnifeInput();e._running=false;return true;
}
bool ResidenceBathOwner::dialog(bool accept){
 if(!_message)return false;if(_question)_answer=accept?0:1;
 _message=_question=false;return true;
}
bool ResidenceBathOwner::update(uint32 elapsed){
 auto&e=_e;if(_failed||!elapsed||!e._progress.health||e._paused||e._focusPaused||e._gameMenuOpen||e._inventoryOpen||e._boxOpen||e._examineOpen||e._filesOpen||e._mapOpen||e._saveMenuMode!=ProbeEngine::kSaveMenuNone||e._doorTransition.active())return false;
 const float units=MIN<uint32>(elapsed,100)*.03f;
 const bool fading=_fadeClock<20;
 if(fading){_fadeClock=MIN(20.f,_fadeClock+units);_fade=_fadeFrom+(_fadeTo-_fadeFrom)*(_fadeClock/20);}
 // Source message waits stop the room task and player, while the independent
 // submitted screen fade continues revealing the message's backdrop.
 if(!e._dialogPages.empty())return fading;
 const bool wasBusy=busy();
 for(uint i=0;i<5;++i)if(_queued[i]&&!_tasks[i].removed){
  if(!advanceResidence402Task(_tasks[i],units,this)){_failed=true;warning("HD Residence bath: source task%u refused: %s",100+i,e._status.c_str());return false;}
 }
 if(e._playerScript&&busy()&&_playerResumed&&e._dialogPages.empty()&&!e.advancePlayerScript(elapsed))return false;
 if(wasBusy&&!busy()){
  if(e._playerScript&&!e.releasePlayerScript())return false;e.publishNativePlayerClass(1,0,0,1);
  debug("HD Residence bath: source101 returned; drain166=%u, pickup340=%u",e._progress.campaign.get(1,166),e._progress.campaign.get(3,340));
 }
 if(!wake()){_failed=true;warning("HD Residence bath: corpse handoff refused: %s",e._status.c_str());return false;}
 return wasBusy||busy()||fading;
}
bool ProbeEngine::residenceBathBusy()const{return _residenceBath&&_residenceBath->busy();}
bool ProbeEngine::interactResidenceBath(){return _residenceBath&&_residenceBath->interact();}
bool ProbeEngine::updateResidenceBath(uint32 elapsed){return _residenceBath&&_residenceBath->update(elapsed);}
} }
