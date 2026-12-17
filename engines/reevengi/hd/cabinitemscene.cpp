/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cabinitems.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::interactCabinWorldItem(uint index){
 if(_customRoom||index>=_pickups.size())return false;
 const auto&p=_pickups[index];
 const bool worldFile=p.item>=200&&p.item<=229;
 const bool worldMap=p.item>=300&&p.item<=309;
 if(!worldFile&&!worldMap)return false;
 if(!pickupAvailable(p,_progress)||p.event>=_events.size()||!canReachWorldPickup(_stage,_room,_events[p.event],_playerPosition,_playerYaw))return true;
 if(worldFile){
  CampaignFlags candidate=_progress.campaign;candidate.set(3,p.collectedBit);Common::String text;
  const uint rawId=p.item-200;
  const uint fileId=rawId==13 ? (candidate.get(3,497) ? 23U:candidate.get(3,496) ? 24U:29U) : (rawId==8 && candidate.get(3,490) ? 28U:rawId);
  if(!originalFileText(rawId,candidate,text)||!openFileDocument(fileId,text,0))return true;
  _progress.campaign=candidate;
  if(_stage==3&&_room==0x14)configureCabinWorldItemAreas(_events,candidate,_status);
  else if(p.event<_events.size()&&_events[p.event].type==4)_events[p.event].enabled=false;
  return true;
 }
 // Generic667BE0: question56 -> actual map GUI9 -> notice57 -> removal.
 // These special item IDs never enter the normal inventory collection path.
 const auto*question=findMessageById(_itemMessages,56);const auto*notice=findMessageById(_itemMessages,57);
 Common::Array<Common::String> pages;
 const auto*current=_mapData.locate(_stage,_room,_playerPosition.y(),_progress.campaign,&_mapRoomContext);
 const uint mapStage=current&&current->drawable()?_mapData.stageFor(current->region,current->floor):3;
 if(!question||!notice||!messagePages(notice->text,pages)||pages.empty()||!loadMapArt(mapStage)||!showMessage(question->text))return true;
 _cabinMapPhase=1;_cabinMapItem=p.item;_cabinMapBit=p.collectedBit;_cabinMapEvent=p.event;return true;
}
bool ProbeEngine::cabinItemDialog(bool accept){
 if(_cabinMapPhase!=1&&_cabinMapPhase!=3)return false;
 if(accept&&_dialogPage+1<_dialogPages.size()){++_dialogPage;_dialogRevealMs=0;_dialogRevealAll=false;return true;}
 const uint phase=_cabinMapPhase;_dialogPages.clear();_dialogPage=0;_cabinMapPhase=0;
 if(_customRoom){_cabinMapItem=_cabinMapBit=0;_cabinMapEvent=~0U;return true;}
 if(phase==3){
  if(_cabinMapBit)_progress.campaign.set(3,_cabinMapBit);
  if(_stage==3&&_room==0x14)configureCabinWorldItemAreas(_events,_progress.campaign,_status);
  else if(_cabinMapEvent<_events.size()&&_events[_cabinMapEvent].type==4)_events[_cabinMapEvent].enabled=false;
  _cabinMapItem=_cabinMapBit=0;_cabinMapEvent=~0U;
  return true;
 }
 if(!accept){_cabinMapItem=_cabinMapBit=0;_cabinMapEvent=~0U;return true;}
 bool reachable=false;
 for(const auto&p:_pickups)if(p.item==_cabinMapItem&&p.collectedBit==_cabinMapBit&&pickupAvailable(p,_progress)&&p.event<_events.size()&&canReachWorldPickup(_stage,_room,_events[p.event],_playerPosition,_playerYaw))reachable=true;
 if(!reachable){_cabinMapItem=_cabinMapBit=0;_cabinMapEvent=~0U;return true;}
 _cabinMapBefore=_progress.campaign;
 if(!_mapData.revealMapItem(_cabinMapItem,_progress.campaign)||!openMap()){_progress.campaign=_cabinMapBefore;_cabinMapItem=_cabinMapBit=0;_cabinMapEvent=~0U;return true;}
 _cabinMapPhase=2;return true;
}
void ProbeEngine::closeCabinMapView(){
 if(_cabinMapPhase!=2)return;
 _cabinMapPhase=0;
 if(_customRoom){_cabinMapItem=_cabinMapBit=0;_cabinMapEvent=~0U;return;}
 const auto*notice=findMessageById(_itemMessages,57);
 if(!notice||!showMessage(notice->text)){_progress.campaign=_cabinMapBefore;_cabinMapItem=_cabinMapBit=0;_cabinMapEvent=~0U;return;}
 _cabinMapPhase=3;
}
} }
