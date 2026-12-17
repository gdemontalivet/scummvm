/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_ACTORCAPTURELINK_H
#define REEVENGI_HD_ACTORCAPTURELINK_H
#include "beecapture.h"
#include "common/str.h"
namespace Reevengi { namespace HD {
// Actual1490 component fields;48/4C/50 are ALSO the recipient's14D8/DC/E0.
// One storage owner is required when an actor both sends and receives, or
// links to itself. Do not create a second capture actor/controller/HP owner.
struct ActorCaptureFields {
 BeeCaptureLink link;
 uint32 parameter48=0,statusOn4C=0,statusOff50=0;
 bool phase44Known=false; //4E4A10 does NOT initialize44.
 ActorCaptureFields(){link.state=link.profile=0xffffffffU;link.capturer.low=link.captured.low=0xffffffffU;link.capturer.high=link.captured.high=0xffff0000U;}
};
struct ActorCaptureLinkView {
 BeeCaptureLink*link=nullptr;
 uint32*parameter48=nullptr,*statusOn4C=nullptr,*statusOff50=nullptr;
 bool*phase44Known=nullptr;
};
inline ActorCaptureLinkView actorCaptureView(ActorCaptureFields&fields){ActorCaptureLinkView v;v.link=&fields.link;v.parameter48=&fields.parameter48;v.statusOn4C=&fields.statusOn4C;v.statusOff50=&fields.statusOff50;v.phase44Known=&fields.phase44Known;return v;}
class ActorCaptureLinkHost {
public:
 virtual ~ActorCaptureLinkHost(){}
 // Actual4EC610. Empty view is confirmed absent/stale; false is unbound.
 virtual bool resolveCapture(const BeeCaptureIdentity&,ActorCaptureLinkView&)=0;
};
// Literal4E5320 then4E52E0. Read-only lifetime lookups, shared actual fields;
// never applies damage/capture acceptance/controllers or advances clocks.
bool publishActorCaptureLink(ActorCaptureLinkView,ActorCaptureLinkHost&,Common::String&);
// Actual4E52B0 and4E52C0 producer operations, with source OR accumulation.
void requestActorCaptureParameter4E52B0(ActorCaptureFields&,uint32);
void requestActorCaptureStatus4E52C0(ActorCaptureFields&,uint32,bool);
} }
#endif
