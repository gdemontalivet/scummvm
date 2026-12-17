/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/hallwindow.h"
#include <cmath>
namespace Reevengi { namespace HD {
bool advanceHallWindowGate(HallWindowGate &state,HallWindowHost &host) {
	if(state.finished || state.waiting || (state.event!=102 && state.event!=103) ||
	   state.phase>(state.event==102 ? 3U:2U) || !std::isfinite(state.remaining))return false;
	const auto wait=[&](uint phase,float units){state.waiting=true;state.phase=phase;state.remaining=units;};
	const auto finish=[&](){host.finish();state.finished=true;};
	// uint32->float precedes multiplication, matching the unsigned x87
	// conversion followed by source single-precision scale c3f620.
	const auto probability=[&](){return float(host.nextRandom())*2.3283064365386963e-10f;};
	if(state.event==102){
		switch(state.phase){
		case 0:wait(1,float(host.nextRandom()%180)+120.0f);return true;
		case 1:host.request((host.nextRandom()&1)+107);state.phase=2;break;
		case 2:break;
		case 3:
			if(host.contact(10)){
				const float chance=probability();
				if(chance<0.30000001192092896f){host.request(104);finish();return true;}
				if(chance<0.6000000238418579f){host.request(105);finish();return true;}
			}
			host.request((host.nextRandom()&1)+107);state.phase=2;return true;
		}
		wait(3,float(host.nextRandom()%120)+120.0f);return true;
	}
	// Contact11 is queried even after a delayed choice's wait has ended.
	if(!host.contact(11))return true;
	if(state.phase==1){host.request(110);finish();return true;}
	if(state.phase==2){host.request(109);finish();return true;}
	const float chance=probability();
	if(chance<0.1599999964237213f){host.request(109);finish();return true;}
	if(chance<0.33000001311302185f){host.request(110);finish();return true;}
	if(chance<0.5f){host.request(113);finish();return true;}
	if(chance>=0.6600000262260437f){
		if(chance>=0.8299999833106995f){finish();return true;}
		wait(2,(float(host.nextRandom()%3)+1.0f)*30.0f);
	}else wait(1,(float(host.nextRandom()%3)+1.0f)*30.0f);
	return true;
}
bool advanceHallWindowWait(HallWindowGate &state,float units) {
	if(state.finished || !state.waiting || !std::isfinite(state.remaining) ||
	   !std::isfinite(units) || units<0)return false;
	state.remaining-=units;
	if(state.remaining<=0)state.waiting=false;
	return true;
}
} }
