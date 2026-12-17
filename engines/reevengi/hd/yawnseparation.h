/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_YAWNSEPARATION_H
#define REEVENGI_HD_YAWNSEPARATION_H
#include "engines/reevengi/hd/yawncontrol.h"
namespace Reevengi { namespace HD {
struct YawnContactCircle { Math::Vector3d position;float radius=0; };
// Source5d5b50/471120 owners. Pair is an animation-ID lookup followed by its
// physical parent, using current WORLD positions. Missing mappings/parents
// end the chain. These are player-separation circles, not weapon-hit shapes.
class YawnSeparationHost {
public:
 virtual ~YawnSeparationHost() {}
 virtual bool playerPresent()=0;
 virtual uint playerAction()=0;
 virtual Math::Vector3d playerPoint()=0;
 virtual Math::Vector3d playerPendingDisplacement()=0;
 virtual float playerRadius()=0;
 virtual float playerFootOffset()=0;
 virtual Math::Vector3d bonePoint(uint animationId)=0;
 virtual bool bodyPair(uint animationId,Math::Vector3d &point,Math::Vector3d &parent,bool &present)=0;
 // Source6811c0 accumulates pending motion; it does not move the root yet.
 virtual bool shiftPlayer(const Math::Vector3d &displacement)=0;
 // Source body10e0+2c8 identity comparison. A player-owned body uses681070
 // (vector,0), including its pose/root/cache update, rather than6811c0.
 virtual bool bodyOwnedByPlayer()=0;
 virtual bool shiftPlayerImmediately(const Math::Vector3d &displacement)=0;
 // Positive prefix before the source radius<=0 sentinel. The ordinary Yawn
 // adapter invokes resolveYawnPlayerCircles; actor/player identity is distinct.
 virtual bool separate(const Common::Array<YawnContactCircle> &circles)=0;
};
// Source471120 orchestration. Sequential circles see current root and pending
// displacement. The immediate actor-pose movement owner remains caller-owned.
bool resolveYawnPlayerCircles(const Common::Array<YawnContactCircle> &circles,YawnSeparationHost &host);
// Complete5d5b50 construction, scripted barriers and publication. Player
// root/foot profile and world bone poses must be bound by the actor owner.
// Refusal is distinct from no contact; issued shifts cannot be rolled back.
bool advanceYawnPlayerSeparation(YawnControlState &state,float units,YawnSeparationHost &host);
} }
#endif
