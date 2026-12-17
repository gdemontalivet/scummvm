/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Stream callbacks follow ScummVM's audio/decoders/vorbis.cpp convention.
 */
#define FORBIDDEN_SYMBOL_EXCEPTION_FILE
#define FORBIDDEN_SYMBOL_EXCEPTION_fseek
#include "engines/reevengi/hd/sound.h"
#include "audio/decoders/vorbis_intern.h"
#include "common/stream.h"

namespace Reevengi {
namespace HD {
#ifdef USE_VORBIS
static size_t readAudio(void *out, size_t size, size_t count, void *context) {
	if (!size || uint64(size)*count > 0xffffffffU) return 0;
	return ((Common::SeekableReadStream *)context)->read(out,size*count)/size;
}
static int seekAudio(void *context, ogg_int64_t offset, int whence) { return ((Common::SeekableReadStream *)context)->seek(offset,whence)?0:-1; }
static int closeAudio(void *) { return 0; }
static long tellAudio(void *context) { return ((Common::SeekableReadStream *)context)->pos(); }

// Read whole source frames. The shared decoder's 8192-byte buffer leaves a
// partial 5.1 frame and causes OV_EINVAL, so it cannot be wrapped for this use.
class HDVorbisStream : public Audio::SeekableAudioStream {
public:
	HDVorbisStream(Common::SeekableReadStream *source) : _source(source) {
		const ov_callbacks callbacks = {readAudio,seekAudio,closeAudio,tellAudio};
		if (ov_open_callbacks(source,&_file,nullptr,0,callbacks) < 0) return;
		_open = true; const vorbis_info *info = ov_info(&_file,-1);
		if (!info || ov_streams(&_file) != 1 || (info->channels != 1 && info->channels != 2 && info->channels != 6) || info->rate < 8000 || info->rate > 192000) return;
		const ogg_int64_t frames = ov_pcm_total(&_file,-1);
		if (frames <= 0 || frames > 0x3fffffff) return;
		_channels = info->channels; _frames = frames; _rate = info->rate;
	}
	~HDVorbisStream() override { if (_open) ov_clear(&_file); delete _source; }
	uint channels() const { return _channels; }
	uint32 frames() const { return _frames; }
	bool isStereo() const override { return true; }
	int getRate() const override { return _rate; }
	Audio::Timestamp getLength() const override { return Audio::Timestamp(0,_frames,_rate); }
	bool endOfData() const override { return !_channels || (_at == _count && _ended); }
	int readBuffer(int16 *out, int samples) override {
		if (!_channels || samples <= 0) return 0;
		int done = 0;
		while (done < samples) {
			if (_at == _count) {
				if (_ended) break;
				int16 raw[1024*6]; long bytes = 0; uint holes = 0;
				do {
#ifdef USE_TREMOR
					bytes = ov_read(&_file,(char *)raw,1024*_channels*2,nullptr);
#else
#ifdef SCUMM_BIG_ENDIAN
					const int bigEndian = 1;
#else
					const int bigEndian = 0;
#endif
					bytes = ov_read(&_file,(char *)raw,1024*_channels*2,bigEndian,2,1,nullptr);
#endif
				} while (bytes == OV_HOLE && ++holes < 4);
				if (bytes <= 0 || bytes % (_channels*2)) { _ended = true; break; }
				_count = bytes/(_channels*2)*2; _at = 0;
				for (uint i = 0; i < _count/2; ++i) downmixVorbisFrame(raw+i*_channels,_channels,_mixed+i*2);
			}
			const uint take = MIN<uint>(samples-done,_count-_at);
			memcpy(out+done,_mixed+_at,take*sizeof(int16)); _at += take; done += take;
		}
		return done;
	}
	bool seek(const Audio::Timestamp &where) override {
		const int64 frame = where.convertToFramerate(_rate).totalNumberOfFrames();
		if (!_channels || frame < 0 || uint64(frame) > _frames || ov_pcm_seek(&_file,frame) != 0) return false;
		_at = _count = 0; _ended = false; return true;
	}
private:
	Common::SeekableReadStream *_source;
	OggVorbis_File _file = {};
	bool _open = false, _ended = false;
	uint _channels = 0, _at = 0, _count = 0, _rate = 0;
	uint32 _frames = 0;
	int16 _mixed[2048];
};
#endif

Audio::SeekableAudioStream *makeHDVorbisStream(Common::SeekableReadStream *source, uint channels, uint rate, uint32 frames, Common::String &error) {
	error = "Vorbis support is unavailable or the audio stream is invalid";
	if (!source) return nullptr;
#ifdef USE_VORBIS
	HDVorbisStream *stream = new HDVorbisStream(source);
	if (!stream->channels() || (channels && stream->channels() != channels) || (rate && uint(stream->getRate()) != rate) || (frames && stream->frames() != frames)) {
		delete stream; return nullptr;
	}
	error.clear(); return stream;
#else
	delete source; return nullptr;
#endif
}
} // namespace HD
} // namespace Reevengi
