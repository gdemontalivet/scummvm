/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/sound.h"
#include "common/endian.h"
#include "common/stream.h"
#include "audio/decoders/raw.h"
#include <cmath>

namespace Reevengi {
namespace HD {

Audio::SeekableAudioStream *makeEffectStream(const Common::Array<byte> &pcm,uint rate,bool stereo) {
	if (pcm.empty() || pcm.size()>4*1024*1024 || pcm.size()%(stereo ? 4 : 2) || rate<8000 || rate>192000) return nullptr;
	byte *owned=static_cast<byte *>(malloc(pcm.size()));
	if (!owned) return nullptr;
	memcpy(owned,pcm.data(),pcm.size());
	return Audio::makeRawStream(owned,pcm.size(),rate,
		Audio::FLAG_16BITS|Audio::FLAG_LITTLE_ENDIAN|(stereo ? Audio::FLAG_STEREO : 0),DisposeAfterUse::YES);
}

bool roomSoundSetting(const RoomSoundMap &map,uint cut,RoomSoundSetting &setting){
 const RoomSoundSetting *fallback=nullptr;
 for(const auto &value:map.settings){if(value.cut==int(cut)){setting=value;return true;}if(value.cut==-1)fallback=&value;}
 if(!fallback)return false;setting=*fallback;return true;
}
int cryptHowlCue(uint32 word,uint32 alternate){
 // Original606de3: selector0/1 request6a/6b, selector2 is silent,
 // selector3 uses a second random word's low bit.
 switch((word>>4)&3){case 0:return 0x6a;case 1:return 0x6b;case 3:return (alternate&1) ? 0x6b : 0x6a;default:return -1;}
}

static bool safePath(const Common::String &path) {
	if (path.empty() || path.size() > 128 || path.contains("..") || path.contains(":") || path[0] == '/' || path[0] == '\\') return false;
	for (uint i = 0; i < path.size(); ++i)
		if (!(Common::isAlnum(path[i]) || path[i] == '_' || path[i] == '\\' || path[i] == '/')) return false;
	return true;
}

bool decodeMusicTracks(const Common::Array<byte> &data, Common::Array<MusicTrack> &tracks, Common::String &error) {
	tracks.clear(); error = "Malformed or unsupported STQR v2 music table";
	if (data.size() < 56 || READ_BE_UINT32(data.data()) != MKTAG('S','T','Q','R') || READ_LE_UINT32(data.data()+4) != 2) return false;
	const uint count = READ_LE_UINT32(data.data()+8), start = READ_LE_UINT32(data.data()+32), end = READ_LE_UINT32(data.data()+36);
	// Original silent profiles (for example r102) have requests but no streams.
	if (count > 256 || start != 56 || uint64(start)+count*36 != end || end > data.size()) return false;
	Common::Array<MusicTrack> result;
	for (uint i = 0; i < count; ++i) {
		const byte *p = data.data()+start+i*36;
		const uint offset = READ_LE_UINT32(p);
		if (offset < end || offset >= data.size()) return false;
		const byte *nul = (const byte *)memchr(data.data()+offset,0,MIN<uint>(129,data.size()-offset));
		if (!nul) return false;
		MusicTrack track; track.path = Common::String((const char *)data.data()+offset,(const char *)nul);
		track.bytes = READ_LE_UINT32(p+4); track.frames = READ_LE_UINT32(p+8); track.channels = READ_LE_UINT32(p+12);
		track.rate = READ_LE_UINT32(p+16); track.loopStart = READ_LE_UINT32(p+20); track.loopEnd = READ_LE_UINT32(p+24);
		const bool oneShot=track.loopStart==0xffffffffU && track.loopEnd==0xffffffffU;
		if (!safePath(track.path) || !track.path.hasPrefix("sound\\bgm\\wav\\") || !track.bytes || track.bytes > 64*1024*1024 ||
		    !track.frames || track.frames > 0x3fffffff || (track.channels != 1 && track.channels != 2 && track.channels != 6) ||
		    track.rate < 8000 || track.rate > 192000 || (!oneShot && (track.loopStart > track.loopEnd || track.loopEnd > track.frames ||
		    (track.loopEnd && track.loopStart == track.loopEnd)))) return false;
		result.push_back(track);
	}
	tracks = result; error.clear(); return true;
}

bool automaticRoomMusic(const Common::Array<byte> &data,Common::Array<uint> &streams,Common::Array<byte> &volumes,Common::String &error) {
 Common::Array<MusicTrack> tracks;if(!decodeMusicTracks(data,tracks,error))return false;
 const uint count=READ_LE_UINT32(data.data()+12),queue=READ_LE_UINT32(data.data()+36);
 if(!count || count>4096 || uint64(queue)+uint64(count)*140>data.size()){error="Invalid room stream request span";return false;}
 Common::Array<uint> selected;Common::Array<byte> gains;
 for(uint i=0;i<count;++i){const byte *p=data.data()+queue+i*140;
  if(!READ_LE_UINT32(p+4) || READ_LE_UINT32(p+8)!=1)continue;
  const uint stream=READ_LE_UINT32(p+0x5c);byte gain;
  if(stream>=tracks.size() || selected.size()>=4 || !musicTrackVolume(data,stream,gain)){error="Invalid automatic room stream request";return false;}
  for(uint previous:selected)if(previous==stream){error="Duplicate automatic room stream";return false;}
  selected.push_back(stream);gains.push_back(gain);
 }
 streams=selected;volumes=gains;error.clear();return true;
}

bool musicTrackVolume(const Common::Array<byte> &data,uint stream,byte &volume) {
	if (data.size()<56 || memcmp(data.data(),"STQR",4) || READ_LE_UINT32(data.data()+4)!=2 || stream>=READ_LE_UINT32(data.data()+8))return false;
	const uint count=READ_LE_UINT32(data.data()+12),queue=READ_LE_UINT32(data.data()+36);
	if (!count || count>4096 || queue<56 || uint64(queue)+uint64(count)*140>data.size())return false;
	bool found=false;byte result=0;
	for(uint i=0;i<count;++i) {
		const byte *p=data.data()+queue+i*140;
		if(READ_LE_UINT32(p+8)!=1 || READ_LE_UINT32(p+0x5c)!=stream)continue;
		const float gain=READ_LE_FLOAT32(p+0x24);
		if(found || !(gain>=-96 && gain<=0))return false;
		result=byte(CLIP<int>(int(255*pow(10.0,double(gain)/20.0)),0,255));found=true;
	}
	if(found)volume=result;return found;
}

bool decodeRoomMusicRequests(const Common::Array<byte> &data,Common::Array<RoomMusicRequest> &requests,Common::String &error) {
	Common::Array<MusicTrack> tracks;
	if(!decodeMusicTracks(data,tracks,error))return false;
	const uint count=READ_LE_UINT32(data.data()+12),queue=READ_LE_UINT32(data.data()+36);
	error="Malformed room BGM requests";
	if(!count || count>4096 || uint64(queue)+uint64(count)*140>data.size())return false;
	Common::Array<RoomMusicRequest> parsed;
	for(uint i=0;i<count;++i){
		const byte *p=data.data()+queue+i*140;RoomMusicRequest request;
		request.id=READ_LE_UINT32(p);request.activity=READ_LE_UINT32(p+8);
		request.flags=READ_LE_UINT32(p+0x4c);request.stream=int32(READ_LE_UINT32(p+0x5c));
		for(const auto &previous:parsed)if(previous.id==request.id)return false;
		if(request.activity==1){
			const float gain=READ_LE_FLOAT32(p+0x24);
			if(request.stream<0 || uint(request.stream)>=tracks.size() || !(gain>=-96 && gain<=0))return false;
			request.volume=byte(CLIP<int>(int(255*pow(10.0,double(gain)/20.0)),0,255));
		}else if(request.activity || request.stream!=-1)return false;
		parsed.push_back(request);
	}
	requests=parsed;error.clear();return true;
}

bool decodeEventAudio(const Common::Array<byte> &data,EventAudioDefinition &audio,Common::String &error) {
	error="Unsupported or malformed STQR v2 event audio";
	if (data.size()<56 || data.size()>4*1024*1024 || memcmp(data.data(),"STQR",4) || READ_LE_UINT32(data.data()+4)!=2) return false;
	const uint tracks=READ_LE_UINT32(data.data()+8),requests=READ_LE_UINT32(data.data()+12);
	const uint64 table=READ_LE_UINT32(data.data()+32),queue=READ_LE_UINT32(data.data()+36),pool=READ_LE_UINT32(data.data()+40);
	if (!tracks || tracks>1024 || !requests || requests>4096 || table!=56 || queue!=table+uint64(tracks)*36 ||
		pool!=((queue+uint64(requests)*140+15)&~uint64(15)) || pool>=data.size()) return false;
	for (uint i=0;i<4;++i) if (READ_LE_UINT32(data.data()+16+i*4) || READ_LE_UINT32(data.data()+40+i*4)!=pool) return false;
	EventAudioDefinition parsed;
	for (uint i=0;i<tracks;++i) {
		const byte *p=data.data()+table+i*36; const uint64 offset=READ_LE_UINT32(p);
		if (offset<pool || offset>=data.size()) return false;
		const byte *nul=(const byte *)memchr(data.data()+offset,0,MIN<uint64>(129,data.size()-offset));
		if (!nul) return false;
		EventAudioTrack track; MusicTrack &stream=track.stream;
		stream.path=Common::String((const char *)data.data()+offset,(const char *)nul);
		stream.bytes=READ_LE_UINT32(p+4); stream.frames=READ_LE_UINT32(p+8); stream.channels=READ_LE_UINT32(p+12); stream.rate=READ_LE_UINT32(p+16);
		stream.loopStart=READ_LE_UINT32(p+20); stream.loopEnd=READ_LE_UINT32(p+24); track.format=READ_LE_UINT32(p+28); track.flags=READ_LE_UINT32(p+32);
		if (!safePath(stream.path) || !stream.path.hasPrefix("sound\\event\\") || !stream.path.contains("\\wav\\") || !stream.bytes || stream.bytes>64*1024*1024 ||
			!stream.frames || stream.frames>0x3fffffff || stream.channels!=2 || stream.rate!=48000 || stream.loopStart!=0xffffffff || stream.loopEnd!=0xffffffff ||
			track.format!=0x255d51cd || track.flags!=3) return false;
		parsed.tracks.push_back(track);
	}
	for (uint i=0;i<requests;++i) {
		EventAudioRequest request; memcpy(request.raw,data.data()+queue+uint64(i)*140,140);
		request.id=READ_LE_UINT16(request.raw); request.activity=READ_LE_UINT32(request.raw+8); request.stream=int32(READ_LE_UINT32(request.raw+0x5c));
		if (request.id==0xffff || (request.activity!=0 && request.activity!=10) || request.stream< -1 || request.stream>=int(tracks) ||
			((request.stream<0)!=(request.activity==0))) return false;
		for (const EventAudioRequest &prior:parsed.requests) if (prior.id==request.id) return false;
		parsed.requests.push_back(request);
	}
	audio=parsed; error.clear(); return true;
}
const EventAudioRequest *eventAudioRequest(const EventAudioDefinition &audio,uint32 id) {
	for (const EventAudioRequest &request:audio.requests) if (request.id==id) return &request;
	return nullptr;
}
bool beginEventAudio(const EventAudioDefinition &audio,EventAudioState &state,EventAudioAction &action) {
	if (audio.requests.empty() || audio.requests.size()>4096) return false;
	EventAudioState next=state; next.bound=true; next.request=0;
	EventAudioAction result; result.prepare=true;
	state=next; action=result; return true;
}
bool eventAudioReady(const EventAudioDefinition &audio,const EventAudioState &state,uint32 backendState) {
	if (!state.bound) return true;
	const EventAudioRequest *request=eventAudioRequest(audio,state.request);
	return !request || !request->activity || backendState==2;
}
bool advanceEventAudio(const EventAudioDefinition &audio,uint32 stage,uint32 room,uint32 cut,
	bool pending,bool sceneReady,uint32 backendState,EventAudioState &state,EventAudioAction &action) {
	if (audio.requests.size()>4096) return false;
	EventAudioState next=state; EventAudioAction result;
	if (next.bound && eventAudioReady(audio,next,backendState) && (next.stage!=stage || next.room!=room || next.cut!=cut) && (!pending || sceneReady)) {
		next.stage=stage; next.room=room; next.cut=cut;
		result.release=true; result.released=next.request;
		const uint32 following=next.request+1;
		if (following<audio.requests.size()) { next.request=following; result.prepare=true; result.prepared=following; }
	}
	state=next; action=result; return true;
}

bool doorAudioCues(const RetailDoorTransition &door,float frame,float lastFrame,bool finished,DoorAudioState &state,Common::Array<uint> &cues){
	if(!(frame>=0 && frame<=1000000 && lastFrame>=0 && lastFrame<=1000000) || door.kind>4)return false;
	Common::Array<uint> next;DoorAudioState value=state;
	if(!value.finished){
		const uint current=uint(frame),trigger=uint(float(door.soundFrame)*.5f);
		const bool special=door.stage==3 && door.room==5 && door.destinationStage==5 && door.destinationRoom==0;
		if(door.kind==3){
			// The original requests alternating stair cues on whole 30-frame
			// boundaries. Deliver a crossed boundary once on the native clock,
			// including a renderer that skips over it, without replaying a burst.
			const uint step=current/30;
			if(step*30>=trigger && (value.lastStep==~0U || step>value.lastStep)){next.push_back(door.cue+(step&1));value.lastStep=step;}
		}else if(special){
			if(!value.phase && frame>=82){next.push_back(0xfa);value.phase=1;}
			if(value.phase==1 && frame>=130){next.push_back(0xe3);value.phase=2;}
		}else if(!value.phase && current>=(trigger ? trigger : uint(lastFrame*.6f))){next.push_back(door.cue+1);value.phase=1;}
		if(finished){
			if(door.kind==3 || door.soundFrame!=0xffff)next.push_back(door.kind==3 && door.flags==3 ? 0x4f : special ? 0xe2 : door.cue);
			value.finished=true;
		}
	}
	state=value;cues=next;return true;
}

bool roomReverbGain4CE770(float db,float&gain){
 if(!std::isfinite(db))return false;
 volatile float exponent=db*.05000000074505806f;
 const float value=db<=-96.f?0.f:powf(10.f,exponent);
 if(!std::isfinite(value))return false;gain=value;return true;
}
bool selectRoomReverb4E3C60(const Common::Array<RoomReverbEntry>&entries,uint32 stage,uint32 room,RoomReverbSetting&out){
 if(entries.size()!=126 || !stage)return false;
 static const uint32 counts[]={29,29,27,19,22};uint32 index=room;
 for(uint32 i=0;i<MIN<uint32>(stage-1,5);++i)index+=counts[i];
 //Out-of-range table lookup uses C2F0E0 itself (29),not its last row.
 if(stage>6)index+=uint32(stage-6)*29U;
 RoomReverbSetting next;
 if(index<126){next.preset=entries[index].preset;next.outputGain=entries[index].outputGain;next.present=true;next.sourceIndex=index;}
 out=next;return true;
}
bool decodeSoundCues(const Common::Array<byte> &data, Common::Array<SoundCue> &cues, Common::String &error) {
	cues.clear(); error = "Malformed or unsupported SRQR v3 cue table";
	if (data.size() < 52 || READ_BE_UINT32(data.data()) != MKTAG('S','R','Q','R') || READ_LE_UINT32(data.data()+4) != 3) return false;
	const uint count = READ_LE_UINT32(data.data()+8), end = READ_LE_UINT32(data.data()+32);
	if (!count || count > 4096 || uint64(52)+count*132 != end || end > data.size()) return false;
	Common::Array<SoundCue> result;
	for (uint i = 0; i < count; ++i) {
		const byte *p = data.data()+52+i*132; SoundCue cue;
		cue.id = READ_LE_UINT32(p); cue.wave = READ_LE_UINT16(p+30); cue.gainDb = READ_LE_FLOAT32(p+36);cue.reverbGainDb=READ_LE_FLOAT32(p+40);
		if ((cue.id & 0xffff0000U) != 0x7f400000U || READ_LE_UINT32(p+8) != 1 || !(cue.gainDb >= -96 && cue.gainDb <= 12)) return false;
  if(!std::isfinite(cue.reverbGainDb))return false;
		for (uint j = 0; j < result.size(); ++j) if (result[j].id == cue.id) return false;
		result.push_back(cue);
	}
	cues = result; error.clear(); return true;
}

void downmixVorbisFrame(const int16 *input, uint channels, int16 *stereo) {
	if (channels == 1) { stereo[0] = stereo[1] = input[0]; return; }
	if (channels == 2) { stereo[0] = input[0]; stereo[1] = input[1]; return; }
	if (channels != 6) { stereo[0] = stereo[1] = 0; return; }
	// Vorbis order: FL, FC, FR, RL, RR, LFE (Xiph specification 4.3.9).
	// Normalize the matrix for headroom even with six full-scale inputs.
	const float surround = 0.70710678f, normalization = 1.0f/(1+2*surround+0.5f);
	stereo[0] = int16(CLIP((input[0]+surround*(float(input[1])+input[3])+0.5f*input[5])*normalization,-32768.0f,32767.0f));
	stereo[1] = int16(CLIP((input[2]+surround*(float(input[1])+input[4])+0.5f*input[5])*normalization,-32768.0f,32767.0f));
}

RegionLoopStream::RegionLoopStream(Audio::SeekableAudioStream *source, uint32 start, uint32 end) : _source(source),_loopStart(start),_loopEnd(end) {
	// STQR uses a paired -1 sentinel for an authored one-shot music stream.
	if(start==0xffffffffU && end==0xffffffffU)_loopStart=_loopEnd=0;
	const int64 length = source->getLength().convertToFramerate(source->getRate()).totalNumberOfFrames();
	if (_loopStart > _loopEnd || _loopEnd > length || (_loopEnd && _loopStart == _loopEnd)) _valid = false;
}
RegionLoopStream::~RegionLoopStream() { delete _source; }
int RegionLoopStream::readBuffer(int16 *buffer, int samples) {
	if (samples <= 0 || !_valid || _failed) return 0;
	const uint channels = isStereo()?2:1; int done = 0;
	while (done < samples) {
		if (_loopEnd && _position == uint64(_loopEnd)*channels) {
			if (!_source->seek(Audio::Timestamp(0,_loopStart,getRate()))) { _failed = true; break; }
			_position = uint64(_loopStart)*channels; ++_loops;
		}
		const int wanted = _loopEnd ? MIN<uint64>(samples-done,uint64(_loopEnd)*channels-_position) : samples-done;
		const int got = _source->readBuffer(buffer+done,wanted);
		if (got <= 0) { if (_loopEnd) _failed = true; break; }
		done += got; _position += got;
	}
	return done;
}
bool RegionLoopStream::seek(const Audio::Timestamp &where) {
	if (!_valid) return false;
	const int64 frame = where.convertToFramerate(getRate()).totalNumberOfFrames();
	if (frame < 0 || (_loopEnd && frame > _loopEnd) || !_source->seek(where)) return false;
	_position = uint64(frame)*(isStereo()?2:1); _failed = false; return true;
}
} // namespace HD
} // namespace Reevengi
