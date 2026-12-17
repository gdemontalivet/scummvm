/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CORPSEBURN_H
#define REEVENGI_HD_CORPSEBURN_H
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
// 69aab0 ->46d2c0: sample thirty units ahead, six expanded box planes,
// then sample Y+5 and Y+10. Native ground actors retain yaw only; the retail
// query also supports pitch/roll. Actor scale does not resize this use box.
inline bool corpseBurnContains(const Math::Vector3d &player,float playerYaw,const Math::Vector3d &corpse,float corpseYaw){
 for(uint i=0;i<3;++i)if(!(fabsf(player.getData()[i])<100000 && fabsf(corpse.getData()[i])<100000))return false;
 if(!(fabsf(playerYaw)<100000 && fabsf(corpseYaw)<100000))return false;
 const auto delta=player+Math::Vector3d(30*sinf(playerYaw),0,30*cosf(playerYaw))-corpse;
 const float x=delta.x()*cosf(corpseYaw)-delta.z()*sinf(corpseYaw),z=delta.x()*sinf(corpseYaw)+delta.z()*cosf(corpseYaw);
 return x>=-60 && x<=60 && z>=-110 && z<=100 && delta.y()>=-70 && delta.y()<=60;
}
} }
#endif
