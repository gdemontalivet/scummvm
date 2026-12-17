/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/gameover.h"
#include "engines/reevengi/hd/texture.h"
#include "common/file.h"
#include "common/fs.h"
#include "common/endian.h"
namespace Reevengi { namespace HD {
bool loadGameOverArt(const Common::Path &game,GameOverArt &art,Common::String &error){
	Common::File file;ArcIndex archive;Common::Array<byte> data;GameOverArt next;
	error="Cannot read the original death archive";
	if(!file.open(Common::FSNode(game.join("nativePC/arc/diedemo/dead.arc"))) || !archive.load(file,error))return false;
	const auto read=[&](const Common::String &name,uint type)->bool{
		for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path==name && archive.entries()[i].type==type)return archive.readEntry(file,i,data,error);
		error="Original death resource is absent: "+name;return false;
	};
	if(!read("camera\\dead\\dead",0x4c0db839) || !decodeSceneTimeline(data,next.timeline,error))return false;
	bool first=false,loop=false,title=false,flash=false;
	for(uint i=0;i<next.timeline.tracks.size();++i){const auto &track=next.timeline.tracks[i];
		if(track.kind==13)for(const auto &key:track.keys){
			if(key.resource=="effect\\e2d\\id\\l_id00_20"){next.first=key.frame;first=true;}
			if(key.resource=="effect\\e2d\\id\\l_id00_21"){next.loop=key.frame;loop=true;}
			if(key.resource=="effect\\e2d\\id\\l_id00_00"){next.titleStart=key.frame;title=true;}
		}
		if(track.kind==8 && track.name=="mColor" && track.parentOrSlot<next.timeline.tracks.size() && next.timeline.tracks[track.parentOrSlot].name=="ImagePlaneFilter"){next.flashTrack=i;flash=true;}
	}
	if(!first || !loop || !title || !flash || next.first>=next.loop || next.loop-next.first!=48 || next.timeline.frames!=360){error="Unsupported original death timeline";return false;}
	if(!read("effect\\tex\\id\\t_id00_20_000",0x4e397417) || data.size()!=72 || memcmp(data.data(),"EAN\0",4))return false;
	const uint width=READ_LE_UINT32(data.data()+24),height=READ_LE_UINT32(data.data()+28);
	if(!width || !height || height>width || width>512){error="Unsupported death effect UV rectangle";return false;}
	next.bloodRows=height*512/width;
	const auto texture=[&](const Common::String &name,SceneTexture &out,uint w,uint h)->bool{
		if(!read(name,0x241f5deb))return false;Graphics::Surface image;
		if(!decodeTexture(data,image,error))return false;
		if(uint(image.w)!=w || uint(image.h)!=h){image.free();error="Unsupported original death texture dimensions";return false;}
		out.width=w;out.height=h;out.pixels.resize(w*h);
		for(uint y=0;y<h;++y)for(uint x=0;x<w;++x){byte a,r,g,b;image.format.colorToARGB(READ_UINT32(image.getBasePtr(x,y)),a,r,g,b);out.pixels[y*w+x]=(uint32(a)<<24)|(uint32(r)<<16)|(uint32(g)<<8)|b;}
		image.free();return true;
	};
	if(!texture("effect\\tex\\id\\t_id00_01_BM",next.title,512,256))return false;
	next.blood.resize(84);
	for(uint i=0;i<84;++i)if(!texture(Common::String::format("effect\\tex\\id\\t_id00_20_%03u_BM",i+2),next.blood[i],512,512))return false;
	art=next;return true;
}
static void sprite(Graphics::Surface &screen,const SceneTexture &image,const Common::Rect &target,float opacity,uint rows=0){
	if(target.isEmpty() || image.pixels.empty())return;
	const uint srcH = rows ? rows : image.height;
	const float du = float(image.width) / MAX(1, int(target.width())), dv = float(srcH) / MAX(1, int(target.height()));
	const float clampedOpacity = CLIP(opacity, 0.f, 1.f);
	for(int y=MAX<int>(0,target.top);y<MIN<int>(screen.h,target.bottom);++y){
		const float sv = (y - target.top + 0.5f) * dv - 0.5f;
		const int y0 = CLIP<int>(int(floorf(sv)), 0, int(srcH) - 1), y1 = MIN<int>(y0 + 1, int(srcH) - 1);
		const uint fy = uint(CLIP<int>(int((sv - floorf(sv)) * 256.0f), 0, 256));
		uint32 *dstRow = static_cast<uint32 *>(screen.getBasePtr(0, y));
		for(int x=MAX<int>(0,target.left);x<MIN<int>(screen.w,target.right);++x){
			const float su = (x - target.left + 0.5f) * du - 0.5f;
			const int x0 = CLIP<int>(int(floorf(su)), 0, int(image.width) - 1), x1 = MIN<int>(x0 + 1, int(image.width) - 1);
			const uint fx = uint(CLIP<int>(int((su - floorf(su)) * 256.0f), 0, 256));
			const uint w00=(256-fx)*(256-fy), w10=fx*(256-fy), w01=(256-fx)*fy, w11=fx*fy;
			const uint32 p00=image.pixels[y0*image.width+x0], p10=image.pixels[y0*image.width+x1];
			const uint32 p01=image.pixels[y1*image.width+x0], p11=image.pixels[y1*image.width+x1];
			const uint pa=(((p00>>24)&255)*w00+((p10>>24)&255)*w10+((p01>>24)&255)*w01+((p11>>24)&255)*w11+32768)>>16;
			const uint a=uint(pa * clampedOpacity);
			if(!a)continue;
			const uint pr=(((p00>>16)&255)*w00+((p10>>16)&255)*w10+((p01>>16)&255)*w01+((p11>>16)&255)*w11+32768)>>16;
			const uint pg=(((p00>>8)&255)*w00+((p10>>8)&255)*w10+((p01>>8)&255)*w01+((p11>>8)&255)*w11+32768)>>16;
			const uint pb=((p00&255)*w00+(p10&255)*w10+(p01&255)*w01+(p11&255)*w11+32768)>>16;
			byte r,g,b;screen.format.colorToRGB(dstRow[x],r,g,b);
			dstRow[x]=screen.format.RGBToColor((pr*a+r*(255-a))/255,(pg*a+g*(255-a))/255,(pb*a+b*(255-a))/255);
		}
	}
}
void drawGameOver(Graphics::Surface &screen,const GameOverArt &art,float frame){
	// Keep the last gameplay view under the effect. The retail camera,
	// color corrector and particle transforms are a separate renderer task.
	const float dark=MIN(1.f,frame/50.f)*.88f;
	Math::Vector4d flash;bool applied=false;sceneTimelineVector(art.timeline.tracks[art.flashTrack],frame,-1,flash,applied);
	const float white=applied ? CLIP(flash.w(),0.f,1.f) : 0;
	for(int y=0;y<screen.h;++y)for(int x=0;x<screen.w;++x){byte r,g,b;screen.format.colorToRGB(READ_UINT32(screen.getBasePtr(x,y)),r,g,b);
		WRITE_UINT32(screen.getBasePtr(x,y),screen.format.RGBToColor(byte(r*(1-dark)*(1-white)+255*white),byte(g*(1-dark)*(1-white)+255*white),byte(b*(1-dark)*(1-white)+255*white)));}
	if(frame>=art.first && frame<art.timeline.frames && !art.blood.empty()){
		const uint index=frame<art.loop ? MIN<uint>(47,uint(frame-art.first)) : 48+uint(frame-art.loop)%36;
		const int w=screen.w,h=w*art.bloodRows/512;
		// The EAN uses only the upper 512x358 region; these frames already
		// contain the animated lettering. Do not draw a second title over it.
		sprite(screen,art.blood[index],Common::Rect(0,(screen.h-h)/2,w,(screen.h+h)/2),1,art.bloodRows);
	}
	if(frame>=art.timeline.frames){const int w=screen.w*4/5,h=w/2;
		sprite(screen,art.title,Common::Rect((screen.w-w)/2,(screen.h-h)/2,(screen.w+w)/2,(screen.h+h)/2),1);}
}
} }
