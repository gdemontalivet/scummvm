/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_FONT_H
#define REEVENGI_HD_FONT_H
#include "common/array.h"
#include "graphics/font.h"
#include "graphics/surface.h"
namespace Reevengi { namespace HD {

// Read the original GFD v0x10c06 Latin font and its external TEX atlas.
// Glyphs and advances come from the installation; no substitute system font.
class GameFont : public Graphics::Font {
public:
	bool load(const Common::Array<byte> &gfd, const Graphics::Surface &atlas, uint height, Common::String &error);
	bool loaded() const { return !_glyphs.empty(); }
	int getFontHeight() const override { return _height; }
	int getMaxCharWidth() const override { return _maxWidth; }
	int getCharWidth(uint32 chr) const override;
	Common::Rect getBoundingBox(uint32 chr) const override;
	void drawChar(Graphics::Surface *dst, uint32 chr, int x, int y, uint32 color) const override;
private:
	struct Glyph {
		uint32 code;
		int bearing, width, height, advance;
		Common::Array<byte> alpha;
	};
	const Glyph *find(uint32 chr) const;
	Common::Array<Glyph> _glyphs;
	int _height = 0, _maxWidth = 0;
};
} }
#endif
