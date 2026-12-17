/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_LISABODYPAIR_H
#define REEVENGI_HD_LISABODYPAIR_H
#include "lisabody.h"
namespace Reevengi { namespace HD {
struct LisaPairActor {
 LisaGroundState body;uint32 packedCategory=0; //Actor0C execution priority bits; NOT identityFC0/category.
 //Actual live allocation-order key,corresponding to original unsigned actor
 //address. Never substitute a persistent enemyID or registry enumeration index.
 uint64 addressOrder=0;
 // Actual FC0/FC4 registration, required only when publishing a box contact.
 bool identityBound=false;uint32 identityLow=0xffffffffU,identityHigh=0xffff0000U;
 bool previousRootBound=false;Math::Vector3d previousRoot;
};
class LisaPairHost {
public:
 virtual ~LisaPairHost(){}
 virtual bool bone(uint32 actor,uint16 id,bool &present,Math::Vector3d &point)=0;
 virtual bool attached(uint32 low,uint32 high,LisaBodyAttached &)=0;
 virtual bool moveOwn(LisaGroundState &,const Math::Vector3d &)=0;
 virtual bool defer(uint32 actor,const Math::Vector3d &)=0;
 //46E1E0's independent second78D2B0 read. Missing live owner refuses.
 virtual bool boxYaw(uint32,float &){return false;}
 virtual bool boxEuler(uint32,Math::Vector3d &){return false;}
};
//472F20 admission + reached46E990 circle/circle owner. Real46F370
//centers,strict distance,source dx<.1 perturbation,priority/address tie and
//immediate-self/deferred-other order. Nonbox/box uses46E1E0 and publishes
//actual FC0/FC4; box/nonbox is the source valid miss. Box/box runs46DB30
//after473140 and requires actual previous-root and independent Euler owners.
bool resolveOriginalBodyPair(LisaPairActor &,const LisaPairActor &,LisaPairHost &,
 uint32 &returned,Common::String &error);
// Retain the existing circle callers; all body modes use the same admission.
bool resolveLisaCirclePair(LisaPairActor &,const LisaPairActor &,LisaPairHost &,
 uint32 &returned,Common::String &error);
} }
#endif
