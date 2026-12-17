/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINMIRRORASSETS_H
#define REEVENGI_HD_CABINMIRRORASSETS_H
#include "cabinmirror.h"
#include "common/path.h"
namespace Reevengi { namespace HD {
struct CabinMirrorAssets {CabinMirrorModel main,child;Common::Array<byte> sourceMainMod,sourceChildMod;};
bool loadCabinMirrorAssets(const Common::Path &game,CabinMirrorAssets &,Common::String &error);
} }
#endif
