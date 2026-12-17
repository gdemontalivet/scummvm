/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "actorcapturelink.h"
namespace Reevengi { namespace HD {
namespace {bool fail(Common::String&e,const char*s){e=s;return false;}}
void requestActorCaptureParameter4E52B0(ActorCaptureFields&s,uint32 value){s.parameter48=value;s.link.flags5C|=0x10;}
void requestActorCaptureStatus4E52C0(ActorCaptureFields&s,uint32 mask,bool enabled){(enabled?s.statusOn4C:s.statusOff50)|=mask;s.link.flags5C|=0x20;}
bool publishActorCaptureLink(ActorCaptureLinkView source,ActorCaptureLinkHost&host,Common::String&e){
 if(!source.link)return fail(e,"Source1490 capture component is unbound");auto&link=*source.link;ActorCaptureLinkView target;
 if(!host.resolveCapture(link.captured,target))return fail(e,"Captured4EC610 owner is unbound");
 if(target.link){
  if((link.flags5C&8)&&source.phase44Known&&!*source.phase44Known)return fail(e,"Source capture phase44 has no real producer");
  if((link.flags5C&0x10)&&(!source.parameter48||!target.parameter48))return fail(e,"Capture parameter field owner is unbound");
  if((link.flags5C&0x20)&&(!source.statusOn4C||!source.statusOff50||!target.statusOn4C||!target.statusOff50))return fail(e,"Capture status field owner is unbound");
  auto&flags=target.link->flags5C;const uint32 from[]={2,0x80,0x40,0x200,0x100},to[]={0x800,0x20000,0x10000,0x80000,0x40000};
  for(uint i=0;i<5;++i)if(link.flags5C&from[i]){flags|=to[i];link.flags5C&=~from[i];}
  if(link.flags5C&8){target.link->phase44=link.phase44;if(target.phase44Known)*target.phase44Known=true;flags|=0x2000;link.flags5C&=~8U;}
  if(link.flags5C&0x10){*target.parameter48=*source.parameter48;flags|=0x4000;link.flags5C&=~0x10U;}
  if(link.flags5C&0x20){*target.statusOn4C=*source.statusOn4C;*target.statusOff50=*source.statusOff50;flags|=0x8000;*source.statusOn4C=*source.statusOff50=0;link.flags5C&=~0x20U;}
 }
 if(link.flags5C&0x400){ActorCaptureLinkView capturer;if(!host.resolveCapture(link.capturer,capturer))return fail(e,"Capturer4EC610 owner is unbound");if(capturer.link&&!(capturer.link->flags5C&1))link.flags5C&=~0x400U;}
 e.clear();return true;
}
} }
