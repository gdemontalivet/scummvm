/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_LISACURVES_H
#define REEVENGI_HD_LISACURVES_H
#include "engines/reevengi/hd/sourcecurve.h"
#include "engines/reevengi/hd/lisaactor.h"
namespace Reevengi { namespace HD {
// One bank per actual Lisa actor/lifecycle. This is the source operation
// namespace: X1744, Z179C, Y1770; it is deliberately not XYZ array order.
struct LisaCurveBank { SourceScalarCurve axis[3]; };
// Execute only the four curve primitives requested by the decision kernel.
// The supplied bank belongs to its current actor, not call.actor (which may
// be null). No wall clock, animation tick or target trajectory is invented.
// Successful void owners preserve the reply; append writes the real key index.
bool dispatchLisaCurveCall(LisaCurveBank &,const LisaActorCall &,LisaActorReply &,Common::String &error);
} }
#endif
