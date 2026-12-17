/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/cabinlegheight.h"
#include <cmath>
namespace Reevengi { namespace HD {
bool cabinLegHeight6802E0(bool known,CabinLegHeightPlayer*player,CabinLegGroundOwner*geometry,float&height,Common::String&e){
 if(!known){e="Player6802E0 binding is unknown";return false;}
 if(!player){height=0;e.clear();return true;}
 if(!geometry){e="Player6802E0 requires the actual typed scene line query";return false;}
 CabinLegMatrix root;float y;if(!player->root50(root,e)||!player->position44(y,e))return false;
 for(float f:root.words)if(!std::isfinite(f)){e="Player6802E0 root contains nonfinite source words";return false;}
 if(!std::isfinite(y)){e="Player6802E0 actor44 is nonfinite";return false;}
 const float denominator=root.words[15]-root.words[11]*7.f,inverse=denominator==0?0.f:1.f/denominator;
 const float x=(root.words[12]-root.words[8]*7.f)*inverse,z=(root.words[14]-root.words[10]*7.f)*inverse;
 CabinLegGroundQuery query;query.upper=CabinLegPoint(x,y+30.f,z,0);query.lower=CabinLegPoint(x,y,z,0);query.options=0;
 if(!std::isfinite(x)||!std::isfinite(z)||!std::isfinite(query.upper.y)){e="Player6802E0 projected source ray is nonfinite";return false;}
 CabinLegGroundHit hit;if(!geometry->query(query,hit)){e="Player6802E0 typed scene query refused";return false;}
 float value=0;if(hit.outcome){if(!player->position44(y,e))return false;value=hit.point.y-y;if(!std::isfinite(value)){e="Player6802E0 hit/current actor44 is nonfinite";return false;}}
 height=value;e.clear();return true;
}
} }
