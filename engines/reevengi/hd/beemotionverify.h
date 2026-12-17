/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_BEEMOTIONVERIFY_H
#define REEVENGI_HD_BEEMOTIONVERIFY_H
#include "engines/reevengi/hd/enemy.h"
namespace Reevengi { namespace HD {
// Installed-resource replay of actual assignment/refresh/binding components.
// This does not claim the full normal bee scene/controller/collision bridge.
bool verifyBeeMotionResources(const EnemyModel &,Common::String &error);
} }
#endif
