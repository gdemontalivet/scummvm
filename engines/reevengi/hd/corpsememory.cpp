/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/corpsememory.h"
#include "engines/reevengi/hd/enemy.h"
#include <cmath>
namespace Reevengi { namespace HD {
const CorpseMemory *findCorpse(const CorpseManager &manager,uint id){for(const auto &record:manager.records)if(record.id==id)return &record;return nullptr;}
bool validCorpseManager(const CorpseManager &manager){
 if(!std::isfinite(manager.clock) || manager.clock<0 || manager.clock>1.e10f || manager.rank>5 || manager.records.size()>1024)return false;
 uint previous=0;bool first=true;
 for(const auto &r:manager.records){
  if(r.id>=1024 || (!first && r.id<=previous) || !std::isfinite(r.deadline) || r.deadline<0 || r.deadline>1.e10f ||
     !std::isfinite(r.yaw) || fabsf(r.yaw)>100000 || r.subtype>15)return false;
  for(uint a=0;a<3;++a)if(!std::isfinite(r.position.getData()[a]) || fabsf(r.position.getData()[a])>100000)return false;
  first=false;previous=r.id;
 }
 return true;
}
uint corpseRestoreKind(const CorpseMemory &record,float clock,bool enabled){return !record.deadline ? 2 : record.deadline>clock || !enabled ? 0:1;}
float corpseDelay(uint rank,uint word){
 static const float minutes[6][4]={{5,10,15,5},{10,5,20,30},{10,20,30,60},{35,15,70,80},{45,20,80,100},{100,60,150,90}};
 volatile float units=minutes[rank<6 ? rank:0][word&3]*1800.f;return units;
}
void corpseMilestone(CorpseManager &manager,uint item){
 const float threshold=item==29 ? 216000.f:item==45 ? 108000.f:item==129 ? 378000.f:item==47 ? 486000.f:-1;
 if(threshold<0)return;
 if(manager.clock<threshold){if(manager.rank)--manager.rank;}else if(manager.rank<5)++manager.rank;
}
bool armCorpse(CorpseManager &manager,uint id,const Math::Vector3d &position,float yaw,uint subtype,uint flags,bool positionGuard,CampaignRandom &random){
 if(id>=1024 || findCorpse(manager,id) || !validCorpseManager(manager))return false;
 auto next=manager;auto rng=random;CorpseMemory record;record.id=id;record.position=position;record.yaw=yaw;record.subtype=subtype;record.flags=flags|0x8000;
 record.deadline=corpseDelay(next.rank,rng.next())+next.clock;
 if(!positionGuard && rng.nextByte()%3<2)record.flags|=0x2000;
 uint at=0;while(at<next.records.size() && next.records[at].id<id)++at;next.records.insert_at(at,record);
 if(!validCorpseManager(next))return false;manager=next;random=rng;return true;
}
void refreshCorpse(CorpseManager &manager,uint id,const Math::Vector3d &position,float yaw,uint flags){
 for(auto &r:manager.records)if(r.id==id){r.position=position;r.yaw=yaw;r.flags=(r.flags&0x2000)|flags;return;}
}
void finishCorpse(CorpseManager &manager,uint id){for(auto &r:manager.records)if(r.id==id){r.deadline=0;return;}}
} }
