/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_SOUNDWAVEBINDINGS_H
#define REEVENGI_HD_SOUNDWAVEBINDINGS_H
#include "common/array.h"
#include "common/str.h"
namespace Reevengi { namespace HD {
struct SoundCue;
struct SoundWaveBinding {uint16 wave=0;Common::String path;};
// Concrete installed SE SBKRv4 key/path layout. Never synthesize a filename.
bool decodeSoundWaveBindings(const Common::Array<byte> &data,Common::Array<SoundWaveBinding> &bindings,Common::String &error);
enum SoundWaveBindingState {kSoundRequestAbsent,kSoundWaveUnbound,kSoundWaveBound};
SoundWaveBindingState soundCueWaveBinding(const Common::Array<SoundCue> &cues,const Common::Array<SoundWaveBinding> &bindings,uint cue,const SoundWaveBinding *&binding);
} }
#endif
