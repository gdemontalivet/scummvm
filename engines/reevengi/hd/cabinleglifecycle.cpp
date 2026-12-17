/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinleglifecycle.h"
namespace Reevengi { namespace HD {
bool removeCabinLegController67FFF0(CabinLegControllerLife&s,CabinLegGraph&g,uint32 modelLifeFlags,Common::String&e){
 for(uint i=0;i<2;++i)if(!detachCabinLegRoot7C3670(g,i,modelLifeFlags,e))return false;
 s.parent1CD0=nullptr;const uint low=s.flags0C&7;
 if(!(s.flags0C&0x2000)&&(low==1||low==2))s.flags0C=(s.flags0C&~4U)|3U;
 e.clear();return true;
}
bool postCabinLegController6802A0(const CabinLegControllerLife&s,const CabinLegGraph&g,Common::String&e){
 if(s.loaded1CD4&&g.solvers.size()<(s.loaded1CD4==1?1U:2U)){e="Retained1570 post lacks its concrete C58D78 solvers";return false;}
 //Source index>=2 aliases solver0; every admitted callback is462C70.
 e.clear();return true;
}
} }
