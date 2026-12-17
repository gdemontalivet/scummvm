/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/playerhitingress.h"
#include "engines/reevengi/hd/combat.h"
#include <cmath>
namespace Reevengi { namespace HD {
bool receivePlayerHit(ProgressState &progress,PlayerHitIngressState &state,
 const PlayerHitIngressPacket &packet,CampaignRandom &random,bool &accepted) {
 const auto &hit=packet.hit;
 if(!progress.validPlayerHealth() || uint32(MAX<int32>(0,state.health))!=progress.health || (progress.poisonFlags&~5U) || (state.statusFlags&5U)!=progress.poisonFlags || !(progress.poisonClock>=0 && std::isfinite(progress.poisonClock)) || !std::isfinite(state.invulnerability) ||
    !std::isfinite(state.heading) || !std::isfinite(hit.parameter) || !std::isfinite(hit.secondary) || hit.damage>0x7fffffffU)return false;
 for(uint i=0;i<3;++i)if(!std::isfinite(hit.vector.getData()[i]))return false;
 ProgressState next=progress;PlayerHitIngressState actor=state;CampaignRandom rng=random;uint32 flags=hit.flags;
 //475c00 kind4/profile-family3 force ingress precedes505080's gate.
 if(flags&1){actor.latch=0;actor.invulnerability=0;flags&=~1U;}
 if((actor.latch&1) || actor.invulnerability!=0){state=actor;accepted=false;return true;}
 if(hit.damage){
  rng.next(); //5721f0(damage,0,flags>>5&1), even zero variance samples.
  actor.health=int32(uint32(int64(actor.health)-hit.damage));
  if(actor.health<=0 && (flags&0x20))actor.health=1;
  next.health=uint32(MAX<int32>(0,actor.health));
 }
 actor.attackerLow=packet.attackerLow;actor.attackerHigh=packet.attackerHigh;
 actor.latch=(flags&2) ? 0:1;actor.invulnerability=hit.parameter;actor.hitPosition=hit.vector;
 if(hit.secondary!=0)actor.heading=hit.secondary;
 if((flags&8) && !(next.poisonFlags&1))tryOrdinaryPoison(next,rng);
 if(flags&0x10)applySpecialPoison(next);
 actor.statusFlags=(actor.statusFlags&~5U)|next.poisonFlags;
 if(((!(flags&4) && !next.health) || (actor.statusFlags&2)) && (actor.modelFlags&4)){
  next.health=0;actor.health=0;actor.primary=3;actor.action=0;
 }else{actor.primary=2;actor.action=hit.reaction;}
 actor.phase=actor.parameter=0;
 progress=next;state=actor;random=rng;accepted=true;return true;
}
} }
