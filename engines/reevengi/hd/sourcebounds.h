/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_SOURCEBOUNDS_H
#define REEVENGI_HD_SOURCEBOUNDS_H
#include "sourceworld.h"
#include "common/array.h"
namespace Reevengi { namespace HD {
// Original8A9730 copies MOD210 header40/50/60 to rModel B0/C0/D0.
// Actor7F2250 retains that resource at F0; the world-cache owner reads those
// original full-model values, regardless of visible parts or decoded vertices.
// Native finite/version/length admission is explicit; failure preserves out.
bool decodeSourceModelBounds210(const Common::Array<byte> &,SourceModelBounds &out,Common::String &error);
} }
#endif
