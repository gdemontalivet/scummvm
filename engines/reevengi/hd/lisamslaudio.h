/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_LISAMSLAUDIO_H
#define REEVENGI_HD_LISAMSLAUDIO_H
#include "engines/reevengi/hd/motioncontroller.h"
#include "engines/reevengi/hd/motionsignals.h"
#include "common/str.h"
namespace Reevengi { namespace HD {
// Actual em0a profile:4E2E70 selector0A,primary19,multiple-profiles0.
// A family9 child is NOT a main Lisa; its separate +40 dispatch is not
// admitted by this owner. Missing cues remain backend lookup misses.
struct LisaMslAudioProfile {
 bool managerPresent=true,bankPresent=true;
 uint activeFamily=19,actorFamily=19;
 bool multipleProfiles=false;
 uint32 commonFlags=0; //actor1444;bit27 bypasses occlusion/reverb updates.
 Math::Vector3d globalOffset; //D58DF0/4/8,not actor position.
 float roomReverbGain=0; //manager5CC78 OutputLevel,linear; NOT stereo pan.
};
struct LisaMslAudioRoomHit {bool hit=false;Math::Vector3d position;};
// Reached4E33E0 arithmetic after real directed source queries. Caller uses
//camera(manager5BB00)->sound,then reverse ONLY if first hit. Exact filter:
//791A10(7FFFFFFF,3FFFFFFF,0,0,10,0,1,1,0,1),791DF0(2,400,1,1).
//No line geometry is fabricated here; unbound queries must refuse upstream.
bool evaluateLisaMslRoomScale(const Math::Vector3d &camera,
 const LisaMslAudioRoomHit &first,const LisaMslAudioRoomHit &reverse,float &scale);
class LisaMslAudioBackend {
public:
 virtual ~LisaMslAudioBackend() {}
 // False means missing native owners; refusal leaves FIFO untouched.
 // Queues themselves are VOID in the original,including full/missing cues.
 virtual bool bound()const=0;
 virtual void queueCue(uint cue,const Math::Vector3d &position)=0; //775030.
 virtual float roomScale(const Math::Vector3d &position)=0; //4E33E0.
 virtual void queueScale(uint cue,float value)=0; //7789A0: multiply88/9C/128.
 virtual void queueReverbGain(uint cue,float value)=0; //778490: multiply9C.
};
// Complete main5E2E00 FIFO consumption + reached4E0E20 em0a routing.
// VirtualDC=462C70 is a proved no-op. Call BEFORE572BC0 maintenance.
// jointPosition is the REAL virtual50(0) result,not controller root motion
// or an actor/fixed-camera approximation. Null bank/manager never reads it.
// Preserves low bytes,queued count,marker caches and previousMarkers.
bool dispatchLisaMslAudio(MotionSignalState &,MotionControllerState &,
 const LisaMslAudioProfile &,bool jointBound,const Math::Vector3d &jointPosition,
 LisaMslAudioBackend &,Common::String &error);
} }
#endif
