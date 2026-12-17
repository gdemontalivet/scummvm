/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/enemycooldowns.h"
#include <cmath>
namespace Reevengi { namespace HD {
EnemyCooldowns::EnemyCooldowns(){for(uint bank=0;bank<3;++bank)for(uint i=0;i<8;++i){ids[bank][i]=0xff;timers[bank][i]=0;}}
bool insertEnemyCooldown(EnemyCooldowns &s,uint bank,uint32 id,float duration,bool &allowed){
 if(bank>=3)return false;
 for(uint i=0;i<8;++i)if(s.ids[bank][i]==id){allowed=false;return true;}
 for(uint i=0;i<8;++i)if(s.ids[bank][i]==0xff){
  if(!std::isfinite(duration))return false;s.ids[bank][i]=id;s.timers[bank][i]=duration;allowed=true;return true;
 }
 allowed=false;return true;
}
bool advanceEnemyCooldowns(EnemyCooldowns &s,float step){
 if(!(step>=0 && std::isfinite(step)))return false;
 for(uint bank=0;bank<3;++bank)for(float timer:s.timers[bank])if(!std::isfinite(timer))return false;
 for(uint i=0;i<8;++i)for(uint bank=0;bank<3;++bank){
  if(s.timers[bank][i]>0)s.timers[bank][i]-=step;
  else{s.timers[bank][i]=0;s.ids[bank][i]=0xff;}
 }
 return true;
}
} }
