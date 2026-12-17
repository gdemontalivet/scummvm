/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_PLAYERCLASSIFICATION_H
#define REEVENGI_HD_PLAYERCLASSIFICATION_H
#include "common/scummsys.h"
namespace Reevengi { namespace HD {
// Original69E3BB..69E4BD publisher.69D990 only reads the stored result.
// The caller must supply the current actual controller fields at its update;
// these classes are neither equipped weapons nor raw actions. Class11 is
// primary1/action7 (source pushing), NOT the gun reload phase6/4.
inline uint32 sourcePlayerState1a40(int32 health,uint32 primary,uint32 action,uint32 phase,uint32 parameter){
 if(health<=0)return 12;
 if(primary==2||primary==5)return 8;
 if(primary==4)return 13;
 if(primary!=1)return 0;
 switch(action){
 case 0:case 1:case 2:case 3:return action;
 case 6:return phase==2?(parameter?6:5):phase==3?7:4;
 case 7:return 11;
 case 10:case 12:case 15:return 9;
 case 11:case 13:case 16:return 10;
 default:return 1;
 }
}
} }
#endif
