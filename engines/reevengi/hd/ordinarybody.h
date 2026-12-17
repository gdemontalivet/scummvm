/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_ORDINARYBODY_H
#define REEVENGI_HD_ORDINARYBODY_H
#include "routeactorbox.h"
#include "yawnactor.h"
namespace Reevengi { namespace HD {
// The ordinary actor's source fields, copied with an uncommitted AI candidate.
// They are independent of weapon target admission and hit-protection timers.
struct OrdinaryZombieBody {
 enum Phase { kStanding, kFalling, kDown, kRecovering, kDead };
 bool bound=false;
 uint32 queryFF4=0;
 RouteActorBox shape;
 uint16 bone111C=1;
 YawnBodyDimensions dimensions;
 Phase phase=kStanding;
 void initialize();
 // Reached intact branches of5EC940,5F47C0,5F3F70 and5EFCD0.
 //470230's nonbox branch uses actor40/height/lower, not the posed center.
 bool enter(Phase next);
 //Original46FCD0 counts body updates, independently of animation units.
 bool advance();
};
} }
#endif
