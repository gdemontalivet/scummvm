/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_FILEREFERENCES_H
#define REEVENGI_HD_FILEREFERENCES_H
#include "engines/reevengi/hd/gameplay.h"
namespace Reevengi { namespace HD {
// Original GM label substitution and the recovered flag-bank FC branches.
// Other tags remain intact for the existing presentation validator. Bounded
// references refuse missing labels, cycles and unsupported branch kinds.
// Kind7/index1 explicitly requires GAME+28 (Real Survival mask0x4);
// the default has no game-mode owner and refuses that condition.
bool resolveFileReferences(const Common::Array<GameMessage> &messages,const Common::String &label,
 const CampaignFlags &flags,Common::String &text,Common::String &error,uint32 sourceGameFlags28=~0U);
// File-only layout and named controller icons. Unknown tags/icons refuse;
// meaningful icon labels survive in the native text viewer.
bool formatFileText(const Common::String &source,Common::String &text,Common::String &error);
// Original cRoom20a character dispatch, not a room-reentry alternate.
// Returns208/228 for an uncollected file; zero also covers the separate Barry
// event branch. Does not grant that event or any acquisition/story flags.
uint specimenFileItem(const ProgressState &progress);
} }
#endif
