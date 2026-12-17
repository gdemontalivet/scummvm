/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/hallwindow.h"
#include "engines/reevengi/hd/gameplay.h"
namespace Reevengi { namespace HD {
uint hallWindowTasks(const CampaignFlags &flags) {
	const bool first=!flags.get(1,8) && !flags.get(3,69) && flags.get(4,16) && !flags.get(2,523);
	const bool second=!flags.get(1,7) && (flags.get(0,98) || flags.get(0,99)) && !flags.get(2,20);
	return uint(first)|(uint(second)<<1);
}
} }
