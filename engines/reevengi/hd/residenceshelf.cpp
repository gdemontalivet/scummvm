/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "residenceshelf.h"
#include "residencebath.h"
#include "residenceentrance.h"
#include "residencebridge.h"
#include "residencebees.h"
#include "residenceaqua.h"
#include "residenceplant.h"
#include "mansionreturn.h"
#include "undergroundcaves.h"
#include "laboratory.h"
#include "heliportending.h"
#include "engine.h"
#include "residencebookcase.h"
#include "lisabodyqueries.h"
#include "playerscript.h"
#include "cinematic.h"
#include "cabinitems.h"
#include "common/config-manager.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
ResidenceShelfOwner::~ResidenceShelfOwner(){_push.interrupt();}
bool ResidenceShelfOwner::eligible(uint32 elapsed)const{
 const auto&e=_e;return elapsed&&!_failed&&!e._customRoom&&e._stage==4&&e._room==6&&e._progress.health&&!e._paused&&!e._focusPaused&&!e._gameMenuOpen&&!e._inventoryOpen&&!e._examineOpen&&!e._filesOpen&&!e._boxOpen&&!e._mapOpen&&e._saveMenuMode==ProbeEngine::kSaveMenuNone&&!e._doorTransition.active();
}
bool ResidenceShelfOwner::start(uint event){
 if(event<101||event>106||event==102||event==103)return false;
 auto&t=_tasks[event-100];if(_queued[event-100]&&!t.removed)return false;
 if(!initializeResidence406Task(event,t,this))return false;
 if(event==105||event==106)return advanceResidence406Task(t,this); //Point callback, not a queued repeating task.
 _queued[event-100]=true;return true;
}
bool ResidenceShelfOwner::publishReport(){
 auto&e=_e;const auto&p=_loading?*_loading:e._progress;auto&area=e._events[9];
 area.enabled=!p.campaign.get(3,484);area.areaType|=0x40;area.number=484;area.work[0]=(211U<<16)|1;area.value=0;
 if(!area.enabled)return true;
 for(const auto&item:e._pickups)if(item.event==9||item.collectedBit==484)return false;
 e._pickups.push_back(_report);e._staticRaster.clear();return true;
}
bool ResidenceShelfOwner::load(const ProgressState&p){
 auto&e=_e;if(e._stage!=4||e._room!=6||e._events.size()!=10||e._doors.size()!=3)return false;
 if(e._events[3].areaType!=3||e._events[3].number!=1||e._events[5].areaType!=3||e._events[5].number!=3||e._events[4].number!=2||e._events[9].type!=4)return false;
 _report.item=211;_report.quantity=1;_report.collectedBit=484;_report.event=9;
 _report.position=Math::Vector3d(21.80000114440918f,88.5f,15.699999809265137f);
 for(const auto&v:e._events[9].polygon)_report.position+=Math::Vector3d(v.getX()*.25f,0,v.getY()*.25f);_report.position.y()+=e._events[9].floor*50.f;
 Common::Array<RoomPickup> items;items.push_back(_report);Common::String text;
 if(!e.loadPickupModels(items)||!e.originalFileText(11,p.campaign,text)||!findMessageById(e._roomMessages,0)||!e._sound||!e._sound->prepareResidenceShelfAudio(p.character,e._status))return false;
 _loading=&p;const bool initialized=initializeResidence406Room(_room,this);_loading=nullptr;if(!initialized)return false;
 //Original4C0E60 is normal Chris;4C1360 is Jill's alternate initializer.
 //The latter's e406_00 scene contains ep01(CapModel101)/Barry ep02.
 if(p.character==1&&!p.campaign.get(0,135)&&p.campaign.get(0,133)&&!p.campaign.get(0,134)){
  CinematicDefinition definition;CinematicState state;
  if(!loadCinematicDefinition(ConfMan.getPath("path"),"e406_00",1,0,definition,e._status)||!beginCinematic(definition,state,e._status))return false;
  _pending100=true;return true;
 }
 if(!p.campaign.get(1,176)){
  if(p.campaign.get(1,184)){_loading=&p;const bool ok=spawn();_loading=nullptr;return ok;}
  Common::File file;ArcIndex archive;ZombiePresentation presentation;
  if(e._enemySpawns.spawns.empty()||!zombiePresentation(32,e._enemySpawns.spawns[0],presentation))return false;
  _preloaded.reset(new EnemyModel());
  if(!file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/em/"+presentation.archive+".arc")))||!archive.load(file,e._status)||!loadEnemyModel(file,archive,presentation.model,*_preloaded,e._status,&presentation.groups))return false;
  _pending102=true;return true;
 }
 if(!p.campaign.get(1,177)){_loading=&p;const bool ok=spawn();_loading=nullptr;if(!ok)return false;e._progress.campaign.set(1,184);}
 return true;
}
bool ResidenceShelfOwner::spawn(){
 auto&e=_e;EnemyScene scene;auto random=e._campaignRandom;
 if(!e.prepareEnemies(4,6,e._enemySpawns,_loading?*_loading:e._progress,scene,random,0))return false;
 if(scene.actors.size()>1||(!scene.actors.empty()&&(scene.actors[0].persistentId!=575||scene.actors[0].model>=scene.models.size()||(scene.models[scene.actors[0].model].name!="em15"&&scene.models[scene.actors[0].model].name!="em55"))))return false;
 if(!e.clearNativeEnemyBodies())return false;e._enemies=scene;e._campaignRandom=random;
 if(!e.bindNativeEnemyBodies())return false;_preloaded.reset();return true;
}
bool ResidenceShelfOwner::encounter(){
 auto&e=_e;
 if(_pending100){
  const uint cut=e._cameraIndex;
  if(!e._sound->residenceShelfMusic(0,false,0,e._status)||!e._sound->residenceShelfSelector(0x5c8e4,0,e._status))return false;
  e._richardPlayed=true;
  if(!e.playCinematicScene("e406_00",ConfMan.getBool("hd_probe_headless"))||e.shouldQuit()||!e.loadBackground(cut))return false;
  if(!e.assignPlayerScript(0,0,0x11,0)||!e.placePlayerScript(Math::Vector3d(-100,0,106.5f),Math::Vector3d(0,14.020000457763672f,0))||!e.releasePlayerScript())return false;
  e._progress.campaign.set(0,135);e._nativeControl.word2C&=~(1U<<15);
  if(!e._sound->cabinEncounterSound(1,0x14,e._status)||!e._sound->residenceShelfMusic(0,true,3000,e._status))return false;
  _pending100=false;return true;
 }
 if(_pending102&&e._cameraIndex==4){
  if(!e._sound->cabinEncounterSound(1,0x14,e._status)||!e._sound->residenceShelfMusic(e._progress.character,false,0,e._status)||!e._sound->residenceShelfSelector(0x5c8e4,1,e._status)||!e._sound->residenceShelfSelector(0x5c8e8,1,e._status)||!spawn())return false;
  e._progress.campaign.set(1,184);_pending102=false;_pending103=true;
 }
 if(_pending103&&e._progress.campaign.get(2,575)){
  if(!e._sound->residenceShelfMusic(e._progress.character,true,3000,e._status))return false;_pending103=false;
 }
 return true;
}
bool ResidenceShelfOwner::call(const Residence406Call&r,Residence406Reply&o){
 auto&e=_e;const auto&p=_loading?*_loading:e._progress;
 ResidenceBookcase *book=nullptr;for(const auto&b:e._residenceBookcases)if(b&&b.get()==r.actor)book=b.get();
 switch(r.operation){
 case kBookDispatch:return r.a>=101&&r.a<=106;
 case kBookPause:o.a=e._nativeControl.word30;o.b=e._nativeControl.word34;return true;
 case kBookFlagRead:o.a=p.campaign.get(r.a,r.b);return true;
 case kBookFlagSet:return !_loading&&e._progress.campaign.set(r.a,r.b);
 case kBookCreate:{if(r.a<0x3a||r.a>0x3b||r.b!=19||e._residenceBookcases[r.a-0x3a])return false;
  Common::SharedPtr<ResidenceBookcase>b(new ResidenceBookcase(e._nativeActorLives,e._nativeActorSerial));if(!b->construct(r.a,r.b,r.p,e._status))return false;e._residenceBookcases[r.a-0x3a]=b;o.actor=b.get();return true;}
 case kBookActorCreate:return book&&book->create(e._file,e._archive,e._status);
 case kBookEuler:return book&&book->setEuler(Math::Vector3d(),e._status);
 case kBookQueryOr:if(!book)return false;book->life().query|=r.a;return true;
 case kBookQueryAnd:if(!book)return false;book->life().query&=r.a;return true;
 case kBookBind:return r.a<2 ? book&&e._residenceBookcases[r.a].get()==book:r.a==4&&r.actor==&_report;
 case kBookFinalize:return book&&book->publishWorld(e._status);
 case kBookLock:if(!book||r.a!=1)return false;book->controller().flags|=1;return true;
 case kBookDoorOwner:o.actor=&e._doors;return true;
 case kBookDoorEnabled:if(r.actor!=&e._doors||r.a!=1||r.b>1)return false;e._doors[1].enabled=r.b;return true;
 case kBookAevEnabled:if(r.a>=e._events.size()||r.b>1)return false;e._events[r.a].enabled=r.b;return true;
 case kBookCollisionBridge:case kBookCollisionBind:{
  const bool bridge=r.operation==kBookCollisionBridge;
  if(!e._roomCollision||r.a!=(bridge?1U:2U)||r.b!=(bridge?0x20U:2U))return false;
  if(!bindRoomAuxiliaryCollision(e._file,e._archive,bridge?"room\\sbc\\st04\\r406\\r4061_ob":"room\\sbc\\st04\\r406\\r4062_pl",r.a,r.b,*e._roomCollision,e._status))return false;
  rebuildRoomPlayerCollision(*e._roomCollision,true,e._collisionMesh);
  return true;}
 case kBookRegisterBridge:if(r.a>=4||(r.b!=105&&r.b!=106)||_pointCallbacks[r.a])return false;_pointCallbacks[r.a]=r.b;return true;
 case kBookRegister:if(r.a!=2||r.b!=104||_actionCallback)return false;_actionCallback=r.b;return true;
 case kBookIdentity:{uint id=0;return r.a==575&&r.b==1&&enemyPersistentId(4,6,0,id)&&id==575;}
 case kBookQueue:return r.a==15&&start(r.b);
 case kBookPickup:if(r.a!=211||r.b!=1||r.c!=484||r.d!=9||r.e||!publishReport())return false;o.actor=p.campaign.get(3,484)?nullptr:&_report;return true;
 case kBookBoundItem:if(r.a>1)return false;o.actor=e._residenceBookcases[r.a].get();return true;
 case kBookContactUpdate:{
  if(!book||e._residenceBookcases[1].get()!=book)return false;const auto&position=book->controller().position;
  int32 band=0;if(!sourceLisaHeightBand(position,band))return false;
  for(const auto&area:e._events)if(area.enabled&&area.areaType==3&&area.number<4&&_pointCallbacks[area.number]&&(!area.height||(band>=area.floor&&band<area.floor+int(area.height)))&&insidePolygon(area.polygon,position.x(),position.z()))if(!start(_pointCallbacks[area.number]))return false;
  return true;}
 case kBookMapUpdate:return e.refreshCurrentRoomMapLayout();
 case kBookWordRead:if(r.a!=0x668)return false;o.a=_word668;return true;
 case kBookWordWrite:if(r.a!=0x668)return false;_word668=r.b;return true;
 case kBookGlobalBit:{if(r.b>=32||r.c>1)return false;auto*w=r.a==0x30?&e._nativeControl.word30:r.a==0x2c?&e._nativeControl.word2C:nullptr;if(!w)return false;if(r.c)*w|=1U<<r.b;else *w&=~(1U<<r.b);return true;}
 case kBookPresentation:return false; //No owner has requested668 presentation bits in this room.
 case kBookMessage:{const auto*m=findMessageById(e._roomMessages,r.a);if(!m||r.a||r.b||!e.showMessage(m->text,true))return false;_message=true;return true;}
 case kBookMessageSettled:o.a=!_message&&e._dialogPages.empty();return true;
 case kBookChoice:o.a=_answer;return true;
 case kBookScenario:if(r.a!=1)return false;_scenario=true;return true;
 case kBookRemove:return r.event==104;
 default:return false;
 }
}
bool ResidenceShelfOwner::beforePlayer(uint32 elapsed){
 _playerPrepared=false;if(!eligible(elapsed)||!_e._dialogPages.empty())return false;
 if(!encounter()){_failed=true;return false;}
 for(uint i=1;i<7;++i)if(_queued[i]&&!_tasks[i].removed)if(!advanceResidence406Task(_tasks[i],this)){_failed=true;return false;}
 if(_scenario){_scenario=false;_e.useDoor(-1,1);return true;}
 if(!_e._dialogPages.empty())return true;
 if(_e._capture.active()||_e._playerDamage.reaction>=0){if(!_push.interrupt())_failed=true;return false;}
 if(!_e.prepareResidenceBookcasePlayer()){_failed=true;return false;}_playerPrepared=true;
 if(_push.active()){_push.update(MIN<uint32>(elapsed,100)*.03f,input());if(_push.failed())_failed=true;}
 return _push.active();
}
bool ResidenceShelfOwner::afterPlayer(uint32 elapsed){
 if(!eligible(elapsed)||!_playerPrepared||!_e._dialogPages.empty())return false;
 bool changed=false;if(!_e.resolveResidenceBookcasePlayer(changed))_failed=true;return changed;
}
bool ResidenceShelfOwner::update(uint32 elapsed){
 if(!eligible(elapsed)||!_e._dialogPages.empty()||_pending100)return false;
 for(const auto&book:_e._residenceBookcases)if(book&&book->ready()){
  book->controller().units=MIN<uint32>(elapsed,100)*.03f;
  if(!book->beginBodyFrame(_e._status)){_failed=true;return false;}
  if(book->life().query&0x20){
   if(!controller(*book)||!book->publishBodyFrameModel(_e._status)||!_e.resolveResidenceBookcaseBodies(*book)){_failed=true;return false;}
   bool scene=false;uint32 hit=0;if(!book->bodyFrameSceneRequired(scene,_e._status)||(scene&&!book->resolveScene(*_e._roomCollision,hit,_e._status))){_failed=true;return false;}
  }
  if(!book->finishBodyFrame(_e._status)){_failed=true;return false;}
 }
 return true;
}
bool ResidenceShelfOwner::interact(){
 if(busy())return true;auto&e=_e;if(!_actionCallback||!e._events[4].enabled||!canReachEvent(e._events[4],e._playerPosition,e._playerYaw))return false;
 if(!start(_actionCallback)){_failed=true;return true;}
 e._events[4].enabled=false;
 if(_actionCallback>=100&&_actionCallback<107&&!advanceResidence406Task(_tasks[_actionCallback-100],this)){_failed=true;return false;}
 return true;
}
bool ResidenceShelfOwner::dialog(bool accept){if(!_message)return false;_answer=accept?0:1;_message=false;return true;}
bool ResidenceShelfOwner::readReport(uint index){
 auto&e=_e;if(index>=e._pickups.size()||e._pickups[index].item!=211)return false;
 const auto&p=e._pickups[index];if(!pickupAvailable(p,e._progress)||!canReachWorldPickup(4,6,e._events[9],e._playerPosition,e._playerYaw))return true;
 auto flags=e._progress.campaign;flags.set(3,484);Common::String text;if(!e.originalFileText(11,flags,text)||!e.openFileDocument(11,text,0))return true;
 e._progress.campaign=flags;e._events[9].enabled=false;return true;
}
bool ResidenceShelfOwner::unsafeSave()const{
 if(busy())return true;const auto&flags=_e._progress.campaign;if(flags.get(1,136)||flags.get(1,156))return false;
 const Math::Vector3d initial[]={Math::Vector3d(89.83300018310547f,0,-244.531005859375f),Math::Vector3d(240.8090057373047f,0,-243.97000122070312f)};
 for(uint i=0;i<2;++i)if(_e._residenceBookcases[i]&&_e._residenceBookcases[i]->controller().position!=initial[i])return true;return false;
}
bool ProbeEngine::residenceShelfBusy()const{return _residenceShelf&&_residenceShelf->busy();}
bool ProbeEngine::residencePushOwnerBusy()const{return residenceShelfBusy()||(_residenceEntrance&&_residenceEntrance->busy())||(_residenceBridge&&_residenceBridge->busy());}
bool ProbeEngine::residenceBeesBusy()const{
 return (_residenceBees&&_residenceBees->busy())||
        (_residenceAqua&&_residenceAqua->busy())||
        (_residencePlant&&_residencePlant->busy())||
        (_mansionReturn&&_mansionReturn->busy())||
        (_undergroundCaves&&_undergroundCaves->busy())||
        (_laboratory&&_laboratory->busy())||
        (_heliportEnding&&_heliportEnding->busy());
}
bool ProbeEngine::campaignOwnersDialogChoice()const{
 return (_residenceShelf&&_residenceShelf->choicePending())||
        (_residenceBath&&_residenceBath->choicePending())||
        (_residenceBridge&&_residenceBridge->choicePending())||
        (_residenceBees&&_residenceBees->choicePending())||
        (_residenceAqua&&_residenceAqua->choicePending())||
        (_residencePlant&&_residencePlant->choicePending())||
        (_mansionReturn&&_mansionReturn->dialogChoice())||
        (_undergroundCaves&&_undergroundCaves->dialogChoice())||
        (_laboratory&&_laboratory->hasPendingDialog())||
        (_heliportEnding&&_heliportEnding->hasPendingDialog());
}
bool ProbeEngine::residenceBeesCaptured()const{return _residenceBees&&_residenceBees->captured();}
bool ProbeEngine::residenceShelfUnsafe()const{return (_residenceShelf&&_residenceShelf->unsafeSave())||(_residenceEntrance&&_residenceEntrance->busy())||(_residenceBridge&&_residenceBridge->busy())||residenceBeesBusy();}
bool ProbeEngine::interactResidenceShelf(){const auto owner=_residenceShelf;return owner&&owner->interact();}
bool ProbeEngine::interactResidenceRooms(){
 if(_residenceBridge&&_residenceBridge->interact())return true;
 if(_residenceBees&&_residenceBees->interact())return true;
 if(_residenceAqua&&_residenceAqua->interact())return true;
 if(_residencePlant&&_residencePlant->interact())return true;
 if(_mansionReturn&&_mansionReturn->interact())return true;
 if(_undergroundCaves&&_undergroundCaves->interact())return true;
 if(_heliportEnding&&_heliportEnding->interact())return true;
 if(_laboratory&&_laboratory->interact())return true;
 return false;
}
bool ProbeEngine::beforeResidenceShelfPlayer(uint32 elapsed){
 const uint prevStage=_stage,prevRoom=_room;
 bool changed=false;
 if(const auto owner=_residenceShelf){
  changed|=owner->beforePlayer(elapsed);
  if(_stage!=prevStage||_room!=prevRoom)return true;
 }
 if(const auto owner=_residenceEntrance)changed|=owner->beforePlayer(elapsed);
 if(const auto owner=_residenceBridge)changed|=owner->beforePlayer(elapsed);
 return changed;
}
bool ProbeEngine::afterResidenceShelfPlayer(uint32 elapsed){
 bool changed=false;
 if(const auto owner=_residenceShelf)changed|=owner->afterPlayer(elapsed);
 if(const auto owner=_residenceEntrance)changed|=owner->afterPlayer(elapsed);
 if(const auto owner=_residenceBridge)changed|=owner->afterPlayer(elapsed);
 return changed;
}
bool ProbeEngine::updateResidenceShelf(uint32 elapsed){
 bool changed=false;
 if(const auto owner=_residenceShelf)changed|=owner->update(elapsed);
 if(const auto owner=_residenceEntrance)changed|=owner->update(elapsed);
 if(const auto owner=_residenceBridge)changed|=owner->update(elapsed);
 if(const auto owner=_residenceBees)changed|=owner->update(elapsed);
 if(const auto owner=_residenceAqua)changed|=owner->update(elapsed);
 if(const auto owner=_residencePlant)changed|=owner->update(elapsed);
 if(const auto owner=_mansionReturn)changed|=owner->update(elapsed);
 if(const auto owner=_undergroundCaves)changed|=owner->update(elapsed);
 if(const auto owner=_laboratory)changed|=owner->update(elapsed);
 if(const auto owner=_heliportEnding)changed|=owner->update(elapsed);
 return changed;
}
bool ProbeEngine::readResidenceReport(uint index){const auto owner=_residenceShelf;return owner&&owner->readReport(index);}
bool ProbeEngine::residenceShelfDialog(bool accept){return _residenceShelf&&_residenceShelf->dialog(accept);}
bool ProbeEngine::residenceRoomsDialog(bool accept){
 if(_residenceBridge&&_residenceBridge->dialog(accept))return true;
 if(_residenceBees&&_residenceBees->dialog(accept))return true;
 if(_residenceAqua&&_residenceAqua->dialog(accept))return true;
 if(_residencePlant&&_residencePlant->dialog(accept))return true;
 if(_mansionReturn&&_mansionReturn->dialog(accept))return true;
 if(_undergroundCaves&&_undergroundCaves->dialog(accept))return true;
 if(_heliportEnding&&_heliportEnding->dialog(accept))return true;
 if(_laboratory&&_laboratory->dialog(accept))return true;
 return false;
}
bool ProbeEngine::useResidenceRoomsItem(uint item){
 if(_residenceBees&&_residenceBees->useItem(item))return true;
 if(_residencePlant&&_residencePlant->useItem(item))return true;
 if(_mansionReturn&&_mansionReturn->useItem(item))return true;
 if(_undergroundCaves&&_undergroundCaves->useItem(item))return true;
 if(_heliportEnding&&_heliportEnding->useItem(item))return true;
 if(_laboratory&&_laboratory->useItem(item))return true;
 return false;
}
bool ProbeEngine::residenceRoomsKey(Common::KeyCode key,bool pressed,bool repeat){
 if(_heliportEnding&&_heliportEnding->handleKey(key,pressed,repeat))return true;
 if(_residenceBees&&_residenceBees->handleKey(key,pressed,repeat))return true;
 if(_residenceAqua&&_residenceAqua->handleKey(key,pressed,repeat))return true;
 if(_residencePlant&&_residencePlant->handleKey(key,pressed,repeat))return true;
 if(_mansionReturn&&_mansionReturn->handleKey(key,pressed,repeat))return true;
 if(_undergroundCaves&&_undergroundCaves->handleKey(key,pressed,repeat))return true;
 if(_laboratory&&_laboratory->handleKey(key,pressed,repeat))return true;
 return false;
}
void ProbeEngine::drawResidenceRooms(Graphics::Surface &surface,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash){
 if(_residenceEntrance)_residenceEntrance->draw(surface,projection,depth,flash);
 if(_residenceBees)_residenceBees->draw(surface,projection,depth,flash);
 if(_residenceAqua)_residenceAqua->draw(surface,projection,depth,flash);
 if(_residencePlant)_residencePlant->draw(surface,projection,depth,flash);
 if(_mansionReturn)_mansionReturn->draw(surface,projection,depth,flash);
 if(_undergroundCaves)_undergroundCaves->draw(surface,projection,depth,flash);
 if(_laboratory)_laboratory->draw(surface,projection,depth,flash);
 if(_heliportEnding)_heliportEnding->draw(surface,projection,depth,flash);
}
void ProbeEngine::drawResidenceOverlay(Graphics::Surface &screen)const{
 if(_residenceBees)_residenceBees->drawOverlay(screen);
 if(_residenceAqua)_residenceAqua->drawOverlay(screen);
 if(_residencePlant)_residencePlant->drawOverlay(screen);
 if(_mansionReturn)_mansionReturn->drawOverlay(screen);
 if(_undergroundCaves)_undergroundCaves->drawOverlay(screen);
 if(_laboratory)_laboratory->drawOverlay(screen);
 if(_heliportEnding)_heliportEnding->drawOverlay(screen);
}
void ProbeEngine::collectResidenceBeeTargets(Common::Array<KnifeTarget> &targets,uint baseActor)const{
 uint offset=baseActor;
 if(_residenceBees){_residenceBees->collectTargets(targets,offset);offset+=_residenceBees->bees().size();}
 if(_residenceAqua){_residenceAqua->collectTargets(targets,offset);offset+=_residenceAqua->targetCount();}
 if(_residencePlant){_residencePlant->collectTargets(targets,offset);offset+=_residencePlant->targetCount();}
 if(_mansionReturn){_mansionReturn->collectTargets(targets,offset);offset+=_mansionReturn->targetCount();}
 if(_undergroundCaves){_undergroundCaves->collectTargets(targets,offset);offset+=_undergroundCaves->targetCount();}
 if(_laboratory){_laboratory->collectTargets(targets,offset);offset+=_laboratory->targetCount();}
 if(_heliportEnding){_heliportEnding->collectTargets(targets,offset);offset+=_heliportEnding->targetCount();}
}
bool ProbeEngine::hitResidenceBeeTarget(uint relativeIndex,uint weaponClass){
 uint idx=relativeIndex;
 if(_residenceBees){const uint n=_residenceBees->bees().size();if(idx<n)return _residenceBees->hitTarget(idx,weaponClass);idx-=n;}
 if(_residenceAqua){const uint n=_residenceAqua->targetCount();if(idx<n)return _residenceAqua->hitTarget(idx,weaponClass);idx-=n;}
 if(_residencePlant){const uint n=_residencePlant->targetCount();if(idx<n)return _residencePlant->hitTarget(idx,weaponClass);idx-=n;}
 if(_mansionReturn){const uint n=_mansionReturn->targetCount();if(idx<n)return _mansionReturn->hitTarget(idx,weaponClass);idx-=n;}
 if(_undergroundCaves){const uint n=_undergroundCaves->targetCount();if(idx<n)return _undergroundCaves->hitTarget(idx,weaponClass);idx-=n;}
 if(_laboratory){const uint n=_laboratory->targetCount();if(idx<n)return _laboratory->hitTarget(idx,weaponClass);idx-=n;}
 if(_heliportEnding){const uint n=_heliportEnding->targetCount();if(idx<n)return _heliportEnding->hitTarget(idx,weaponClass);idx-=n;}
 return false;
}
} }
