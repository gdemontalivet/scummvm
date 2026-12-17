/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Packed LMT quaternion layouts were checked against RevilLib's codecs.cpp,
 * Copyright (C) 2017-2023 Lukas Cone, GPL-3.0-or-later. In particular the
 * 11/9-bit components rotate bits within each field; they are not plain UNORM.
 */
#include "engines/reevengi/hd/animation.h"
#include "engines/reevengi/hd/camera.h"
#include "common/endian.h"
#include "math/quat.h"

namespace Reevengi {
namespace HD {

static bool finiteValue(float v) {
	return v >= -1000000 && v <= 1000000;
}

static bool readMatrix(const byte *p, Math::Matrix4 &matrix) {
	for (uint row = 0; row < 4; ++row) {
		for (uint col = 0; col < 4; ++col) {
			const float value = READ_LE_FLOAT32(p + (col * 4 + row) * 4);
			if (!finiteValue(value)) return false;
			matrix(row, col) = value; // Stored DirectX row-vector matrix, transposed.
		}
	}
	return fabsf(matrix(3, 0)) < 0.0001f && fabsf(matrix(3, 1)) < 0.0001f &&
		fabsf(matrix(3, 2)) < 0.0001f && fabsf(matrix(3, 3) - 1) < 0.0001f;
}

bool isPlayerLocomotion(uint motion) {
	return (motion>=37 && motion<=42) || motion==0x200 || motion==0x201 || motion==0x204 || motion==0x205 || motion==0x208 || motion==0x209;
}
uint playerTurningMotion(uint health,uint maximum,uint poisonFlags,int direction) {
	const bool healthy=health>=maximum/2 && !(poisonFlags&5);
	return direction<0 ? (healthy ? 0x208 : 37) : (healthy ? 0x209 : 38);
}
void LocomotionBlend::begin(uint from, float fromFrame, uint to) {
	*this=LocomotionBlend();
	if (from==to || !isPlayerLocomotion(from) || !isPlayerLocomotion(to)) return;
	previous=from; target=to; frame=fromFrame; elapsed=0;
}
void LocomotionBlend::advance(const Common::Array<MotionClip> &clips, uint milliseconds) {
	if (previous<0 || uint(previous)>=clips.size() || target<0 || uint(target)>=clips.size()) { *this=LocomotionBlend(); return; }
	milliseconds=MIN(milliseconds,100U);
	frame=playbackFrame(clips[previous],frame+milliseconds*.03f);
	elapsed=MIN(100U,elapsed+milliseconds);
	if (elapsed==100) *this=LocomotionBlend();
}

uint playerLocomotionMotion(uint health, uint maximum, uint poisonFlags, int direction, bool running) {
	const bool healthy = health >= maximum / 2 && !(poisonFlags & 5);
	if (direction < 0) return healthy ? 0x205 : 41;
	if (direction > 0) return running ? (healthy ? 0x204 : 42) : (healthy ? 0x201 : 40);
	return healthy ? 0x200 : 39;
}

bool decodeSkeleton(const Common::Array<byte> &data, Common::Array<PlayerBone> &bones, Common::String &error) {
	bones.clear();
	error = "Unsupported or malformed MOD v210 skeleton";
	if (data.size() < 132 || READ_BE_UINT32(data.data()) != MKTAG('M', 'O', 'D', 0) || data[4] != 210)
		return false;
	const uint count = READ_LE_UINT16(data.data() + 6);
	const uint32 offset = READ_LE_UINT32(data.data() + 36);
	if (!count || count > 256 || offset < 132 || uint64(offset) + count * 152 + 256 > data.size())
		return false;
	Math::Vector3d minimum, maximum;
	for (uint i = 0; i < 3; ++i) {
		minimum.getData()[i] = READ_LE_FLOAT32(data.data() + 80 + i * 4);
		maximum.getData()[i] = READ_LE_FLOAT32(data.data() + 96 + i * 4);
		if (!finiteValue(minimum.getData()[i]) || !finiteValue(maximum.getData()[i])) return false;
	}
	// Original rModel::load (8a9730): max(maximum) - min(minimum).
	// Absolute extrema mis-scale models whose bounds sit off the origin.
	const float dimension = MAX(maximum.x(), MAX(maximum.y(), maximum.z())) -
		MIN(minimum.x(), MIN(minimum.y(), minimum.z()));
	// Outdoor scenery uses the same MOD skeleton encoding at a larger
	// scale: r311_g48's original bounding-box dimension is11520.93.
	if (!(dimension > 0 && dimension < 100000)) return false;
	Math::Matrix4 inverseBox;
	for (uint i = 0; i < 3; ++i) {
		inverseBox(i, i) = 1 / dimension;
		inverseBox(i, 3) = -minimum.getData()[i] / dimension;
	}
	Common::Array<PlayerBone> result;
	Common::Array<Math::Matrix4> worldBind;
	bool ids[256] = {};
	for (uint i = 0; i < count; ++i) {
		const byte *record = data.data() + offset + i * 24;
		PlayerBone bone;
		bone.animationId = record[0]; bone.parent = record[1]; bone.mirror = record[2];
		bone.length=READ_LE_FLOAT32(record+8);
		if (bone.animationId == 255 || ids[bone.animationId] || (bone.parent != 255 && bone.parent >= i))
			return false; // Enforce an acyclic, parent-before-child hierarchy.
		if (bone.mirror != 255 && bone.mirror >= count) return false;
		ids[bone.animationId] = true;
		if (!readMatrix(data.data() + offset + count * 24 + i * 64, bone.localBind) ||
		    !readMatrix(data.data() + offset + count * 88 + i * 64, bone.inverseBind))
			return false;
		// The stored inverse bind consumes normalized bbox coordinates, whereas
		// SceneMesh vertices have already been converted to model coordinates.
		bone.inverseBind = bone.inverseBind * inverseBox;
		worldBind.push_back(bone.parent == 255 ? bone.localBind : worldBind[bone.parent] * bone.localBind);
		const Math::Matrix4 closure = worldBind[i] * bone.inverseBind;
		for (uint row = 0; row < 4; ++row)
			for (uint col = 0; col < 4; ++col)
				if (!(fabsf(closure(row, col) - (row == col ? 1.0f : 0.0f)) < 0.02f))
					return false;
		result.push_back(bone);
	}
	bones = result;
	error.clear();
	return true;
}

static bool normalizeRotation(Math::Vector4d &value) {
	const float length = sqrtf(value.x() * value.x() + value.y() * value.y() + value.z() * value.z() + value.w() * value.w());
	if (!(length > 0.1f && length < 2)) return false;
	value /= length;
	return true;
}

static bool readTrack(const Common::Array<byte> &data, const byte *p, uint frames, MotionTrack &track, uint &totalKeys) {
	const uint format = p[0];
	track.usage = p[1]; track.boneId = p[3];
	track.sourceWeight = READ_LE_FLOAT32(p + 4);
	track.sourceDataOffset = READ_LE_UINT32(p + 12);
	const bool rotation = track.usage == 0 || track.usage == 3;
	const bool rootService = track.boneId == 255 && (track.usage == 3 || track.usage == 4);
	if (p[2] != 0 || track.usage > 5 || !finiteValue(track.sourceWeight) ||
	    (!rootService && !(fabsf(track.sourceWeight - 1) < 0.0001f)))
		return false;
	const uint32 length = READ_LE_UINT32(p + 8), offset = READ_LE_UINT32(p + 12), boundsOffset = READ_LE_UINT32(p + 32);
	if (uint64(offset) + length > data.size() || (boundsOffset && uint64(boundsOffset) + 32 > data.size()))
		return false;
	float bounds[8] = {};
	if (boundsOffset) {
		for (uint i = 0; i < 8; ++i) {
			bounds[i] = READ_LE_FLOAT32(data.data() + boundsOffset + i * 4);
			if (!finiteValue(bounds[i])) return false;
		}
	}
	MotionKey reference;
	for (uint i = 0; i < 4; ++i) {
		reference.value.getData()[i] = READ_LE_FLOAT32(p + 16 + i * 4);
		if (!finiteValue(reference.value.getData()[i])) return false;
	}
	if (rotation && !normalizeRotation(reference.value)) return false;
	if (!length) {
		if (++totalKeys > 500000) return false;
		track.keys.push_back(reference);
		return true;
	}
	uint size = 0;
	bool bounded = false;
	if (!rotation) {
		switch (format) {
		case 1: size = 12; break;
		case 3: case 9: size = 16; break;
		case 4: size = 8; bounded = true; break;
		case 5: size = 4; bounded = true; break;
		default: return false;
		}
	} else {
		switch (format) {
		case 6: size = 8; break;
		case 7: case 11: case 12: case 13: size = 4; bounded = true; break;
		case 14: size = 6; bounded = true; break;
		case 15: size = 5; bounded = true; break;
		default: return false;
		}
	}
	if (length % size || (bounded && !boundsOffset) || (format == 1 && length != size) || totalKeys + length / size > 500000)
		return false;
	totalKeys += length / size;
	uint32 time = 0;
	for (uint32 at = 0; at < length; at += size) {
		const byte *key = data.data() + offset + at;
		MotionKey decoded;
		decoded.frame = time;
		uint32 duration = 0;
		if (!rotation && (format == 1 || format == 3 || format == 9)) {
			for (uint i = 0; i < 3; ++i) decoded.value.getData()[i] = READ_LE_FLOAT32(key + i * 4);
			if (format != 1) duration = READ_LE_UINT32(key + 12);
		} else if (!rotation) {
			for (uint i = 0; i < 3; ++i)
				decoded.value.getData()[i] = format == 4 ? READ_LE_UINT16(key + i * 2) / 65535.0f : key[i] / 255.0f;
			duration = format == 4 ? READ_LE_UINT16(key + 6) : key[3];
		} else {
			uint64 packed = 0;
			for (uint i = 0; i < size; ++i) packed |= uint64(key[i]) << (i * 8);
			if (format == 6) {
				for (uint i = 0; i < 4; ++i) {
					int component = (packed >> ((3 - i) * 14)) & 16383;
					if (component > 8191) component -= 16383;
					decoded.value.getData()[i] = component * (4.0f / 16383);
				}
				duration = packed >> 56;
			} else if (format == 7) {
				for (uint i = 0; i < 4; ++i) decoded.value.getData()[i] = ((packed >> ((3 - i) * 7)) & 127) / 127.0f;
				duration = packed >> 28;
			} else if (format >= 11 && format <= 13) {
				decoded.value.getData()[format - 11] = (packed & 16383) / 16383.0f;
				decoded.value.w() = ((packed >> 14) & 16383) / 16383.0f;
				duration = packed >> 28;
			} else if (format == 14) {
				const uint values[] = {uint(packed & 2047), uint((((packed >> 11) << 6) | (READ_LE_UINT16(key + 2) & 63)) & 2047),
					uint((((packed >> 22) << 1) | (READ_LE_UINT16(key + 4) & 1)) & 2047), uint((packed >> 33) & 2047)};
				for (uint i = 0; i < 4; ++i) decoded.value.getData()[i] = values[i] / 2047.0f;
				duration = packed >> 44;
			} else {
				const uint values[] = {uint(((packed << 1) | (key[1] & 1)) & 511), uint((((packed >> 9) << 2) | (key[2] & 3)) & 511),
					uint((((packed >> 18) << 3) | (key[3] & 7)) & 511), uint((((packed >> 27) << 4) | (key[4] & 15)) & 511)};
				for (uint i = 0; i < 4; ++i) decoded.value.getData()[i] = values[i] / 511.0f;
				duration = packed >> 36;
			}
		}
		for (uint i = 0; i < 4; ++i) {
			float &value = decoded.value.getData()[i];
			if (bounded) value = bounds[i + 4] + value * bounds[i];
			if (!finiteValue(value)) return false;
		}
		if (rotation && !normalizeRotation(decoded.value)) return false;
		if (uint64(time) + duration >= frames || (!duration && at + size != length) || (duration && at + size == length))
			return false;
		track.keys.push_back(decoded);
		time += duration;
	}
	return format == 1 || time == frames - 1;
}

static float cameraScalarProduct(float a,float b) { volatile float value=a*b; return value; }
static float cameraScalarValue(const CameraMotion &clip,uint encoded) {
	const float normalization=clip.fovFormat==4 ? 1.0f/65520 : 1.0f/240;
	const float normalized=cameraScalarProduct(float(int(encoded)-8),normalization);
	return cameraScalarProduct(normalized,clip.fovScale)+clip.fov;
}
bool decodeCameraMotions(const Common::Array<byte> &data, Common::Array<CameraMotion> &clips, Common::String &error) {
	clips.clear(); error = "Unsupported or malformed LCM v5 camera animation";
	if (data.size()<8 || data.size()>1024*1024 || memcmp(data.data(),"LCM\0",4) || READ_LE_UINT16(data.data()+4)!=5) return false;
	const uint count=READ_LE_UINT16(data.data()+6);
	if (!count || count>512 || 8+count*4>data.size()) return false;
	Common::Array<CameraMotion> parsed; uint total=0;
	for (uint i=0;i<count;++i) {
		CameraMotion clip; const uint32 offset=READ_LE_UINT32(data.data()+8+i*4);
		if (offset) {
			if (offset<8+count*4 || uint64(offset)+172>data.size()) return false;
			const byte *p=data.data()+offset;
			clip.frames=READ_LE_UINT32(p+32); clip.fov=READ_LE_FLOAT32(p+160); clip.fovScale=READ_LE_FLOAT32(p+164); clip.fovFormat=READ_LE_UINT32(p+152);
			if (!clip.frames || clip.frames>10000 || !finiteValue(clip.fov) || !finiteValue(clip.fovScale)) return false;
			const uint length=READ_LE_UINT32(p+156),values=READ_LE_UINT32(p+168);
			if (clip.fovFormat==2) {
				if (length || !(clip.fov>0 && clip.fov<180)) return false;
			} else {
				const uint stride=clip.fovFormat==4 ? 4 : clip.fovFormat==5 ? 2 : 0;
				if (!stride || !length || length%stride || values<8+count*4 || uint64(values)+length>data.size() || total+length/stride>500000) return false;
				total+=length/stride; uint time=0;
				for (uint at=0;at<length;at+=stride) {
					const byte *key=data.data()+values+at; CameraFovKey decoded;
					decoded.frame=time; decoded.encoded=stride==4 ? READ_LE_UINT16(key) : key[0];
					const float fov=cameraScalarValue(clip,decoded.encoded); if (!(fov>0 && fov<180)) return false;
					const uint duration=stride==4 ? READ_LE_UINT16(key+2) : key[1];
					if (uint64(time)+duration>=clip.frames || (!duration && at+stride!=length) || (duration && at+stride==length)) return false;
					clip.fovKeys.push_back(decoded); time+=duration;
				}
				if (time!=clip.frames-1) return false;
			}
			MotionTrack *tracks[]={&clip.position,&clip.target,&clip.rotation};
			for (uint t=0;t<3;++t) {
				byte descriptor[36]; memcpy(descriptor,p+44+t*36,36);
				if (READ_LE_UINT32(descriptor+4) || descriptor[1] != (t==2 ? 0 : 1)) return false;
				// LCM uses a zero reserved word where LMT stores track weight.
				WRITE_LE_FLOAT32(descriptor+4,1);
				if (!readTrack(data,descriptor,clip.frames,*tracks[t],total)) return false;
			}
		}
		parsed.push_back(clip);
	}
	clips=parsed; error.clear(); return true;
}

bool sampleCameraFov(const CameraMotion &clip,float frame,float &fov) {
	if (!clip.frames || !(frame>=-1000000 && frame<=1000000) || !finiteValue(clip.fov) || !finiteValue(clip.fovScale)) return false;
	if (clip.fovFormat==2) {
		if (!(clip.fov>0 && clip.fov<180) || !clip.fovKeys.empty()) return false;
		fov=clip.fov; return true;
	}
	if ((clip.fovFormat!=4 && clip.fovFormat!=5) || clip.fovKeys.empty()) return false;
	uint selected=0;
	frame=CLIP(frame,0.0f,float(clip.frames-1));
	for (uint k=0;k<clip.fovKeys.size();++k) {
		const CameraFovKey &key=clip.fovKeys[k];
		if (key.frame>=clip.frames || key.encoded>(clip.fovFormat==4 ? 65535U : 255U) ||
			(!k && key.frame) || (k && key.frame<=clip.fovKeys[k-1].frame)) return false;
		if (key.frame<=frame) selected=k;
	}
	float result=cameraScalarValue(clip,clip.fovKeys[selected].encoded);
	if (selected+1<clip.fovKeys.size()) {
		const float t=(frame-float(clip.fovKeys[selected].frame))/float(clip.fovKeys[selected+1].frame-clip.fovKeys[selected].frame);
		// Original a79f70/a7a000 normalize (encoded-8) before applying the
		// reference scale/base, then blend decoded endpoints in this order.
		result=cameraScalarProduct(cameraScalarValue(clip,clip.fovKeys[selected+1].encoded),t)+cameraScalarProduct(1-t,result);
	}
	if (!(result>0 && result<180)) return false;
	fov=result; return true;
}

bool sampleMotionCamera(const CameraMotion &clip,float frame,RoomCamera &camera) {
	if (!clip.frames || clip.position.keys.empty() || clip.target.keys.empty() || clip.rotation.keys.empty() || !(frame>=-100000000 && frame<=100000000)) return false;
	frame=CLIP(frame,0.0f,float(clip.frames-1));
	const Math::Vector4d position=sampleTrack(clip.position,frame),target=sampleTrack(clip.target,frame);
	RoomCamera sampled={};
	for (uint i=0;i<3;++i) { sampled.position[i]=position.getData()[i]; sampled.target[i]=target.getData()[i]; }
	if (!sampleCameraFov(clip,frame,sampled.fovY)) return false;
	Math::Vector3d forward(target.x()-position.x(),target.y()-position.y(),target.z()-position.z());
	if (forward.length()<0.0001f) return false;
	forward.normalize(); Math::Vector3d right=Math::Vector3d::crossProduct(forward,Math::Vector3d(0,1,0));
	if (right.length()<0.0001f) return false;
	right.normalize(); const Math::Vector3d up=Math::Vector3d::crossProduct(right,forward);
	Math::Vector3d authoredUp(0,1,0);
	Math::Quaternion(sampleTrack(clip.rotation,frame)).toMatrix().transform(&authoredUp,false);
	sampled.roll=-atan2f(Math::Vector3d::dotProduct(authoredUp,right),Math::Vector3d::dotProduct(authoredUp,up))*float(180/M_PI);
	if (!(sampled.roll>=-180 && sampled.roll<=180)) return false;
	camera=sampled; return true;
}

bool decodeMotions(const Common::Array<byte> &data, Common::Array<MotionClip> &clips, Common::String &error) {
	clips.clear();
	error = "Unsupported or malformed LMT v67 motion table";
	if (data.size() < 8 || READ_BE_UINT32(data.data()) != MKTAG('L', 'M', 'T', 0) || READ_LE_UINT16(data.data() + 4) != 67)
		return false;
	const uint count = READ_LE_UINT16(data.data() + 6);
	if (!count || count > 512 || 8 + count * 4 > data.size()) return false;
	Common::Array<MotionClip> result;
	uint totalKeys = 0, used = 0;
	for (uint i = 0; i < count; ++i) {
		MotionClip clip;
		const uint32 offset = READ_LE_UINT32(data.data() + 8 + i * 4);
		if (!offset) { result.push_back(clip); continue; }
		if (offset < 8 + count * 4 || uint64(offset) + 64 > data.size()) return false;
		const byte *header = data.data() + offset;
		const uint32 tracksOffset = READ_LE_UINT32(header), tracks = READ_LE_UINT32(header + 4);
		clip.frames = READ_LE_UINT32(header + 8);
		clip.loopFrame = int32(READ_LE_UINT32(header + 12));
		if (!clip.frames || clip.frames > 10000 || !tracks || tracks > 256 || tracksOffset < 8 + count * 4 ||
		    uint64(tracksOffset) + tracks * 36 > data.size() || clip.loopFrame < -1 || clip.loopFrame >= int(clip.frames))
			return false;
		bool channels[256][6] = {};
		for (uint t = 0; t < tracks; ++t) {
			MotionTrack track;
			if (!readTrack(data, data.data() + tracksOffset + t * 36, clip.frames, track, totalKeys)) {
				error = Common::String::format("Unsupported or malformed LMT clip %u track %u", i, t);
				return false;
			}
			if (channels[track.boneId][track.usage]) return false;
			channels[track.boneId][track.usage] = true;
			clip.tracks.push_back(track);
		}
		++used;
		result.push_back(clip);
	}
	if (!used) return false;
	clips = result;
	error.clear();
	return true;
}

Math::Vector4d sampleTrack(const MotionTrack &track, float frame) {
	if (track.keys.empty()) return Math::Vector4d();
	uint lo = 0, hi = track.keys.size();
	while (lo + 1 < hi) {
		const uint mid = (lo + hi) / 2;
		if (track.keys[mid].frame <= frame) lo = mid;
		else hi = mid;
	}
	const MotionKey &a = track.keys[lo];
	if (lo + 1 == track.keys.size() || frame <= a.frame) return a.value;
	const MotionKey &b = track.keys[lo + 1];
	const float t = (frame - a.frame) / (b.frame - a.frame);
	if (track.usage == 0 || track.usage == 3)
		return Math::Quaternion(a.value).slerpQuat(Math::Quaternion(b.value), t);
	return a.value * (1 - t) + b.value * t;
}

float playbackFrame(const MotionClip &clip, float frame) {
	if (!clip.frames || !(frame >= 0)) return 0;
	const float end = clip.frames - 1;
	if (frame <= end) return frame;
	if (clip.loopFrame >= 0 && clip.loopFrame < end)
		return clip.loopFrame + fmodf(frame - clip.loopFrame, end - clip.loopFrame);
	return end;
}

bool rootTranslationDelta(const MotionClip &clip, float from, float to, Math::Vector3d &delta) {
	if (!clip.frames || !(from>=0 && to>=from && to<=clip.frames-1)) return false;
	const MotionTrack *translation=nullptr;
	for (uint i=0;i<clip.tracks.size();++i) {
		const MotionTrack &track=clip.tracks[i]; if (track.boneId!=255) continue;
		if (track.usage==4) {
			if (translation || track.keys.empty()) return false;
			translation=&track;
		} else if (track.usage==3) {
			for (uint k=0;k<track.keys.size();++k) {
				const Math::Vector4d &v=track.keys[k].value;
				if (!(fabsf(v.x())<0.00001f && fabsf(v.y())<0.00001f && fabsf(v.z())<0.00001f && fabsf(fabsf(v.w())-1)<0.00001f)) return false;
			}
		}
	}
	if (!translation) return false;
	const Math::Vector4d value=sampleTrack(*translation,to)-sampleTrack(*translation,from);
	if (!(fabsf(value.x())<100000 && fabsf(value.y())<100000 && fabsf(value.z())<100000)) return false;
	delta=Math::Vector3d(value.x(),value.y(),value.z()); return true;
}

bool loopedRootTranslation(const MotionClip &clip, float from, float advance, Math::Vector3d &delta, float &frame) {
	if (clip.frames<2 || clip.loopFrame<0 || clip.loopFrame>=int(clip.frames-1) ||
	    !(from>=0 && from<=clip.frames-1 && advance>=0 && advance<=10000)) return false;
	const float end=clip.frames-1, loop=clip.loopFrame, next=from+advance;
	Math::Vector3d result;
	float poseFrame=next;
	if (next<=end) {
		if (!rootTranslationDelta(clip,from,next,result)) return false;
	} else {
		Math::Vector3d cycle, tail;
		const float period=end-loop, remaining=next-end;
		const uint cycles=uint(floorf(remaining/period));
		poseFrame=loop+fmodf(remaining,period);
		if (!rootTranslationDelta(clip,from,end,result) || !rootTranslationDelta(clip,loop,end,cycle) ||
		    !rootTranslationDelta(clip,loop,poseFrame,tail)) return false;
		result+=cycle*cycles+tail;
	}
	if (!(fabsf(result.x())<100000 && fabsf(result.y())<100000 && fabsf(result.z())<100000)) return false;
	delta=result; frame=poseFrame; return true;
}

bool planarRootDelta(const MotionClip &clip, float from, float to, bool mirrored,
		Math::Vector3d &delta, float &yaw) {
	if (!clip.frames || !(from>=0 && to>=from && to<=clip.frames-1)) return false;
	const MotionTrack *translation=nullptr, *rotation=nullptr;
	for (uint i=0;i<clip.tracks.size();++i) {
		const MotionTrack &track=clip.tracks[i]; if (track.boneId!=255) continue;
		if (track.usage==4) {
			if (translation || track.keys.empty()) return false;
			translation=&track;
		} else if (track.usage==3) {
			if (rotation || track.keys.empty()) return false;
			for (uint k=0;k<track.keys.size();++k) {
				const Math::Vector4d &q=track.keys[k].value;
				if (!(fabsf(q.x())<0.00001f && fabsf(q.z())<0.00001f &&
				      fabsf(q.y()*q.y()+q.w()*q.w()-1)<0.001f)) return false;
			}
			rotation=&track;
		} else return false;
	}
	if (!translation) return false;
	const Math::Vector4d raw=sampleTrack(*translation,to)-sampleTrack(*translation,from);
	if (!(fabsf(raw.x())<100000 && fabsf(raw.y())<100000 && fabsf(raw.z())<100000)) return false;
	float initial=0, turn=0;
	if (rotation) {
		const Math::Vector4d a=sampleTrack(*rotation,from), b=sampleTrack(*rotation,to);
		initial=2*atan2f(a.y(),a.w());
		turn=2*atan2f(b.y()*a.w()-b.w()*a.y(),b.w()*a.w()+b.y()*a.y());
		turn=fmodf(turn+float(M_PI),float(2*M_PI)); if (turn<0) turn+=float(2*M_PI); turn-=float(M_PI);
	}
	const float s=sinf(initial), c=cosf(initial);
	Math::Vector3d result(raw.x()*c-raw.z()*s,raw.y(),raw.z()*c+raw.x()*s);
	// Source motion flag 0x100 reflects root X and quaternion Y/Z.
	if (mirrored) { result.x()=-result.x(); turn=-turn; }
	delta=result; yaw=turn; return true;
}

bool posePlayer(const SceneMesh &mesh, const Common::Array<PlayerBone> &bones, const MotionClip *clip,
		float frame, Common::Array<Math::Vector3d> &vertices, Common::String &error, bool mirrored, Common::Array<Math::Matrix4> *bonePose,
		const MotionClip *secondary, float secondaryFrame, uint secondaryWeight,
		const MotionClip *tertiary, float tertiaryFrame, uint tertiaryWeight) {
	vertices.clear();
	error = "Invalid player skin or animation pose";
	if (bones.empty() || bones.size() > 256 || mesh.skin.size() != mesh.vertices.size() || !finiteValue(frame) ||
	    secondaryWeight>255 || tertiaryWeight>255 ||
	    (secondaryWeight && (!secondary || !secondary->frames || !finiteValue(secondaryFrame))) ||
	    (tertiaryWeight && (!tertiary || !tertiary->frames || !finiteValue(tertiaryFrame)))) return false;
	const bool blended=secondaryWeight || tertiaryWeight;
	Common::Array<Math::Matrix4> local, world, skin;
	Common::Array<Math::Vector3d> scale;
	Common::Array<Math::Vector4d> rotation;
	int mapping[256];
	for (uint i = 0; i < 256; ++i) mapping[i] = -1;
	for (uint b = 0; b < bones.size(); ++b) {
		mapping[bones[b].animationId] = b;
		Math::Matrix4 bind=bones[b].localBind;
		if (mirrored && bones[b].mirror!=255) {
			if (bones[b].mirror>=bones.size()) return false;
			bind=bones[bones[b].mirror].localBind;
			for (uint row=0;row<4;++row) for (uint col=0;col<4;++col)
				if ((row==0)!=(col==0)) bind(row,col)=-bind(row,col);
		}
		local.push_back(bind);
		scale.push_back(Math::Vector3d(1,1,1));
		if (blended) rotation.push_back(Math::Quaternion(bind));
	}
	const MotionClip *layers[]={clip,secondary,tertiary};
	const float times[]={frame,secondaryFrame,tertiaryFrame};
	const uint weights[]={255,secondaryWeight,tertiaryWeight};
	for (uint layer=0;layer<3;++layer) {
		const MotionClip *motion=layers[layer];
		if (!motion || !weights[layer]) continue;
		const float time=playbackFrame(*motion,times[layer]);
		// 0x487dcd supplies slot +0x4e8 to the model evaluator at 0x801aa0.
		const float weight=layer ? weights[layer]*0.003921568859368563f : 1;
		for (uint t = 0; t < motion->tracks.size(); ++t) {
			const MotionTrack &track = motion->tracks[t];
			const int source = mapping[track.boneId];
			if (track.boneId == 255 || source < 0) continue;
			const Math::Vector4d sampled = sampleTrack(track, time);
			for (uint b=0;b<(mirrored ? bones.size() : 1);++b) {
				const uint bone=mirrored ? b : source;
				const bool reflect=mirrored && bones[bone].mirror!=255;
				// 0x801d8d: each destination reads its counterpart's channels.
				// A 255 counterpart selects its own, unmirrored channels.
				if (mirrored && (reflect ? bones[bone].mirror : bone)!=uint(source)) continue;
				Math::Vector4d value=sampled;
				if (reflect && track.usage==0) { value.y()=-value.y(); value.z()=-value.z(); }
				else if (reflect && track.usage==1) value.x()=-value.x();
				if (track.usage == 0) {
					if (layer) {
						const Math::Vector4d &previous=rotation[bone];
						const float dot=previous.x()*value.x()+previous.y()*value.y()+previous.z()*value.z()+previous.w()*value.w();
						if (dot<0) value*= -1;
						value=previous+(value-previous)*weight;
						if (!normalizeRotation(value)) return false;
					}
					if (blended) rotation[bone]=value;
					local[bone].setRotation(Math::Quaternion(value).toMatrix().getRotation());
				} else if (track.usage == 1) {
					const Math::Vector3d position(value.x(),value.y(),value.z());
					local[bone].setPosition(layer ? local[bone].getPosition()+(position-local[bone].getPosition())*weight : position);
				} else if (track.usage == 2) {
					const Math::Vector3d size(value.x(),value.y(),value.z());
					scale[bone]=layer ? scale[bone]+(size-scale[bone])*weight : size;
				} else {
					return false; // Absolute/scale channels on model bones need separate semantics.
				}
			}
		}
	}
	for (uint b = 0; b < bones.size(); ++b) {
		for (uint row=0;row<3;++row) for (uint col=0;col<3;++col) local[b](row,col)*=scale[b].getData()[col];
		if (bones[b].parent != 255 && bones[b].parent >= b) return false;
		world.push_back(bones[b].parent == 255 ? local[b] : world[bones[b].parent] * local[b]);
		skin.push_back(world[b] * bones[b].inverseBind);
	}
	Common::Array<Math::Vector3d> result;
	for (uint v = 0; v < mesh.vertices.size(); ++v) {
		Math::Vector3d point;
		for (uint w = 0; w < ARRAYSIZE(mesh.skin[v].weight); ++w) {
			const float weight = mesh.skin[v].weight[w];
			if (!weight) continue;
			const uint bone = mesh.skin[v].bone[w];
			if (bone >= skin.size()) return false;
			Math::Vector3d transformed = mesh.vertices[v];
			skin[bone].transform(&transformed, true);
			point += transformed * weight;
		}
		if (!finiteValue(point.x()) || !finiteValue(point.y()) || !finiteValue(point.z())) return false;
		result.push_back(point);
	}
	vertices = result;
	if (bonePose) *bonePose=world;
	error.clear();
	return true;
}

bool posePlayerWithNormals(const SceneMesh &mesh,const Common::Array<PlayerBone> &bones,const MotionClip *clip,
		float frame,Common::Array<Math::Vector3d> &vertices,Common::Array<Math::Vector3d> &normals,Common::String &error){
	Common::Array<Math::Vector3d> nextVertices,nextNormals;Common::Array<Math::Matrix4> frames;
	if(!posePlayer(mesh,bones,clip,frame,nextVertices,error,false,&frames))return false;
	if(!poseNormals(mesh,bones,frames,nextNormals)){error="Invalid world object normal pose";return false;}
	vertices=nextVertices;normals=nextNormals;error.clear();return true;
}

bool poseNormals(const SceneMesh &mesh,const Common::Array<PlayerBone> &bones,
 const Common::Array<Math::Matrix4> &bonePose,Common::Array<Math::Vector3d> &normals){return poseDirections(mesh,bones,bonePose,mesh.normals,normals);}
bool poseDirections(const SceneMesh &mesh,const Common::Array<PlayerBone> &bones,
 const Common::Array<Math::Matrix4> &bonePose,const Common::Array<Math::Vector3d> &directions,Common::Array<Math::Vector3d> &normals,bool allowZero) {
	if (directions.size()!=mesh.vertices.size() || mesh.skin.size()!=mesh.vertices.size() || bonePose.size()!=bones.size()) return false;
	Common::Array<Math::Matrix4> skin;
	for(uint b=0;b<bones.size();++b) skin.push_back(bonePose[b]*bones[b].inverseBind);
	Common::Array<Math::Vector3d> result;result.reserve(mesh.vertices.size());
	for(uint v=0;v<mesh.vertices.size();++v) {
		Math::Vector3d normal;
		for(uint w=0;w<ARRAYSIZE(mesh.skin[v].weight);++w) {
			const float weight=mesh.skin[v].weight[w];if(!weight)continue;
			const uint bone=mesh.skin[v].bone[w];if(bone>=skin.size())return false;
			Math::Vector3d transformed=directions[v];skin[bone].transform(&transformed,false);normal+=transformed*weight;
		}
		if (!finiteValue(normal.x()) || !finiteValue(normal.y()) || !finiteValue(normal.z()))return false;
  if(normal.length()>0.000001f)normal.normalize();else if(!allowZero)return false;
  result.push_back(normal);
	}
	normals=result;return true;
}

} // namespace HD
} // namespace Reevengi
