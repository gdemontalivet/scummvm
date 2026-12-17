/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/backdrop.h"
#include "engines/reevengi/hd/arc.h"
#include "engines/reevengi/hd/texture.h"
#include "common/file.h"
#include "common/fs.h"
namespace Reevengi {
namespace HD {
bool loadSceneBackdrop(const Common::Path &game,uint stage,uint room,uint cut,Graphics::Surface &image,
		Common::Array<float> &depth,CutScreenParams &params,Common::String &error,Common::Array<byte> *alternate) {
	error="Unsupported cinematic screen coordinates or layer composition";
	if (!stage || stage>9 || room>255 || cut>99) return false;
	const Common::String stem=Common::String::format("scr\\st%02u\\r%u%02x\\r%u%02x%02u",stage,stage,room,stage,room,cut);
	const Common::String path=Common::String::format("nativePC/arc/scr/st%02u/r%u%02x/r%u%02x%02u.arc",stage,stage,room,stage,room,cut);
	Common::File file; ArcIndex archive;
	if (!file.open(Common::FSNode(game.join(path))) || !archive.load(file,error)) return false;
	error="Cinematic screen resource is missing or duplicated: "+stem;
	uint fields[3]={archive.entries().size(),archive.entries().size(),archive.entries().size()};
	const Common::String names[]={stem,stem+"_000_BM_NOMIP",stem+"_000_z"};
	const uint32 types[]={0x3ada2f17,0x241f5deb,0x241f5deb};
	for (uint i=0;i<archive.entries().size();++i) for (uint f=0;f<3;++f) if (archive.entries()[i].path==names[f] && archive.entries()[i].type==types[f]) {
		if (fields[f]!=archive.entries().size()) return false;
		fields[f]=i;
	}
	if(fields[0]==archive.entries().size() || fields[1]==archive.entries().size())return false;
	Common::Array<byte> data; CutScreenParams parsed; DepthTexture sourceDepth;
	if (!archive.readEntry(file,fields[0],data,error) || !decodeCutScreenParams(data,parsed,error)) return false;
	if (!parsed.layers || parsed.layers>2 || (parsed.layers==2 && !alternate)) { error="Cinematic screen requires unsupported multiple or realtime layers"; return false; }
	if(fields[2]==archive.entries().size()){
		// Animated establishing shots are already composited movie frames.
		// Refuse a missing depth map everywhere else.
		uint movies=0;for(const auto &entry:archive.entries())if(entry.type==0x5f84f7c4)++movies;
		if(!parsed.movie || movies!=1 || stage!=1 || room!=6 || cut!=17)return false;
	}else if(!archive.readEntry(file,fields[2],data,error) || !decodeDepthTexture(data,sourceDepth,error))return false;
	if(!archive.readEntry(file,fields[1],data,error))return false;
	Graphics::Surface texture;
	if (!decodeTexture(data,texture,error)) { texture.free(); return false; }
	if(parsed.movie && fields[2]==archive.entries().size()){sourceDepth.width=texture.w;sourceDepth.height=texture.h;sourceDepth.values.resize(texture.w*texture.h);for(float &value:sourceDepth.values)value=1;}
	if (sourceDepth.width!=uint(texture.w) || sourceDepth.height!=uint(texture.h)) {
		error="Cinematic screen color/depth dimensions differ"; texture.free(); return false;
	}
	Graphics::Surface *scaled=nullptr;
	if (uint(texture.w)==kSceneWidth && uint(texture.h)==kSceneHeight) {
		image.copyFrom(texture);
		texture.free();
	} else {
		scaled=texture.scale(kSceneWidth,kSceneHeight,true); texture.free();
		if (!scaled) { error="Cannot allocate cinematic screen composition"; return false; }
	}
	Common::Array<byte> second;
	if (parsed.layers==2) {
		uint found=archive.entries().size(); const Common::String secondName=stem+"_001_BM_NOMIP";
		for (uint i=0;i<archive.entries().size();++i) if (archive.entries()[i].path==secondName && archive.entries()[i].type==0x241f5deb) {
			if (found!=archive.entries().size()) { if (scaled) { scaled->free(); delete scaled; } return false; }
			found=i;
		}
		Graphics::Surface other;
		if (found==archive.entries().size() || !archive.readEntry(file,found,data,error) || !decodeTexture(data,other,error) ||
		    uint(other.w)!=sourceDepth.width || uint(other.h)!=sourceDepth.height) {
			error="Cinematic alternate screen is missing, malformed or a different size";
			other.free(); if (scaled) { scaled->free(); delete scaled; } return false;
		}
		second.resize(kScenePixels*4);
		if (uint(other.w)==kSceneWidth && uint(other.h)==kSceneHeight) {
			for (uint y=0;y<kSceneHeight;++y) memcpy(second.data()+y*kScenePitch,other.getBasePtr(0,y),kScenePitch);
			other.free();
		} else {
			Graphics::Surface *resized=other.scale(kSceneWidth,kSceneHeight,true); other.free();
			if (!resized) { if (scaled) { scaled->free(); delete scaled; } return false; }
			for (uint y=0;y<kSceneHeight;++y) memcpy(second.data()+y*kScenePitch,resized->getBasePtr(0,y),kScenePitch);
			resized->free(); delete resized;
		}
	}
	Common::Array<float> values; values.resize(kScenePixels);
	if (sourceDepth.width==kSceneWidth && sourceDepth.height==kSceneHeight) {
		for (uint i=0;i<kScenePixels;++i) {
			const float value=sourceDepth.values[i]; values[i]=value==0 ? 1 : value;
		}
	} else {
		for (uint y=0;y<kSceneHeight;++y) for (uint x=0;x<kSceneWidth;++x) {
			const uint sx=MIN(sourceDepth.width-1,uint((x+0.5f)*sourceDepth.width/kSceneWidth));
			const uint sy=MIN(sourceDepth.height-1,uint((y+0.5f)*sourceDepth.height/kSceneHeight));
			const float value=sourceDepth.values[sy*sourceDepth.width+sx]; values[y*kSceneWidth+x]=value==0 ? 1 : value;
		}
	}
	if (scaled) { image.copyFrom(*scaled); scaled->free(); delete scaled; }
	depth=values; params=parsed; if (alternate) *alternate=second; error.clear(); return true;
}
} // namespace HD
} // namespace Reevengi
