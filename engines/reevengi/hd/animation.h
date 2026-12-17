/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_ANIMATION_H
#define REEVENGI_HD_ANIMATION_H

#include "engines/reevengi/hd/geometry.h"
#include "math/matrix4.h"
#include "math/vector4d.h"

namespace Reevengi {
namespace HD {

struct PlayerBone {
	byte animationId = 0, parent = 255, mirror = 255;
	float length=0; // Original MOD bone record+8; used by uEm30's tail solver.
	Math::Matrix4 localBind, inverseBind;
};

struct MotionKey {
	uint32 frame = 0;
	Math::Vector4d value;
};

struct MotionTrack {
	byte boneId = 0, usage = 0;
	// LMT descriptor+4, copied into the original channel reader by a7a780.
	// Root service weights are independent of the model-channel layer weight.
	float sourceWeight = 1;
	uint32 sourceDataOffset = 0; // LMT descriptor+0x0c, retained for real reader binding.
	Common::Array<MotionKey> keys;
};

struct MotionClip {
	uint frames = 0;
	int loopFrame = -1;
	Common::Array<MotionTrack> tracks;
};

// Retail 0x4fb260 chooses the weapon-bank gait at >= half health, except
// poison status bits 1/4. The common-bank alternatives are injured motions.
uint playerLocomotionMotion(uint health, uint maximum, uint poisonFlags, int direction, bool running);
uint playerTurningMotion(uint health, uint maximum, uint poisonFlags, int direction);
bool isPlayerLocomotion(uint motion);
// Native presentation blend. Only the destination clip drives world movement;
// the old clip contributes a fading skeletal pose for 100 ms.
struct LocomotionBlend {
	int previous = -1, target = -1;
	float frame = 0;
	uint elapsed = 100;
	void begin(uint from, float fromFrame, uint to);
	void advance(const Common::Array<MotionClip> &clips, uint milliseconds);
	uint weight() const { return previous<0 || elapsed>=100 ? 0 : (100-elapsed)*255/100; }
};
bool decodeSkeleton(const Common::Array<byte> &data, Common::Array<PlayerBone> &bones, Common::String &error);
bool decodeMotions(const Common::Array<byte> &data, Common::Array<MotionClip> &clips, Common::String &error);
struct CameraFovKey { uint frame=0,encoded=0; };
struct RoomCamera;
struct CameraMotion {
	uint frames=0,fovFormat=2;
	float fov=55,fovScale=0;
	MotionTrack position,target,rotation;
	Common::Array<CameraFovKey> fovKeys;
};
bool decodeCameraMotions(const Common::Array<byte> &data, Common::Array<CameraMotion> &clips, Common::String &error);
bool sampleCameraFov(const CameraMotion &clip,float frame,float &fov);
// Camera position/target, authored roll and FOV at an explicitly supplied
// source frame. Does not advance a camera clock or apply screen-layer offsets.
bool sampleMotionCamera(const CameraMotion &clip,float frame,RoomCamera &camera);
Math::Vector4d sampleTrack(const MotionTrack &track, float frame);
float playbackFrame(const MotionClip &clip, float frame);
// Difference of the cumulative actor-root channel over one non-wrapping
// interval. Animated root rotation needs separate composition and is refused.
bool rootTranslationDelta(const MotionClip &clip, float from, float to, Math::Vector3d &delta);
// Relative planar root transform in the actor's current local frame. Turning
// clips need the inverse starting root heading, not just position subtraction.
bool planarRootDelta(const MotionClip &clip, float from, float to, bool mirrored,
	Math::Vector3d &delta, float &yaw);
// Unroll the cumulative root over loop boundaries while keeping pose time
// inside the clip. The initial non-looping lead-in is retained.
bool loopedRootTranslation(const MotionClip &clip, float from, float advance, Math::Vector3d &delta, float &frame);
// Animation IDs are mapped to MOD bone indices. Service/root-motion tracks are
// deliberately excluded from this in-place preview; they do not drive movement.
bool posePlayer(const SceneMesh &mesh, const Common::Array<PlayerBone> &bones, const MotionClip *clip,
	float frame, Common::Array<Math::Vector3d> &vertices, Common::String &error, bool mirrored = false,
	Common::Array<Math::Matrix4> *bonePose = nullptr, const MotionClip *secondary = nullptr,
	float secondaryFrame = 0, uint secondaryWeight = 0,
	const MotionClip *tertiary = nullptr, float tertiaryFrame = 0, uint tertiaryWeight = 0);
// Publish matching vertex/normal poses together for animated world objects.
bool posePlayerWithNormals(const SceneMesh &mesh,const Common::Array<PlayerBone> &bones,const MotionClip *clip,
	float frame,Common::Array<Math::Vector3d> &vertices,Common::Array<Math::Vector3d> &normals,Common::String &error);
bool poseDirections(const SceneMesh &mesh,const Common::Array<PlayerBone> &bones,
 const Common::Array<Math::Matrix4> &bonePose,const Common::Array<Math::Vector3d> &directions,Common::Array<Math::Vector3d> &posed,bool allowZero=false);
bool poseNormals(const SceneMesh &mesh, const Common::Array<PlayerBone> &bones,
	const Common::Array<Math::Matrix4> &bonePose, Common::Array<Math::Vector3d> &normals);
// Optional ordinary layers use source byte weights, shortest-hemisphere
// normalized quaternion lerp, and linear position/scale blending. The tertiary
// layer operates on the accumulated primary/secondary local pose; absent
// channels retain that pose. Hierarchy and skinning run after all layers.
// Additive/absolute layers and previous/current transitions remain separate.

} // namespace HD
} // namespace Reevengi
#endif
