/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/specimen.h"
namespace Reevengi { namespace HD {
uint specimenDisplayItem(const ProgressState &p,uint board){
 if(board>1)return 0;
 if(p.campaign.get(1,70))return board==0 ? (p.campaign.get(1,79) ? 0U:115U):118U;
 if(!p.campaign.get(3,139) && board==(p.campaign.get(1,73) ? 0U:1U))return 115;
 if(!p.campaign.get(3,140) && board==(p.campaign.get(1,74) ? 1U:0U))return p.campaign.get(1,72) ? 118:116;
 return 0;
}
bool specimenTake(ProgressState &p,uint board,uint item){
 if(!p.health || !p.inventory.valid() || !p.itemBox.valid() || p.campaign.get(1,70) ||
    (item!=115 && item!=116 && item!=118) || specimenDisplayItem(p,board)!=item)return false;
 if(item==115 ? p.inventory.count(115)+p.itemBox.count(115) :
    p.inventory.count(116)+p.inventory.count(118)+p.itemBox.count(116)+p.itemBox.count(118))return false;
 auto next=p;if(!next.inventory.add(item))return false;
 next.campaign.set(3,item==115 ? 139:140);p=next;return true;
}
bool specimenTakeHook(ProgressState &p){
 if(!p.health || !p.inventory.valid() || p.campaign.get(3,141))return false;
 auto next=p;if(!next.inventory.add(117))return false;
 next.campaign.set(3,141);p=next;return true;
}
bool specimenPlace(ProgressState &p,uint board,uint slot){
 if(!p.health || !p.inventory.valid() || !p.itemBox.valid() || board>1 || p.campaign.get(1,70) ||
    specimenDisplayItem(p,board) || slot>=p.inventory.capacity)return false;
 const auto object=p.inventory.slots[slot];const uint item=object.item;
 if((item!=115 && item!=116 && item!=118) || object.quantity!=1 || object.uses!=-1 ||
    !p.campaign.get(3,item==115 ? 139:140))return false;
 auto next=p;if(!next.inventory.remove(slot))return false;next.inventory.compact();
 if(item==115){next.campaign.set(1,73,board==0);next.campaign.set(3,139,false);}
 else {next.campaign.set(1,74,board==1);next.campaign.set(3,140,false);if(item==118)next.campaign.set(1,72);}
 p=next;return true;
}
bool specimenReady(const ProgressState &p){
 return !p.campaign.get(3,139) && !p.campaign.get(3,140) &&
  p.campaign.get(1,73) && p.campaign.get(1,74) && p.campaign.get(1,72);
}
bool specimenSolve(ProgressState &p){
 if(!p.health || p.campaign.get(1,70) || !specimenReady(p))return false;
 p.campaign.set(1,70);return true;
}
bool specimenReleaseBee(ProgressState &p){
 if(!p.health || !p.campaign.get(1,70) || p.campaign.get(1,79))return false;
 p.campaign.set(1,79);return true;
}
bool specimenCollectCrest(ProgressState &p){
 if(!p.health || !p.inventory.valid() || !p.campaign.get(1,79) || p.campaign.get(3,138))return false;
 auto next=p;if(!next.inventory.add(57))return false;
 next.campaign.set(3,138);p=next;return true;
}
bool configureSpecimenEvents(Common::Array<RoomEvent> &events,const ProgressState &p,Common::String &error){
 static const uint type[17]={4,9,0,0,11,11,11,1,11,11,11,1,10,4,10,10,10};
 static const uint number[17]={0,2,3,1,115,116,118,128,115,116,118,129,3,1,0,1,2};
 if(events.size()!=17){error="Original specimen interaction count differs";return false;}
 for(uint i=0;i<17;++i)if(events[i].type!=type[i] || events[i].number!=number[i] ||
   events[i].areaType!=(i>=4 && i<=11 ? 16U:17U)){
  error="Original specimen interaction profile differs";return false;
 }
 // Event102 re-enables its region even after collecting the hook; later
 // inspections still show the original fishing-specimen description5.
 auto next=events;next[1].enabled=true;
 for(uint board=0;board<2;++board){const bool empty=!specimenDisplayItem(p,board) && !p.campaign.get(1,70);
  for(uint i=0;i<3;++i)next[4+board*4+i].enabled=empty;
 }
 next[13].enabled=p.campaign.get(1,79) && !p.campaign.get(3,138);
 events=next;error.clear();return true;
}
} }
