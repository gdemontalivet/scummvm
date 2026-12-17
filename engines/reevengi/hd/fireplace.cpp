/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/fireplace.h"
namespace Reevengi { namespace HD {
uint fireplaceScreen(uint cut,bool lit) { return lit && cut<6 ? (cut+3)%6 : cut; }
bool configureFireplaceEvents(Common::Array<RoomEvent> &events,bool lit,Common::String &error,bool mounted,bool collected) {
 if(events.size()!=12 || events[3].type!=11 || events[3].number!=77 || events[3].areaType!=16 ||
  events[4].type!=11 || events[4].number!=108 || events[5].type!=10 || events[5].number || events[6].type!=10 || events[6].number!=1 || events[7].type!=4){error="Original study fireplace interaction profile differs";return false;}
 auto next=events;next[3].enabled=!lit;next[4].enabled=!mounted;next[5].enabled=!lit;next[6].enabled=lit && !mounted;
 // Item302 is a map reward, never an ordinary inventory object.
 next[7].enabled=lit && mounted && !collected;events=next;error.clear();return true;
}
bool placeFireplaceMount(ProgressState &p,uint slot){
 if(!p.health || !p.inventory.valid() || p.campaign.get(1,144) || slot>=p.inventory.capacity || p.inventory.slots[slot].item!=108 || p.inventory.slots[slot].quantity!=1)return false;
 auto bag=p.inventory;if(!bag.remove(slot))return false;p.inventory=bag;p.campaign.set(1,144);return true;
}
bool fireplaceMapAvailable(const ProgressState &p){return p.health && p.campaign.get(1,143) && p.campaign.get(1,144) && !p.campaign.get(3,466);}
} }
