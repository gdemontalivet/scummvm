/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/playerdirectdamage.h"
namespace Reevengi { namespace HD {
static int32 signedWord(uint32 word){int32 value;memcpy(&value,&word,4);return value;}
bool requestPlayerDirectDamage(const PlayerDirectDamageState &target,int32 amount,uint32 variance,
 uint32 flags,const PlayerDirectDamageOwner &owner,CampaignRandom &random,
 PlayerDirectDamageEvents &events,bool &lethal){
 if(!target.bound)return false;
 if(!target.present){lethal=false;return true;}
 if(!owner.bound || variance>0x3fffffffU)return false;
 const uint32 sampled=random.next()&0xffff;
 if(variance){const int32 delta=int32(sampled%(variance*2))-int32(variance);amount=signedWord(uint32(amount)+uint32(delta));}
 const bool prediction=!(flags&1) && ((flags&2) || target.health<=amount);
 PlayerDirectDamagePacket packet;packet.amount=amount;packet.flags=flags;
 packet.targetLow=target.identityLow;packet.targetHigh=target.identityHigh;
 packet.attackerLow=owner.attackerLow;packet.attackerHigh=owner.attackerHigh;
 if(!events.queueDirectDamage(packet,random))return false;
 lethal=prediction;return true;
}
bool receivePlayerDirectDamage(PlayerDirectDamageState &target,const PlayerDirectDamagePacket &packet,
 CampaignRandom &random,bool &accepted){
 if(!target.bound)return false;
 if(!target.present){accepted=false;return true;}
 if(target.identityLow!=packet.targetLow || target.identityHigh!=packet.targetHigh)return false;
 random.next();int32 health=signedWord(uint32(target.health)-uint32(packet.amount));
 if(packet.flags&2)health=0;
 if(health<=0 && (packet.flags&1))health=1;
 target.health=health;accepted=true;return true;
}
bool receivePlayerDirectDamage(ProgressState &progress,PlayerDirectDamageState &target,
 const PlayerDirectDamagePacket &packet,CampaignRandom &random,bool &accepted){
 if(!progress.validPlayerHealth() || !target.bound || (target.present && uint32(MAX<int32>(0,target.health))!=progress.health))return false;
 auto next=target;CampaignRandom rng=random;bool used=false;
 if(!receivePlayerDirectDamage(next,packet,rng,used))return false;
 const uint32 health=used ? uint32(MAX<int32>(0,next.health)):progress.health;
 if(health>progress.maxHealth)return false;
 target=next;random=rng;progress.health=health;accepted=used;return true;
}
} }
