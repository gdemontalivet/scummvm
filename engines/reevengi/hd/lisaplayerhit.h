/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_LISAPLAYERHIT_H
#define REEVENGI_HD_LISAPLAYERHIT_H
#include "playerdirectdamage.h"
#include "playercontact.h"
namespace Reevengi { namespace HD {
struct LisaHitAdmissionFields {uint32 word15A0=0,word15A4=0;};
// Borrow the ACTUAL shared CF2DF4/C0D0 owner under its native manager lock.
// It is not a per-Lisa latch. The real frame/manager controls its reset.
struct LisaHitAdmissionManager {bool bound=false,present=false;uint32 wordC0D0=0;};
// Complete reached5E2C30 +4EB260 set-mask arithmetic. Source publication uses
// the LOW BYTE of request. A known-null manager clears both actor words.
// Unknown reached ownership refuses before changing local state/output.
bool admitLisaPlayerHit(LisaHitAdmissionFields &,LisaHitAdmissionManager &,
 uint32 mask,uint32 request,bool &admitted);

class LisaPlayerHitEvents:public PlayerDirectDamageEvents,public PlayerContactEvents {
public:
 virtual bool bound()const=0;
 // Actual target78D2B0 yaw +680FF0(target40,point,yaw,PI), only reached
 // after a nonlethal queued packet. No model clock or invented heading.
 virtual bool relativeHeading680FF0(const PlayerDirectDamageState &,const Math::Vector3d &,float &)=0;
 // Real5B4EA0 resource/request publication; presentation can be separately
 // reported unavailable, but success must own the source visual request.
 virtual bool hitVisual5B4EA0(const PlayerDirectDamageState &,const Math::Vector3d &)=0;
};
struct LisaPlayerHitRequest {
 uint room=0,configuration=0,kind=0;
 int32 damage=0;
 bool pointPresent=true;
 Math::Vector3d point,sourceZeroVector;
};
// Exact source5AF660 Cabin314 path. Arena315's throw/placement branch is a
// separate owner and refuses here. No generic capture profile is requested.
// Owns ordering/admission/scaling, real family3/family4 packets and effect
// request. Queue acceptance is NOT synchronous HP/motion application.
bool queueLisaCabinPlayerHit(const LisaPlayerHitRequest &,const PlayerDirectDamageState &,
 const PlayerDirectDamageOwner &,LisaHitAdmissionFields &,LisaHitAdmissionManager &,
 CampaignRandom &,LisaPlayerHitEvents &,bool &published,Common::String &error);
// Reached reaction selection after actual680FF0. Fatal prediction selects0
// without reading the heading. Nonzero kind uses the strict source >=PI/2
// boolean; kind0 uses complete5B3EF0 quadrants. All packets use parameter10.
bool selectLisaPlayerHitReaction(bool fatal,uint kind,float heading,
 const Math::Vector3d &sourceZeroVector,PlayerContactReaction &out);
} }
#endif
