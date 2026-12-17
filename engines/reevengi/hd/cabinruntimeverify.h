/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINRUNTIMEVERIFY_H
#define REEVENGI_HD_CABINRUNTIMEVERIFY_H
#include "common/path.h"
#include "common/str.h"
namespace Reevengi { namespace HD {
struct CabinPipelineReport {
 uint modelProfiles=0,modelFrames=0,childFrames=0,playerProfiles=0,playerFrames=0,mslFrames=0,mslNotices=0,partViews=0;
};
// Read-only installed-resource/component check. It does not create a live
// actor, run leg IK/chain physics, render an encounter or change campaign state.
bool verifyCabinRuntimePipeline(const Common::Path &,CabinPipelineReport &,Common::String &error);
} }
#endif
