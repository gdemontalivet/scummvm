/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/font.h"
#include "common/endian.h"
#include "common/util.h"
#include <cmath>
namespace Reevengi { namespace HD {

bool GameFont::load(const Common::Array<byte> &gfd, const Graphics::Surface &atlas, uint height, Common::String &error) {
	const auto fail=[&]() { error="Invalid or unsupported original GFD font"; return false; };
	if (gfd.size()<48 || memcmp(gfd.data(),"GFD\0",4) || READ_LE_UINT32(gfd.data()+4)!=0x10c06 ||
	    READ_LE_UINT32(gfd.data()+8)!=0 || READ_LE_UINT32(gfd.data()+24)!=1 ||
	    !atlas.getPixels() || atlas.format.bytesPerPixel!=4 || !height || height>96) return fail();
	const byte *data=gfd.data();
	const uint count=READ_LE_UINT32(data+28), metrics=READ_LE_UINT32(data+32);
	const float ascent=READ_LE_FLOAT32(data+36), descent=READ_LE_FLOAT32(data+40);
	if (!count || count>8192 || !metrics || metrics>16 || !std::isfinite(ascent) || !std::isfinite(descent) ||
	    ascent<=0 || descent<0 || ascent+descent>256 || gfd.size()<48+metrics*4) return fail();
	for (uint i=0;i<metrics;++i) if (!std::isfinite(READ_LE_FLOAT32(data+44+i*4))) return fail();
	const uint pathOffset=48+metrics*4, pathLength=READ_LE_UINT32(data+pathOffset-4);
	if (!pathLength || pathLength>1024 || uint64(pathOffset)+pathLength+1+uint64(count)*16!=gfd.size() ||
	    data[pathOffset+pathLength]!=0 || memchr(data+pathOffset,0,pathLength)) return fail();
	const float scale=height/(ascent+descent);
	Common::Array<Glyph> glyphs; int maxWidth=0; uint totalPixels=0;
	for (uint i=0;i<count;++i) {
		const byte *record=data+pathOffset+pathLength+1+i*16;
		const uint32 xy=READ_LE_UINT32(record+5), size=READ_LE_UINT32(record+9);
		const uint x=xy&4095, y=(xy>>12)&4095, w=size&4095, h=(size>>12)&4095;
		Glyph glyph; glyph.code=READ_LE_UINT32(record);
		if ((i && glyph.code<=glyphs.back().code) || glyph.code>0x10ffff || record[4]!=0 ||
		    x+w>uint(atlas.w) || y+h>uint(atlas.h) || w>256 || h>256 || (record[14]&~4) || record[15]) return fail();
		glyph.bearing=int(roundf(int8(xy>>24)*scale));
		glyph.advance=MAX(1,int(roundf((size>>24)*scale)));
		glyph.width=int(ceilf(w*scale)); glyph.height=int(ceilf(h*scale));
		if (!(record[14]&4)) {
			totalPixels+=glyph.width*glyph.height; if (totalPixels>8*1024*1024) return fail();
			glyph.alpha.resize(glyph.width*glyph.height);
			const auto alpha=[&](int px,int py) {
				if (px<0 || py<0 || px>=int(w) || py>=int(h)) return 0;
				byte a,r,g,b; atlas.format.colorToARGB(READ_UINT32(atlas.getBasePtr(x+px,y+py)),a,r,g,b); return int(a);
			};
			for (int dy=0;dy<glyph.height;++dy) for (int dx=0;dx<glyph.width;++dx) {
				const float u=(dx+.5f)/scale-.5f, v=(dy+.5f)/scale-.5f;
				const int left=int(floorf(u)), top=int(floorf(v)); const float fx=u-left, fy=v-top;
				glyph.alpha[dy*glyph.width+dx]=byte(CLIP(int(roundf(
					alpha(left,top)*(1-fx)*(1-fy)+alpha(left+1,top)*fx*(1-fy)+
					alpha(left,top+1)*(1-fx)*fy+alpha(left+1,top+1)*fx*fy)),0,255));
			}
		}
		maxWidth=MAX(maxWidth,MAX(glyph.advance,glyph.width+glyph.bearing)); glyphs.push_back(glyph);
	}
	_glyphs=glyphs; _height=height; _maxWidth=maxWidth; error.clear(); return true;
}

const GameFont::Glyph *GameFont::find(uint32 chr) const {
	uint lo=0, hi=_glyphs.size();
	while (lo<hi) { const uint mid=(lo+hi)/2; if (_glyphs[mid].code<chr) lo=mid+1; else hi=mid; }
	if (lo<_glyphs.size() && _glyphs[lo].code==chr) return &_glyphs[lo];
	return chr=='?' ? nullptr : find('?');
}
int GameFont::getCharWidth(uint32 chr) const { const Glyph *g=find(chr); return g ? g->advance : 0; }
Common::Rect GameFont::getBoundingBox(uint32 chr) const {
	const Glyph *g=find(chr); return g && !g->alpha.empty() ? Common::Rect(g->bearing,0,g->bearing+g->width,g->height) : Common::Rect();
}
void GameFont::drawChar(Graphics::Surface *dst, uint32 chr, int x, int y, uint32 color) const {
	const Glyph *g=find(chr); if (!dst || dst->format.bytesPerPixel!=4 || !g || g->alpha.empty()) return;
	x+=g->bearing; byte red,green,blue; dst->format.colorToRGB(color,red,green,blue);
	for (int dy=MAX(0,-y);dy<MIN(g->height,int(dst->h)-y);++dy) for (int dx=MAX(0,-x);dx<MIN(g->width,int(dst->w)-x);++dx) {
		const uint a=g->alpha[dy*g->width+dx]; if (!a) continue;
		byte r,b,gr; byte *pixel=(byte *)dst->getBasePtr(x+dx,y+dy); dst->format.colorToRGB(READ_UINT32(pixel),r,gr,b);
		WRITE_UINT32(pixel,dst->format.RGBToColor((red*a+r*(255-a)+127)/255,(green*a+gr*(255-a)+127)/255,(blue*a+b*(255-a)+127)/255));
	}
}
} }
