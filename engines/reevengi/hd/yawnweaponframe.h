/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_YAWNWEAPONFRAME_H
#define REEVENGI_HD_YAWNWEAPONFRAME_H
#include "engines/reevengi/hd/yawnweapon.h"
namespace Reevengi { namespace HD {
// Source6aaf60 precontext: current physical yaw, selected high/mid/low pitch,
// and current player bone2 world position. The source places the query frame
// thirty units behind that position before inversion. No guessed muzzle or
// actor-root substitute is supplied by this helper.
bool prepareYawnWeaponFrame(uint height,float yaw,const Math::Vector3d &bone2,
 Math::Matrix4 &worldToWeapon);
// Bind the actual sampled model hierarchy to source world-matrix queries.
class YawnModelWeaponPose:public YawnWeaponPoseHost {
 const EnemyModel &_model;const EnemyActor &_actor;
public:
 YawnModelWeaponPose(const EnemyModel &model,const EnemyActor &actor):_model(model),_actor(actor){}
 bool root(Math::Matrix4 &matrix) const;
 bool weaponBone(byte animationId,Math::Matrix4 &world,bool &present) override;
};
} }
#endif
