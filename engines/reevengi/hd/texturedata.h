/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_TEXTUREDATA_H
#define REEVENGI_HD_TEXTUREDATA_H
#include "common/array.h"
#include "common/ptr.h"
#include "common/str.h"
namespace Reevengi { namespace HD {
enum TextureStorage { kTextureBC1, kTextureBC3, kTextureBGRA8, kTextureR32F };
struct TextureMip {
	uint face=0,level=0,width=0,height=0,offset=0,size=0,rowPitch=0,rows=0;
};
struct TextureImage {
	uint type=0,format=0,width=0,height=0,faces=0,mipCount=0;
	uint32 attributes=0,layout=0;
	TextureStorage storage=kTextureBC1;
	Common::Array<TextureMip> mips; // Original face-major, then mip order.
	Common::SharedPtr<const Common::Array<byte>> bytes; // Entire immutable TEX, including cube metadata.
};
// Original Windows TEX v157 2D/cube storage. Retains all authored mip levels,
// gaps and the cube's 108 metadata bytes; no decompression/color conversion.
// Bounded span/shape failures preserve the previously published image.
bool decodeTextureImage(const Common::Array<byte> &data,TextureImage &image,Common::String &error);
} }
#endif
