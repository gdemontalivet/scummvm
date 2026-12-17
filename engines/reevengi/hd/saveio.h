/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_SAVEIO_H
#define REEVENGI_HD_SAVEIO_H
#include "common/savefile.h"
#include "engines/reevengi/hd/gameplay.h"
namespace Reevengi {
namespace HD {
// A pair retains the previous generation when writing/verifying the next.
bool loadProgressPair(Common::SaveFileManager &manager, const char *prefix, ProgressState &state);
bool writeProgressPair(Common::SaveFileManager &manager, const char *prefix, const ProgressState &source,
	ProgressState &saved, Common::String &error);
} // namespace HD
} // namespace Reevengi
#endif
