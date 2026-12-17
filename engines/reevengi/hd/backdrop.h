/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_BACKDROP_H
#define REEVENGI_HD_BACKDROP_H
#include "common/path.h"
#include "engines/reevengi/hd/camera.h"
#include "graphics/surface.h"
namespace Reevengi {
namespace HD {
// Read the original screen color/depth pair into the existing
// 800x600 composition. No room load, actor creation, audio or campaign mutation.
// A supplied alternate receives the second baked color layer when present.
// More than two/realtime layers refuse; this does not execute a blend controller.
// Failure preserves the prior image/depth/parameters.
bool loadSceneBackdrop(const Common::Path &game,uint stage,uint room,uint cut,Graphics::Surface &image,
	Common::Array<float> &depth,CutScreenParams &params,Common::String &error,Common::Array<byte> *alternate=nullptr);
} // namespace HD
} // namespace Reevengi
#endif
