/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/timeline.h"
#include "common/endian.h"

namespace Reevengi {
namespace HD {
// SDL descriptors/frame packing cross-checked with Lukas Cone's GPLv3+
// RevilLib (e17f9718, src/sdl.cpp); v22 x86 spans measured from game resources.
static uint timelineStride(byte kind,byte property) {
	// Integer keys retain four-byte storage even for a reflected byte property
	// (for example r512 mBlankAlpha). Typed setters remain separate.
	if (kind==6 && (property==4 || property==5 || property==6 || property==10)) return 4;
	// GUI Vector2 properties retain a padded four-float key in SDL v22.
	if (kind==8 && (property==20 || property==21 || property==34)) return 16;
	if (kind==9 && property==12) return 4;
	if (kind==11 && property==3) return 1;
	if (kind==12 && property==2) return 4;
	if (kind==13 && property==128) return 4;
	if (kind==15 && (property==24 || property==28)) return 4;
	if (kind==16 && property==57) return 64;
	return 0;
}
static bool timelineString(const Common::Array<byte> &data,uint64 offset,Common::String &text) {
	if (offset>=data.size()) return false;
	const char *start=(const char *)data.data()+offset;
	const char *end=(const char *)memchr(start,0,MIN<uint64>(data.size()-offset,512));
	if (!end) return false;
	text=Common::String(start,end); return true;
}
bool decodeSceneTimeline(const Common::Array<byte> &data,SceneTimeline &scene,Common::String &error) {
	error="Unsupported or malformed SDL v22 scene timeline";
	if (data.size()<24 || data.size()>4*1024*1024 || memcmp(data.data(),"SDL\0",4) || READ_LE_UINT16(data.data()+4)!=22) return false;
	const uint count=READ_LE_UINT16(data.data()+6);
	const uint64 tableEnd=24+uint64(count)*32,pool=READ_LE_UINT32(data.data()+20);
	if (!count || count>4096 || tableEnd>data.size() || pool<tableEnd || pool>=data.size()) return false;
	SceneTimeline parsed; parsed.checksum=READ_LE_UINT32(data.data()+8);
	const uint32 frame=READ_LE_UINT32(data.data()+12); parsed.frames=frame&0xffffff; parsed.frameMode=frame>>24;
	parsed.baseTrack=READ_LE_UINT32(data.data()+16); if (parsed.baseTrack>=count) return false;
	uint total=0;
	for (uint i=0;i<count;++i) {
		const byte *record=data.data()+24+i*32;
		SceneTimelineTrack track; track.kind=record[0]; track.propertyType=record[1];
		const uint keys=READ_LE_UINT16(record+2);
		track.parentOrSlot=READ_LE_UINT32(record+4); track.hashOrIndex=READ_LE_UINT32(record+12); track.unitGroup=READ_LE_UINT64(record+16);
		if (!timelineString(data,pool+READ_LE_UINT32(record+8),track.name)) return false;
		if (track.kind>=1 && track.kind<=5) {
			if (keys || (track.kind==5 ? track.propertyType!=1 : track.propertyType!=0) || (track.kind==5 && track.parentOrSlot>=i)) return false;
		} else {
			const uint stride=timelineStride(track.kind,track.propertyType);
			const uint64 frames=READ_LE_UINT32(record+24),values=READ_LE_UINT32(record+28);
			if (!stride || track.parentOrSlot>=i || total+keys>65536) return false;
			if (keys && (frames<tableEnd || values<tableEnd ||
				frames+uint64(keys)*4>pool || values+uint64(keys)*stride>pool ||
				(frames<values+uint64(keys)*stride && values<frames+uint64(keys)*4))) return false;
			total+=keys;
			for (uint k=0;k<keys;++k) {
				SceneTimelineKey key; const uint32 packed=READ_LE_UINT32(data.data()+frames+k*4);
				key.frame=packed&0xffffff; key.mode=packed>>24;
				if (k && key.frame<track.keys.back().frame) return false;
				key.value.resize(stride); memcpy(key.value.data(),data.data()+values+uint64(k)*stride,stride);
				if (track.kind==11 && key.value[0]>1) return false;
				if (track.kind==12 && READ_LE_UINT32(key.value.data())>=count) return false;
				if (track.kind==13) {
					const uint32 offset=READ_LE_UINT32(key.value.data());
					if (offset) {
						if (pool+uint64(offset)+4>=data.size()) return false;
						key.resourceType=READ_LE_UINT32(data.data()+pool+offset);
						if (!timelineString(data,pool+uint64(offset)+4,key.resource)) return false;
					}
				}
				track.keys.push_back(key);
			}
		}
		parsed.tracks.push_back(track);
	}
	if (parsed.tracks[0].kind!=1) return false;
	scene=parsed; error.clear(); return true;
}
bool sceneTimelineKey(const SceneTimelineTrack &track,float frame,uint &index) {
	if (track.keys.empty() || !(frame>=-16777215 && frame<=16777215)) return false;
	const uint32 position=uint32(int32(frame));
	uint selected=0;
	for (uint k=0;k<track.keys.size();++k) {
		if (track.keys[k].frame>0xffffff || (k && track.keys[k].frame<track.keys[k-1].frame)) return false;
		if (track.keys[k].frame<=position) selected=k;
	}
	index=selected; return true;
}
bool sceneTimelineUInt(const SceneTimelineTrack &track,float frame,uint32 &value) {
	if (track.kind!=6 || (track.propertyType!=5 && track.propertyType!=6 && track.propertyType!=10)) return false;
	for (const SceneTimelineKey &key:track.keys) if (key.mode || key.value.size()!=4) return false;
	uint key; if (!sceneTimelineKey(track,frame,key)) return false;
	value=READ_LE_UINT32(track.keys[key].value.data()); return true;
}
bool eventCutTrack(const SceneTimeline &scene,uint &index) {
	uint found=scene.tracks.size();
	for (uint i=0;i<scene.tracks.size();++i) {
		const SceneTimelineTrack &track=scene.tracks[i];
		if (track.name!="mEventCutNo" || track.kind!=6 || track.propertyType!=6 || track.parentOrSlot>=i) continue;
		const SceneTimelineTrack &parent=scene.tracks[track.parentOrSlot];
		if (parent.kind!=3 || parent.name!="ScrManager" || parent.hashOrIndex!=0x02f5af7d) continue;
		if (found!=scene.tracks.size()) return false;
		found=i;
	}
	if (found==scene.tracks.size() || (scene.baseTrack && scene.baseTrack!=found)) return false;
	index=found; return true;
}

static float timelineProduct(float a,float b) { volatile float value=a*b; return value; }
static bool timelineFrame(float value) { return value>=-16777215 && value<=16777215; }
bool beginSceneTimeline(const SceneTimeline &scene,SceneTimelineClock &clock) {
	if (scene.tracks.empty() || scene.frames>0xffffff) return false;
	clock.bound=true; clock.frame=0; clock.previous=-1; return true;
}
bool pauseSceneTimeline(SceneTimelineClock &clock,bool paused) {
	if (!timelineFrame(clock.frame)) return false;
	if (clock.paused!=paused) { clock.paused=paused; clock.previous=clock.frame-1; }
	return true;
}
bool advanceSceneTimeline(const SceneTimeline &scene,float step,SceneTimelineClock &clock,SceneTimelineEvaluation &evaluation) {
	if (!timelineFrame(clock.frame) || !timelineFrame(clock.previous) || !(clock.speed>=-10000 && clock.speed<=10000) ||
		!(step>=0 && step<=1000000) || scene.frames>0xffffff) return false;
	SceneTimelineClock next=clock; SceneTimelineEvaluation sampled;
	if (next.bound) {
		sampled.frame=next.frame; sampled.previous=next.previous; sampled.apply=next.frame!=next.previous;
		if (sampled.apply) next.previous=next.frame;
		sampled.quantized=(scene.frameMode&1)!=0;
		if (!next.paused) next.frame=timelineProduct(step,next.speed)+next.frame;
		if (next.speed<0 && next.frame<0) next.frame=next.loop ? float(scene.frames) : 0;
		else if (next.frame>=float(scene.frames)) {
			if (next.loop) { next.frame=0; next.previous=-1; }
			else next.frame=float(scene.frames);
		}
	}
	clock=next; evaluation=sampled; return true;
}
bool sceneTimelineFloat(const SceneTimelineTrack &track,float frame,float previous,float &value,bool &applied) {
	if (track.kind!=9 || track.propertyType!=12 || track.keys.empty() || !timelineFrame(frame) || !timelineFrame(previous)) return false;
	for (uint i=0;i<track.keys.size();++i) {
		const SceneTimelineKey &key=track.keys[i];
		if (key.value.size()!=4 || key.frame>0xffffff || (i && key.frame<track.keys[i-1].frame)) return false;
		const float v=READ_LE_FLOAT32(key.value.data()); if (!(v>=-100000000 && v<=100000000)) return false;
	}
	uint selected;
	if (!sceneTimelineKey(track,frame,selected)) return false;
	const SceneTimelineKey &key=track.keys[selected]; const float start=key.frame;
	if (frame<start || (key.mode==2 && previous>=start && frame!=start)) { applied=false; return true; }
	const float a=READ_LE_FLOAT32(key.value.data()); float result=a;
	if (key.mode==1 || key.mode==4) result=(frame-start)+a;
	else if ((key.mode==3 || key.mode==5) && selected+1<track.keys.size()) {
		const SceneTimelineKey &following=track.keys[selected+1];
		const float t=(frame-start)/float(following.frame-key.frame),b=READ_LE_FLOAT32(following.value.data());
		if (key.mode==3) result=timelineProduct(t,b)+timelineProduct(1-t,a);
		else {
			const float before=READ_LE_FLOAT32(track.keys[selected ? selected-1 : 0].value.data());
			const float after=READ_LE_FLOAT32(track.keys[MIN<uint>(selected+2,track.keys.size()-1)].value.data());
			const float difference=b-before,m0=timelineProduct(difference,0.5f),m1=timelineProduct(after-a,0.5f);
			const float t2=timelineProduct(t,t),t3=timelineProduct(t2,t);
			const float cubic=((a+a)-(b+b))+m0+m1;
			const float quadratic=((timelineProduct(b,3)-timelineProduct(a,3))-difference)-m1;
			result=(timelineProduct(cubic,t3)+timelineProduct(quadratic,t2))+(timelineProduct(m0,t)+a);
		}
	}
	if (!(result>=-1000000000000.0f && result<=1000000000000.0f)) return false;
	value=result; applied=true; return true;
}
bool sceneTimelineVector(const SceneTimelineTrack &track,float frame,float previous,Math::Vector4d &value,bool &applied) {
	if (track.kind!=8 || (track.propertyType!=20 && track.propertyType!=21) || track.keys.empty() || !timelineFrame(frame) || !timelineFrame(previous)) return false;
	for (uint i=0;i<track.keys.size();++i) {
		const SceneTimelineKey &key=track.keys[i];
		if (key.value.size()!=16 || key.frame>0xffffff || (i && key.frame<track.keys[i-1].frame)) return false;
		for (uint c=0;c<4;++c) { const float v=READ_LE_FLOAT32(key.value.data()+4*c); if (!(v>=-100000000 && v<=100000000)) return false; }
	}
	uint selected; if (!sceneTimelineKey(track,frame,selected)) return false;
	const SceneTimelineKey &key=track.keys[selected]; const float start=key.frame;
	if (frame<start || (key.mode==2 && previous>=start && frame!=start)) { applied=false; return true; }
	Math::Vector4d result;
	const bool interpolate=(key.mode==3 || key.mode==5) && selected+1<track.keys.size();
	float t=0,h00=0,h01=0,h10=0,h11=0;
	if (interpolate) {
		t=(frame-start)/float(track.keys[selected+1].frame-key.frame);
		if (key.mode==5) {
			const float t2=timelineProduct(t,t),t3=timelineProduct(t2,t),twice=t3+t3,three=timelineProduct(t2,3);
			h00=(twice-three)+1; h01=three-twice; h10=(t3-(t2+t2))+t; h11=t3-t2;
		}
	}
	for (uint c=0;c<4;++c) {
		const float a=READ_LE_FLOAT32(key.value.data()+4*c); float v=a;
		if (key.mode==1 || key.mode==4) v=(frame-start)+a;
		else if (interpolate) {
			const float b=READ_LE_FLOAT32(track.keys[selected+1].value.data()+4*c);
			if (key.mode==3) v=timelineProduct(1-t,a)+timelineProduct(t,b);
			else {
				const float before=READ_LE_FLOAT32(track.keys[selected ? selected-1 : 0].value.data()+4*c);
				const float after=READ_LE_FLOAT32(track.keys[MIN<uint>(selected+2,track.keys.size()-1)].value.data()+4*c);
				const float m0=timelineProduct(b-before,0.5f),m1=timelineProduct(after-a,0.5f);
				v=((timelineProduct(m0,h10)+timelineProduct(a,h00))+timelineProduct(b,h01))+timelineProduct(m1,h11);
			}
		}
		if (!(v>=-1000000000000.0f && v<=1000000000000.0f)) return false;
		result.getData()[c]=v;
	}
	value=result; applied=true; return true;
}
static bool heldGate(const SceneTimelineTrack &track,float frame,float previous,uint &selected,bool &apply) {
	if (track.keys.empty() || !timelineFrame(frame) || !timelineFrame(previous) || !sceneTimelineKey(track,frame,selected)) return false;
	const SceneTimelineKey &key=track.keys[selected];
	apply=!(frame<float(key.frame) || (key.mode==2 && previous>=float(key.frame) && frame!=float(key.frame))); return true;
}
bool sceneTimelineBool(const SceneTimelineTrack &track,float frame,float previous,bool &value,bool &applied) {
	if (track.kind!=11 || track.propertyType!=3) return false;
	for (const SceneTimelineKey &key:track.keys) if (key.value.size()!=1 || key.value[0]>1) return false;
	uint selected; bool apply; if (!heldGate(track,frame,previous,selected,apply)) return false;
	if (apply) value=track.keys[selected].value[0]!=0;
	applied=apply; return true;
}
bool sceneTimelineGatedUInt(const SceneTimelineTrack &track,float frame,float previous,uint32 &value,bool &applied) {
	if (track.kind!=6 || (track.propertyType!=5 && track.propertyType!=6 && track.propertyType!=10)) return false;
	for (const SceneTimelineKey &key:track.keys) if (key.value.size()!=4 || (key.mode!=0 && key.mode!=2)) return false;
	uint selected; bool apply; if (!heldGate(track,frame,previous,selected,apply)) return false;
	if (apply) value=READ_LE_UINT32(track.keys[selected].value.data());
	applied=apply; return true;
}
} // namespace HD
} // namespace Reevengi
