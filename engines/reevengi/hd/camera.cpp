/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/camera.h"
#include "common/endian.h"
#include "common/memstream.h"

namespace Reevengi {
namespace HD {

static bool checkClass(const Common::Array<byte> &data, uint32 offset, uint32 dataStart,
		const char *const *names, const uint16 *types, uint count) {
	if (offset < 32 || uint64(offset) + 8 + count * 24 > dataStart ||
	    READ_LE_UINT32(data.data() + offset + 4) != count)
		return false;
	for (uint i = 0; i < count; ++i) {
		const byte *field = data.data() + offset + 8 + i * 24;
		const uint64 nameOffset = uint64(READ_LE_UINT32(field)) + 24;
		const uint length = strlen(names[i]) + 1;
		const uint16 size = types[i] == 20 ? 16 : (types[i] == 3 ? 1 : 4);
		if (nameOffset + length > dataStart || READ_LE_UINT16(field + 4) != types[i] ||
		    READ_LE_UINT16(field + 6) != size ||
		    memcmp(data.data() + nameOffset, names[i], length))
			return false;
	}
	return true;
}

static bool readValues(Common::SeekableReadStream &stream, float *values, uint count) {
	if (stream.readUint32LE() != 1)
		return false;
	for (uint i = 0; i < count; ++i) {
		values[i] = stream.readFloatLE();
		// This also rejects NaN and infinity, without platform-specific math calls.
		if (!(values[i] >= -100000000.0f && values[i] <= 100000000.0f))
			return false;
	}
	return !stream.err() && !stream.eos();
}

bool decodeCameras(const Common::Array<byte> &data, Common::Array<RoomCamera> &cameras, Common::String &error) {
	cameras.clear();
	error = "Unsupported or malformed XFS camera array";
	if (data.size() < 32 || READ_BE_UINT32(data.data()) != MKTAG('X', 'F', 'S', 0) ||
	    READ_LE_UINT16(data.data() + 4) != 15 || READ_LE_UINT32(data.data() + 16) != 2)
		return false;
	const uint64 start = uint64(READ_LE_UINT32(data.data() + 20)) + 24;
	const uint64 class0 = uint64(READ_LE_UINT32(data.data() + 24)) + 24;
	const uint64 class1 = uint64(READ_LE_UINT32(data.data() + 28)) + 24;
	if (start + 17 > data.size() || class0 >= start || class1 >= start)
		return false;
	static const char *const rootNames[] = { "mAutoDelete", "mpArray" };
	static const uint16 rootTypes[] = { 3, 0xa002 };
	static const char *const cameraNames[] = { "mCameraPos", "mTargetPos", "mRoll", "mFovy" };
	static const uint16 cameraTypes[] = { 20, 20, 12, 12 };
	if (!checkClass(data, class0, start, rootNames, rootTypes, 2) ||
	    !checkClass(data, class1, start, cameraNames, cameraTypes, 4))
		return false;

	Common::MemoryReadStream stream(data.data(), data.size());
	stream.seek(start);
	if (stream.readUint16LE() != 1 || stream.readUint16LE() != 0)
		return false;
	const uint32 rootSize = stream.readUint32LE();
	if (uint64(start) + 4 + rootSize != data.size() || stream.readUint32LE() != 1)
		return false;
	if (stream.readByte() > 1)
		return false;
	const uint32 count = stream.readUint32LE();
	if (!count || count > 256 || uint64(stream.pos()) + uint64(count) * 64 != data.size() ||
	    READ_LE_UINT32(data.data() + 8) != count + 1)
		return false;
	Common::Array<RoomCamera> result;
	for (uint i = 0; i < count; ++i) {
		if (stream.readUint16LE() != 3 || stream.readUint16LE() != i + 1 || stream.readUint32LE() != 60)
			return false;
		RoomCamera camera;
		if (!readValues(stream, camera.position, 4) || !readValues(stream, camera.target, 4) ||
		    !readValues(stream, &camera.roll, 1) || !readValues(stream, &camera.fovY, 1) ||
		    !(camera.fovY > 0 && camera.fovY < 180))
			return false;
		result.push_back(camera);
	}
	cameras = result;
	error.clear();
	return true;
}

bool decodeCutScreenParams(const Common::Array<byte> &data, CutScreenParams &params, Common::String &error) {
	params = CutScreenParams();
	error = "Unsupported or malformed rCutScrParam";
	if (data.size() != 44 || READ_LE_UINT32(data.data()) != 1) return false;
	for (uint i = 4; i <= 20; i += 4)
		if (READ_LE_UINT32(data.data()+i) > 1) return false;
	const uint layers = READ_LE_UINT32(data.data()+24), scroll = READ_LE_UINT32(data.data()+28);
	const float offset = READ_LE_FLOAT32(data.data()+32), range = READ_LE_FLOAT32(data.data()+36), bias = READ_LE_FLOAT32(data.data()+40);
	// The installed animated cuts include14/15/30 baked images. This
	// bound protects the native decoder; eight was not a format limit.
	if (layers > 32 || scroll > 1 || !(offset >= -10000 && offset <= 10000) ||
	    !(range >= 0 && range < 1) || !(bias >= -10 && bias <= 10)) return false;
	// Realtime rooms have no baked layers. r112 cut3 also requests a
	// mirror-model pass; retain it separately from its base scenery.
	if (!layers) for (uint i=4;i<=20;i+=4) if (i!=16 && READ_LE_UINT32(data.data()+i)) return false;
	params.movie=READ_LE_UINT32(data.data()+4)!=0;
	params.mirrorModel = READ_LE_UINT32(data.data()+16)!=0;
	params.layers = layers; params.playerScroll = scroll;
	params.offsetY = offset; params.scrollRange = range; params.rangeOffset = bias;
	error.clear(); return true;
}

// Source 56DC80 binds rCutScrParam.OffsetY to currentCamera3C4;
// 56DD40 changes the same scroll offset through managerA4. The native crop
// adapter maps source 180 units onto the active widescreen crop range
// (360 pixels at native 1920x1440 -> 1920x1080).
bool WidescreenPan::sourceOffset(float sourceY, bool wide) {
	if (!(sourceY >= -10000 && sourceY <= 10000)) return false;
	const float range = float(_sceneHeight - _wideHeight);
	const uint before = top();
	_ready = true;
	_targetOffset = _top = wide ? CLIP(sourceY * (range / 180.f), 0.f, range) : 0;
	return before != top();
}
bool WidescreenPan::update(float projectedAnchorY, uint32 elapsed, bool wide, const CutScreenParams &params) {
	if (!(projectedAnchorY >= -10000000 && projectedAnchorY <= 10000000) || !_sceneHeight) return false;
	const float range = float(_sceneHeight - _wideHeight);
	const float halfScene = _sceneHeight * 0.5f;
	const float halfRange = range * 0.5f;
	const uint before = top();
	float target = 0;
	if (wide && range > 0) {
		if (!params.playerScroll) target = CLIP(params.offsetY * (range / 180.0f), 0.0f, range);
		else {
			// Original display handler 0x6b2293..0x6b2358: centered dead
			// zone in NDC, then a 0.4*(1-range) ramp to either crop edge.
			const float center = 1.0f - projectedAnchorY / halfScene + params.rangeOffset;
			const float ramp = 0.4f * (1.0f - params.scrollRange);
			if (!(ramp > 0)) return false;
			const float follow = center > params.scrollRange ? MIN((center - params.scrollRange) / ramp, 1.0f) :
				center < -params.scrollRange ? MAX((center + params.scrollRange) / ramp, -1.0f) : 0;
			target = halfRange * (1.0f - follow);
		}
	}
	if (!_ready || !wide || !params.playerScroll) _targetOffset = _top = target;
	else if (elapsed) {
		// Original mRate defaults to 0.1 (0x6b0879). Display update
		// 0x6b2358..0x6b2382 first lerps mTargetOffsetY, then the visible
		// offset toward that NEW value. Normalize this recurrence to a
		// provisional 60 Hz display cadence so native frame rate cannot
		// change its speed. Its fractional matrix power preserves both
		// stages and agrees exactly with n ordinary updates at integer n.
		const float steps = elapsed * 0.06f, decay = powf(0.9f, steps);
		const float previousTarget = _targetOffset - target;
		_top = CLIP(target + decay * (_top - target + 0.1f * steps * previousTarget), 0.0f, range);
		_targetOffset = target + decay * previousTarget;
	}
	_ready = true;
	return top() != before;
}

} // namespace HD
} // namespace Reevengi
