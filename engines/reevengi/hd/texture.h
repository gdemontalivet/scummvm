/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_TEXTURE_H
#define REEVENGI_HD_TEXTURE_H

#include "common/array.h"
#include "common/str.h"
#include "graphics/surface.h"

namespace Reevengi {
namespace HD {

// Decode mip zero of a single-image, 2D TEX v157 BC1 (19/20) or BC3 (24/31/43) texture.
// Format 31 retains raw AG normal channels; format 43 retains raw channels here; its GUI shader color conversion is separate.
// TEX bit fields follow Albam's tex-157.ksy. Output is RGBA32.
bool decodeTexture(const Common::Array<byte> &data, Graphics::Surface &surface, Common::String &error);

struct DepthTexture {
	uint width = 0;
	uint height = 0;
	uint uncoveredSamples = 0;
	uint beyondFarSamples = 0;
	Common::Array<float> values;
};

// Observed TEX v157 format 14: one float32 depth value per texel.
bool decodeDepthTexture(const Common::Array<byte> &data, DepthTexture &depth, Common::String &error);
// Scoped exception for the original r20500 R32F sample at(156,1028).
// Generic NaNs remain rejected; original installation data is never modified.
bool decodeRoomDepthTexture(const Common::Array<byte> &data,uint stage,uint room,uint cut,DepthTexture &depth,Common::String &error);

} // namespace HD
} // namespace Reevengi
#endif
