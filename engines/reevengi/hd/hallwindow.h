/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_HALLWINDOW_H
#define REEVENGI_HD_HALLWINDOW_H
#include "common/scummsys.h"
namespace Reevengi { namespace HD {
struct CampaignFlags;
// Bits0/1 register source tasks102/103, in that order. This does not
// activate either task or grant their eventual broken-window flags.
uint hallWindowTasks(const CampaignFlags &flags);
// Original r204 event102/103 fields158/f8/fc. The room creates these
// tasks only through its story/identity gates; this is not a spawn selector.
struct HallWindowGate {
	uint event=102,phase=0;
	float remaining=0;
	bool waiting=false,finished=false;
};
class HallWindowHost {
public:
	virtual ~HallWindowHost() {}
	virtual uint32 nextRandom()=0;
	virtual bool contact(uint number)=0;
	virtual void request(uint event)=0;
	virtual void finish()=0;
};
// One source task invocation, after any wait callback. Host calls retain
// source order and can observe intermediate state. No scene/asset IO here.
bool advanceHallWindowGate(HallWindowGate &state,HallWindowHost &host);
// Shared source6af170 wait owner: <=0 releases; negative remainder is kept.
bool advanceHallWindowWait(HallWindowGate &state,float units);
struct HallWindowEvent:HallWindowGate {
	uint parameter=0; // Source160: entry counter or sound-position selector.
	HallWindowEvent(){event=104;}
};
// Scene boundary for complete r204 events104/105/107..115. Actor/window
// methods retain the original null-object checks inside their adapter.
class HallWindowEventHost {
public:
	virtual ~HallWindowEventHost() {}
	virtual uint identity(uint slot)=0;
	virtual bool defeated(uint identity)=0;
	virtual bool contact(uint number)=0;
	virtual void flag(uint bank,uint bit)=0;
	virtual void barrier(uint slot,bool enabled)=0;
	virtual void spawn(uint pattern,uint slot)=0;
	// Source5f9230/5f9280 bind/remove named SBC collision resources.
	virtual void scenery(uint index,bool enabled)=0;
	virtual void signal(uint slot,uint32 mask)=0;
	virtual void protection(uint slot,float units)=0;
	virtual void mode(uint bit,bool enabled)=0;
	virtual void silence()=0;
	virtual void fadeOut()=0;
	virtual void voice(uint slot,uint cue)=0;
	virtual void sound(uint slot,uint cue)=0;
	virtual void motion(uint slot,uint clip)=0;
	virtual bool ready(uint slot)=0;
	virtual void queue(uint event,uint parameter)=0;
	virtual void finish()=0;
};
bool advanceHallWindowEvent(HallWindowEvent &state,HallWindowEventHost &host);
} }
#endif
