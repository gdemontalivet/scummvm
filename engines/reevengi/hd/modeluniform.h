/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_MODELUNIFORM_H
#define REEVENGI_HD_MODELUNIFORM_H
#include "engines/reevengi/hd/modelstream.h"
#include "math/matrix4.h"
namespace Reevengi {
namespace HD {
struct ModelJointRows {
	uint count=0;
	Common::Array<byte> data; // Three LE float4 rows per joint, original upload order.
};
struct ModelMatrixMapAllocator {
	uint32 occupied[64]={},written[64]={}; // Original 28 allocation bits per row.
};
struct ModelMatrixMapPlan {
	uint32 handle=0xffffffffU,rowPitch=0,capacityBytes=0;
	uint64 byteOffset=0;
	uint row=0,firstBlock=0,blocks=0;
	uint vectorLimitTag=0; // >=16 leaves original constant-buffer views unchanged.
	uint32 constantWords[3]={}; // CBSkinning's fourth word is unwritten.
};
// Original first-fit allocation in 64 rows of 28 blocks, 12 joints per block.
// Counts through 336 are representable; zero retains the source's empty handle.
// Allocation failure preserves the allocator and caller's previous handle.
bool allocateModelMatrixMap(ModelMatrixMapAllocator &allocator,uint jointCount,uint32 &handle,Common::String &error);
bool releaseModelMatrixMap(ModelMatrixMapAllocator &allocator,uint32 handle,Common::String &error);
// Decode the original packed handle and row-pitch address, texture coordinates
// and dynamic constant-buffer limit. No host addresses or GPU allocation.
bool planModelMatrixMap(uint32 handle,uint32 rowPitch,ModelMatrixMapPlan &plan,Common::String &error);
// Claim a region once per caller-controlled write phase and copy only authored
// joint rows. Unused block capacity and surrounding bytes remain untouched.
// Release does not clear write claims; the caller controls when claims reset.
bool writeModelMatrixMap(ModelMatrixMapAllocator &allocator,uint32 handle,uint32 rowPitch,
	const ModelJointRows &rows,Common::Array<byte> &data,Common::String &error);
// Multiply original, unadjusted MOD inverse-bind matrices by supplied current
// joint transforms. Inputs use ScummVM's transposed (column-vector) convention.
// This consumes normalized packed positions; it does not use CPU inverseBox
// adjustment, normalize weights, add an actor transform or call a GPU API.
// The source's pairwise float arithmetic is retained; failure is transactional.
bool prepareModelJointRows(const ModelStreams &streams,const Common::Array<Math::Matrix4> &jointPose,
	ModelJointRows &rows,Common::String &error);
} // namespace HD
} // namespace Reevengi
#endif
