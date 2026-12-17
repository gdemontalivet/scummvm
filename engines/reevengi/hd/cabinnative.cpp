/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cabinnative.h"
#include "engines/reevengi/hd/playerscript.h"
#include <cmath>
namespace Reevengi { namespace HD {
bool CabinNativeOwner::valid()const{return _engine._cabinNative.get()==this&&_engine._roomMode&&!_engine._customRoom&&_engine._stage==3&&_engine._room==0x14;}
bool CabinNativeOwner::refuse(CabinR314Operation op){_engine._status=Common::String::format("Cabin operation%u has no current native owner",uint(op));return false;}
bool CabinNativeOwner::encounterReady()const{
 // Deliberately explicit until the source Lisa/children/chain, source room
 // audio and full6A4C40 reset have concrete live owners. Do not enable an
 // encounter by accepting their requests as silent/no-op successes.
 return false;
}
bool CabinNativeOwner::begin(){
 if(!valid()||!encounterReady())return false;
 if(!initializeCabinR314Room(0x314,_roomState,this))return false;
 _automatic=true;return true;
}
bool CabinNativeOwner::controlsLocked()const{return valid()&&((_engine._nativeControl.word30&(1U<<8))||(_engine._nativeControl.word2C&(1U<<17)));}
bool CabinNativeOwner::unsafe()const{
 if(!valid())return false;
 if(_engine._nativeControl.word2C||_engine._nativeControl.word30||_cameraNotification)return true;
 for(const auto&t:_tasks)if(!t.removed&&t.callback!=101&&t.callback!=106&&t.callback!=107)return true;
 for(const auto&t:_queued)if(t.callback!=101&&t.callback!=106&&t.callback!=107)return true;
 return false;
}
bool CabinNativeOwner::hasTask(uint event)const{
 for(const auto&t:_tasks)if(t.event==event&&!t.removed)return true;
 for(const auto&t:_queued)if(t.event==event)return true;
 return false;
}
bool CabinNativeOwner::queue(uint event){
 if(!valid())return false;CabinR314Task task;
 if(!initializeCabinR314Task(event,task))return false;
 if(event==100&&(!encounterReady()||hasTask(100)))return refuse(kCabinEnemySpawn);
 _queued.push_back(task);return true;
}
bool CabinNativeOwner::encounterAreaEntered()const{
 return valid()&&_callbacks[1]==100&&_engine._events.size()>5&&
  !_engine._progress.campaign.get(1,45)&&insideAutomaticEvent(_engine._events[5],_engine._playerPosition);
}
bool CabinNativeOwner::advance(uint32 elapsed){
 auto&e=_engine;
 if(!valid()||!elapsed||e._paused||e._focusPaused||e._gameMenuOpen||e._inventoryOpen||e._boxOpen||e._examineOpen||e._filesOpen||e._mapOpen||!e._dialogPages.empty()||e._saveMenuMode!=ProbeEngine::kSaveMenuNone)return false;
 if(!synchronizeWorldActors())return false;
 // Incomplete admission cannot alter locks, camera or story state.
 if(_automatic&&encounterAreaEntered()&&!encounterReady())return false;
 if(_automatic&&encounterAreaEntered()&&!hasTask(100)&&!queue(100))return false;
 for(const auto&t:_queued)_tasks.push_back(t);_queued.clear();
 bool changed=false;
 const uint count=_tasks.size();
 for(uint i=0;i<count;++i){
  _executing=i;const auto before=_tasks[i];
  if(!advanceCabinR314Task(_tasks[i],MIN<uint32>(elapsed,100)*.03f,this)){_executing=~0U;return false;}
  changed|=_tasks[i].phase!=before.phase||_tasks[i].removed!=before.removed||_tasks[i].remaining!=before.remaining;
 }
 _executing=~0U;
 for(uint i=_tasks.size();i>0;--i)if(_tasks[i-1].removed)_tasks.remove_at(i-1);
 return changed;
}
bool CabinNativeOwner::call(const CabinR314Call&r,CabinR314Reply&o){
 if(!valid())return false;auto&e=_engine;
 const bool player=r.actor==static_cast<void*>(&e);
 switch(r.operation){
 case kCabinPauseWords:o.a=_engine._nativeControl.word30;o.b=_engine._nativeControl.word34;if(e._paused||e._focusPaused||e._gameMenuOpen||e._inventoryOpen||e._boxOpen||e._examineOpen||e._filesOpen||e._mapOpen||!e._dialogPages.empty()||e._saveMenuMode!=ProbeEngine::kSaveMenuNone)o.a|=0x20;return true;
 case kCabinCharacter:o.a=e._playerCharacter;return true;
 case kCabinCampaignRead:if(r.b>=CampaignFlags::capacity(r.a))return false;o.a=e._progress.campaign.get(r.a,r.b);return true;
 case kCabinCampaignWrite:if(r.b>=CampaignFlags::capacity(r.a)||r.c>1)return false;return e._progress.campaign.set(r.a,r.b,r.c!=0);
 case kCabinRandomWord:o.a=e._campaignRandom.next();return true;
 case kCabinQueueTask:if(r.a!=15||r.c||r.d)return false;return queue(r.b);
 case kCabinRegisterCallback:if(r.a>=4||r.c||r.d||!((r.a==1&&r.b==100)||(r.a==3&&r.b==108)))return false;_callbacks[r.a]=r.b;return true;
 case kCabinAevEnabled:if(r.a>=e._events.size()||r.b>1)return false;e._events[r.a].enabled=r.b;return true;
 case kCabinAdrEnabled:if(r.a>=e._doors.size()||r.b>1)return false;e._doors[r.a].enabled=r.b;return true;
 case kCabinAevNumber:if(r.a>=e._events.size()||r.b>0xffff)return false;e._events[r.a].number=r.b;return true;
 case kCabinAevType:if(r.a>=e._events.size()||r.b>0xff)return false;e._events[r.a].type=r.b;return true;
 case kCabinCameraRegionEnabled:if(r.a>=e._cameraRegions.size()||r.b>1)return false;e._cameraRegions[r.a].enabled=r.b;return true;
 case kCabinPlayer:o.actor=&e;return true;
 case kCabinGlobalBit:{if(r.c>1)return false;if(!((r.a==0x2c&&r.b==17)||(r.a==0x30&&r.b==8)))return refuse(r.operation);uint32&word=r.a==0x2c?_engine._nativeControl.word2C:_engine._nativeControl.word30;if(r.c)word|=1U<<r.b;else word&=~(1U<<r.b);return true;}
 case kCabinContextRead:if(r.a>=32)return false;o.a=(_context>>r.a)&1;return true;
 case kCabinContextWrite:if(r.a>=32)return false;_context|=1U<<r.a;return true;
 case kCabinCurrentCamera:o.a=e._cameraIndex;return true;
 case kCabinSelectCamera:if(r.a>=e._cameras.size()||!e.loadBackground(r.a))return false;_selectedCamera=r.a;return true;
 case kCabinCameraNotification:if(r.a>1||(r.a&&(_selectedCamera==~0U||e._cameraIndex!=_selectedCamera)))return false;_cameraNotification=r.a;return true;
 case kCabinCameraSettled:o.a=_cameraNotification&&_selectedCamera<e._cameras.size()&&e._cameraIndex==_selectedCamera&&e._background.getPixels();return true;
 case kCabinActorMotion:if(!player)return false;return e.assignPlayerScript(r.a,r.b,r.c,r.d);
 case kCabinActorPose:if(!player)return false;return e.placePlayerScript(r.p,r.q);
 case kCabinPlayerAlign:if(!player)return false;return e.placePlayerScript(r.p,Math::Vector3d(0,r.x,0));
 case kCabinActorPositionRead:if(!player)return false;o.p=e._playerPosition;return true;
 case kCabinPlayerStance:if(!e.playerScriptOwned())return refuse(r.operation);o.a=1;return true;
 case kCabinPlayerWeaponMode:if(!player||r.a>1)return false;return e.showPlayerScriptEquipment(r.a==0);
 case kCabinPlayerResume:if(!player||r.a!=0)return refuse(r.operation);return e.releasePlayerScript();
 case kCabinRoomPresentation:if(r.a!=1||r.b>1)return refuse(r.operation);e._showPlayer=r.b;return true;
 case kCabinRemoveEvent:if(_executing>=_tasks.size()||r.sourceEvent!=_tasks[_executing].event)return false;return true; // Kernel commits removed=true; erase after the pass.
 default:return refuse(r.operation);
 }
}
bool ProbeEngine::cabinRuntimeBusy()const{return cabinEncounterBusy()||lisaMessagesPending()||(_cabinNative&&_cabinNative->unsafe());}
bool ProbeEngine::cabinControlsLocked()const{return cabinEncounterBusy()||(_cabinNative&&_cabinNative->controlsLocked());}
bool ProbeEngine::updateCabinRuntime(uint32 elapsed){return _cabinNative&&_cabinNative->advance(elapsed);}
} }
