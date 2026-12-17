/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/shadergpu.h"
#include "engines/reevengi/hd/lightuniform.h"
#include "engines/reevengi/hd/shadow.h"
#include "common/file.h"
#include "image/png.h"
#include "common/config-manager.h"
#include "common/crc.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/fs.h"
namespace Reevengi {
namespace HD {
static bool gpuResource(Common::File &file,const ArcIndex &archive,const char *name,uint32 type,Common::Array<byte> &data,Common::String &error) {
	for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path==name && archive.entries()[i].type==type)return archive.readEntry(file,i,data,error);
	error=Common::String::format("GPU reference resource is missing: %s",name);return false;
}
static void gpuConstants(const ShaderMetadata &m,ShaderBindingContext &c,const char *name,const float *values,uint count,uint offset=0) {
	for(uint i=1;i<m.symbols.size();++i)if(m.symbols[i].name==name){auto &data=c.slots[i].value.constantData;assert((offset+count)*4<=data.size());for(uint j=0;j<count;++j)WRITE_LE_FLOAT32(data.data()+(offset+j)*4,values[j]);}
}
static bool gpuNeighborhood(const Common::Array<byte>&mask,uint width,uint height,uint x,uint y) {
	for(uint dy=MAX<int>(0,int(y)-1);dy<=MIN(height-1,y+1);++dy)for(uint dx=MAX<int>(0,int(x)-1);dx<=MIN(width-1,x+1);++dx)if(mask[dy*width+dx])return true;
	return false;
}
static bool gpuReference(const ShaderGpuFrame &gpu,const Common::Array<Math::Vector3d>&pose,const SceneMesh&mesh,
		float angle,float zOffset,uint &checked,uint &coverage,Common::String &error,bool checkPassMask=true) {
	const uint width=gpu.width,height=gpu.height;Common::Array<float>depth;depth.resize(width*height);for(auto &z:depth)z=1;
	Common::Array<byte>cpuMask,gpuMask,edgeMask;edgeMask.resize(width*height);memset(edgeMask.data(),0,edgeMask.size());cpuMask.resize(width*height);gpuMask.resize(width*height);memset(cpuMask.data(),0,cpuMask.size());
	for(uint i=0;i<gpuMask.size();++i)gpuMask[i]=gpu.rgba[i*4+3]>0.5f;
	for(const auto &batch:mesh.streams->batches){
		// Controlled pass mask 1; the source wrapper tests this intersection.
		// This fixture does not infer the live shadow scheduler's pass mask.
		if(checkPassMask&&!(READ_LE_UINT16(batch.record)&1))continue;
		for(uint at=0;at<batch.indices.size();at+=6){
			float p[3][3];
			for(uint v=0;v<3;++v){const auto&q=pose[batch.firstVertex+READ_LE_UINT16(batch.indices.data()+at+v*2)-batch.minimumIndex];p[v][0]=((cosf(angle)*q.x()+sinf(angle)*q.z())/150+1)*width*0.5f;p[v][1]=(1-(q.y()/150-0.6f))*height*0.5f;p[v][2]=zOffset+(-sinf(angle)*q.x()+cosf(angle)*q.z())/1000;}
			const float area=(p[1][0]-p[0][0])*(p[2][1]-p[0][1])-(p[1][1]-p[0][1])*(p[2][0]-p[0][0]);if(fabsf(area)<1e-8f)continue;
			const int left=MAX(0,int(floorf(MIN(p[0][0],MIN(p[1][0],p[2][0]))-1.5f))),right=MIN(int(width)-1,int(ceilf(MAX(p[0][0],MAX(p[1][0],p[2][0]))+.5f)));
			const int top=MAX(0,int(floorf(MIN(p[0][1],MIN(p[1][1],p[2][1]))-1.5f))),bottom=MIN(int(height)-1,int(ceilf(MAX(p[0][1],MAX(p[1][1],p[2][1]))+.5f)));
			for(int y=top;y<=bottom;++y)for(int x=left;x<=right;++x){
				float edge[3];for(uint j=0;j<3;++j){const uint k=(j+1)%3;edge[j]=(x+.5f-p[j][0])*(p[k][1]-p[j][1])-(y+.5f-p[j][1])*(p[k][0]-p[j][0]);}
				// Hardware snaps triangle coverage to a subpixel grid. Exclude
				// one-eighth-pixel neighborhoods of projected triangle edges from
				// the strict float comparison, including internal occlusion edges.
				bool expanded=true,nearEdge=false;
				for(uint j=0;j<3;++j){const uint k=(j+1)%3;const float dx=p[k][0]-p[j][0],dy=p[k][1]-p[j][1];const float length=sqrtf(dx*dx+dy*dy);const float distance=length>0 ? edge[j]*(area<0?1:-1)/length : 0;expanded&=distance>=-.125f;nearEdge|=fabsf(distance)<=.125f;}
				if(expanded&&nearEdge)edgeMask[y*width+x]=1;
				if(area<0 ? MIN(edge[0],MIN(edge[1],edge[2]))<0 : MAX(edge[0],MAX(edge[1],edge[2]))>0)continue;
				const float z=-(edge[1]*p[0][2]+edge[2]*p[1][2]+edge[0]*p[2][2])/area;if(z<0 || z>1)continue;
				const uint i=y*width+x;cpuMask[i]=1;depth[i]=MIN(depth[i],z);
			}
		}
	}
	uint distant=0,missing=0,colorBad=0,depthBad=0;checked=0;coverage=0;
	for(uint y=0;y<height;++y)for(uint x=0;x<width;++x){const uint i=y*width+x;
		if(gpuMask[i]){++coverage;if(!gpuNeighborhood(cpuMask,width,height,x,y))++distant;}
		if(cpuMask[i]&&!gpuNeighborhood(gpuMask,width,height,x,y))++missing;
		bool interior=gpuMask[i]&&cpuMask[i]&&!edgeMask[i]&&x>0&&x+1<width&&y>0&&y+1<height;
		if(interior)for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx)if(!cpuMask[(y+dy)*width+x+dx])interior=false;
		if(!interior)continue;++checked;
		const float expected[]={depth[i],depth[i]*depth[i],0,1};for(uint c=0;c<4;++c)if(!(fabsf(gpu.rgba[i*4+c]-expected[c])<0.0001f))++colorBad;
		if(!(fabsf(gpu.depth[i]-depth[i])<0.0001f))++depthBad;
	}
	if(coverage<100 || checked<100 || distant || missing || colorBad || depthBad){error=Common::String::format("GPU reference differs: covered%u/interior%u, outside%u/missing%u/color%u/depth%u",coverage,checked,distant,missing,colorBad,depthBad);return false;}
	return true;
}
static int gpuSymbol(const ShaderMetadata &metadata,const char *name) {
	for(uint i=1;i<metadata.symbols.size();++i)if(metadata.symbols[i].name==name)return i;return -1;
}
static bool gpuSamplerReference(ShaderGpu &renderer,const ShaderMetadata &metadata,const ShaderPipelineTable &table,
		const ShaderBindingContext &defaults,Common::String &error) {
	const int technique=gpuSymbol(metadata,"TSystem"),base=gpuSymbol(metadata,"tBaseMap"),sampler=gpuSymbol(metadata,"SSSystemCopy");
	if(technique<0||base<0||sampler<0)return false;
	// Controlled BGRA8 fixture with distinct mip colors. Use the original
	// System Copy pair, selected by its complete original dependency key.
	Common::Array<byte>tex;tex.resize(112);memset(tex.data(),0,tex.size());
	WRITE_BE_UINT32(tex.data(),MKTAG('T','E','X',0));WRITE_LE_UINT32(tex.data()+4,0x2000209d);WRITE_LE_UINT32(tex.data()+8,3|(4<<6)|(4<<19));WRITE_LE_UINT32(tex.data()+12,1|(39<<8)|(1<<16));
	WRITE_LE_UINT32(tex.data()+16,28);WRITE_LE_UINT32(tex.data()+20,92);WRITE_LE_UINT32(tex.data()+24,108);
	for(uint y=0;y<4;++y)for(uint x=0;x<4;++x){byte *p=tex.data()+28+(y*4+x)*4;p[0]=40+x*y*5;p[1]=y*60;p[2]=x*60;p[3]=255;}
	for(uint i=92;i<108;i+=4){tex[i]=204;tex[i+1]=102;tex[i+2]=51;tex[i+3]=255;}tex[108]=51;tex[109]=153;tex[110]=230;tex[111]=255;
	if(!renderer.uploadTexture(3000,tex,error))return false;
	ShaderBindingContext context=defaults;auto &slot=context.slots[base];slot.id=metadata.symbols[base].id&0xfffff000U;slot.texture.present=true;slot.texture.source=3000;slot.texture.width=4;slot.texture.packedHeight=4;slot.texture.packedDepth=1;slot.value.width=4;slot.value.packedHeight=4;slot.value.packedDepth=1;
	Common::Array<uint32>ids;ShaderPipelineKey key;const uint32 layouts[]={0xabee5001U,0,0,0};
	if(!shaderContextIDs(metadata,context,ids,error)||!buildShaderPipelineKey(metadata,metadata.symbols[technique].passes[0],ids,layouts,0,key,error))return false;
	const auto *pipeline=findShaderPipeline(table,key.primary,key.secondary);if(!pipeline||pipeline->vertex!=5||pipeline->pixel!=5){error="Original System Copy fixture has no exact pipeline";return false;}
	const float zero[]={0,0,0,0};gpuConstants(metadata,context,"CBScreen",zero,4,8);
	ModelStreamBatch batch;batch.format=layouts[0];batch.stride=16;batch.vertexCount=4;batch.primitive=3;batch.vertices.resize(64);batch.indices.resize(12);const uint16 indices[]={0,1,2,2,1,3};for(uint i=0;i<6;++i)WRITE_LE_UINT16(batch.indices.data()+i*2,indices[i]);
	struct Case { const char *sampler;bool linear;uint address;float span,offset;int mip; };
	const Case cases[]={
		{"SSPoint",false,3,2,-.5f,0},{"SSLinear",true,3,2,-.5f,0},
		{"SSWrapPoint",false,1,2,-.5f,0},{"SSWrapLinear",true,1,2,-.5f,0},
		{"SSBorderPoint",false,4,2,-.5f,0},{"SSBorderLinear",true,4,2,-.5f,0},
		{"SSAlbedoMap",true,1,2,-.5f,0},{"SSPoint",false,3,32,0,1},
		{"SSLinear",true,3,64,0,2},{"SSEnvMapLODBias1",true,3,16,0,1},
		{"SSEnvMapLODBias2",true,3,16,0,2},{"SSShadowVarianceMIP0",true,3,32,0,0}
	};
	for(uint test=0;test<ARRAYSIZE(cases);++test){const auto &c=cases[test];const int object=gpuSymbol(metadata,c.sampler);if(object<0)return false;context.slots[sampler]=defaults.slots[object];
		for(uint i=0;i<4;++i){const float x=i&1?1:-1,y=i&2?1:-1;const float v[]={x,y,c.offset+(x+1)*c.span*.5f,c.offset+(1-y)*c.span*.5f};for(uint j=0;j<4;++j)WRITE_LE_FLOAT32(batch.vertices.data()+i*16+j*4,v[j]);}
		ShaderGpuState state;state.depthTest=false;state.depthWrite=false;ShaderGpuFrame output;
		if(!renderer.beginFrame(64,64,zero,1,error)||!renderer.draw(metadata,*pipeline,context,batch,state,error)||!renderer.readFrame(output,error))return false;
		uint bad=0;float maxError=0;
		for(uint y=0;y<64;++y)for(uint x=0;x<64;++x){float expected[4]={};
			if(c.mip>0){const byte *p=tex.data()+(c.mip==1?92:108);expected[0]=p[2]/255.f;expected[1]=p[1]/255.f;expected[2]=p[0]/255.f;expected[3]=p[3]/255.f;}
			else {const float u=c.offset+c.span*(x+.5f)/64,v=c.offset+c.span*(y+.5f)/64;const float tx=u*4-(c.linear?.5f:0),ty=v*4-(c.linear?.5f:0);const int ix=int(floorf(tx)),iy=int(floorf(ty));const float fx=tx-floorf(tx),fy=ty-floorf(ty);
				for(uint dy=0;dy<(c.linear?2U:1U);++dy)for(uint dx=0;dx<(c.linear?2U:1U);++dx){int sx=ix+dx,sy=iy+dy;
					if(c.address==4&&(sx<0||sx>3||sy<0||sy>3))continue;
					if(c.address==1){sx=(sx%4+4)%4;sy=(sy%4+4)%4;}else{sx=CLIP(sx,0,3);sy=CLIP(sy,0,3);}
					const float weight=c.linear?(dx?fx:1-fx)*(dy?fy:1-fy):1;const byte *p=tex.data()+28+(sy*4+sx)*4;const uint channels[]={2,1,0,3};for(uint channel=0;channel<4;++channel)expected[channel]+=p[channels[channel]]/255.f*weight;
				}
			}
			for(uint channel=0;channel<4;++channel){const float delta=fabsf(output.rgba[(y*64+x)*4+channel]-expected[channel]);maxError=MAX(maxError,delta);// The driver filters UNORM8 in fixed precision: observed
				// results round to 1/16 of one byte step. Allow one such
				// step for filtering, while point reads stay float-exact.
				if(!(delta<(c.linear?1.f/(255*16)+.000001f:.000001f)))++bad;}
		}
		if(bad){error=Common::String::format("Original GPU sampler case%u (%s) differs: %u channels, max error%g",test,c.sampler,bad,maxError);return false;}
	}
	// Exercise hardware BC decoding, including DXT1 cutout alpha and the
	// executable's DXT5 mapping for format43. Keep the controlled linear copy
	// context; this checks storage decoding, not live material identity setup.
	context.slots[sampler]=defaults.slots[gpuSymbol(metadata,"SSPoint")];
	for(uint i=0;i<4;++i){const float x=i&1?1:-1,y=i&2?1:-1;const float v[]={x,y,(x+1)*.5f,(1-y)*.5f};for(uint j=0;j<4;++j)WRITE_LE_FLOAT32(batch.vertices.data()+i*16+j*4,v[j]);}
	const uint formats[]={19,25,31,43,39};
	for(uint test=0;test<ARRAYSIZE(formats);++test){Common::Array<byte>b;const bool bc3=test==2||test==3;b.resize(test==4?84:20+(bc3?16:8));memset(b.data(),0,b.size());
		WRITE_BE_UINT32(b.data(),MKTAG('T','E','X',0));WRITE_LE_UINT32(b.data()+4,0x2000209d);WRITE_LE_UINT32(b.data()+8,1|(4<<6)|(4<<19));WRITE_LE_UINT32(b.data()+12,1|(formats[test]<<8)|(1<<16));WRITE_LE_UINT32(b.data()+16,20);
		float expected[]={1,1,1,1};
		if(test==1){WRITE_LE_UINT16(b.data()+22,65535);WRITE_LE_UINT32(b.data()+24,0xffffffffU);for(auto &v:expected)v=0;}
		else if(test==4){for(uint i=20;i<84;i+=4){b[i]=51;b[i+1]=102;b[i+2]=153;b[i+3]=204;}expected[0]=.6f;expected[1]=.4f;expected[2]=.2f;expected[3]=.8f;}
		else {WRITE_LE_UINT16(b.data()+(bc3?28:20),65535);if(bc3){b[20]=128;expected[3]=128/255.f;}}
		const float clear[]={.125f,.25f,.5f,.75f};ShaderGpuState state;state.depthTest=false;state.depthWrite=false;ShaderGpuFrame output;
		if(!renderer.uploadTexture(3000,b,error)||!renderer.beginFrame(64,64,clear,1,error)||!renderer.draw(metadata,*pipeline,context,batch,state,error)||!renderer.readFrame(output,error))return false;
		for(uint i=0;i<output.rgba.size();++i)if(!(fabsf(output.rgba[i]-expected[i&3])<.000001f)){error=Common::String::format("Original GPU TEX decoding differs for format%u",formats[test]);return false;}
	}
	debug("HD original GPU texture sampling: PASS: BC1 opaque/cutout, BC3 including format43, exact alpha and replacement back to BGRA8; 81920 float channels within 1e-6");
	debug("HD original GPU sampler rendering: PASS: %u System Copy draws, clamp/wrap/border point+linear, anisotropy, mip selection and positive/negative LOD bias; 196608 float channels checked (point 1e-6; filtered 1/16 UNORM8 step)",uint(ARRAYSIZE(cases)));
	return true;
}
static bool gpuRetainedTargets(OSystem *system,const ShaderMetadata &metadata,const ShaderPackage &package,
		const ShaderPipelineTable &table,const ShaderBindingContext &defaults,Common::String &error) {
	ShaderGpu renderer;if(!renderer.initialize(system,package,error))return false;
	const int technique=gpuSymbol(metadata,"TSystem"),base=gpuSymbol(metadata,"tBaseMap"),sampler=gpuSymbol(metadata,"SSSystemCopy");
	const int point=gpuSymbol(metadata,"SSPoint"),linear=gpuSymbol(metadata,"SSLinear");
	if(technique<0 || base<0 || sampler<0 || point<0 || linear<0)return false;
	ShaderBindingContext context=defaults;context.slots[base].id=metadata.symbols[base].id&0xfffff000U;
	context.slots[sampler]=defaults.slots[point];
	auto bind=[&](int source,uint width,uint height){auto &slot=context.slots[base];slot.texture.present=true;slot.texture.source=source;slot.texture.width=width;slot.texture.packedHeight=height;slot.texture.packedDepth=1;slot.value.width=width;slot.value.packedHeight=height;slot.value.packedDepth=1;};
	bind(4000,4,4);
	Common::Array<uint32>ids;ShaderPipelineKey key;const uint32 layouts[]={0xabee5001U,0,0,0};
	if(!shaderContextIDs(metadata,context,ids,error) || !buildShaderPipelineKey(metadata,metadata.symbols[technique].passes[0],ids,layouts,0,key,error))return false;
	const auto *pipeline=findShaderPipeline(table,key.primary,key.secondary);
	if(!pipeline || pipeline->vertex!=5 || pipeline->pixel!=5){error="Retained target has no exact original Copy pipeline";return false;}
	const float zero[]={0,0,0,0};gpuConstants(metadata,context,"CBScreen",zero,4,8);
	ModelStreamBatch quad;quad.format=layouts[0];quad.stride=16;quad.vertexCount=4;quad.primitive=3;quad.vertices.resize(64);quad.indices.resize(12);
	const uint16 indices[]={0,1,2,2,1,3};for(uint i=0;i<6;++i)WRITE_LE_UINT16(quad.indices.data()+i*2,indices[i]);
	for(uint i=0;i<4;++i){const float x=i&1?1:-1,y=i&2?1:-1;const float words[]={x,y,(x+1)*.5f,(1-y)*.5f};for(uint j=0;j<4;++j)WRITE_LE_FLOAT32(quad.vertices.data()+i*16+j*4,words[j]);}
	Common::Array<byte> input;input.resize(4*4*16);
	for(uint i=0;i<16;++i){const float words[]={float(int(i)-3)*.125f,float(15-i)*.07123f-.2f,.33f,.66f};for(uint c=0;c<4;++c)WRITE_LE_FLOAT32(input.data()+i*16+c*4,words[c]);}
	ShaderGpuState state;state.depthTest=false;state.depthWrite=false;
	const float clear[]={-.125f,.25f,.5f,.75f};
	if(renderer.beginFrame(0,0,clear,1,error) || !renderer.uploadFloat4Texture(4000,4,4,64,input,error) ||
		!renderer.createRenderTarget(4001,16,12,kShaderTargetR32F,error) || !renderer.createRenderTarget(4002,16,12,kShaderTargetG16R16,error))return false;
	ShaderGpuFrame stored;
	if(renderer.resumeTarget(4001,error) || !renderer.beginTarget(4001,clear,.35f,error) || !renderer.draw(metadata,*pipeline,context,quad,state,error) || !renderer.readFrame(stored,error))return false;
	auto check=[&](const ShaderGpuFrame &frame,bool normalized,bool patch){
		if(frame.width!=16 || frame.height!=12)return false;
		for(uint y=0;y<12;++y)for(uint x=0;x<16;++x){
			const bool inside=patch && x>=4 && x<12 && y>=3 && y<9;
			const uint sx=inside?(x-4)/2:x/4,sy=inside?(y-3)*4/6:y/3,i=sy*4+sx;
			for(uint c=0;c<4;++c){float expected=c==0 || (normalized && c==1)?READ_LE_FLOAT32(input.data()+i*16+c*4):1;
				if(normalized && c<2)expected=floorf(CLIP(expected,0.f,1.f)*65535+.5f)/65535;
				if(!(fabsf(frame.rgba[(y*16+x)*4+c]-expected)<.000001f)){error=Common::String::format("Retained target differs at %u,%u channel%u: %g vs %g (UNORM%d patch%d)",x,y,c,frame.rgba[(y*16+x)*4+c],expected,normalized,patch);return false;}
			}
		}
		return true;
	};
	if(!check(stored,false,false))return false;
	for(float z:stored.depth)if(fabsf(z-.35f)>.000001f){error="Retained target lost its depth clear";return false;}
	// Original Copy samples the retained map, rather than a CPU round-trip.
	bind(4001,16,12);
	for(uint mode=0;mode<3;++mode){context.slots[sampler]=defaults.slots[mode==2?linear:point];
		if(!renderer.beginFrame(16,12,zero,1,error) || !renderer.draw(metadata,*pipeline,context,quad,state,error) || !renderer.readFrame(stored,error) || !check(stored,false,false))return false;
		if(renderer.stats().targetCopies!=(mode==2?2U:1U)){error="Retained target sampler cache copied an unchanged revision";return false;}
	}
	// Partial update without clear invalidates both independent sampler views.
	bind(4000,4,4);context.slots[sampler]=defaults.slots[point];
	state.viewportX=4;state.viewportY=3;state.viewportWidth=8;state.viewportHeight=6;
	if(!renderer.resumeTarget(4001,error) || !renderer.draw(metadata,*pipeline,context,quad,state,error) || !renderer.readFrame(stored,error) || !check(stored,false,true))return false;
	state.viewportX=state.viewportY=state.viewportWidth=state.viewportHeight=0;bind(4001,16,12);
	if(!renderer.beginFrame(16,12,zero,1,error) || !renderer.draw(metadata,*pipeline,context,quad,state,error) || !renderer.readFrame(stored,error) || !check(stored,false,true) || renderer.stats().targetCopies!=3)return false;
	// G16R16 stores two UNORM16 moments, not half-floats or float4 values.
	bind(4000,4,4);
	if(!renderer.beginTarget(4002,clear,.6f,error) || !renderer.draw(metadata,*pipeline,context,quad,state,error) || !renderer.readFrame(stored,error) || !check(stored,true,false))return false;
	bind(4002,16,12);const auto before=renderer.stats();
	if(renderer.draw(metadata,*pipeline,context,quad,state,error) || renderer.createRenderTarget(4000,16,12,kShaderTargetR32F,error) ||
		renderer.createRenderTarget(4003,0,12,kShaderTargetR32F,error) || renderer.createRenderTarget(4003,16,12,static_cast<ShaderTargetFormat>(99),error) ||
		renderer.beginTarget(9999,clear,1,error) || renderer.uploadFloat4Texture(4002,4,4,64,input,error)){
		error="Retained target accepted feedback, collision or malformed replacement";return false;
	}
	ShaderGpuFrame retained;if(!renderer.readFrame(retained,error) || retained.rgba!=stored.rgba || retained.depth!=stored.depth || renderer.stats().draws!=before.draws || renderer.stats().targetAllocations!=before.targetAllocations)return false;
	if(!renderer.beginFrame(16,12,zero,1,error) || !renderer.draw(metadata,*pipeline,context,quad,state,error) || !renderer.readFrame(stored,error) || !check(stored,true,false))return false;
	if(!renderer.releaseRenderTarget(4002,error) || renderer.draw(metadata,*pipeline,context,quad,state,error) ||
		!renderer.createRenderTarget(4002,16,12,kShaderTargetR32F,error) || renderer.resumeTarget(4002,error) || !renderer.beginTarget(4002,clear,.4f,error))return false;
	bind(4000,4,4);
	if(!renderer.draw(metadata,*pipeline,context,quad,state,error) || !renderer.beginFrame(16,12,zero,1,error))return false;
	bind(4002,16,12);
	if(!renderer.draw(metadata,*pipeline,context,quad,state,error) || !renderer.readFrame(stored,error) || !check(stored,false,false))return false;
	// R32F TEX uploads retain red bits and provide the same missing channels.
	Common::Array<byte> tex;tex.resize(84);memset(tex.data(),0,tex.size());WRITE_BE_UINT32(tex.data(),MKTAG('T','E','X',0));
	WRITE_LE_UINT32(tex.data()+4,0x2000209d);WRITE_LE_UINT32(tex.data()+8,1|(4<<6)|(4<<19));WRITE_LE_UINT32(tex.data()+12,1|(14<<8)|(1<<16));WRITE_LE_UINT32(tex.data()+16,20);
	for(uint i=0;i<16;++i)WRITE_LE_UINT32(tex.data()+20+i*4,READ_LE_UINT32(input.data()+i*16));
	Common::Array<byte> readback;if(!renderer.uploadTexture(4003,tex,error) || !renderer.readTextureMip(4003,0,0,readback,error) || readback.size()!=64)return false;
	for(uint i=0;i<16;++i)if(READ_LE_UINT32(readback.data()+i*4)!=READ_LE_UINT32(input.data()+i*16))return false;
	bind(4003,4,4);
	if(!renderer.beginFrame(16,12,zero,1,error) || !renderer.draw(metadata,*pipeline,context,quad,state,error) || !renderer.readFrame(stored,error) || !check(stored,false,false))return false;
	// Missing D3D components remain one for border samples as well.
	// Square sampling avoids exact nearest-texel boundaries in this fixture.
	const int borderPoint=gpuSymbol(metadata,"SSBorderPoint");if(borderPoint<0)return false;context.slots[sampler]=defaults.slots[borderPoint];
	for(uint i=0;i<4;++i){const float x=i&1?1:-1,y=i&2?1:-1;WRITE_LE_FLOAT32(quad.vertices.data()+i*16+8,x+.5f);WRITE_LE_FLOAT32(quad.vertices.data()+i*16+12,.5f-y);}
	if(!renderer.beginFrame(16,16,zero,1,error) || !renderer.draw(metadata,*pipeline,context,quad,state,error) || !renderer.readFrame(stored,error))return false;
	for(uint y=0;y<16;++y)for(uint x=0;x<16;++x){const int sx=int(floorf((-.5f+2*(x+.5f)/16)*4)),sy=int(floorf((-.5f+2*(y+.5f)/16)*4));
		const float red=sx<0 || sx>=4 || sy<0 || sy>=4?0:READ_LE_FLOAT32(input.data()+(sy*4+sx)*16);
		for(uint c=0;c<4;++c)if(fabsf(stored.rgba[(y*16+x)*4+c]-(c?1:red))>.000001f){error=Common::String::format("Original R32F border differs at %u,%u channel%u (%d,%d): %g vs %g",x,y,c,sx,sy,stored.rgba[(y*16+x)*4+c],c?1:red);return false;}
	}
	if(!renderer.resumeTarget(4002,error) || !renderer.releaseRenderTarget(4002,error) || renderer.readFrame(stored,error) || !renderer.releaseRenderTarget(4001,error) || renderer.releaseRenderTarget(4001,error))return false;
	debug("HD retained GPU targets: PASS: R32F/G16R16 precision, D3D missing channels, top-left GPU copies, independent sampler views/revision refresh, partial viewport preservation, feedback rejection, release/recreate and R32F TEX storage/sampling; original Copy shader, supplied pass context");
	error.clear();return true;
}
static bool gpuMainMaterial(OSystem *system,const Common::Path &game,const ShaderMetadata &metadata,
		const ShaderBindingContext &defaults,const SceneMesh &mesh,const Common::Array<PlayerBone> &bones,
		const Common::Array<MotionClip> &clips,const MaterialLibrary &materials,const Common::Array<ShaderTextureValue> &textures,Common::String &error){
	Common::File file;ArcIndex archive;Common::Array<byte>data;
	if(!file.open(Common::FSNode(game.join("nativePC/arc/room/st01/r106.arc")))||!archive.load(file,error)||!gpuResource(file,archive,"scheduler\\filter\\r106",0x4c0db839,data,error))return false;
	SceneTimeline filter;Common::Array<SceneLightBinding>bindings;Common::Array<SceneLightValues>values;
	if(!decodeSceneTimeline(data,filter,error)||!sceneLightBindings(filter,bindings))return false;
	values.resize(bindings.size());for(uint i=0;i<bindings.size();++i)values[i].properties.resize(bindings[i].properties.size());
	SceneTimelineEvaluation evaluation;evaluation.apply=true;evaluation.previous=-1;
	if(!applySceneLightProperties(filter,bindings,evaluation,values,error))return false;
	ShaderSHCoefficients sh;uint hemispheres=0;
	for(uint i=0;i<bindings.size();++i)if(filter.tracks[bindings[i].unit].hashOrIndex==0x60c10879){
		float direction[3]={},color[3]={},reverse[3]={};uint found=0;
		for(uint j=0;j<bindings[i].properties.size();++j){const auto &track=filter.tracks[bindings[i].properties[j]];const auto &value=values[i].properties[j];
			if(!value.assigned)continue;float *target=nullptr;
			if(track.name=="mDir"){target=direction;found|=1;}else if(track.name=="mColor"){target=color;found|=2;}else if(track.name=="mRevColor"){target=reverse;found|=4;}
			if(target)for(uint c=0;c<3;++c)target[c]=value.vector.getData()[c];
		}
		if(found!=7||!prepareHemisphereSH(direction,color,reverse,sh,error))return false;++hemispheres;
	}
	if(hemispheres!=1){error="Original hall fixture requires one authored hemisphere unit";return false;}
	file.close();if(!file.open(Common::FSNode(game.join("nativePC/sa/DX9/Game.arc")))||!archive.load(file,error)||!gpuResource(file,archive,"sc\\DX9\\Game",0x02358e1a,data,error))return false;
	ShaderPackage package;ShaderPipelineTable table;
	if(!decodeShaderPackage(data,package,error)||!decodeShaderPipelineTable(package,table,error))return false;
	ShaderGpu renderer;if(!renderer.initialize(system,package,error))return false;
	file.close();if(!file.open(Common::FSNode(game.join("nativePC/arc/pl/pl00.arc")))||!archive.load(file,error))return false;
	for(uint i=0;i<materials.textures.size();++i)if(materials.textures[i].type){if(!gpuResource(file,archive,materials.textures[i].path.c_str(),0x241f5deb,data,error)||!renderer.uploadTexture(i,data,error))return false;}
	const int ambient=gpuSymbol(metadata,"CBAmbient"),technique=gpuSymbol(metadata,"TMaterialStd");if(ambient<0||technique<0)return false;
	AmbientShaderInputs lighting;lighting.hasSH=true;lighting.sh=sh;
	// Controlled unused global fields; no live light collection/pass scheduling
	// is claimed here. The visible SH values come from the original hall unit.
	lighting.lightingLogRange=16;Common::Array<byte>ambientConstants;
	if(!prepareAmbientShaderConstants(lighting,defaults.slots[ambient].value.constantData,ambientConstants,error))return false;
	Common::CRC32 crc;uint previousHash=0,totalPixels=0;
	for(uint test=0;test<2;++test){
		Common::Array<Math::Vector3d>pose;Common::Array<Math::Matrix4>joints;ModelJointRows rows;
		const MotionClip *clip=test?&clips[0]:nullptr;const float frame=clip?(clip->frames-1)*.6f:0;
		if(!posePlayer(mesh,bones,clip,frame,pose,error,false,&joints)||!prepareModelJointRows(*mesh.streams,joints,rows,error))return false;
		ModelMatrixMapAllocator allocator;uint32 handle;ShaderBufferValue buffer,absentBuffer;buffer.source=17;buffer.data.resize(16384*64);memset(buffer.data.data(),0,buffer.data.size());
		if(!allocateModelMatrixMap(allocator,rows.count,handle,error)||!writeModelMatrixMap(allocator,handle,16384,rows,buffer.data,error)||!renderer.uploadFloat4Texture(900,1024,64,16384,buffer.data,error))return false;
		ShaderTextureValue matrix,absentTexture;matrix.present=true;matrix.source=900;matrix.width=1024;matrix.packedHeight=64;matrix.packedDepth=1;
		Common::Array<byte>scratch;scratch.resize(16);memset(scratch.data(),0,16);
		const float angle=test?.6f:0;const float projection[]={cosf(angle)/150,0,-sinf(angle)/1000,0,0,1.f/150,0,0,sinf(angle)/150,0,cosf(angle)/1000,0,0,-.6f,.5f,1};const float camera[]={500*sinf(angle),90,-500*cosf(angle),0},zero[]={0,0,0,0};
		if(!renderer.beginFrame(512,512,zero,1,error))return false;
		Common::SharedPtr<ModelStreams> selected(new ModelStreams);selected->metadata=mesh.streams->metadata;
		uint missing=0;
		for(const auto &batch:mesh.streams->batches){const auto &name=mesh.materialNames[batch.material];const uint hash=crc.crcFast((const byte*)name.c_str(),name.size())^0xffffffffU;const MaterialDefinition *material=nullptr;for(const auto &m:materials.materials)if(m.nameHash==hash)material=&m;if(!material)return false;
			ShaderBindingContext context=defaults;ShaderFrontFaceState front;front.renderMode=2;
			if(!applyMaterialShaderBindings(metadata,*material,textures,defaults,context,error)||!applyModelShaderFunctions(metadata,batch,defaults,context,error)||!applyShaderColorFunctions(metadata,true,defaults,context,error)||!applyShaderFrontFaceFunction(metadata,front,defaults,context,error)||!applyModelMatrixMapBindings(metadata,handle,16384,matrix,absentTexture,buffer,absentBuffer,scratch,context,error))return false;
			Common::Array<uint32>ids;ShaderPipelineKey key;const uint32 layouts[]={batch.format,0,0,0};
			if(!shaderContextIDs(metadata,context,ids,error)||!buildShaderPipelineKey(metadata,metadata.symbols[technique].passes[0],ids,layouts,5,key,error))return false;
			const auto *pipeline=findShaderPipeline(table,key.primary,key.secondary);
			// This controlled pass has 29 exact keys across all45 records;
			// live pass scheduling and the other16 records remain unresolved.
			if(!pipeline){++missing;continue;}
			context.slots[ambient].value.constantData=ambientConstants;gpuConstants(metadata,context,"CBViewProjection",projection,16);gpuConstants(metadata,context,"CBViewProjection",camera,4,16);gpuConstants(metadata,context,"CBScreen",zero,4,8);gpuConstants(metadata,context,"CBMorph",zero,4);
			ShaderGpuState state;if(!renderer.draw(metadata,*pipeline,context,batch,state,error))return false;selected->batches.push_back(batch);
		}
		if(selected->batches.size()!=29||missing!=16){error="Original main material fixture batch selection differs";return false;}
		ShaderGpuFrame output;if(!renderer.readFrame(output,error))return false;
		uint pixels=0,lit=0,hash=0;for(uint i=0;i<output.depth.size();++i){if(output.depth[i]<1){++pixels;float maximum=0;for(uint c=0;c<4;++c){const float value=output.rgba[i*4+c];if(!(value>=-1000000&&value<=1000000)){error="Original main material shader produced a nonfinite value";return false;}if(c<3)maximum=MAX(maximum,value);hash=hash*33+uint(CLIP(value,0.f,1.f)*65535);}if(maximum>.001f)++lit;}}
		if(pixels<1000||lit<pixels/2||(test&&hash==previousHash)){error="Original main material fixture is invisible, unlit or unchanged";return false;}previousHash=hash;totalPixels+=pixels;
		// Check geometry/depth independently while leaving material RGB intact.
		SceneMesh selectedMesh=mesh;selectedMesh.streams=selected;ShaderGpuFrame geometry=output;for(uint i=0;i<geometry.depth.size();++i){geometry.rgba[i*4]=geometry.depth[i];geometry.rgba[i*4+1]=geometry.depth[i]*geometry.depth[i];geometry.rgba[i*4+2]=0;geometry.rgba[i*4+3]=geometry.depth[i]<1?1:0;}uint checked=0,covered=0;
		if(!gpuReference(geometry,pose,selectedMesh,angle,.5f,checked,covered,error,false))return false;
		if(ConfMan.hasKey("hd_scene_capture")&&!ConfMan.get("hd_scene_capture").empty()){
			Graphics::Surface image;image.create(512,512,Graphics::PixelFormat(4,8,8,8,8,0,8,16,24));for(uint y=0;y<512;++y)for(uint x=0;x<512;++x){byte channels[4];for(uint c=0;c<4;++c)channels[c]=byte(CLIP(output.rgba[(y*512+x)*4+c],0.f,1.f)*255+.5f);WRITE_UINT32(image.getBasePtr(x,y),image.format.ARGBToColor(channels[3],channels[0],channels[1],channels[2]));}
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_scene_capture").join(Common::String::format("original-main-material-%u.png",test))).createWriteStream());const bool saved=out&&Image::writePNG(*out,image);image.free();if(!saved){error="Cannot write original main material capture";return false;}
		}
		debug("HD original GPU main material case: PASS: %u, 29 batches, %u covered/%u lit pixels, %u CPU depth comparisons; authored r106 hemisphere, original 2D/cube maps, simultaneous VTF/pixel samplers",test,pixels,lit,checked);
	}
	const auto stats=renderer.stats();debug("HD original GPU main material: PASS: %u original pairs/%u stages/%u draws, %u covered pixels; controlled views and hemisphere input, 16 unresolved records (14 bridge/two hair) and live direct lighting/render states remain",stats.programs,stats.shaders,stats.draws,totalPixels);return true;
}
static bool gpuPointShadowReference(const ShaderGpuFrame &gpu,const PointShadowViews &views,const float light[3],float distance,
 const SceneMesh &mesh,const Common::Array<Math::Vector3d> &pose,ShaderTargetFormat format,uint &checked,uint &coverage,Common::String &error) {
 const uint width=gpu.width,height=gpu.height;Common::Array<float> depth,value;depth.resize(width*height);value.resize(width*height);
 Common::Array<byte> cpu,mask,edges;cpu.resize(width*height);mask.resize(width*height);edges.resize(width*height);
 for(uint i=0;i<depth.size();++i){depth[i]=1;cpu[i]=edges[i]=0;mask[i]=gpu.depth[i]<1;}
 for(const auto &face:views.faces)for(const auto &batch:mesh.streams->batches){if(!modelBatchInPass(batch,true,1,shadowDrawMasks(0,0).cast))continue;
  for(uint at=0;at<batch.indices.size();at+=6){float clip[3][4]={},p[3][3],inverse[3];Math::Vector3d world[3];
   for(uint v=0;v<3;++v){world[v]=pose[batch.firstVertex+READ_LE_UINT16(batch.indices.data()+at+v*2)-batch.minimumIndex];const float point[]={world[v].x(),world[v].y(),world[v].z(),1};
    for(uint c=0;c<4;++c)for(uint r=0;r<4;++r)clip[v][c]+=point[r]*face.viewProjection[r*4+c];}
   bool rejected=false,inside=true;
   for(uint plane=0;plane<6;++plane){uint outside=0;for(uint v=0;v<3;++v){const float *q=clip[v];const float d=plane==0?q[0]+q[3]:plane==1?q[3]-q[0]:plane==2?q[1]+q[3]:plane==3?q[3]-q[1]:plane==4?q[2]:q[3]-q[2];outside+=d<0;}
    rejected |= outside==3;inside &= outside==0;}
   if(rejected)continue;if(!inside){error="Point-shadow CPU fixture crosses a clip boundary; independent clipping is required";return false;}
   for(uint v=0;v<3;++v){inverse[v]=1/clip[v][3];p[v][0]=face.left+(clip[v][0]*inverse[v]+1)*(face.right-face.left)*.5f;p[v][1]=face.top+(1-clip[v][1]*inverse[v])*(face.bottom-face.top)*.5f;p[v][2]=clip[v][2]*inverse[v];}
   const float area=(p[1][0]-p[0][0])*(p[2][1]-p[0][1])-(p[1][1]-p[0][1])*(p[2][0]-p[0][0]);if(fabsf(area)<1e-8f)continue;
   const int left=MAX(int(face.left),int(floorf(MIN(p[0][0],MIN(p[1][0],p[2][0]))-1.5f))),right=MIN(int(face.right)-1,int(ceilf(MAX(p[0][0],MAX(p[1][0],p[2][0]))+.5f)));
   const int top=MAX(int(face.top),int(floorf(MIN(p[0][1],MIN(p[1][1],p[2][1]))-1.5f))),bottom=MIN(int(face.bottom)-1,int(ceilf(MAX(p[0][1],MAX(p[1][1],p[2][1]))+.5f)));
   for(int y=top;y<=bottom;++y)for(int x=left;x<=right;++x){float edge[3];bool expanded=true,near=false;
    for(uint j=0;j<3;++j){const uint k=(j+1)%3;edge[j]=(x+.5f-p[j][0])*(p[k][1]-p[j][1])-(y+.5f-p[j][1])*(p[k][0]-p[j][0]);const float dx=p[k][0]-p[j][0],dy=p[k][1]-p[j][1],length=sqrtf(dx*dx+dy*dy);const float d=length>0?edge[j]*(area<0?1:-1)/length:0;expanded &= d>=-.125f;near |= fabsf(d)<=.125f;}
    const uint i=y*width+x;if(expanded&&near)edges[i]=1;
    if(area<0?MIN(edge[0],MIN(edge[1],edge[2]))<0:MAX(edge[0],MAX(edge[1],edge[2]))>0)continue;
    const float weights[]={-edge[1]/area,-edge[2]/area,-edge[0]/area};float z=0,denominator=0;Math::Vector3d position;
    for(uint v=0;v<3;++v){z+=weights[v]*p[v][2];const float weight=weights[v]*inverse[v];denominator+=weight;position+=world[v]*weight;}
    if(z<0 || z>1 || z>=depth[i])continue;position/=denominator;depth[i]=z;value[i]=(position-Math::Vector3d(light)).length()/distance;cpu[i]=1;
   }
  }
 }
 uint outside=0,missing=0,bad=0,margins=0;checked=coverage=0;
 for(uint y=0;y<height;++y)for(uint x=0;x<width;++x){const uint i=y*width+x;coverage+=mask[i];
  if(mask[i]&&!gpuNeighborhood(cpu,width,height,x,y))++outside;if(cpu[i]&&!gpuNeighborhood(mask,width,height,x,y))++missing;
  bool viewport=false;for(const auto &face:views.faces)viewport |= x>=face.left&&x<face.right&&y>=face.top&&y<face.bottom;
  if(!viewport){
   const float clear[]={format==kShaderTargetG16R16?0.f:-5.f,format==kShaderTargetFloat4?-5.f:format==kShaderTargetG16R16?0.f:1.f,format==kShaderTargetFloat4?-5.f:1.f,format==kShaderTargetFloat4?0.f:1.f};
   bool badMargin=gpu.depth[i]!=1;for(uint c=0;c<4;++c)badMargin |= gpu.rgba[i*4+c]!=clear[c];margins+=badMargin;continue;
  }
  bool interior=cpu[i]&&mask[i]&&!edges[i]&&x>0&&y>0&&x+1<width&&y+1<height;
  if(interior)for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx)if(!cpu[(y+dy)*width+x+dx])interior=false;
  if(!interior)continue;++checked;float expected[]={value[i],format==kShaderTargetR32F?1:value[i]*value[i],format==kShaderTargetFloat4?0.f:1.f,1};
  if(format==kShaderTargetG16R16)for(uint c=0;c<2;++c)expected[c]=floorf(CLIP(expected[c],0.f,1.f)*65535+.5f)/65535;
  for(uint c=0;c<4;++c)bad+=!(fabsf(gpu.rgba[i*4+c]-expected[c])<.0001f);bad+=!(fabsf(gpu.depth[i]-depth[i])<.0001f);
 }
 if(coverage<100 || checked<30 || outside || missing || bad || margins){error=Common::String::format("Original point atlas differs: coverage%u/interior%u outside%u missing%u color/depth%u margins%u",coverage,checked,outside,missing,bad,margins);return false;}
 return true;
}
static bool gpuPointShadow(OSystem *system,const Common::Path &game,const ShaderMetadata &metadata,const ShaderPackage &package,
 const ShaderPipelineTable &table,const ShaderBindingContext &defaults,const SceneMesh &mesh,const Common::Array<PlayerBone> &bones,
 const Common::Array<MotionClip> &clips,const MaterialLibrary &materials,const Common::Array<ShaderTextureValue> &textures,Common::String &error) {
 Common::File file;ArcIndex archive;Common::Array<byte> bytes;SceneTimeline timeline;Common::Array<Common::Array<RoomGeometryShadow>> shadows;
 if(!file.open(Common::FSNode(game.join("nativePC/arc/room/st01/r112.arc"))) || !archive.load(file,error) || !gpuResource(file,archive,"scheduler\\bo\\r112",0x4c0db839,bytes,error) || !decodeSceneTimeline(bytes,timeline,error) || !decodeRoomShadows(timeline,8,shadows,error) || shadows[6].size()!=1)return false;
 // Original r112/cut6 disables the target-light link and supplies its own
 // light position, distance and near plane. Resolve map size to explicit
 // quality1 (1024), not the gated authored1024 assignment.
 float light[3]={},distance=0,near=0,bias=0,alpha=.125f;uint group=0;bool target=true;
 for(const auto &property:shadows[6][0].properties){const auto &v=property.value;if(!v.assigned)return false;
  if(property.name=="mLightPos")for(uint a=0;a<3;++a)light[a]=v.vector.getData()[a];
  else if(property.name=="mShadowViewDistance")distance=v.scalar;else if(property.name=="NearClipDistance")near=v.scalar;
  else if(property.name=="mShadowDepthBias")bias=v.scalar;else if(property.name=="mAlphaThreshold")alpha=v.scalar;
  else if(property.name=="mTargetLightEnable")target=v.boolean;else if(property.name=="mShadowGroup")group=v.integer;
 }
 if(target || group || bias || near!=.5f || distance!=1200){error="Original independent r112 point-shadow fixture changed";return false;}
 PointShadowViews views;if(!preparePointShadowViews(light,near,distance,1024,views,error))return false;
 const int lightSlot=gpuSymbol(metadata,"CBShadowLight"),castSlot=gpuSymbol(metadata,"CBShadowCast");const ShaderSymbol *technique=nullptr;
 for(const auto &s:metadata.symbols)if(s.name=="TShadowCast")technique=&s;
 if(lightSlot<0 || castSlot<0 || !technique || technique->passes.empty())return false;
 ShaderGpu renderer;if(!renderer.initialize(system,package,error))return false;Common::CRC32 crc;uint totalChecked=0,totalCoverage=0;
 for(uint test=0;test<6;++test){const uint poseIndex=test%2;const ShaderTargetFormat format=test<2?kShaderTargetFloat4:test<4?kShaderTargetR32F:kShaderTargetG16R16;
  PointShadowTargetLayout targets;if(!preparePointShadowTargetLayout(format==kShaderTargetG16R16?1:0,1024,targets,error))return false;
  const auto &targetDescription=targets.color;const uint targetExtra=(targetDescription.flags>>20)&15;
  const MotionClip *clip=poseIndex?&clips[2]:nullptr;Common::Array<Math::Vector3d> pose;Common::Array<Math::Matrix4> joints;ModelJointRows rows;
  if(!posePlayer(mesh,bones,clip,clip?(clip->frames-1)*.6f:0,pose,error,false,&joints) || !prepareModelJointRows(*mesh.streams,joints,rows,error))return false;
  ModelMatrixMapAllocator allocator;uint32 handle;ShaderBufferValue buffer,absentBuffer;buffer.source=17;buffer.data.resize(16384*64);memset(buffer.data.data(),0,buffer.data.size());
  if(!allocateModelMatrixMap(allocator,rows.count,handle,error) || !writeModelMatrixMap(allocator,handle,16384,rows,buffer.data,error) || !renderer.uploadFloat4Texture(905,1024,64,16384,buffer.data,error))return false;
  ShaderTextureValue matrix,absentTexture;matrix.present=true;matrix.source=905;matrix.width=1024;matrix.packedHeight=64;matrix.packedDepth=1;Common::Array<byte> scratch;scratch.resize(16);memset(scratch.data(),0xcd,scratch.size());
  const float clear[]={-5,-5,-5,0},zero[]={0,0,0,0};
  if(format==kShaderTargetFloat4){if(!renderer.beginFrame(views.width,views.height,clear,1,error))return false;}
  else if(!renderer.createRenderTarget(906,views.width,views.height,format,error) || !renderer.beginTarget(906,clear,1,error))return false;
  uint selected=0;ShaderBindingContext lastContext;const ModelStreamBatch *lastBatch=nullptr;const ShaderPipeline *lastPipeline=nullptr;
  for(const auto &face:views.faces)for(const auto &batch:mesh.streams->batches){if(!modelBatchInPass(batch,true,1,shadowDrawMasks(group,0).cast))continue;
   const auto &name=mesh.materialNames[batch.material];const uint hash=crc.crcFast((const byte*)name.c_str(),name.size())^0xffffffffU;const MaterialDefinition *material=nullptr;for(const auto &m:materials.materials)if(m.nameHash==hash)material=&m;if(!material)return false;
   auto context=defaults;
   if(!applyMaterialShaderBindings(metadata,*material,textures,defaults,context,error) || !applyModelShaderFunctions(metadata,batch,defaults,context,error) ||
    !applyShadowCastBiasFunction(metadata,bias,defaults,context,error) || !applyLocalShadowCasterFunction(metadata,true,0,defaults,context,error) || !applyShaderColorFunctions(metadata,true,defaults,context,error) ||
    !applyModelMatrixMapBindings(metadata,handle,16384,matrix,absentTexture,buffer,absentBuffer,scratch,context,error) ||
    !prepareLocalShadowLightConstants(light,nullptr,distance,context.slots[lightSlot].value.constantData,context.slots[lightSlot].value.constantData,error) ||
    !prepareShadowCastConstants(bias,0,alpha,context.slots[castSlot].value.constantData,context.slots[castSlot].value.constantData,error))return false;
   gpuConstants(metadata,context,"CBViewProjection",face.viewProjection,16);gpuConstants(metadata,context,"CBScreen",zero,4,8);gpuConstants(metadata,context,"CBMorph",zero,4);
   Common::Array<uint32> ids;ShaderPipelineKey key;const uint32 layouts[]={batch.format,0,0,0};if(!shaderContextIDs(metadata,context,ids,error) || !buildShaderPipelineKey(metadata,technique->passes[0],ids,layouts,targetExtra,key,error))return false;
   const auto *pipeline=findShaderPipeline(table,key.primary,key.secondary);if(!pipeline){error="Original point-shadow cast has no exact paired shader key";return false;}
   ShaderGpuState state;state.viewportX=face.left;state.viewportY=face.top;state.viewportWidth=face.right-face.left;state.viewportHeight=face.bottom-face.top;
   if(!renderer.draw(metadata,*pipeline,context,batch,state,error))return false;++selected;lastContext=context;lastBatch=&batch;lastPipeline=pipeline;
  }
  ShaderGpuFrame output;uint checked=0,coverage=0;if(selected!=132 || !renderer.readFrame(output,error) || !gpuPointShadowReference(output,views,light,distance,mesh,pose,format,checked,coverage,error))return false;
  if(!test){const auto before=renderer.stats();ShaderGpuState invalid;invalid.viewportX=views.width;invalid.viewportWidth=invalid.viewportHeight=1;
   if(renderer.draw(metadata,*lastPipeline,lastContext,*lastBatch,invalid,error) || renderer.beginFrame(8192,8192,clear,1,error))return false;ShaderGpuFrame retained;
   if(!renderer.readFrame(retained,error) || retained.rgba!=output.rgba || retained.depth!=output.depth || renderer.stats().draws!=before.draws){error="Rejected point-shadow viewport/target budget changed existing pixels/draw count";return false;}
  }
  if(ConfMan.hasKey("hd_scene_capture")){Graphics::Surface image;image.create(output.width,output.height,Graphics::PixelFormat::createFormatRGBA32());
   for(uint y=0;y<output.height;++y)for(uint x=0;x<output.width;++x){const uint i=(y*output.width+x)*4;const byte value=output.depth[y*output.width+x]<1?byte(CLIP((1-output.rgba[i])*255,0.f,255.f)):0;WRITE_UINT32(image.getBasePtr(x,y),image.format.RGBToColor(value,value,value));}
   Common::DumpFile out;if(!out.open(ConfMan.getPath("hd_scene_capture").join(Common::String::format("original-point-shadow-atlas-%u.png",test))) || !Image::writePNG(out,image)){image.free();return false;}image.free();}
  // The ordinary System Copy fixture has no compiled variance-identity14
  // permutation. Do not erase the identity or substitute another shader.
  // Variance pixels are checked by direct readback above; receiving/filtering
  // must use their original techniques before variance sampling is claimed.
  if(format==kShaderTargetR32F){
   const int techniqueSlot=gpuSymbol(metadata,"TSystem"),baseSlot=gpuSymbol(metadata,"tBaseMap"),samplerSlot=gpuSymbol(metadata,"SSSystemCopy"),pointSlot=gpuSymbol(metadata,"SSPoint");
   if(techniqueSlot<0 || baseSlot<0 || samplerSlot<0 || pointSlot<0)return false;
   auto copyContext=defaults;auto &slot=copyContext.slots[baseSlot];slot.texture.identity=shaderTextureIdentity(targetDescription.format,targetDescription.flags,targetDescription.resourceKind);slot.id=(metadata.symbols[baseSlot].id&0xfffff000U)|slot.texture.identity;slot.texture.present=true;slot.texture.source=906;slot.texture.width=views.width;slot.texture.packedHeight=views.height;slot.texture.packedDepth=1;slot.value.width=views.width;slot.value.packedHeight=views.height;slot.value.packedDepth=1;
   copyContext.slots[samplerSlot]=defaults.slots[pointSlot];gpuConstants(metadata,copyContext,"CBScreen",zero,4,8);
   const uint32 layouts[]={0xabee5001U,0,0,0};Common::Array<uint32> ids;ShaderPipelineKey key;
   if(!shaderContextIDs(metadata,copyContext,ids,error) || !buildShaderPipelineKey(metadata,metadata.symbols[techniqueSlot].passes[0],ids,layouts,0,key,error))return false;
   const auto *copyPipeline=findShaderPipeline(table,key.primary,key.secondary);if(!copyPipeline){error="Original shadow atlas Copy has no exact texture-identity key";return false;}
   ModelStreamBatch quad;quad.format=layouts[0];quad.stride=16;quad.vertexCount=4;quad.primitive=3;quad.vertices.resize(64);quad.indices.resize(12);const uint16 indices[]={0,1,2,2,1,3};
   for(uint i=0;i<6;++i)WRITE_LE_UINT16(quad.indices.data()+i*2,indices[i]);
   for(uint i=0;i<4;++i){const float x=i&1?1:-1,y=i&2?1:-1,words[]={x,y,(x+1)*.5f,(1-y)*.5f};for(uint j=0;j<4;++j)WRITE_LE_FLOAT32(quad.vertices.data()+i*16+j*4,words[j]);}
   ShaderGpuState state;state.depthTest=false;state.depthWrite=false;ShaderGpuFrame copied;
   if(!renderer.beginFrame(views.width,views.height,zero,1,error) || !renderer.draw(metadata,*copyPipeline,copyContext,quad,state,error) || !renderer.readFrame(copied,error) || copied.rgba!=output.rgba){error="Original point-shadow target differs after GPU Copy sampling";return false;}
  }
  if(format!=kShaderTargetFloat4 && !renderer.releaseRenderTarget(906,error))return false;
  debug("HD point-shadow atlas: PASS case%u: 22 source-selected batches x6 faces, %u coverage/%u interior pixels; original distance/moments, perspective depth, tile margins; target format%u, source target extra%u/texture identity%u",test,coverage,checked,uint(format),targetExtra,shaderTextureIdentity(targetDescription.format,targetDescription.flags,targetDescription.resourceKind));totalChecked+=checked;totalCoverage+=coverage;
 }
 debug("HD point-shadow pipeline: PASS 792 caster draws plus two original R32F GPU Copy draws, r112 authored point position/near/range, source cast mask8/enable/LOD selection; %u covered/%u interior pixels. Diagnostic float4 and original R32F/G16R16 formats; R32F atlas sampling matches every pixel; variance source extra12/identity14 retained, variance filtering/receiving not exercised. Supplied raster context; source lifecycle/filter/receiver/composite/live gameplay integration remain pending",totalCoverage,totalChecked);
 return true;
}
bool ProbeEngine::verifyGpuRenderer() {
	debug("HD original GPU: preparing metadata/package");
	const Common::Path game=ConfMan.getPath("path");Common::File metadataFile;Common::Array<byte>data;ShaderMetadata metadata;ShaderPackage package;ShaderPipelineTable table;ShaderBindingContext defaults;
	if(!metadataFile.open(Common::FSNode(game.join("nativePC/shader/BHDShaderPackage.mfx"))) || metadataFile.size()<24 || metadataFile.size()>16*1024*1024)return false;
	data.resize(metadataFile.size());if(metadataFile.read(data.data(),data.size())!=data.size() || !decodeShaderMetadata(data,metadata,_status) || !createShaderBindingContext(metadata,defaults,_status))return false;
	Common::File file;ArcIndex archive;
	if(!file.open(Common::FSNode(game.join("nativePC/sa/DX9/root.arc"))) || !archive.load(file,_status) || !gpuResource(file,archive,"sc\\DX9\\root",0x02358e1a,data,_status) ||
		!decodeShaderPackage(data,package,_status) || !decodeShaderPipelineTable(package,table,_status) || !validateShaderPipelineSymbols(metadata,table,_status))return false;
	file.close();if(!file.open(Common::FSNode(game.join("nativePC/arc/pl/pl00.arc"))) || !archive.load(file,_status))return false;
	debug("HD original GPU: preparing model/materials");
	SceneMesh mesh;Common::Array<PlayerBone>bones;Common::Array<MotionClip>clips;MaterialLibrary materials;
	if(!gpuResource(file,archive,"model\\pl\\pl00\\pl00",0x58a15856,data,_status) || !decodePlayerMesh(data,mesh,_status) || !decodeSkeleton(data,bones,_status) ||
		!gpuResource(file,archive,"model\\pl\\pl00\\pl00",0x2749c8a8,data,_status) || !decodeMaterialLibrary(data,materials,_status) || !resolveMaterialLibrary(metadata,materials,_status) ||
		!gpuResource(file,archive,"motion\\pl\\pl00\\pl00_0cmn",0x76820d81,data,_status) || !decodeMotions(data,clips,_status) || clips.size()<3)return false;
	Common::Array<ShaderTextureValue>textures;textures.resize(materials.textures.size());
	for(uint i=0;i<textures.size();++i){const auto &source=materials.textures[i];auto&t=textures[i];t.present=true;t.source=i;uint format;
		if(!source.type){if(source.record.size()!=76)return false;format=READ_LE_UINT32(source.record.data()+16);t.width=READ_LE_UINT32(source.record.data()+20);t.packedHeight=READ_LE_UINT32(source.record.data()+24);t.packedDepth=1;}
		else{if(!gpuResource(file,archive,source.path.c_str(),0x241f5deb,data,_status) || data.size()<16)return false;const uint32 dims=READ_LE_UINT32(data.data()+8),layout=READ_LE_UINT32(data.data()+12);format=(layout>>8)&255;t.width=(dims>>6)&8191;t.packedHeight=dims>>19;t.packedDepth=(layout>>16)&8191;}
		t.identity=shaderTextureIdentity(format,0,0);
	}
	const ShaderSymbol *technique=nullptr;for(const auto &s:metadata.symbols)if(s.name=="TShadowCast")technique=&s;
	if(!technique || technique->passes.empty() || mesh.streams->batches.size()!=45)return false;
	debug("HD original GPU: initializing renderer");
	ShaderGpu renderer;if(!renderer.initialize(_system,package,_status))return false;
	// Verify the real GPU allocation at every authored face/level. This also
	// catches incomplete cube mip chains and format-table mistakes (43 is BC3).
	uint texCount=0,mipCount=0,cubeCount=0;uint64 texBytes=0;
	for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].type==0x241f5deb){
		TextureImage image;if(!archive.readEntry(file,i,data,_status)||!decodeTextureImage(data,image,_status)||!renderer.uploadTexture(1000+i,data,_status))return false;
		for(const auto &mip:image.mips){Common::Array<byte>read;
			if(!renderer.readTextureMip(1000+i,mip.face,mip.level,read,_status)||read.size()!=mip.size||memcmp(read.data(),data.data()+mip.offset,mip.size)){
				_status=Common::String::format("Original GPU TEX storage differs at archive entry%u face%u mip%u",i,mip.face,mip.level);return false;
			}++mipCount;texBytes+=read.size();
		}
		// Rejected late-span corruption must leave all uploaded bytes intact.
		if(!texCount){auto invalid=data;invalid.resize(invalid.size()-1);const auto before=renderer.stats();Common::Array<byte> retained;
			if(renderer.uploadTexture(1000+i,invalid,_status)||renderer.stats().textureUploads!=before.textureUploads)return false;
			const auto &last=image.mips.back();if(!renderer.readTextureMip(1000+i,last.face,last.level,retained,_status)||retained.size()!=last.size||memcmp(retained.data(),data.data()+last.offset,last.size))return false;
		}
		++texCount;if(image.type==6)++cubeCount;
	}
	if(texCount!=54||cubeCount!=4){_status="Original GPU player TEX fixture resource count differs";return false;}
	debug("HD original GPU texture storage: PASS: %u original TEX (%u cubes), %u face/mip spans, %llu compressed bytes read back exactly; rejected replacement preserves previous storage",texCount,cubeCount,mipCount,(unsigned long long)texBytes);
	Common::CRC32 crc;uint totalInterior=0,totalCoverage=0;
	ShaderBindingContext sampleContext;const ShaderPipeline *samplePipeline=nullptr;const ModelStreamBatch *sampleBatch=nullptr;
	for(uint test=0;test<9;++test){
		debug("HD original GPU: preparing case %u",test);
		const MotionClip *clip=test<2 || test==8?nullptr:&clips[(test-2)/2];const float frame=clip?(clip->frames-1)*(test%2?.7f:.15f):0;
		Common::Array<Math::Vector3d>pose;Common::Array<Math::Matrix4>joints;ModelJointRows rows;
		if(!posePlayer(mesh,bones,clip,frame,pose,_status,false,&joints) || !prepareModelJointRows(*mesh.streams,joints,rows,_status))return false;
		ModelMatrixMapAllocator allocator;uint32 handle,dummy;if(test%2){for(uint r=0;r<7;++r)if(!allocateModelMatrixMap(allocator,336,dummy,_status))return false;if(!allocateModelMatrixMap(allocator,24,dummy,_status))return false;}
		ShaderBufferValue buffer,absentBuffer;buffer.source=17;buffer.data.resize(16384*64);memset(buffer.data.data(),0,buffer.data.size());
		if(!allocateModelMatrixMap(allocator,rows.count,handle,_status) || !writeModelMatrixMap(allocator,handle,16384,rows,buffer.data,_status) || !renderer.uploadFloat4Texture(900,1024,64,16384,buffer.data,_status))return false;
		const float clear[4]={0,0,0,0};const uint size=test==8?256:512;if(!renderer.beginFrame(size,size,clear,1,_status))return false;
		const float angle=test%2?.6f:0,zOffset=test==8?0:.5f;
		const float projection[]={cosf(angle)/150,0,-sinf(angle)/1000,0, 0,1.0f/150,0,0, sinf(angle)/150,0,cosf(angle)/1000,0, 0,-.6f,zOffset,1};const float zero[]={0,0,0,0};
		ShaderTextureValue matrix,absentTexture;matrix.present=true;matrix.source=900;matrix.width=1024;matrix.packedHeight=64;matrix.packedDepth=1;
		Common::Array<byte>scratch;scratch.resize(16);memset(scratch.data(),0xcd,16);uint selected=0;
		for(const auto &batch:mesh.streams->batches){if(!(READ_LE_UINT16(batch.record)&1))continue;
			const MaterialDefinition*material=nullptr;const auto &name=mesh.materialNames[batch.material];const uint hash=crc.crcFast((const byte*)name.c_str(),name.size())^0xffffffffU;for(const auto &m:materials.materials)if(m.nameHash==hash)material=&m;if(!material)return false;
			ShaderBindingContext context=defaults;
			if(!applyMaterialShaderBindings(metadata,*material,textures,defaults,context,_status) || !applyModelShaderFunctions(metadata,batch,defaults,context,_status) ||
				!applyShadowDepthShaderFunctions(metadata,true,defaults,context,_status) || !applyShaderColorFunctions(metadata,true,defaults,context,_status) ||
				!applyModelMatrixMapBindings(metadata,handle,16384,matrix,absentTexture,buffer,absentBuffer,scratch,context,_status))return false;
			gpuConstants(metadata,context,"CBViewProjection",projection,16);gpuConstants(metadata,context,"CBScreen",zero,4,8);gpuConstants(metadata,context,"CBShadowCast",zero,4);gpuConstants(metadata,context,"CBMorph",zero,4);
			Common::Array<uint32>ids;ShaderPipelineKey key;const uint32 layouts[]={batch.format,0,0,0};if(!shaderContextIDs(metadata,context,ids,_status) || !buildShaderPipelineKey(metadata,technique->passes[0],ids,layouts,0,key,_status))return false;
			const auto *pipeline=findShaderPipeline(table,key.primary,key.secondary);if(!pipeline){_status="Original controlled shadow pass has no exact paired shader key";return false;}
			ShaderGpuState state;if(!renderer.draw(metadata,*pipeline,context,batch,state,_status))return false;++selected;
			if(!samplePipeline){sampleContext=context;samplePipeline=pipeline;sampleBatch=&batch;}
		}
		ShaderGpuFrame output;uint checked=0,coverage=0;
		if(selected!=31 || !renderer.readFrame(output,_status) || !gpuReference(output,pose,mesh,angle,zOffset,checked,coverage,_status))return false;
		if(!test){
			const auto before=renderer.stats();auto missingTexture=sampleContext;
			const auto *matrixSymbol=findShaderSymbol(metadata,0xe06ea332U);if(!matrixSymbol)return false;
			missingTexture.slots[matrixSymbol-metadata.symbols.data()].texture.present=false;
			Common::Array<byte>shortTexture;ShaderGpuState state;
			if(renderer.draw(metadata,*samplePipeline,missingTexture,*sampleBatch,state,_status) ||
				renderer.uploadFloat4Texture(900,1024,64,16384,shortTexture,_status) || renderer.beginFrame(0,size,clear,1,_status) ||
				renderer.initialize(_system,package,_status)){_status="Original GPU accepted invalid replacement input";return false;}
			ShaderGpuFrame retained;if(!renderer.readFrame(retained,_status) || retained.width!=output.width || retained.height!=output.height ||
				retained.rgba!=output.rgba || retained.depth!=output.depth || renderer.stats().draws!=before.draws || renderer.stats().textureUploads!=before.textureUploads || renderer.stats().programs!=before.programs){_status="Rejected original GPU input changed the existing frame/resources";return false;}
			debug("HD original GPU rejection: PASS: missing texture, short upload, invalid resize and duplicate initialization preserve all float color/depth pixels and resource counters");
		}
		totalInterior+=checked;totalCoverage+=coverage;debug("HD original GPU case: PASS: %u, %ux%u, %u batches, %u covered/%u interior pixels; %s, atlas %08x",test,size,size,selected,coverage,checked,test==8?"D3D near-plane clipping":"posed depth/moments",handle);
	}
	const auto stats=renderer.stats();if(stats.programs!=5 || stats.shaders!=6 || stats.draws!=279 || stats.textureUploads!=9+texCount){_status="Original GPU cache/upload profile differs";return false;}
	if(!gpuSamplerReference(renderer,metadata,table,defaults,_status))return false;
	const auto finalStats=renderer.stats();if(finalStats.programs!=6||finalStats.shaders!=8||finalStats.draws!=296||finalStats.textureUploads!=69){_status="Original GPU combined texture/sampler cache profile differs";return false;}
	// Recreate the executor while ScummVM retains ownership of its GL context.
	renderer.shutdown();renderer.shutdown();ShaderGpuFrame reset;reset.width=123;
	if(renderer.readFrame(reset,_status) || reset.width!=123 || renderer.stats().draws || !renderer.initialize(_system,package,_status))return false;
	const float clear[]={.125f,.25f,.5f,1};if(!renderer.beginFrame(32,64,clear,.3f,_status) || !renderer.readFrame(reset,_status))return false;
	for(uint i=0;i<reset.depth.size();++i){if(fabsf(reset.depth[i]-.3f)>0.000001f)return false;for(uint c=0;c<4;++c)if(reset.rgba[i*4+c]!=clear[c])return false;}
	debug("HD original GPU lifecycle: PASS: repeated shutdown, unavailable readback preservation and reinitialization with a fresh 32x64 float/depth target");
	// Verify the width needed by the original quality0 point atlas without
	// claiming a full6144x4096 high-quality allocation/performance test.
	if(renderer.maximumTargetDimension()>=6144){
		if(!renderer.beginFrame(6144,64,clear,.3f,_status) || !renderer.readFrame(reset,_status) || reset.width!=6144 || reset.height!=64)return false;
		for(uint i=0;i<reset.depth.size();++i){if(fabsf(reset.depth[i]-.3f)>0.000001f)return false;for(uint c=0;c<4;++c)if(reset.rgba[i*4+c]!=clear[c])return false;}
		debug("HD original GPU target width: PASS6144x64 (source high-quality point-atlas width; full-height allocation/performance not tested)");
	}

	renderer.shutdown();
	if(!gpuRetainedTargets(_system,metadata,package,table,defaults,_status))return false;
	if(!gpuMainMaterial(_system,game,metadata,defaults,mesh,bones,clips,materials,textures,_status))return false;
	if(!gpuPointShadow(_system,game,metadata,package,table,defaults,mesh,bones,clips,materials,textures,_status))return false;
	debug("HD original GPU: PASS: ScummVM-owned context, %u cached programs/%u shaders/%u texture uploads/%u indexed draws; %u covered/%u interior float pixels match CPU geometry, nearest depth and moments; D3D near-plane clipping and target resize verified; controlled pass inputs, live game renderer/material/lighting integration pending",finalStats.programs,finalStats.shaders,finalStats.textureUploads,finalStats.draws,totalCoverage,totalInterior);
	return true;
}
} // namespace HD
} // namespace Reevengi
