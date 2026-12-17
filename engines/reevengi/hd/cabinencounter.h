/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINENCOUNTER_H
#define REEVENGI_HD_CABINENCOUNTER_H
#include "engines/reevengi/hd/cabinr314.h"
namespace Reevengi { namespace HD {
// Bounded native gameplay adapter. The original full actor20/24/28 and room
// initializer remain separately guarded; this owns neither their readiness nor
// a second model/player clock. Event100 still owns its actual completion bit.
struct CabinEncounter {
 bool active=false,live=false,completed=false,failed=false;
 bool cameraNotify=false,playerBegun=false,weaponHidden=false,attackHit=false;
 uint selectedCut=0,actorPhase=0,actorClip=0;
 float fade=1,fadeStart=1,fadeTarget=1,fadeRemaining=0,fadeDuration=0;
 float musicPauseMs=0,attackWait=0,stun=0;uint damage=200,weaponHits=0,playerHits=0;
 int32 endurance=1000;
 Math::Vector3d playerAnchor;Math::Vector3d playerEuler;
 uint32 context=0;CabinR314Task intro;
};
} }
#endif
