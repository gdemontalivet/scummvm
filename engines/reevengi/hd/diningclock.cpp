/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/diningclock.h"
namespace Reevengi { namespace HD {
bool beginClockTurn(ClockHands &hands,uint hand,int direction) {
	if(hands.turning() || hand>1 || (direction!=1 && direction!=-1))return false;
	hands.hand=hand;hands.direction=direction;hands.elapsed=0;
	hands.targets[0]=hands.angles[3+hand]-direction*1.5707963705062866f;
	hands.targets[1]=hands.angles[0]+direction*.5235987901687622f;
	hands.targets[2]=hands.angles[1]-direction*.7853981852531433f;
	hands.targets[3]=hands.angles[2]+direction*1.5707963705062866f;return true;
}
bool advanceClockTurn(ClockHands &hands,float units,bool &finished) {
	finished=false;if(!hands.turning() || !(units>=0 && units<=100))return false;
	if(hands.elapsed<60){
		// Original SSE stores each product before adding. Prevent ARM FMA
		// contraction from accumulating a different intermediate gear angle.
		volatile float handStep=hands.direction*-.02617993950843811f*units;
		volatile float gear0Step=hands.direction*.008726646192371845f*units;
		volatile float gear1Step=hands.direction*-.013089969754219055f*units;
		volatile float gear2Step=hands.direction*.02617993950843811f*units;
		hands.angles[3+hands.hand]+=handStep;
		hands.angles[0]+=gear0Step;hands.angles[1]+=gear1Step;hands.angles[2]+=gear2Step;
		hands.elapsed+=units;return true;
	}
	hands.angles[3+hands.hand]=hands.targets[0];for(uint i=0;i<3;++i)hands.angles[i]=hands.targets[i+1];hands.direction=0;finished=true;return true;
}
static float sourceAngle(float value){const float result=value-float(int(value*.15915493667125702f))*6.2831854820251465f;return value<0 ? result+6.2831854820251465f : result;}
bool diningClockSolved(const ClockHands &hands) {
	for(float a:hands.angles)if(!(a>-100000 && a<100000))return false;
	const float small=sourceAngle(hands.angles[3]),large=sourceAngle(hands.angles[4]);
	return (small>6.02138614654541f || small<.2617993950843811f) && large>2.879793405532837f && large<3.4033920764923096f;
}
float diningClockSlide(float units) {
	if(!(units>=0))return 252;units=MIN(units,75.f);
	static const float ends[]={8,6,2,0,2,0,2,0};
	float previous=0,next=0;const uint index=uint(units);
	for(uint i=0;i<75;++i){previous=next;const float delta=i<4 ? 1.f : i==4 ? 2.f : i==5 ? 4.f : i==6 ? 8.f : i<67 ? 10.f : ends[i-67];next+=delta*.10000000149011612f;
		if(i==index)return 252+((next-previous)*(units-index)+previous);}
	return 252+next;
}
bool placeDiningGold(ProgressState &progress,uint slot) {
	if(!progress.health || progress.campaign.get(1,64) || !progress.campaign.get(1,75) || !progress.campaign.get(3,135) || progress.canTakeEmblem() || slot>=progress.inventory.capacity || progress.inventory.slots[slot].item!=70)return false;
	ProgressState next=progress;if(!next.inventory.remove(slot))return false;next.campaign.set(1,64);progress=next;return true;
}
bool diningClockPages(uint id,const Common::String &text,Common::Array<Common::String> &pages) {
	Common::String plain=text,suffix;
	if(id==9)suffix="<YN><YNJ clock_yes NULL>";
	else if(id==11)suffix="<S 2>";
	else if(id==12)suffix="<YN>";
	else if(id==13)suffix="<S 1>";
	else if(id!=2 && id!=10)return false;
	plain.trim();if(!suffix.empty()){if(!plain.hasSuffix(suffix))return false;plain=plain.substr(0,plain.size()-suffix.size());}
	return messagePages(plain,pages);
}
} }
