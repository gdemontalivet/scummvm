/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_NATIVEENEMYBODY_H
#define REEVENGI_HD_NATIVEENEMYBODY_H
#include "cabinnativelife.h"
#include "routeactorbox.h"
namespace Reevengi { namespace HD {
class ProbeEngine;
struct EnemyActor;
struct NativeEnemyBodyView {
 CabinNativeHandle identity;
 uint32 queryFF4=0;
 int32 health=0;
 RouteActorBox shape;
};
// Stable source registration borrowing the current EnemyScene actor. No copied
//root/HP, persistent-ID-as-handle, weapon-admission filter or extra model clock.
class NativeEnemyBody {
 ProbeEngine &_engine;
 CabinNativeLife _life;
 bool _registered=false;
public:
 explicit NativeEnemyBody(ProbeEngine&);
 NativeEnemyBody(const NativeEnemyBody&)=delete;
 NativeEnemyBody&operator=(const NativeEnemyBody&)=delete;
 ~NativeEnemyBody();
 bool bind(EnemyActor&);
 bool retire();
 bool view(NativeEnemyBodyView&);
 CabinNativeLife &life(){return _life;}
};
} }
#endif
