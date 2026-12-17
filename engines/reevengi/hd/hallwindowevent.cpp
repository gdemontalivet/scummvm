/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/hallwindow.h"
#include <cmath>
namespace Reevengi { namespace HD {
bool advanceHallWindowEvent(HallWindowEvent &state,HallWindowEventHost &host) {
	if(state.finished || state.waiting || !std::isfinite(state.remaining) ||
	   state.event<104 || state.event>115 || state.event==112 || state.phase>4)return false;
	const auto wait=[&](uint phase,float time){state.waiting=true;state.phase=phase;state.remaining=time;};
	const auto finish=[&](){host.finish();state.finished=true;};
	const uint event=state.event;
	if(event==106 || event==111){
		if(host.defeated(host.identity(event==106 ? 1:0))){
			if(!host.contact(event==106 ? 6:5))host.fadeOut();
			host.mode(event==106 ? 5:6,false);finish();
		}
		return true;
	}
	if(event==114 || event==115){
		const uint slot=state.parameter&1;
		if(event==114){
			if(state.phase==4){finish();return true;}
			host.sound(slot,state.phase==0 ? 34:36);
			const float times[]={11,24,15,24};wait(state.phase+1,times[state.phase]);
		}else{
			host.sound(slot,state.phase==3 ? 35:36);
			if(state.phase==4){finish();return true;}
			const float times[]={19,11,20,10};wait(state.phase+1,times[state.phase]);
		}
		return true;
	}
	if(event==107 || event==108 || event==113){
		const uint slot=event==113 ? 1:0;
		if(state.phase==0){
			if(event!=113){if(host.contact(7)){finish();return true;}host.mode(7,true);}
			host.barrier(slot==0 ? 1:0,false);host.queue(event==107 ? 115:114,slot);
			host.motion(slot,event==107 ? 0:1);
			wait(1,1);
		}else if(state.phase==1){
			if(host.ready(slot)){
				host.barrier(slot==0 ? 1:0,true);
				if(event!=113){host.mode(7,false);host.mode(10,false);}
				finish();
			}else if(event==107)wait(1,1); // Event108/113 keep polling without a new wait.
		}
		return true;
	}
	const bool first=event==104 || event==105,noticed=event==105 || event==110;
	const uint slot=first ? 0:1,barrier=first ? 1:0;
	if(state.phase==0){
		state.parameter=0;
		if(first){
			const uint identity=host.identity(1);
			if(identity!=522 && identity!=523){finish();return true;}
			host.flag(1,identity==522 ? 148:149);
		}
		host.barrier(barrier,false);host.flag(1,first ? 8:7);
		host.spawn(first ? (noticed ? 30:28):31,slot);
		state.phase=1;
		if(!first){wait(1,1);return true;}
	}
	if(state.phase==1){
		if(first){host.scenery(1,true);host.scenery(2,true);}
		else host.scenery(4,true);
		if(noticed)host.signal(slot,0x80000000U);
		else if(!first)host.signal(slot,0x100);
		if(!host.contact(first ? 6:5))host.silence();
		host.mode(first ? 5:6,true);host.voice(slot,noticed ? 32:33);
		host.motion(slot,noticed ? 2:3);wait(2,1);return true;
	}
	if(state.phase==2){
		++state.parameter;
		const uint end=noticed ? 23:first ? 68:70;
		if(!noticed && state.parameter<end)host.protection(slot,2);
		if(state.parameter==end){
			if(event==110)host.scenery(4,false);
			state.phase=3;
		}else if(event==104 && state.parameter==10)host.signal(slot,0x100);
		wait(state.phase,1);return true;
	}
	if(state.phase==3){
		if(!host.ready(slot))return true;
		if(first){host.scenery(1,false);host.scenery(2,false);}
		else if(event==109)host.scenery(4,false);
		wait(4,10);return true;
	}
	host.barrier(barrier,true);state.event=first ? 106:111;state.phase=0;state.remaining=0;state.waiting=false;
	return true;
}
} }
