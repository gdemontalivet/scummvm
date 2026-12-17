/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_YAWNWEAPON_H
#define REEVENGI_HD_YAWNWEAPON_H
#include "engines/reevengi/hd/enemycombat.h"
#include "engines/reevengi/hd/yawncontrol.h"
namespace Reevengi { namespace HD {
class YawnWeaponPoseHost {
public:
 virtual ~YawnWeaponPoseHost() {}
 // Source animation-ID map488 -> bone484+10 matrix, including its current
 // WORLD translation+40. A missing map is successful absence; an unavailable
 // pose is failure. Raw model-local EnemyActor bonePose is not this matrix.
 virtual bool weaponBone(byte animationId,Math::Matrix4 &world,bool &present)=0;
};
struct YawnWeaponMidpoint {
 uint bone=0;
 Math::Vector3d point;
};
// Source5d7f20/46fab0/46fb60 initial linked profile: root bone1, then20..46.
// Complete28-shape broad candidate construction from6aa990. Rotate each
// offset by victim root, then add the mapped bone TRANSLATION; missing bones
// add actor position instead. Radius/height are the FIXED shape fields40/38
// in root body10e0 (50/50), not interpolated body30/34; auxiliaries40/20.
// The root matrix is source virtual50(-1), in world space. Target.actor is
// retained. Does not implement candidate enumeration, eligibility or walls.
bool buildYawnWeaponTarget(const Math::Vector3d &position,const Math::Matrix4 &root,
 YawnWeaponPoseHost &host,KnifeTarget &target);
// Distinct source6aaf60 midpoint construction: transform offset+(0,height/2,0)
// by the full current BONE matrix. Missing bones use the ATTACKER's full root
// matrix (EDI in6aaf60), not victim root, AND report bone0. Output keeps linked
// list order, including duplicate fallbacks.
bool sampleYawnWeaponMidpoints(const Math::Matrix4 &attackerRoot,YawnWeaponPoseHost &host,
 Common::Array<YawnWeaponMidpoint> &points);
// Source player15d0 is the weapon CLASS, not an inventory item number.
// Complete6aaf60 range selection: classes1/6/7/9/10/11 ->300,5 ->500,
// otherwise3000. The prepared inverse weapon frame remains caller-owned.
float yawnWeaponBoneRange(uint weaponClass);
// Complete6ab630..6ababa midpoint ranking after the caller's source inverse
// weapon frame is prepared. Later equal scores win; horizontal penalties
// affect the subsequent vertical angle. A valid no-selection returns bone0.
// This does not replace the broad weapon volume or scene obstruction test.
bool rankYawnWeaponBones(const Common::Array<YawnWeaponMidpoint> &points,
 const Math::Matrix4 &worldToWeapon,float range,uint &bone);
// The fields of source681a80 represented by YawnControlState: OR flags into
//13d8, replace13d4 bone/13dc class/13e0 clock. No acceptance gate, damage,
// random draw or consumption is inferred. Other681a80 packet fields (blood
// position, distance/height and notices) remain the runtime packet owner's.
struct YawnWeaponHitPacket {
 uint32 flags=0;
 uint bone=0,weapon=0;
 float hitClock=0;
};
bool latchYawnWeaponHit(YawnControlState &state,const YawnWeaponHitPacket &packet);
} }
#endif
