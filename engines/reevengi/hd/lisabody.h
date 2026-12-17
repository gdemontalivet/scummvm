/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_LISABODY_H
#define REEVENGI_HD_LISABODY_H
#include "engines/reevengi/hd/beebody.h"
#include "engines/reevengi/hd/yawnactor.h"
#include "sourceeuler-body-extension.h"
namespace Reevengi { namespace HD {
struct LisaBodyNode {
 Math::Vector3d offset,storedCenter;float radius=35,lower=35,height=120;
 uint16 bone=1,flags=0x41;
};
struct LisaGroundState {
 bool bound=false,actorPresent=true;uint32 actor=0,queryFlags=0,flags1684=0;
 Math::Vector3d position,angles,normal,direction,resolvedDelta;
 float floorReach=1000,facingNormal=0;uint32 floorClass=0,category=0;
 uint32 attachedLow=0xffffffffU,attachedHigh=0xffff0000U;
 uint32 pairContact11B0=0,pairLow11B4=0xffffffffU,pairHigh11B8=0xffff0000U;
 SourcePackedTrigBackend trig=kSourceLegacyPacked;
 LisaBodyNode root;Common::Array<LisaBodyNode> auxiliary;
 CollisionExtendedQuery profile;
};
struct LisaGroundHit {uint32 classification=0,category=0;Math::Vector3d point,normal;};
struct LisaBodyAttached {bool present=false;uint32 identity=0;uint16 flags=0;Math::Vector3d position;};
class LisaGroundHost {
public:
 virtual ~LisaGroundHost(){}
 // Actual MOD animation-ID mapping and current physical cached world point.
 // Missing map is a valid fallback; unavailable pose ownership refuses.
 virtual bool bone(uint16 id,bool &present,Math::Vector3d &point)=0;
 virtual bool segment(const CollisionExtendedQuery &,const Math::Vector3d &,const Math::Vector3d &,bool &,Math::Vector3d &,Math::Vector3d &)=0;
 virtual bool sphere(const CollisionExtendedQuery &,const Math::Vector3d &,const Math::Vector3d &,float,Math::Vector3d &)=0;
 // Direct792220;caller already owns copied profile/masks. No tiny-ray gate.
 virtual bool floor(const CollisionExtendedQuery &,const Math::Vector3d &,const Math::Vector3d &,LisaGroundHit &)=0;
 // Actual4EC610,including confirmed invalid handle -> absent.
 virtual bool attached(uint32 low,uint32 high,LisaBodyAttached &)=0;
 // Actual681070(delta,0):current bones/actor40,10C0 and1440bit40.
 virtual bool move(LisaGroundState &,const Math::Vector3d &)=0;
 // Actual6811C0:queue delta in the other actor10D0,not direct movement.
 virtual bool defer(uint32 actor,const Math::Vector3d &)=0;
};
CollisionExtendedQuery sourceLisaInitializedBodyProfile();
bool initializeLisaGroundState(LisaGroundState &,uint32 actor,uint32 query,
 const Math::Vector3d &position,const Math::Vector3d &angles,SourcePackedTrigBackend,
 LisaGroundHost &,Common::String &error);
struct LisaBodyMoveState {
 Math::Vector3d position,home10C0;uint32 flags1440=0;
 Common::Array<Math::Vector4d> currentBonePoints;
};
//681070 with real7C9120 semantics. Moves CURRENT physical cached matrix
// translations only; previous part records and actorB0 are separate owners.
bool moveLisaBodyCachedWorld(LisaBodyMoveState &,const Math::Vector3d &,bool cacheOnly);
// Actual46FEC0 (separate from46FCD0 interpolation).
bool refreshLisaBodyDimensions(YawnBodyDimensions &,float radius,float lower,int32 updates);
//472B50 full non-flag20 current actor-Euler branch,with real mapped bone or
// source root fallback. Flag20 needs its distinct bone-matrix Euler owner.
bool sourceLisaGroundCenter(const LisaGroundState &,const LisaBodyNode &,bool mapped,
 const Math::Vector3d &bone,Math::Vector3d &,Common::String &error);
//4741B0 root-first linked body-center cache refresh. Actual actor Euler is
// supplied in state. Reached flag20 requires the current virtual50(0) WORLD
// matrix (including its source scale); no quaternion normalization or clock.
// Null matrix refuses only when that distinct branch is reached.
bool cacheLisaBodyCenters4741B0(LisaGroundState &,LisaGroundHost &,
 const SourceEulerMatrix *rootWorld,Common::String &error);
//46F370 circular pair center,distinct Y/product order and no ground override.
bool sourceLisaCircleCenter(const LisaGroundState &,const LisaBodyNode &,bool mapped,
 const Math::Vector3d &bone,Math::Vector3d &,Common::String &error);
// Complete non-box471C20+473C60 ground-node orchestration,auxiliary nodes
// in source linked order then root. Real4726B0 is reused. No entire-body
// callback or free-movement/no-hit fallback. External issued effects cannot
// roll back; local fields commit only on success. Box flag2 refuses explicitly.
bool resolveLisaGroundContact(LisaGroundState &,LisaGroundHost &,uint32 &returned,Common::String &error);
//5B2180 skip-and-clear1684bit100,including query-disabled cases.
bool resolveLisaBodySkipOwner(LisaGroundState &,LisaGroundHost &,Common::String &error);
} }
#endif
