/* ScummVM - Graphic Adventure Engine
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef REEVENGI_HD_ARC_H
#define REEVENGI_HD_ARC_H

#include "common/array.h"
#include "common/str.h"
#include "common/stream.h"

namespace Reevengi {
namespace HD {

struct ArcEntry {
	Common::String path;
	uint32 type;
	uint32 packedSize;
	uint32 unpackedSize;
	uint32 offset;
	byte flags;
};

// Read-only MT Framework ARC v7 index. The caller retains the source stream.
class ArcIndex {
public:
	bool load(Common::SeekableReadStream &stream, Common::String &error);
	bool readEntry(Common::SeekableReadStream &stream, uint index,
	               Common::Array<byte> &output, Common::String &error) const;
	const Common::Array<ArcEntry> &entries() const { return _entries; }

private:
	Common::Array<ArcEntry> _entries;
};

} // namespace HD
} // namespace Reevengi

#endif
