/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "lisaplayerhit.h"
#include "lisamath.h"
#include <cmath>
namespace Reevengi { namespace HD {
bool admitLisaPlayerHit(LisaHitAdmissionFields &actor,LisaHitAdmissionManager &manager,
 uint32 mask,uint32 request,bool &admitted) {
 const bool publish=(request&255)!=0;
 if(publish&&!manager.bound)return false;
 actor.word15A0|=mask;actor.word15A4|=mask;
 admitted=false;
 if(!publish)return true;
 if(!manager.present){actor.word15A0=actor.word15A4=0;return true;}
 // Actual4EB260(mask,1): any overlapping bit rejects; mask0 succeeds.
 if(manager.wordC0D0&mask)return true;
 manager.wordC0D0|=mask;admitted=true;return true;
}
bool selectLisaPlayerHitReaction(bool fatal,uint kind,float heading,
 const Math::Vector3d &zero,PlayerContactReaction &out) {
 byte direction=0;
 if(!fatal){
  if(!std::isfinite(heading))return false;
  if(kind)direction=std::fabs(heading)>=1.5707963705062866f?1:0;
  else if(!lisaTurnChoice(heading,direction))return false;
 }
 PlayerContactReaction next;
 next.reaction=direction==1?1:direction==2?0x19:direction==3?0x18:0;
 next.parameter=10;next.vector=zero;out=next;return true;
}
bool queueLisaCabinPlayerHit(const LisaPlayerHitRequest &request,const PlayerDirectDamageState &target,
 const PlayerDirectDamageOwner &attacker,LisaHitAdmissionFields &fields,LisaHitAdmissionManager &manager,
 CampaignRandom &random,LisaPlayerHitEvents &events,bool &published,Common::String &e) {
 e.clear();
 if(!request.pointPresent||(target.bound&&!target.present)){published=false;return true;}
 e="Lisa player hit requires its actual Cabin314/target owners";
 if(request.room!=0x314||!target.bound)return false;
 e="Lisa player hit admission manager is unbound";
 if(!manager.bound)return false;
 bool admitted=false;
 if(!admitLisaPlayerHit(fields,manager,1,1,admitted))return false;
 if(!admitted){published=false;e.clear();return true;}
 e="Lisa player hit queue/attacker is unbound";
 if(!attacker.bound||!events.bound())return false;
 const int32 damage=lisaSourceOutgoingDamage(request.configuration,request.damage);
 bool fatal=false;
 e="Lisa original direct damage queue refused publication";
 if(!requestPlayerDirectDamage(target,damage,0,0,attacker,random,events,fatal))return false;
 float heading=0;
 e="Lisa hit has no reached actual target yaw/heading owner";
 if(!fatal&&!events.relativeHeading680FF0(target,request.point,heading))return false;
 PlayerContactReaction reaction;
 e="Lisa player reaction selection/queue refused publication";
 if(!selectLisaPlayerHitReaction(fatal,request.kind,heading,request.sourceZeroVector,reaction)||
    !events.reaction(reaction,random))return false;
 e="Lisa original hit visual resource/request owner is unbound";
 if(!events.hitVisual5B4EA0(target,request.point))return false;
 published=true;e.clear();return true;
}
} }
