/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINSOURCEBOUNDS_H
#define REEVENGI_HD_CABINSOURCEBOUNDS_H
#include "sourcebounds.h"
#include "common/path.h"
namespace Reevengi { namespace HD {
struct CabinSourceBounds {
 bool loaded=false;
 SourceModelBounds main,child,chain;
};
// Reads the actual em0a/em0aa/em0af MOD resources, not derived mesh bounds.
bool loadCabinSourceBounds(const Common::Path &,CabinSourceBounds &,Common::String &error);
} }
#endif
