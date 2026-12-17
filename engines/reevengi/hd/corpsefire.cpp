/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/corpsefire.h"
#include "engines/reevengi/hd/texture.h"
#include "common/endian.h"
#include "common/file.h"
#include "common/fs.h"
#include <cmath>

namespace Reevengi { namespace HD {
static bool corpseFinite(float value,float bound=1000000) { return value>=-bound && value<=bound; }
bool decodeCorpseFireEffect(const Common::Array<byte> &data,CorpseFireAssets &assets,Common::String &error) {
	error="Unsupported original corpse-fire EFL profile";
	if(data.size()!=3664 || memcmp(data.data(),"EFL\0",4) || READ_LE_UINT32(data.data()+4)!=0x20120306 ||
		READ_LE_UINT32(data.data()+8)!=3616 || READ_LE_FLOAT32(data.data()+12)!=30 ||
		READ_LE_UINT16(data.data()+16)!=8 || READ_LE_UINT16(data.data()+18)!=5) return false;
	CorpseFireAssets next;
	const int bones[5]={16,20,1,1,-1};
	for(uint i=0;i<5;++i) {
		const uint offset=48+READ_LE_UINT32(data.data()+48+8*16+i*4);
		if(offset>data.size()-112) return false;
		const byte *g=data.data()+offset;
		if(READ_LE_UINT32(g)!=(0x20400400U|i) || READ_LE_UINT32(g+4)!=(i==4 ? 0x28U:0x20U) ||
			int32(READ_LE_UINT32(g+0x2c))!=bones[i]) return false;
		for(uint j=0;j<3;++j) if(READ_LE_FLOAT32(g+8+j*8)!=1 || READ_LE_FLOAT32(g+12+j*8)!=0) return false;
		CorpseFireGroup group; group.bone=bones[i];
		group.offset=Math::Vector3d(READ_LE_FLOAT32(g+0x20),READ_LE_FLOAT32(g+0x24),READ_LE_FLOAT32(g+0x28));
		if(group.offset!=Math::Vector3d(0,i<2 ? -25 : i==4 ? 50:0,0)) return false;
		if(READ_LE_FLOAT32(g+0x30)!=0 || READ_LE_FLOAT32(g+0x34)!=(i==3 ? -1.f:0.f) ||
			READ_LE_FLOAT32(g+0x38)!=0 || (i==3 ? fabsf(READ_LE_FLOAT32(g+0x3c))>.000001f:READ_LE_FLOAT32(g+0x3c)!=1)) return false;
		group.mirrorX=i==3;
		next.groups.push_back(group);
	}
	const uint groupIds[8]={0,0,1,1,2,2,3,4};
	for(uint i=0;i<8;++i) {
		const byte *record=data.data()+48+i*16;
		const uint packed=READ_LE_UINT32(record+4),offset=48+(packed>>8),type=packed&255;
		if((READ_LE_UINT32(record)&255)!=groupIds[i] || type!=(i==7 ? 10U:0U)) return false;
		if(i==7) continue; // Actual type10 light; no fabricated native point light.
		if(offset>data.size()-0x1a0) return false;
		const byte *p=data.data()+offset;
		CorpseFireLayer layer; layer.group=groupIds[i];layer.atlas=(i==0 || i==2 || i==4) ? 0:1;
		const char *stem=layer.atlas ? "effect\\tex\\cm\\t_cm04_00":"effect\\tex\\cm\\t_cm05_02";
		const Common::String animation(stem),texture=animation+"_BM";
		if(!memchr(p+0x70,0,64) || !memchr(p+0x130,0,64) || Common::String((const char *)p+0x70)!=texture ||
			Common::String((const char *)p+0x130)!=animation) return false;
		layer.bank=p[0x52];layer.first=READ_LE_UINT16(p+0x54);layer.randomFrames=READ_LE_UINT16(p+0x56);
		layer.speed=READ_LE_FLOAT32(p+0x58);layer.width=READ_LE_UINT32(p+0x60);layer.height=READ_LE_UINT32(p+0x64);
		layer.scale=READ_LE_FLOAT32(p+0x28);layer.randomScale=READ_LE_FLOAT32(p+0x2c);
		layer.growth=READ_LE_FLOAT32(p+0x30);layer.randomGrowth=READ_LE_FLOAT32(p+0x34);
		layer.angle=READ_LE_FLOAT32(p+0x170);layer.randomAngle=READ_LE_FLOAT32(p+0x174);
		layer.angularSpeed=READ_LE_FLOAT32(p+0x178);layer.randomAngularSpeed=READ_LE_FLOAT32(p+0x17c);
		layer.color=(uint32(p[0x4b])<<24)|(uint32(p[0x48])<<16)|(uint32(p[0x49])<<8)|p[0x4a];
		if(layer.bank!=(layer.atlas ? 1U:0U) || layer.first!=(layer.atlas ? 20U:0U) ||
			layer.randomFrames!=(layer.atlas ? 2U:5U) || layer.width!=(layer.atlas ? 36U:64U) || layer.height!=layer.width ||
			layer.speed!=(i==6 ? 1.f:.5f) || !(layer.scale>0 && layer.scale<=1) || !(layer.randomScale>=0 && layer.randomScale<=1) ||
			!(layer.growth>=0 && layer.growth<=.1f) || !(layer.randomGrowth>=0 && layer.randomGrowth<=.1f) ||
			!corpseFinite(layer.angle,7) || !corpseFinite(layer.randomAngle,7) || !corpseFinite(layer.angularSpeed,1) ||
			!corpseFinite(layer.randomAngularSpeed,1)) return false;
		next.layers.push_back(layer);
	}
	assets=next;error.clear();return true;
}
static bool corpseRead(Common::SeekableReadStream &file,const ArcIndex &arc,const Common::String &name,uint32 type,
	Common::Array<byte> &bytes,Common::String &error) {
	uint found=arc.entries().size();
	for(uint i=0;i<arc.entries().size();++i) if(arc.entries()[i].path==name && arc.entries()[i].type==type) {
		if(found!=arc.entries().size()) { error="Duplicate corpse-fire resource";return false; } found=i;
	}
	if(found==arc.entries().size()) { error="Original corpse-fire resource absent: "+name;return false; }
	return arc.readEntry(file,found,bytes,error);
}
static bool corpseAtlas(Common::SeekableReadStream &file,const ArcIndex &arc,const char *stem,CorpseFireAtlas &atlas,Common::String &error) {
	Common::Array<byte> bytes;Graphics::Surface texture;
	if(!corpseRead(file,arc,Common::String(stem)+"_BM",0x241f5deb,bytes,error) || !decodeTexture(bytes,texture,error)) return false;
	if(texture.w!=1024 || (texture.h!=512 && texture.h!=1024)) { texture.free();error="Unexpected corpse-fire atlas dimensions";return false; }
	CorpseFireAtlas next;next.texture.width=texture.w;next.texture.height=texture.h;next.texture.pixels.resize(texture.w*texture.h);
	for(int y=0;y<texture.h;++y) for(int x=0;x<texture.w;++x) {
		byte a,r,g,b;texture.format.colorToARGB(READ_UINT32(texture.getBasePtr(x,y)),a,r,g,b);
		next.texture.pixels[y*texture.w+x]=(uint32(a)<<24)|(uint32(r)<<16)|(uint32(g)<<8)|b;
	}
	texture.free();
	if(!corpseRead(file,arc,stem,0x4e397417,bytes,error)) return false;
	error="Invalid corpse-fire EAN cells";
	if(bytes.size()<48 || memcmp(bytes.data(),"EAN\0",4) || READ_LE_UINT32(bytes.data()+4)!=0x20120224 ||
		READ_LE_UINT32(bytes.data()+8)!=bytes.size()-16) { error="Invalid corpse-fire EAN";return false; }
	const uint banks=READ_LE_UINT32(bytes.data()+12),expected=next.texture.height==512 ? 1:3;
	if(banks!=expected || 16+banks*32>bytes.size()) { error="Unexpected corpse-fire EAN bank count";return false; }
	for(uint bank=0;bank<banks;++bank) {
		const byte *p=bytes.data()+16+bank*32;const uint offset=READ_LE_UINT32(p),count=READ_LE_UINT16(p+4);
		if(count!=(expected==1 ? 22U:bank==0 ? 24U:30U) || offset<banks*32 || offset>bytes.size()-16 || count>(bytes.size()-16-offset)/24) return false;
		Common::Array<Common::Rect> frames;
		for(uint i=0;i<count;++i) {
			p=bytes.data()+16+offset+i*24;const uint x=READ_LE_UINT16(p),y=READ_LE_UINT16(p+2),w=READ_LE_UINT16(p+4),h=READ_LE_UINT16(p+6);
			if(!w || !h || x+w>next.texture.width || y+h>next.texture.height) return false;
			frames.push_back(Common::Rect(x,y,x+w,y+h));
		}
		next.banks.push_back(frames);
	}
	atlas=next;return true;
}
bool loadCorpseFire(const Common::Path &game,const Common::String &modelName,CorpseFireAssets &assets,Common::String &error) {
	if(modelName!="em10" && modelName!="em11" && modelName!="em12" && modelName!="em15" && modelName!="em16" &&
		modelName!="em17" && modelName!="em18" && modelName!="em19" && modelName!="em1a" && modelName!="em1b" && modelName!="em50" && modelName!="em51" && modelName!="em52" && modelName!="em55") {
		error="Unsupported corpse-fire enemy resource";return false;
	}
	if(assets.loaded && assets.model==modelName) { error.clear();return true; }
	Common::File file;ArcIndex arc;Common::Array<byte> bytes;CorpseFireAssets next;
	// Crimson em50 is an original model in em10.arc and uses uEm10's effect
	// provision. This is its actual resource owner, not a missing-ARC fallback.
	const Common::String archive=modelName=="em50" ? "em10":modelName=="em51" ? "em11":modelName=="em52" ? "em12":modelName=="em55" ? "em15":modelName;
	if(!file.open(Common::FSNode(game.join(Common::String("nativePC/arc/em/")+archive+".arc"))) || !arc.load(file,error) ||
		!corpseRead(file,arc,"effect\\efl\\em\\l_em10_ds01_0000",0x6d5ae854,bytes,error) || !decodeCorpseFireEffect(bytes,next,error) ||
		!corpseAtlas(file,arc,"effect\\tex\\cm\\t_cm05_02",next.smoke,error) || !corpseAtlas(file,arc,"effect\\tex\\cm\\t_cm04_00",next.fire,error)) return false;
	next.loaded=true;next.model=modelName;assets=next;error.clear();return true;
}
static uint32 corpseRandom(CorpseFire &fire) { fire.random=fire.random*1664525U+1013904223U;return fire.random; }
static float corpseUnit(CorpseFire &fire) { return (corpseRandom(fire)>>8)*(1.f/16777216.f); }
static bool corpseAnchor(const CorpseFireGroup &group,const EnemyActor &actor,const EnemyModel &model,Math::Vector3d &point) {
	point=group.offset;
	if(group.bone>=0) {
		uint index=model.bones.size();
		for(uint i=0;i<model.bones.size();++i) if(model.bones[i].animationId==uint(group.bone)) { index=i;break; }
		if(index>=actor.bonePose.size()) return false;
		actor.bonePose[index].transform(&point,true);
	}
	point*=actor.scale;const float s=sinf(actor.yaw),c=cosf(actor.yaw);
	point=actor.position+Math::Vector3d(point.x()*c+point.z()*s,point.y(),point.z()*c-point.x()*s);
	return corpseFinite(point.x()) && corpseFinite(point.y()) && corpseFinite(point.z());
}
bool updateCorpseFire(const CorpseFireAssets &assets,CorpseFire &fire,const EnemyActor &actor,const EnemyModel &model,
	uint32 elapsed,bool emitting,Common::String &error) {
	error="Invalid corpse-fire presentation state";
	if(!assets.loaded || assets.layers.size()!=7 || assets.groups.size()!=5 || elapsed>1000 ||
		!(actor.scale>0 && actor.scale<10) || !corpseFinite(actor.yaw,100000) ||
		!(fire.remainder>=0 && fire.remainder<1.001f) || (!fire.particles.empty() && fire.particles.size()!=7)) return false;
	if(!elapsed) { error.clear();return true; }
	Math::Vector3d anchors[7];
	for(uint i=0;i<7;++i) {
		const auto &layer=assets.layers[i];
		if(layer.group>=assets.groups.size() || layer.atlas>1 || !corpseAnchor(assets.groups[layer.group],actor,model,anchors[i])) return false;
	}
	CorpseFire next=fire;if(next.particles.empty()) next.particles.resize(7);
	next.remainder+=elapsed*.03f;const uint steps=uint(next.remainder);next.remainder-=steps;
	for(uint step=0;step<steps;++step) for(uint i=0;i<7;++i) {
		const auto &layer=assets.layers[i];const auto &atlas=layer.atlas ? assets.fire:assets.smoke;
		if(layer.bank>=atlas.banks.size()) return false;
		const uint frames=atlas.banks[layer.bank].size();auto &p=next.particles[i];
		if(p.active) {
			p.age+=1;p.scale+=p.growth;p.angle+=p.angularSpeed;
			// A bounded particle traverses one complete atlas cycle from its
   // authored random phase. Retiring at the numerical last cell discarded
   // the bright portion of fire bank1, whose source start phase is20..22.
   // Generator lifetime/emission curves remain a separate executor.
   if(uint(p.age*layer.speed)>=frames) p.active=false;
		}
		if(!p.active && emitting) {
			p=CorpseFireParticle();p.active=true;p.first=layer.first+corpseRandom(next)%(layer.randomFrames+1);
			p.scale=layer.scale+corpseUnit(next)*layer.randomScale;p.growth=layer.growth+corpseUnit(next)*layer.randomGrowth;
			p.angle=layer.angle+corpseUnit(next)*layer.randomAngle;p.angularSpeed=layer.angularSpeed+corpseUnit(next)*layer.randomAngularSpeed;
		}
		p.position=anchors[i];p.actorScale=actor.scale;p.mirrorX=assets.groups[layer.group].mirrorX;
	}
	fire=next;error.clear();return true;
}
static void corpseBillboard(const CorpseFireLayer &layer,const CorpseFireParticle &particle,const CorpseFireAtlas &atlas,
	Graphics::Surface &image,const RoomProjection &projection,const Common::Array<float> &depth) {
	if(!particle.active || !(particle.scale>0 && particle.scale<16) || !corpseFinite(particle.angle) ||
		!(particle.age>=0 && particle.age<=1000) || !(particle.actorScale>0 && particle.actorScale<10) ||
		layer.bank>=atlas.banks.size() || !atlas.texture.width || !atlas.texture.height ||
		uint64(atlas.texture.width)*atlas.texture.height!=atlas.texture.pixels.size()) return;
	const uint frames=atlas.banks[layer.bank].size();if(!frames)return;
 const uint frame=(particle.first+uint(particle.age*layer.speed))%frames;
	const Common::Rect &cell=atlas.banks[layer.bank][frame];
	const float halfX=layer.width*.5f*particle.scale*particle.actorScale,halfY=layer.height*.5f*particle.scale*particle.actorScale;
	const float s=sinf(particle.angle),c=cosf(particle.angle);ProjectedPoint p[4];
	for(uint i=0;i<4;++i) {
		const float x=i&1 ? halfX:-halfX,y=i&2 ? -halfY:halfY;
		if(!projection.projectBillboard(particle.position,Math::Vector3d(x*c-y*s,x*s+y*c,0),p[i])) return;
	}
	float left=p[0].x,right=left,top=p[0].y,bottom=top;
	for(uint i=1;i<4;++i) { left=MIN(left,p[i].x);right=MAX(right,p[i].x);top=MIN(top,p[i].y);bottom=MAX(bottom,p[i].y); }
	const auto edge=[](const ProjectedPoint &a,const ProjectedPoint &b,float x,float y) { return (x-a.x)*(b.y-a.y)-(y-a.y)*(b.x-a.x); };
	const uint tri[2][3]={{0,1,2},{2,1,3}};
	for(int y=MAX(0,int(floorf(top)));y<MIN<int>(image.h,ceilf(bottom));++y) for(int x=MAX(0,int(floorf(left)));x<MIN<int>(image.w,ceilf(right));++x) for(const auto &t:tri) {
		const float area=edge(p[t[0]],p[t[1]],p[t[2]].x,p[t[2]].y);if(fabsf(area)<.00001f) continue;
		const float a=edge(p[t[1]],p[t[2]],x+.5f,y+.5f)/area,b=edge(p[t[2]],p[t[0]],x+.5f,y+.5f)/area,d=1-a-b;
		if(a<-.000001f || b<-.000001f || d<-.000001f) continue;
		const float q=a/p[t[0]].z+b/p[t[1]].z+d/p[t[2]].z;
		if(!(q>0) || projection.depth(1/q)>depth[y*image.w+x]) break;
		float u=(a*(t[0]&1)/p[t[0]].z+b*(t[1]&1)/p[t[1]].z+d*(t[2]&1)/p[t[2]].z)/q;
		const float v=(a*(t[0]>>1)/p[t[0]].z+b*(t[1]>>1)/p[t[1]].z+d*(t[2]>>1)/p[t[2]].z)/q;
		if(particle.mirrorX) u=1-u;
		const float tx=CLIP(cell.left+u*cell.width(),cell.left+.5f,cell.right-.5f),ty=CLIP(cell.top+v*cell.height(),cell.top+.5f,cell.bottom-.5f);
		const uint32 pixel=sampleSceneTexture(atlas.texture,tx/atlas.texture.width,ty/atlas.texture.height,true);
		const uint alpha=(pixel>>24)*(layer.color>>24)/255;if(!alpha) break;
		byte old[3];image.format.colorToRGB(READ_UINT32(image.getBasePtr(x,y)),old[0],old[1],old[2]);uint color[3];
		for(uint channel=0;channel<3;++channel) { const uint shift=16-channel*8,value=((pixel>>shift)&255)*((layer.color>>shift)&255)/255; color[channel]=(old[channel]*(255-alpha)+value*alpha+127)/255; }
		WRITE_UINT32(image.getBasePtr(x,y),image.format.RGBToColor(color[0],color[1],color[2]));break;
	}
}
void drawCorpseFire(const CorpseFireAssets &assets,const CorpseFire &fire,Graphics::Surface &image,
	const RoomProjection &projection,const Common::Array<float> &depth) {
	if(!assets.loaded || fire.particles.size()!=7 || assets.layers.size()!=7 || !image.getPixels() || image.format.bytesPerPixel!=4 ||
		image.w>4096 || image.h>4096 || depth.size()!=uint(image.w*image.h)) return;
	for(uint i=0;i<7;++i) if(assets.layers[i].atlas<=1) corpseBillboard(assets.layers[i],fire.particles[i],assets.layers[i].atlas ? assets.fire:assets.smoke,image,projection,depth);
}
} }
