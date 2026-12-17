/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/shadow.h"
#include "common/endian.h"
#include <cmath>
namespace Reevengi { namespace HD {
ShadowDrawMasks shadowDrawMasks(uint group,uint stage) {
	ShadowDrawMasks masks;masks.cast=group ? 512 : 8;
	if(stage==1 || stage==2){masks.include=masks.cast|0x2000;masks.exclude=stage==1 ? masks.include : masks.cast;}
	return masks;
}
bool modelBatchInPass(const ModelStreamBatch &batch,bool visible,byte lod,uint16 pass) {
	return visible && (batch.record[8]&1) && (batch.record[7]&lod) && (READ_LE_UINT16(batch.record)&pass);
}
bool preparePointShadowTargetLayout(uint mapType,uint size,PointShadowTargetLayout &layout,Common::String &error) {
	error="Invalid original point-shadow target size";
	if(size<32 || size>4096 || (size&31))return false;
	PointShadowTargetLayout next;
	next.color.width=size*3;next.color.height=size*2;next.color.resourceKind=2;
	next.color.format=mapType==1 ? 12 : 14;next.color.flags=mapType==1 ? 0xc0e000U : 0;
	next.temporary=next.cachedColor=next.color;
	next.depth.width=size*3;next.depth.height=size*2;next.depth.format=15;next.depth.resourceKind=5;
	next.cachedDepth=next.depth;next.cachedDepth.flags=0x80;
	layout=next;error.clear();return true;
}
static float product(float a,float b){volatile float value=a*b;return value;}
static float sum(float a,float b){volatile float value=a+b;return value;}
static float dot(const float a[3],const float b[3]){return sum(sum(product(a[0],b[0]),product(a[1],b[1])),product(a[2],b[2]));}
static bool vectorValid(const float *v){return v && v[0]>=-1000000 && v[0]<=1000000 && v[1]>=-1000000 && v[1]<=1000000 && v[2]>=-1000000 && v[2]<=1000000;}
bool preparePointShadowViews(const float position[3],float nearClip,float distance,uint size,PointShadowViews &views,Common::String &error) {
	error="Invalid original point-shadow projection";
	if(!vectorValid(position) || !(nearClip>0 && nearClip<distance && distance<=1000000) || size<32 || size>4096 || (size&31))return false;
	PointShadowViews result;result.width=size*3;result.height=size*2;
	const float cot=1/tanf(product(1.5707963705062866211f,.5f)),scale=distance/(distance-nearClip);
	result.projection[0]=cot;result.projection[5]=cot;result.projection[10]=scale;result.projection[11]=1;result.projection[14]=-product(scale,nearClip);
	static const float forward[6][3]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
	static const float up[6][3]={{0,1,0},{0,1,0},{0,0,-1},{0,0,1},{0,1,0},{0,1,0}};
	for(uint face=0;face<6;++face){auto &target=result.faces[face];const float *f=forward[face],*u=up[face];
		const float right[]={u[1]*f[2]-u[2]*f[1],u[2]*f[0]-u[0]*f[2],u[0]*f[1]-u[1]*f[0]};
		const float raised[]={f[1]*right[2]-f[2]*right[1],f[2]*right[0]-f[0]*right[2],f[0]*right[1]-f[1]*right[0]};
		for(uint axis=0;axis<3;++axis){target.view[axis*4]=right[axis];target.view[axis*4+1]=raised[axis];target.view[axis*4+2]=f[axis];}
		target.view[12]=-dot(position,right);target.view[13]=-dot(position,raised);target.view[14]=-dot(position,f);target.view[15]=1;
		for(uint row=0;row<4;++row)for(uint col=0;col<4;++col){float value=0;
			for(uint k=0;k<4;++k)value=sum(value,product(target.view[row*4+k],result.projection[k*4+col]));
			target.viewProjection[row*4+col]=value;
		}
		target.left=(face%3)*size+8;target.top=(face/3)*size+8;target.right=target.left+size-16;target.bottom=target.top+size-16;
	}
	views=result;error.clear();return true;
}
bool prepareLocalShadowLightConstants(const float position[3],const float *direction,float distance,
		const Common::Array<byte> &scratch,Common::Array<byte> &constants,Common::String &error) {
	error="Invalid original local-shadow light constants";
	if(!vectorValid(position) || (direction && !vectorValid(direction)) || !(distance>0 && distance<=1000000) || scratch.size()!=32)return false;
	auto next=scratch;for(uint i=0;i<3;++i){WRITE_LE_FLOAT32(next.data()+i*4,position[i]);WRITE_LE_FLOAT32(next.data()+(i+5)*4,direction ? direction[i] : 0);}
	WRITE_LE_FLOAT32(next.data()+12,1/distance);constants=next;error.clear();return true;
}
bool prepareShadowCastConstants(float bias,float slope,float alpha,const Common::Array<byte> &scratch,
		Common::Array<byte> &constants,Common::String &error) {
	error="Invalid original shadow-cast constants";
	if(!(bias>=-1000000 && bias<=1000000 && slope>=-1000000 && slope<=1000000 && alpha>=0 && alpha<=1) || scratch.size()!=16)return false;
	auto next=scratch;WRITE_LE_FLOAT32(next.data(),bias);WRITE_LE_FLOAT32(next.data()+4,slope);WRITE_LE_FLOAT32(next.data()+8,alpha);constants=next;error.clear();return true;
}
ShadowReceiverFunctions selectShadowReceiverFunctions(bool point,const ShadowReceiverState &s) {
	ShadowReceiverFunctions result;auto *w=result.words;
	if(point){
		w[0]=w[1]=0xf2b906b7U;w[2]=0x2087075bU;
		w[4]=s.mapType==1 ? 0xcc41169dU : s.mapType || !s.pcfType ? 0xa741069aU : s.pcfType==1 ? 0xf2eb169bU : s.pcfType==2 ? 0x4ad9769cU : 0x51056689U;
		w[6]=s.flag129 ? (s.mode118 ? 0x94b5867dU : 0x8187a67cU) : (s.mode118 ? 0x1990d680U : 0xc6bf767fU);
		w[7]=0x93bbf166U;
	}else{
		if(s.mapType==1){w[0]=0x313b96b5U;w[1]=0x2f2576b6U;w[2]=0x1f5d275aU;w[3]=0x4c59a694U;}
		else{
			w[0]=0xa97eb6a1U;w[1]=0xada616a2U;w[2]=0x56a59754U;
			if(s.mapType || !s.pcfType)w[3]=s.comparison7a ? 0x01f8a68cU : 0x858ec68bU;
			else if(s.pcfType==1)w[3]=s.comparison7a ? 0x73d8e68fU : 0xd024d68eU;
			else if(s.pcfType==2)w[3]=s.comparison7a ? 0x0df10692U : 0x6816b691U;
			else w[3]=0x51056689U;
		}
		w[6]=s.flag129 ? (s.mode118 ? 0x94b5867dU : 0x8187a67cU) : (s.mode118 ? 0x80e45682U : 0xedc8b681U);
		w[7]=s.flag129 ? 0x47a52254U : 0x93bbf166U;
	}
	w[5]=0x2da0e69fU;return result;
}
bool preparePointShadowReceiverConstants(const PointShadowReceiverParameters &p,Common::Array<byte> &constants,Common::String &error) {
	error="Invalid original point-shadow receiver inputs";
	if(!vectorValid(p.position) || !(p.distance>0 && p.distance<=1000000) || !(p.distanceBias>=-1000000 && p.distanceBias<=1000000) ||
		!(p.attenuation>=0 && p.attenuation<=1) || !(p.borderGradation>0 && p.borderGradation<=1000000) ||
		!(p.varianceMinimum>=0 && p.varianceMinimum<=1000000 && p.variancePower>=0 && p.variancePower<=1000000) ||
		p.mapSize<32 || p.mapSize>4096 || (p.mapSize&31) || (p.texturePresent && (!p.textureWidth || !p.textureHeight || p.textureWidth>16383 || p.textureHeight>16383)))return false;
	Common::Array<byte> next;next.resize(0x170);memset(next.data(),0,next.size());
	auto word=[&](uint index,float value){WRITE_LE_FLOAT32(next.data()+index*4,value);};
	if(p.mapType==1){word(87,p.varianceMinimum);word(88,p.variancePower);}
	else{word(68,p.texturePresent ? p.textureWidth : 1);word(69,p.texturePresent ? p.textureHeight : 1);word(70,p.texturePresent ? 1.f/p.textureWidth : 1);word(71,p.texturePresent ? 1.f/p.textureHeight : 1);}
	word(84,1/p.borderGradation);word(85,1024);
	for(uint i=0;i<3;++i){word(i,p.position[i]);word(i+8,p.distance);}
	word(3,1/p.distance);word(4,p.distanceBias);word(11,1/p.distance);
	word(60,product(p.distance,.8000000119209289551f));word(61,p.distance);
	word(64,8.f/(p.mapSize*3));word(65,8.f/(p.mapSize*2));word(66,float(p.mapSize-16)/(p.mapSize*3));word(67,float(p.mapSize-16)/(p.mapSize*2));word(90,p.attenuation);
	constants=next;error.clear();return true;
}
} }
