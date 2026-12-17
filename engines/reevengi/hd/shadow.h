/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_SHADOW_H
#define REEVENGI_HD_SHADOW_H
#include "common/array.h"
#include "common/str.h"
#include "engines/reevengi/hd/modelstream.h"
namespace Reevengi { namespace HD {
struct ShadowDrawMasks { uint16 cast=0,include=0,exclude=0; };
// Source7cd040. Stage1/2 are the two cached/static draw phases; other
// stages retain zero include/exclude masks. Any nonzero shadow group uses512.
ShadowDrawMasks shadowDrawMasks(uint group,uint stage);
// Source7ef49f..7ef4f3 part visibility, record+8 enable, LOD and pass intersection.
// Frustum/occlusion/callback selection remains the scene controller's job.
bool modelBatchInPass(const ModelStreamBatch &batch,bool partVisible,byte lod,uint16 pass);
struct ShadowTextureDescription {
	uint width=0,height=0,levels=1,format=0,resourceKind=0;
	uint32 flags=0;
};
struct PointShadowTargetLayout {
	ShadowTextureDescription color,temporary,depth,cachedColor,cachedDepth;
};
// Source7d3f10 allocation arguments, after the controller resolves map size.
// Variance flags0xc0e000 also select texture identity14 and target key extra12.
// Describes resources only: allocation gates, caches and ownership remain external.
bool preparePointShadowTargetLayout(uint mapType,uint mapSize,PointShadowTargetLayout &layout,Common::String &error);
struct ShadowFaceView {
	float view[16]={},viewProjection[16]={}; // Original row-vector memory order.
	uint left=0,top=0,right=0,bottom=0; // Top-left atlas pixel coordinates.
};
struct PointShadowViews {
	float projection[16]={};
	ShadowFaceView faces[6];
	uint width=0,height=0;
};
// Source7d52d0/6c5070/6c56e0: +X,-X,+Y,-Y,+Z,-Z in a3x2 atlas,
// 8-pixel tile margins, 90-degree LH projection and D3D depth0..1.
// Map size is a resolved, 32-aligned caller input, not an authored setter assignment.
bool preparePointShadowViews(const float position[3],float nearClip,float distance,uint mapSize,
	PointShadowViews &views,Common::String &error);
// Source7defc0/7df190 writes words0..3/5..7, preserving scratch word4.
bool prepareLocalShadowLightConstants(const float position[3],const float *direction,float distance,
	const Common::Array<byte> &scratch,Common::Array<byte> &constants,Common::String &error);
// Source7d4d60 writes depth bias, slope bias and alpha threshold; word3 retains
// its previous scratch contents. These are constants, not raster bias state.
bool prepareShadowCastConstants(float bias,float slope,float alpha,const Common::Array<byte> &scratch,
	Common::Array<byte> &constants,Common::String &error);
struct ShadowReceiverState {
	uint32 mapType=0,pcfType=0,mode118=0;
	// Raw source fields +7a/+129; their lifetime belongs to the controller.
	bool comparison7a=false,flag129=false;
};
struct ShadowReceiverFunctions {
	// Source vtable+78 plan: receive, RT, multiple RT, filter, point filter,
	// light face, attenuation, sampler. Caller7dfb20 zeroes the plan first.
	uint32 words[8]={};
};
ShadowReceiverFunctions selectShadowReceiverFunctions(bool point,const ShadowReceiverState &state);
struct PointShadowReceiverParameters {
	float position[3]={};
	float distance=0,distanceBias=0,attenuation=0,borderGradation=0;
	float varianceMinimum=0,variancePower=0;
	uint mapType=0,mapSize=0,textureWidth=0,textureHeight=0;
	bool texturePresent=false;
};
// Source7dfb20 initialization +7dff50(nonprojected) +7e2d40 receiver CB.
// Does not prepare the separate optional frustum, projected receiver transform,
// source allocation/journals, shadow textures or frame-owned global state.
bool preparePointShadowReceiverConstants(const PointShadowReceiverParameters &parameters,
	Common::Array<byte> &constants,Common::String &error);
} }
#endif
