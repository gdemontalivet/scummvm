/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_LISAMATH_H
#define REEVENGI_HD_LISAMATH_H
#include "common/scummsys.h"
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
// Source5E2430/475B70 for family19. Numeric configuration3 selects.75.
int32 lisaSourceHealth(uint configuration,int32 base=1000);
int32 lisaSourceOutgoingDamage(uint configuration,int32 damage);
// SourceC00920/C02050 scalar dispatch(CPU flag<2), scalar SSE rounding.
// Optimized higher CPU dispatchC02210 is not selected by this portable kernel.
// Admitted finite angle range covers every normalized Lisa heading.
bool lisaSourceSinCos(float angle,float &sine,float &cosine);
// Complete499110+5B3EF0. Refuses nonfinite/overflowing source conversions.
bool lisaTurnChoice(float relativeHeading,byte &choice);
// SourceC423E0/5E25B0 plus exact5B2960 knife/range adjustments. The shared
// damage subtraction RNG draw remains the controller owner's responsibility.
bool lisaSourceIncomingDamage(uint kind,bool jill,float rangeSquared,bool superDamage,uint32 &damage,bool &closeShotgun);
// Source prediction math before actual heading/distance services in5B48A0.
Math::Vector3d lisaAttackPrediction(const Math::Vector3d &current,const Math::Vector3d &previous,byte random);
struct LisaAttackCandidates {byte index[5];uint count;LisaAttackCandidates():count(0){for(uint i=0;i<5;++i)index[i]=0;}};
// Complete five strict windows/ranges/current+last exclusion. The original
// motion-window mirror is supplied by its real MSL owner, not guessed.
bool lisaAttackCandidates(float angle,float rangeSquared,uint currentMotion,uint lastMotion,bool specialVariant,bool mirrored,LisaAttackCandidates &);
// Source selected candidate/fallback and168C damage assignment.
bool lisaSelectAttack(const LisaAttackCandidates &,byte random,uint &motion,uint32 &damage);
//5B4C00 Cabin-only two-window candidate selection, including its count2
// deterministic index1 and distinct no-candidate random fallback.
bool lisaCabinAttackCandidates(float angle,float rangeSquared,bool mirrored,LisaAttackCandidates &);
bool lisaSelectCabinAttack(const LisaAttackCandidates &,byte random,uint &motion,uint32 &damage);
} }
#endif
