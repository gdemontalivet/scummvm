/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_MODELSTREAM_H
#define REEVENGI_HD_MODELSTREAM_H
#include "common/array.h"
#include "common/str.h"
namespace Reevengi {
namespace HD {
struct ModelStreamBatch {
	uint32 format=0,material=0,group=0,firstVertex=0,firstIndex=0;
	uint32 sourceVertexOffset=0,sourceIndexOffset=0;
	uint16 vertexCount=0,stride=0,minimumIndex=0;
	byte primitive=0,record[48]={};
	Common::Array<byte> vertices,indices; // Original packed bytes, including all channels.
};
struct ModelStreams {
	// Original bytes preceding the vertex buffer. Retained file offsets remain
	// offsets; this prefix and the selected batches are not a reconstructed file.
	Common::Array<byte> metadata;
	Common::Array<ModelStreamBatch> batches;
};
// Bounded MOD v210 packed draw streams. Null groups selects group 0, matching
// the existing mesh loader; explicit groups retain the selected body parts.
// Failure preserves the previously published streams.
bool decodeModelStreams(const Common::Array<byte> &data,ModelStreams &streams,Common::String &error,const Common::Array<uint> *groups=nullptr);
} // namespace HD
} // namespace Reevengi
#endif
