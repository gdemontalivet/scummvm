/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINMSLAUDIO_H
#define REEVENGI_HD_CABINMSLAUDIO_H
#include "cabinmotion.h"
#include "lisamslaudio.h"
namespace Reevengi { namespace HD {
// Concrete resource/runtime bridge. Does NOT advance time,scan MSL again,
// regenerate markers,consume child notices or perform model maintenance.
bool dispatchCabinLisaMslAudio(CabinMotionRuntime &,const LisaMslAudioProfile &,
 LisaMslAudioBackend &,Common::String &error);
} }
#endif
