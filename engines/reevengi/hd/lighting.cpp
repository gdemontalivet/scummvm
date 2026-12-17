/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/lighting.h"
#include "common/endian.h"

namespace Reevengi {
namespace HD {

bool sceneLightBindings(const SceneTimeline &scene,Common::Array<SceneLightBinding> &bindings) {
	Common::Array<SceneLightBinding> result;
	for (uint i=0;i<scene.tracks.size();++i) {
		const SceneTimelineTrack &unit=scene.tracks[i];
		if (unit.kind!=2 || (unit.hashOrIndex!=0x49a43f8e && unit.hashOrIndex!=0x5982031d &&
			unit.hashOrIndex!=0x60c10879 && unit.hashOrIndex!=0x7dcce7a6 && unit.hashOrIndex!=0x6a2ec243)) continue;
		SceneLightBinding binding; binding.unit=i;
		for (uint j=i+1;j<scene.tracks.size();++j) {
			const SceneTimelineTrack &track=scene.tracks[j];
			if (track.kind<5) continue;
			uint parent=track.parentOrSlot;
			while (parent<j && scene.tracks[parent].kind==5) {
				const uint next=scene.tracks[parent].parentOrSlot;
				if (next>=parent) return false;
				parent=next;
			}
			if (parent!=i || track.kind==5) continue;
			bool applied=false,b=false; uint32 u=0; float f=0; Math::Vector4d v; bool supported=false;
			if (track.kind==8) supported=sceneTimelineVector(track,0,-1,v,applied);
			else if (track.kind==9) supported=sceneTimelineFloat(track,0,-1,f,applied);
			else if (track.kind==11) supported=sceneTimelineBool(track,0,-1,b,applied);
			else if (track.kind==6) supported=sceneTimelineGatedUInt(track,0,-1,u,applied);
			(supported ? binding.properties : binding.unsupported).push_back(j);
		}
		result.push_back(binding);
	}
	bindings=result; return true;
}
bool applySceneLightProperties(const SceneTimeline &scene,const Common::Array<SceneLightBinding> &bindings,
		const SceneTimelineEvaluation &input,Common::Array<SceneLightValues> &values,Common::String &error) {
	error="Invalid cinematic light property state";
	if (values.size()!=bindings.size() || !(input.frame>=0 && input.frame<=16777215) || !(input.previous>=-16777215 && input.previous<=16777215)) return false;
	SceneTimelineEvaluation evaluation=input;
	if (evaluation.quantized) { evaluation.frame=floorf(input.frame); evaluation.previous=floorf(input.previous); }
	Common::Array<SceneLightValues> next=values;
	for (uint i=0;i<bindings.size();++i) {
		if (bindings[i].unit>=scene.tracks.size() || next[i].properties.size()!=bindings[i].properties.size()) return false;
		for (uint j=0;j<bindings[i].properties.size();++j) {
			const uint index=bindings[i].properties[j]; if (index>=scene.tracks.size()) return false;
			if (!evaluation.apply) continue;
			const SceneTimelineTrack &track=scene.tracks[index]; SceneLightProperty &value=next[i].properties[j];
			bool applied=false,valid=false;
			if (track.kind==8) valid=sceneTimelineVector(track,evaluation.frame,evaluation.previous,value.vector,applied);
			else if (track.kind==9) valid=sceneTimelineFloat(track,evaluation.frame,evaluation.previous,value.scalar,applied);
			else if (track.kind==11) valid=sceneTimelineBool(track,evaluation.frame,evaluation.previous,value.boolean,applied);
			else if (track.kind==6) valid=sceneTimelineGatedUInt(track,evaluation.frame,evaluation.previous,value.integer,applied);
			if (!valid) return false;
			if (applied) value.assigned=true;
		}
	}
	values=next; error.clear(); return true;
}

static bool finiteValue(float v) { return v == v && fabsf(v) < 3.4e38f; }

Math::Vector3d ThunderLight::direction(uint cut) const {
	Math::Vector3d result;
	const uint frame=cameraFrames.empty() ? cut*4 : cameraFrames[MIN<uint>(cut,cameraFrames.size()-1)];
	for (uint i = 0; i < directions.size() && directions[i].frame <= frame; ++i)
		result = directions[i].value;
	if (result.length() > 0) result.normalize();
	return result;
}
Math::Vector3d ThunderLight::colorAt(uint cut) const {
 const uint frame=cameraFrames.empty() ? cut*4 : cameraFrames[MIN<uint>(cut,cameraFrames.size()-1)];
 Math::Vector3d result=color;for(const auto &key:colors){if(key.frame>frame)break;result=key.value;}return result;
}

// SDL frame bit packing/types cross-checked with Lukas Cone's GPLv3+ RevilLib,
// e17f9718, src/sdl.cpp. This bounded v22 layout was measured independently.
bool decodeThunderLight(const Common::Array<byte> &data, ThunderLight &light, Common::String &error) {
	light = ThunderLight();
	error = "Invalid SDL v22 lightning tracks";
	if (data.size() < 24 || data.size() > 1024 * 1024 || memcmp(data.data(), "SDL\0", 4) || READ_LE_UINT16(data.data()+4) != 22)
		return false;
	const uint count = READ_LE_UINT16(data.data()+6);
	const uint32 pool = READ_LE_UINT32(data.data()+20);
	if (!count || count > 2048 || 24 + count * 32 > data.size() || pool < 24 + count * 32 || pool >= data.size()) return false;
	Common::Array<Common::String> names;
	int unit = -1;
	for (uint i = 0; i < count; ++i) {
		const byte *e = data.data()+24+i*32;
		const uint32 offset = READ_LE_UINT32(e+8);
		if (offset >= data.size()-pool) return false;
		const char *name = (const char *)data.data()+pool+offset;
		const void *end = memchr(name, 0, data.size()-pool-offset);
		if (!end || (const char *)end-name > 128) return false;
		names.push_back(name);
		if (names[i] == "Thunder_Light" && e[0] == 2) {
			if (unit >= 0 || READ_LE_UINT32(e+12) != 0x1e2ea697) return false;
			unit = i;
		}
	}
	if (unit < 0) { error.clear(); return true; }
	ThunderLight parsed;
	bool draw = false, color = false, direction = false;
	for (uint i = 0; i < count; ++i) {
		const byte *e = data.data()+24+i*32;
		if (READ_LE_UINT32(e+4) != uint(unit)) continue;
		const bool isDraw = names[i] == "Draw", isColor = names[i] == "mColor", isDir = names[i] == "mDir";
		if (!isDraw && !isColor && !isDir) continue;
		if (i <= uint(unit) || (isDraw && (draw || e[0] != 11 || e[1] != 3)) ||
		    (isColor && color) || (isDir && direction) || ((!isDraw) && (e[0] != 8 || e[1] != 20))) return false;
		const uint keys = READ_LE_UINT16(e+2), stride = isDraw ? 1 : 16;
		const uint32 frames = READ_LE_UINT32(e+24), values = READ_LE_UINT32(e+28);
		if (!keys || keys > 512 || (isDraw && keys != 1) || frames < 24+count*32 || values < 24+count*32 ||
		    uint64(frames)+keys*4 > pool || uint64(values)+keys*stride > pool ||
		    (uint64(frames) < uint64(values)+keys*stride && uint64(values) < uint64(frames)+keys*4)) return false;
		uint32 previous = 0;
		for (uint k = 0; k < keys; ++k) {
			const uint32 packed = READ_LE_UINT32(data.data()+frames+k*4), frame = packed & 0xffffff;
			if ((packed >> 24) > 3 || (!k && frame != 0) || (k && frame <= previous)) return false;
			if(keys>1 && (packed>>24)!=0)return false;
			previous = frame;
			const byte *v = data.data()+values+k*stride;
			if (isDraw) {
				if (*v > 1) return false;
				parsed.enabled = *v != 0;
			} else {
				float xyz[4];
				for (uint c = 0; c < 4; ++c) {
					xyz[c] = READ_LE_FLOAT32(v+c*4);
					if (!finiteValue(xyz[c]) || fabsf(xyz[c]) > 10000) return false;
				}
				Math::Vector3d value(xyz[0],xyz[1],xyz[2]);
				if (isColor) {
					if (value.x() < 0 || value.y() < 0 || value.z() < 0) return false;
					if(!k)parsed.color = value;
					LightKey key;key.frame=frame;key.value=value;parsed.colors.push_back(key);
				} else {
					if (value.length() < 0.001f) return false;
					LightKey key; key.frame = frame; key.value = value; parsed.directions.push_back(key);
				}
			}
		}
		if (isDraw) draw = true;
		if (isColor) color = true;
		if (isDir) direction = true;
	}
	if (!draw || !color || !direction) return false;
 const uint base=READ_LE_UINT32(data.data()+16);
 if(base>=count)return false;
 const byte *camera=data.data()+24+base*32;
 // Tiny legacy diagnostic fixtures have no base-track keys. Installed
 // schedules provide the original camera-key list, including irregular gaps.
 if(camera[0]!=2){
  const uint keys=READ_LE_UINT16(camera+2);const uint32 frames=READ_LE_UINT32(camera+24);
  if(!keys || keys>256 || frames<24+count*32 || uint64(frames)+keys*4>pool)return false;
  uint previous=0;for(uint i=0;i<keys;++i){const uint packed=READ_LE_UINT32(data.data()+frames+i*4),frame=packed&0xffffff;
   if((packed>>24)>3 || (i && frame<previous))return false;parsed.cameraFrames.push_back(frame);previous=frame;
  }
 }
	light = parsed;
	error.clear();
	return true;
}

byte LightningClock::level() const {
	static const uint times[] = {0,25,110,150,210,270,480};
	static const uint levels[] = {0,255,38,0,217,128,0};
	for (uint i = 1; i < ARRAYSIZE(times); ++i) {
		if (_phase < times[i]) {
			const int a = levels[i-1], b = levels[i];
			return byte(a + (b-a)*int(_phase-times[i-1])/int(times[i]-times[i-1]));
		}
	}
	return 0;
}

bool LightningClock::advance(uint32 elapsed, bool paused) {
	const byte before = level();
	if (!paused) {const uint64 next=uint64(_phase)+elapsed;_strikes+=next/12000;_phase=next%12000;}
	return before != level();
}

bool roomHasThunder(uint stage,uint room){
 // All118 installed room filters audited: these11 contain Thunder_Light.
 return (stage==1 && (room==3 || room==5 || room==6 || room==8 || room==9 || room==10)) ||
  (stage==2 && (room==2 || room==7 || room==11 || room==16)) || (stage==3 && room==20);
}
int roomLightningLayer(uint stage,uint room,uint layers){return roomHasThunder(stage,room) && layers>=2 ? int(layers-1) : -1;}
bool roomLightningLightsActors(uint stage,uint room,uint cut){
 // Source66a470 suppresses the actor-light write in these views.
 return !(stage==1 && ((room==6 && cut==3) || (room==3 && (cut==3 || cut==18))));
}
byte lightningThunderCues(const LightningClock &clock,uint32 &serial,int32 &handledMs){
	int32 before=handledMs;
	if(serial!=clock.strikes()){serial=clock.strikes();before=-1;}
	else if(before<0)return 0;
	const int32 age=clock.strikeAgeMs();byte cues=0;
	if(before<1000 && age>=1000)cues|=1;
	if(before<3334 && age>=3334)cues|=2;
	handledMs=age>=3334 ? -1 : age;
	return cues;
}

Math::Vector3d flashContribution(const Math::Vector3d &normal, const ActorFlash &flash) {
	// Original HDR response is not recovered; this gain is deliberately explicit.
	const float diffuse = MAX(0.0f, Math::Vector3d::dotProduct(normal, flash.direction));
	return flash.color * (0.14f * CLIP(flash.strength,0.0f,1.0f) * diffuse);
}

bool blendLightning(Graphics::Surface &screen, const Graphics::Surface &base,
		const Common::Array<byte> &flash, byte level) {
	if (base.w != screen.w || base.h != screen.h || base.format != screen.format || base.format.bytesPerPixel != 4 ||
	    uint64(base.w)*base.h*4 != flash.size()) return false;
	const uint rowBytes = uint(base.w) * 4;
	if (level == 0) {
		if (&screen != &base)
			for (int y = 0; y < base.h; ++y)
				memcpy(screen.getBasePtr(0, y), base.getBasePtr(0, y), rowBytes);
		return true;
	}
	if (level == 255) {
		for (int y = 0; y < base.h; ++y)
			memcpy(screen.getBasePtr(0, y), flash.data() + uint(y) * rowBytes, rowBytes);
		return true;
	}
	const uint inv = 255 - level;
	for (int y = 0; y < base.h; ++y) {
		const byte *a = (const byte *)base.getBasePtr(0,y), *b = flash.data()+uint(y)*rowBytes;
		byte *out = (byte *)screen.getBasePtr(0,y);
		for (uint x = 0; x < rowBytes; ++x)
			out[x] = (uint(a[x])*inv+uint(b[x])*level+127)/255;
	}
	return true;
}

} // namespace HD
} // namespace Reevengi
