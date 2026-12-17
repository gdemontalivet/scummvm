/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/ambience.h"
#include "engines/reevengi/hd/texture.h"
#include "common/endian.h"
#include "common/file.h"
#include "common/fs.h"
namespace Reevengi { namespace HD {
// Source88e550/88ea20: body-relative packed emitter offsets. Sourceae7a80
// reads half extents at type+1c0/1c8; a9e1c0 selects a random EAN start.
// The supported profile is the installed study fire: one static XY billboard,
// centered origin, fixed size/color, a looping sequence, no curves/velocity.
bool decodeFlameSprite(const Common::Array<byte> &data,FlameSprite &sprite,Common::String &error) {
 const auto fail=[&](){error="Unsupported or truncated original fireplace EFL sprite";return false;};
 if(data.size()<64 || memcmp(data.data(),"EFL\0",4) || READ_LE_UINT32(data.data()+4)!=0x20120306 ||
    READ_LE_UINT32(data.data()+8)!=data.size()-48 || READ_LE_UINT16(data.data()+16)!=1 || READ_LE_UINT16(data.data()+18)!=1)return fail();
 const uint type=READ_LE_UINT32(data.data()+52),offset=48+(type>>8);
 if((type&255)!=2 || offset>data.size() || data.size()-offset<0x1f0)return fail();
 const byte *p=data.data()+offset;
 const uint table=READ_LE_UINT16(data.data()+16)*16;
 if(table>data.size()-52)return fail();
 const uint group=READ_LE_UINT32(data.data()+48+table);
 if(group>data.size()-48 || data.size()-48-group<0x70)return fail();
 const byte *g=data.data()+48+group;
 if(READ_LE_UINT32(g)!=0x20400400 || READ_LE_UINT32(g+4)!=0x28)return fail();
 for(uint i=0;i<3;++i)if(READ_LE_FLOAT32(g+8+i*8)!=1 || READ_LE_FLOAT32(g+12+i*8)!=0 || READ_LE_FLOAT32(g+0x30+i*4)!=0)return fail();
 if(READ_LE_FLOAT32(g+0x3c)!=1 || READ_LE_UINT16(g+0x68) || READ_LE_UINT16(g+0x6a) || READ_LE_UINT16(g+0x6c) || READ_LE_UINT16(g+0x6e))return fail();
 // ae69f0/acff20/9d8270: full camera alignment1, XY plane4, centered pivot0.
 if(READ_LE_UINT32(p+0x1a0)!=0x100644 || READ_LE_UINT32(p+0x50)!=3 || READ_LE_UINT32(p+0x44) || READ_LE_UINT32(p+0x38) || READ_LE_UINT32(p+0x1ac) || READ_LE_UINT32(p+0x1b0) || READ_LE_UINT32(p+0x1b4) ||
    READ_LE_FLOAT32(p+0x2c)!=0 || READ_LE_FLOAT32(p+0x30)!=0 || READ_LE_FLOAT32(p+0x34)!=0 ||
    READ_LE_FLOAT32(p+0x1c4)!=0 || READ_LE_FLOAT32(p+0x1cc)!=0 || READ_LE_FLOAT32(p+0x1d0)!=0 || READ_LE_FLOAT32(p+0x1d8)!=0)return fail();
 for(uint i=0;i<4;++i)if(READ_LE_FLOAT32(p+0x1e0+i*4)!=1)return fail();
 for(uint at=0x170;at<0x1a0;at+=4)if(READ_LE_FLOAT32(p+at)!=0)return fail();
 FlameSprite next;next.enabled=true;next.fps=READ_LE_FLOAT32(data.data()+12);next.speed=READ_LE_FLOAT32(p+0x58);
 next.halfWidth=READ_LE_FLOAT32(p+0x1c0);next.halfHeight=READ_LE_FLOAT32(p+0x1c8);
 next.particleScale=READ_LE_FLOAT32(p+0x28);
 next.emitterOffset=Math::Vector3d(READ_LE_FLOAT32(g+0x20),READ_LE_FLOAT32(g+0x24),READ_LE_FLOAT32(g+0x28));
 if(!(next.particleScale>0 && next.particleScale<=16 && next.emitterOffset.length()<=1024))return fail();
 next.firstFrame=READ_LE_UINT16(p+0x54);next.randomFrames=READ_LE_UINT16(p+0x56);
 if(!(next.fps>0 && next.fps<=120 && next.speed>0 && next.speed<=16 && next.halfWidth>0 && next.halfWidth<=1024 && next.halfHeight>0 && next.halfHeight<=1024) || next.firstFrame+next.randomFrames>255)return fail();
 const auto name=[&](uint at,Common::String &out)->bool{
  for(uint i=0;i<64;++i){const byte c=p[at+i];if(!c)return !out.empty();if(c<32 || c>126)return false;out+=char(c);}return false;
 };
 if(!name(0x70,next.texture) || !name(0x130,next.animation) || next.texture!=next.animation+"_BM")return fail();
 sprite=next;error.clear();return true;
}
uint flameSpriteFrame(const FlameSprite &sprite,float frame,float coefficient,uint phase,uint count) {
 if(!count || !(frame>=0 && frame<=1.e10f) || !(coefficient>=0 && coefficient<=16))return 0;
 // Visual-only phase: never consume combat/puzzle RNG. The source chooses a
 // random initial frame in [first,first+randomFrames], then loops all EAN cells.
 const uint start=sprite.firstFrame+phase%(sprite.randomFrames+1);
 const double elapsed=double(frame)*coefficient*sprite.speed*sprite.fps/30.;
 return (uint64(elapsed)+start)%count;
}
bool flameSpriteQuad(const RoomFlame &flame,const FlameSprite &sprite,const RoomProjection &projection,ProjectedPoint (&corners)[4]) {
 // Root78ce50/78d510 order4 is qY*qX*qZ. ab2570 applies emitter
 // scale to each basis column before ae1a00 adds the camera-facing basis.
 const float cx=cosf(flame.angle.x()),sx=sinf(flame.angle.x());
 const float cy=cosf(flame.angle.y()),sy=sinf(flame.angle.y());
 const float cz=cosf(flame.angle.z()),sz=sinf(flame.angle.z());
 const auto rotate=[&](float x,float y,float z){
  const float zx=cz*x-sz*y,zy=sz*x+cz*y;
  const float xy=cx*zy-sx*z,xz=sx*zy+cx*z;
  return Math::Vector3d(cy*zx+sy*xz,xy,-sy*zx+cy*xz);
 };
 const Math::Vector3d center=flame.position+rotate(sprite.emitterOffset.x()*flame.scale.x(),sprite.emitterOffset.y()*flame.scale.y(),sprite.emitterOffset.z()*flame.scale.z());
 for(uint i=0;i<4;++i){
  const float x=(i&1 ? 1:-1)*sprite.halfWidth*flame.scale.x()*sprite.particleScale;
  const float y=(i&2 ? -1:1)*sprite.halfHeight*flame.scale.y()*sprite.particleScale;
  if(!projection.projectBillboard(center,rotate(x,y,0),corners[i]))return false;
 }
 return true;
}
static uint32 flameCellSample(const FlameAtlas &atlas,const Common::Rect &source,float u,float v) {
 const float tx=CLIP(source.left+u*source.width(),source.left+.5f,source.right-.5f);
 const float ty=CLIP(source.top+v*source.height(),source.top+.5f,source.bottom-.5f);
 return sampleSceneTexture(atlas.texture,tx/atlas.texture.width,ty/atlas.texture.height,true);
}
static void blendFlamePixel(Graphics::Surface &image,int x,int y,uint32 pixel,const RoomFlame &flame) {
 const uint a=uint((pixel>>24)*flame.alpha*((flame.color>>24)&255)/255.f);if(!a)return;
 byte r,g,b;image.format.colorToRGB(READ_UINT32(image.getBasePtr(x,y)),r,g,b);
 WRITE_UINT32(image.getBasePtr(x,y),image.format.RGBToColor((((pixel>>16)&255)*(flame.color&255)*a/255+r*(255-a))/255,(((pixel>>8)&255)*((flame.color>>8)&255)*a/255+g*(255-a))/255,((pixel&255)*((flame.color>>16)&255)*a/255+b*(255-a))/255));
}
static void drawFireSprite(Graphics::Surface &image,const RoomProjection &projection,const Common::Array<float> &depth,const RoomFlame &flame,const FlameAtlas &atlas,const Common::Rect &source) {
 ProjectedPoint p[4];if(!flameSpriteQuad(flame,atlas.sprite,projection,p))return;
 float left=p[0].x,right=left,top=p[0].y,bottom=top;
 for(uint i=1;i<4;++i){left=MIN(left,p[i].x);right=MAX(right,p[i].x);top=MIN(top,p[i].y);bottom=MAX(bottom,p[i].y);}
 const auto edge=[](const ProjectedPoint &a,const ProjectedPoint &b,float x,float y){return (x-a.x)*(b.y-a.y)-(y-a.y)*(b.x-a.x);};
 const uint tris[2][3]={{0,1,2},{2,1,3}};
 for(int y=MAX(0,int(floorf(top)));y<MIN<int>(image.h,ceilf(bottom));++y)for(int x=MAX(0,int(floorf(left)));x<MIN<int>(image.w,ceilf(right));++x){
  for(const auto &t:tris){
   const float area=edge(p[t[0]],p[t[1]],p[t[2]].x,p[t[2]].y);if(fabsf(area)<.00001f)continue;
   const float a=edge(p[t[1]],p[t[2]],x+.5f,y+.5f)/area,b=edge(p[t[2]],p[t[0]],x+.5f,y+.5f)/area,c=1-a-b;
   if(a<-.000001f || b<-.000001f || c<-.000001f)continue;
   const float q=a/p[t[0]].z+b/p[t[1]].z+c/p[t[2]].z;
   if(!(q>0) || projection.depth(1/q)>depth[y*image.w+x]+.0001f)break;
   float u=(a*(t[0]&1)/p[t[0]].z+b*(t[1]&1)/p[t[1]].z+c*(t[2]&1)/p[t[2]].z)/q;
   float v=(a*(t[0]>>1)/p[t[0]].z+b*(t[1]>>1)/p[t[1]].z+c*(t[2]>>1)/p[t[2]].z)/q;
   if(flame.flipX)u=1-u;if(flame.flipY)v=1-v;
   blendFlamePixel(image,x,y,flameCellSample(atlas,source,u,v),flame);break;
  }
 }
}
// Source4954c0: common SST effects are enabled by explicit room camera lists.
// They can coexist with a camera-specific placement; presence is not a fallback
// selector. Preserve the source hall list's repeated22 and omitted32.
bool roomFlameVisible(uint stage,uint room,int placementCut,uint camera){
	if(placementCut==int(camera))return true;if(placementCut!=-1)return false;
	if(stage==3 && room==0x19){static const uint cuts[]={1,2,3,4,5,6,7,8,9,15,16,17,20,21};for(uint cut:cuts)if(cut==camera)return true;return false;}
	if(stage!=1)return false;
	static const uint hall[]={1,2,3,4,5,8,9,10,11,12,13,15,16,18,19,20,22,23,24,25,27,28,29,30,31,22,33,34,35,36,37,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59};
	static const uint dining[]={10,11,13,14,15,16,17,18,20,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38};
	if(room==6){for(uint cut:hall)if(cut==camera)return true;}
	else if(room==5){for(uint cut:dining)if(cut==camera)return true;}
	return false;
}
bool hallCandleWick(const RoomFlame &flame,uint cut,float &x,float &y) {
	// Bounded visual calibration against the unmodified r10600/r10614 HD backdrops.
	// These are wick locations, not recovered EFL transforms. Match the source
	// position rather than its array index; unrecognized placements are unaffected.
	// The source effects/transforms remain untouched; these observed wick
	// positions correct only the explicitly measured camera placements.
	if((cut!=0 && cut!=14) || flame.cut!=int(cut) || (flame.effect!=0x1003038 && flame.effect!=0x1003138))return false;
	static const struct {uint cut;float px,py,pz,x,y;} anchors[]={
		{ 0, -176.0000000f, 481.9898071f, -18.5000000f, 13, 147 },
		{ 0, 202.3222046f, 501.4898071f, -60.6716690f, 301, 120 },
		{ 0, 228.8847046f, 481.9898071f, -77.0327530f, 311, 134 },
		{ 0, 198.3282928f, 501.4898071f, -83.3222427f, 290, 120 },
		{ 0, 181.9673004f, 481.9898071f, -109.8846970f, 270, 134 },
		{ 0, 179.6717072f, 501.4898071f, -56.6777611f, 290, 120 },
		{ 0, 149.1152954f, 481.9898071f, -62.9672508f, 270, 134 },
		{ 0, -162.5000000f, 500.5000000f, -47.5000000f, 13, 127 },
		{ 0, 614.4461060f, 520.5048218f, 174.2967987f, 582, 107 },
		{ 0, 615.1793213f, 522.0427856f, 126.0020981f, 565, 107 },
		{ 0, 607.5526123f, 522.8428955f, 159.8975983f, 576, 107 },
		{ 0, 603.5764771f, 521.6636963f, 147.5433960f, 570, 107 },
		{ 0, 609.6765137f, 523.8131714f, 136.8746948f, 568, 107 },
		{ 0, -133.5000000f, 481.9898071f, -59.0000000f, 46, 144 },
		{ 0, -162.5000000f, 500.5000000f, -70.5000000f, 6, 126 },
		{ 0, 615.2606201f, 480.7457886f, -298.5132141f, 388, 124 },
		{ 0, 614.3685913f, 479.2077942f, -250.1549988f, 399, 124 },
		{ 0, 603.4830933f, 480.3666077f, -276.9643860f, 391, 124 },
		{ 0, 609.7072754f, 482.5162048f, -287.8564148f, 390, 124 },
		{ 0, 607.5750122f, 481.5458069f, -264.8063049f, 396, 124 },
		{ 0, 196.0326996f, 481.9898071f, -30.1152897f, 311, 134 },
		{ 0, 175.6777954f, 501.4898071f, -79.3283310f, 279, 121 },
		{ 14, -125.5000000000f, 708.0000000000f, -501.7500000000f, 123.0f, 416.0f },
		{ 14, -148.1405944824f, 708.0000000000f, -501.7500000000f, 97.0f, 455.0f },
		{ 14, -125.5000000000f, 708.0000000000f, -479.0000000000f, 189.0f, 413.0f },
		{ 14, -148.5000000000f, 707.0000000000f, -479.5000000000f, 171.0f, 452.0f },
		{ 14, 130.9765930176f, 704.3671875000f, -502.5000000000f, 243.5f, 240.0f },
		{ 14, 127.2656021118f, 705.6641235352f, -479.5000000000f, 273.0f, 240.0f },
		{ 14, 151.6015930176f, 706.6953125000f, -502.3438110352f, 248.5f, 232.0f },
		{ 14, 148.5000000000f, 707.0000000000f, -479.5000000000f, 276.5f, 232.0f },
	};
	for(const auto &a:anchors) {
		if(a.cut==cut && fabsf(flame.position.x()-a.px)<.0001f && fabsf(flame.position.y()-a.py)<.0001f && fabsf(flame.position.z()-a.pz)<.0001f) {
			x=a.x;y=a.y;return true;
		}
	}
	return false;
}
static bool westStairCandleWick(const RoomFlame &flame,uint cut,float &x,float &y){
 // Four wall candles measured in the unmodified r10108 background. Keep
 // this bounded camera correction separate from the unfinished EFL transform.
 if(cut!=8 || flame.cut!=8 || (flame.effect!=0x1003038 && flame.effect!=0x1003138))return false;
 static const struct {float px,py,pz,x,y;} anchors[]={
  {-92.5000000000f,612.2000122070f,48.0000000000f,647.5f,156.0f},
  {-137.1002960205f,612.5000000000f,477.9598083496f,74.5f,156.0f},
  {-101.0000000000f,609.5000000000f,472.0000000000f,47.0f,159.0f},
  {-129.8000030518f,610.0000000000f,51.5000000000f,638.5f,160.0f},
 };
 for(const auto &a:anchors)if(fabsf(flame.position.x()-a.px)<.0001f && fabsf(flame.position.y()-a.py)<.0001f && fabsf(flame.position.z()-a.pz)<.0001f){x=a.x;y=a.y;return true;}
 return false;
}
static Common::Rect candleRasterBoundsBasis(float x,float y,float width,float height,float cs,float sn,uint canvasWidth,uint canvasHeight) {
 // The inverse texture transform below admits exactly this rotated quad.
 // A square of side |width|+height also encloses it, but scans substantial
 // empty space for the many narrow, nearly upright mansion candle flames.
 cs=fabsf(cs);sn=fabsf(sn);
 const float halfWidth=(fabsf(width)*cs+height*sn)*.5f;
 const float halfHeight=(fabsf(width)*sn+height*cs)*.5f;
 return Common::Rect(CLIP<int>(int(floorf(x-halfWidth)),0,canvasWidth),
                     CLIP<int>(int(floorf(y-halfHeight)),0,canvasHeight),
                     CLIP<int>(int(ceilf(x+halfWidth)),0,canvasWidth),
                     CLIP<int>(int(ceilf(y+halfHeight)),0,canvasHeight));
}
Common::Rect candleRasterBounds(float x,float y,float width,float height,float angle,uint canvasWidth,uint canvasHeight) {
 return candleRasterBoundsBasis(x,y,width,height,cosf(angle),sinf(angle),canvasWidth,canvasHeight);
}
bool loadRoomFlames(const Common::Path &game,uint stage,uint room,RoomFlames &flames,Common::String &error){
	Common::File file;ArcIndex arc;Common::Array<byte> data;RoomFlames next;next.stage=stage;next.room=room;
	if(!file.open(Common::FSNode(game.join(Common::String::format("nativePC/arc/room/st%02u/r%u%02x.arc",stage,stage,room)))) || !arc.load(file,error))return false;
	const auto read=[&](const Common::String &path,uint type)->bool{for(uint i=0;i<arc.entries().size();++i)if(arc.entries()[i].path==path && arc.entries()[i].type==type)return arc.readEntry(file,i,data,error);error="Missing original room flame resource: "+path;return false;};
	const Common::String table=Common::String::format("room\\sst\\r%u%02x",stage,room);bool present=false;
	for(const auto &entry:arc.entries())if(entry.path==table && entry.type==0x730e8ba3)present=true;
	// A room without an SST has no static flame placements. A present but
	// malformed table or missing required atlas still refuses publication.
	if(!present){flames=next;error.clear();return true;}
	if(!read(table,0x730e8ba3) || !decodeRoomFlames(data,next.placements,error,stage==2 && room==0x0b)){error=table+": "+error;return false;}
	const auto atlas=[&](const char *name,FlameAtlas &out)->bool{
		const Common::String path=Common::String(name).contains("\\") ? Common::String(name) : Common::String("effect\\tex\\st\\")+name;
		if(!read(path+"_BM",0x241f5deb))return false;Graphics::Surface image;if(!decodeTexture(data,image,error))return false;
		out.texture.width=image.w;out.texture.height=image.h;out.texture.pixels.resize(image.w*image.h);
		for(int y=0;y<image.h;++y)for(int x=0;x<image.w;++x){byte a,r,g,b;image.format.colorToARGB(READ_UINT32(image.getBasePtr(x,y)),a,r,g,b);out.texture.pixels[y*image.w+x]=(uint32(a)<<24)|(uint32(r)<<16)|(uint32(g)<<8)|b;}image.free();
		if(!read(path,0x4e397417) || data.size()<48 || memcmp(data.data(),"EAN\0",4))return false;
		const uint count=READ_LE_UINT16(data.data()+20);if(!count || count>256 || 48+count*24!=data.size())return false;
		for(uint i=0;i<count;++i){const byte *p=data.data()+48+i*24;const uint x=READ_LE_UINT16(p),y=READ_LE_UINT16(p+2),w=READ_LE_UINT16(p+4),h=READ_LE_UINT16(p+6);
			if(!w || !h || x+w>out.texture.width || y+h>out.texture.height)return false;out.frames.push_back(Common::Rect(x,y,x+w,y+h));}
		return true;
	};
	bool candle=false,fire=false,tall=false,study=false;for(const auto &p:next.placements){candle|=p.effect==0x1003038 || p.effect==0x1003138;fire|=p.effect==0x1003632;tall|=p.effect==0x1003832;study|=p.effect==0x1003238;}
	if((candle && !atlas("t_g80",next.candle)) || (fire && !atlas("t_26_fire03",next.fire)) || (tall && !atlas("t_28_fire01",next.fireTall)))return false;
 if(study){
  FlameSprite sprite;
  if(!read("effect\\efl\\st\\82\\l_st_82_b01",0x6d5ae854) || !decodeFlameSprite(data,sprite,error) || !atlas(sprite.animation.c_str(),next.fire))return false;
  if(sprite.firstFrame+sprite.randomFrames>=next.fire.frames.size()){error="Fireplace EFL start exceeds original EAN";return false;}
  next.fire.sprite=sprite;
 }
	flames=next;error.clear();return true;
}
void drawRoomFlames(Graphics::Surface &image,const RoomProjection &projection,const Common::Array<float> &depth,uint cut,const RoomFlames &flames){
	if(depth.size()!=uint(image.w*image.h))return;
	for(uint i=0;i<flames.placements.size();++i){const RoomFlame &flame=flames.placements[i];
		if(!roomFlameVisible(flames.stage,flames.room,flame.cut,cut))continue;
		const FlameAtlas &atlas=flame.effect==0x1003632 || flame.effect==0x1003238 ? flames.fire : flame.effect==0x1003832 ? flames.fireTall : flames.candle;
		if(atlas.frames.empty())continue;
		const uint frame=uint(flames.frame*flame.speed);const uint start=MIN<uint>(flame.loop,atlas.frames.size()-1);
		uint sample=frame<atlas.frames.size() ? frame : start+(frame-start)%(atlas.frames.size()-start);
  if(atlas.sprite.enabled){
   uint phase=2166136261U;for(uint c=0;c<3;++c){const float v=flame.position.getData()[c];uint32 bits;memcpy(&bits,&v,4);phase=(phase^bits)*16777619U;}
   sample=flameSpriteFrame(atlas.sprite,flames.frame,flame.speed,phase,atlas.frames.size());
  }
  const auto &source=atlas.frames[sample];
  if(atlas.sprite.enabled){drawFireSprite(image,projection,depth,flame,atlas,source);continue;}
		ProjectedPoint center,top;if(!projection.project(flame.position,center) || !projection.project(flame.position+Math::Vector3d(0,source.height()*flame.scale.y(),0),top))continue;
		const float h=MAX(1.f,fabsf(top.y-center.y));
  const float w=h*source.width()/source.height()*flame.scale.x()/flame.scale.y();
  if(!(fabsf(w)>0 && h>0))continue;
		if(fabsf(w)>image.w*2 || h>image.h*2)continue;
		const float z=projection.depth(center.z),cs=cosf(flame.angle.z()),sn=sinf(flame.angle.z());
		float wickX,wickY;
		if(flames.stage==1 && ((flames.room==6 && hallCandleWick(flame,cut,wickX,wickY)) ||
                         (flames.room==1 && westStairCandleWick(flame,cut,wickX,wickY)))) {
			// The blue base of t_g80 is near cell (64,123). Keep that point
			// fixed while the authored Z rotation and atlas animation play.
			center.x=wickX*image.w/800.f+.46f*h*sn;
			center.y=wickY*image.h/600.f-.46f*h*cs;
		}
		// Signed source X scale mirrors the quad, independently of the
		// explicit texture flip. r306 authors both and they cancel each other.
		const Common::Rect bounds=candleRasterBoundsBasis(center.x,center.y,w,h,cs,sn,image.w,image.h);
		for(int y=bounds.top;y<bounds.bottom;++y)for(int x=bounds.left;x<bounds.right;++x){const float dx=x+.5f-center.x,dy=y+.5f-center.y;float u=(dx*cs+dy*sn)/w+.5f,v=(-dx*sn+dy*cs)/h+.5f;
			if(u<0 || u>=1 || v<0 || v>=1 || z>depth[y*image.w+x]+.0001f)continue;if(flame.flipX)u=1-u;if(flame.flipY)v=1-v;
			const uint sx=source.left+MIN<uint>(source.width()-1,uint(u*source.width())),sy=source.top+MIN<uint>(source.height()-1,uint(v*source.height()));const uint32 pixel=atlas.texture.pixels[sy*atlas.texture.width+sx];
			const uint a=uint((pixel>>24)*flame.alpha*((flame.color>>24)&255)/255.f);if(!a)continue;byte r,g,b;image.format.colorToRGB(READ_UINT32(image.getBasePtr(x,y)),r,g,b);
			// Native alpha composition; full original EFL/material blend execution remains pending.
			WRITE_UINT32(image.getBasePtr(x,y),image.format.RGBToColor((((pixel>>16)&255)*(flame.color&255)*a/255+r*(255-a))/255,(((pixel>>8)&255)*((flame.color>>8)&255)*a/255+g*(255-a))/255,((pixel&255)*((flame.color>>16)&255)*a/255+b*(255-a))/255));
		}
	}
}
} }
