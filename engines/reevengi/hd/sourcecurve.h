/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OPENRE_STAGED_SOURCECURVE_H
#define OPENRE_STAGED_SOURCECURVE_H
#include "common/array.h"
#include "common/str.h"
namespace Reevengi { namespace HD {
// Native dynamic storage for the keys created ONLY by4816D0/4815C0.
// Actual6CD200 gives every such key mode2, timestamp=index, cumulative value.
// This is not the SDL timeline owner or a general authored Bezier key codec.
struct SourceScalarCurve {
 Common::Array<float> offsets;
 float base=0,clock=0; bool complete=false;
};
// Explicit native resource-admission bound, not an original gameplay limit.
static const uint32 kSourceScalarCurveMaximumKeys=65536;
// Begin clears keys, stores base, resets clock/complete, inserts key(0,+0).
bool beginSourceScalarCurve4816D0(SourceScalarCurve &curve,float base,Common::String &error);
// Appends last cumulative offset+increment at current count. Does NOT reset
// clock or completion. The returned key index is the source EAX result.
bool appendSourceScalarCurve4815C0(SourceScalarCurve &curve,float increment,int32 &keyIndex,Common::String &error);
// Value is LAST cumulative key, not a clock sample; never changes clock/flags.
// Only the LOW BYTE of the source flag controls adding base, including0x100=0.
bool valueSourceScalarCurve481630(const SourceScalarCurve &curve,uint32 relativeFlag,float &value,Common::String &error);
// Advances clock FIRST, finds signed CVTT-truncated interval, interpolates
// actual mode2 keys, and recomputes completion. Negative deltas/rewind and
// (-1,0) backwards extrapolation are source behavior, not clamped trajectories.
// Finite float CVTT overflow reproduces original INT_MIN sentinel selection.
bool sampleSourceScalarCurve481710(SourceScalarCurve &curve,float delta,uint32 relativeFlag,float &value,Common::String &error);
// All native refusal paths preserve state/output. Managed allocation failure
// follows Common::Array's engine policy; no original heap-failure parity claimed.
} }
#endif
