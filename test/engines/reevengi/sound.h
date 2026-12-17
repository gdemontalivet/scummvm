#include <cxxtest/TestSuite.h>
#include "audio/decoders/raw.h"
#include "common/endian.h"
#include "common/memstream.h"
#include "engines/reevengi/hd/sound.h"

class HDSoundTestSuite : public CxxTest::TestSuite {
private:
	Common::Array<byte> musicTable() {
		Common::Array<byte> data; data.resize(128); memset(data.data(),0,data.size());
		memcpy(data.data(),"STQR",4); WRITE_LE_UINT32(data.data()+4,2); WRITE_LE_UINT32(data.data()+8,1);
		WRITE_LE_UINT32(data.data()+32,56); WRITE_LE_UINT32(data.data()+36,92);
		const uint32 values[] = {92,10000,48000,6,48000,200,47900};
		for (uint i=0; i<ARRAYSIZE(values); ++i) WRITE_LE_UINT32(data.data()+56+i*4,values[i]);
		memcpy(data.data()+92,"sound\\bgm\\wav\\test\\test",24);
		return data;
	}
	Common::Array<byte> cueTable() {
		Common::Array<byte> data; data.resize(52+2*132); memset(data.data(),0,data.size());
		memcpy(data.data(),"SRQR",4); WRITE_LE_UINT32(data.data()+4,3); WRITE_LE_UINT32(data.data()+8,2);
		WRITE_LE_UINT32(data.data()+32,data.size());
		for (uint i=0; i<2; ++i) {
			byte *p=data.data()+52+i*132;
			WRITE_LE_UINT32(p,0x7f400070+i); WRITE_LE_UINT32(p+8,1); WRITE_LE_UINT16(p+30,100+i); WRITE_LE_FLOAT32(p+36,-6.0f*i);
		}
		return data;
	}
	Common::Array<byte> silentMusicTable() {
		Common::Array<byte> data; data.resize(624); memset(data.data(),0,data.size());
		memcpy(data.data(),"STQR",4); WRITE_LE_UINT32(data.data()+4,2); WRITE_LE_UINT32(data.data()+12,4);
		WRITE_LE_UINT32(data.data()+32,56); WRITE_LE_UINT32(data.data()+36,56);
		for (uint i=0;i<4;++i) {
			WRITE_LE_UINT32(data.data()+40+i*4,624);
			byte *request=data.data()+56+i*140;
			WRITE_LE_UINT32(request,i); WRITE_LE_UINT32(request+4,1); WRITE_LE_UINT32(request+0x5c,0xffffffffU);
		}
		return data;
	}
	Audio::SeekableAudioStream *pcm() {
		byte *data=(byte *)malloc(8*2*2);
		for (uint i=0; i<16; ++i) WRITE_LE_UINT16(data+i*2,100+i);
		return Audio::makeRawStream(data,32,8000,Audio::FLAG_16BITS|Audio::FLAG_LITTLE_ENDIAN|Audio::FLAG_STEREO,DisposeAfterUse::YES);
	}
public:
 void testReverbDatabaseOutputAndStrictSilenceBoundary(){
  using namespace Reevengi::HD;float gain=7;TS_ASSERT(roomReverbGain4CE770(-96,gain));TS_ASSERT_EQUALS(gain,0.f);
  TS_ASSERT(roomReverbGain4CE770(-120,gain));TS_ASSERT_EQUALS(gain,0.f);TS_ASSERT(roomReverbGain4CE770(0,gain));TS_ASSERT_EQUALS(gain,1.f);
  TS_ASSERT(roomReverbGain4CE770(-6,gain));TS_ASSERT_DELTA(gain,.5011872f,1e-7f);
 }
 void testReverbSelectionPreservesOriginalFlatteningAndUnsignedAddition(){
  using namespace Reevengi::HD;Common::Array<RoomReverbEntry> entries;entries.resize(126);for(uint i=0;i<126;++i){entries[i].preset=i;entries[i].outputGain=i*.01f;}
  RoomReverbSetting s;TS_ASSERT(selectRoomReverb4E3C60(entries,3,0x14,s));TS_ASSERT(s.present);TS_ASSERT_EQUALS(s.sourceIndex,78U);TS_ASSERT_EQUALS(s.preset,78U);
  TS_ASSERT(selectRoomReverb4E3C60(entries,1,78,s));TS_ASSERT_EQUALS(s.sourceIndex,78U);
  TS_ASSERT(selectRoomReverb4E3C60(entries,6,0,s));TS_ASSERT(!s.present);TS_ASSERT_EQUALS(s.preset,0U);TS_ASSERT_EQUALS(s.outputGain,0.f);
  TS_ASSERT(selectRoomReverb4E3C60(entries,3,0xffffffc6U,s));TS_ASSERT(s.present);TS_ASSERT_EQUALS(s.sourceIndex,0U);
  TS_ASSERT(selectRoomReverb4E3C60(entries,7,0xffffffa6U,s));TS_ASSERT(s.present);TS_ASSERT_EQUALS(s.sourceIndex,65U);
  s.preset=7;TS_ASSERT(!selectRoomReverb4E3C60(entries,0,0,s));TS_ASSERT_EQUALS(s.preset,7U);
 }
	void testExplicitRoomMusicUsesRequestIdsAndPreservesDormantSlots() {
		using namespace Reevengi::HD;auto data=musicTable();data.resize(720);memset(data.data()+92,0,data.size()-92);
		WRITE_LE_UINT32(data.data()+56,680);memcpy(data.data()+680,"sound\\bgm\\wav\\test\\test",24);WRITE_LE_UINT32(data.data()+12,4);
		const uint ids[]={3,1,0,2};
		for(uint i=0;i<4;++i){byte *p=data.data()+92+i*140;WRITE_LE_UINT32(p,ids[i]);WRITE_LE_UINT32(p+0x5c,0xffffffff);}
		byte *source=data.data()+92+2*140;WRITE_LE_UINT32(source+8,1);WRITE_LE_UINT32(source+0x5c,0);WRITE_LE_UINT32(source+0x4c,1);WRITE_LE_FLOAT32(source+0x24,-11);
		Common::Array<RoomMusicRequest> requests;Common::String error;
		TS_ASSERT(decodeRoomMusicRequests(data,requests,error));TS_ASSERT(error.empty());TS_ASSERT_EQUALS(requests.size(),4U);
		TS_ASSERT_EQUALS(requests[0].id,3U);TS_ASSERT_EQUALS(requests[0].stream,-1);TS_ASSERT_EQUALS(requests[0].activity,0U);
		TS_ASSERT_EQUALS(requests[2].id,0U);TS_ASSERT_EQUALS(requests[2].stream,0);TS_ASSERT_EQUALS(requests[2].activity,1U);
		TS_ASSERT_EQUALS(requests[2].flags,1U);TS_ASSERT_EQUALS(requests[2].volume,71);
	}
	void testExplicitRoomMusicRejectsBadRequestsWithoutReplacingBindings() {
		using namespace Reevengi::HD;auto data=silentMusicTable();Common::Array<RoomMusicRequest> requests;Common::String error;
		TS_ASSERT(decodeRoomMusicRequests(data,requests,error));TS_ASSERT_EQUALS(requests.size(),4U);
		for(uint mode=0;mode<5;++mode){auto bad=data;byte *p=bad.data()+56;
			if(mode==0)WRITE_LE_UINT32(p+140,0); // Duplicate source ID.
			if(mode==1)WRITE_LE_UINT32(p+8,1); // Active request without stream.
			if(mode==2)WRITE_LE_UINT32(p+0x5c,0); // Silent request with invalid stream.
			if(mode==3)WRITE_LE_UINT32(p+8,10); // Voice request is not BGM.
			if(mode==4)bad.resize(600);
			TS_ASSERT(!decodeRoomMusicRequests(bad,requests,error));TS_ASSERT(!error.empty());
			TS_ASSERT_EQUALS(requests.size(),4U);TS_ASSERT_EQUALS(requests[3].id,3U);TS_ASSERT_EQUALS(requests[3].stream,-1);
		}
	}
	void testSilentRoomMusicHasNoStreamsAndClearsPreviousSelection() {
		using namespace Reevengi::HD;
		Common::Array<MusicTrack> tracks; Common::String error;
		TS_ASSERT(decodeMusicTracks(musicTable(),tracks,error));
		const auto silent=silentMusicTable(); error="Previous room failure";
		TS_ASSERT(decodeMusicTracks(silent,tracks,error)); TS_ASSERT(tracks.empty()); TS_ASSERT(error.empty());
		Common::Array<uint> streams; Common::Array<byte> gains; streams.push_back(7); gains.push_back(99);
		TS_ASSERT(automaticRoomMusic(silent,streams,gains,error));
		TS_ASSERT(streams.empty()); TS_ASSERT(gains.empty()); TS_ASSERT(error.empty());
	}
	void testSilentMusicRejectsMissingStreamsAndTruncatedRequests() {
		using namespace Reevengi::HD;
		Common::Array<uint> streams; Common::Array<byte> gains; streams.push_back(7); gains.push_back(99);
		Common::String error; auto data=silentMusicTable();
		WRITE_LE_UINT32(data.data()+56+8,1); WRITE_LE_UINT32(data.data()+56+0x5c,0);
		TS_ASSERT(!automaticRoomMusic(data,streams,gains,error));
		TS_ASSERT_EQUALS(streams.size(),1U); TS_ASSERT_EQUALS(streams[0],7U); TS_ASSERT_EQUALS(gains[0],99);
		data=silentMusicTable(); data.resize(615);
		TS_ASSERT(!automaticRoomMusic(data,streams,gains,error)); TS_ASSERT(!error.empty());
		TS_ASSERT_EQUALS(streams[0],7U); TS_ASSERT_EQUALS(gains[0],99);
		data=silentMusicTable(); WRITE_LE_UINT32(data.data()+36,92);
		Common::Array<MusicTrack> tracks;
		TS_ASSERT(!decodeMusicTracks(data,tracks,error)); TS_ASSERT(!error.empty());
	}
	void testEffectStreamOwnsSamplesAfterCacheStorageIsReused() {
		using namespace Reevengi::HD;Common::Array<byte> pcm;pcm.resize(32);
		for (uint i=0;i<16;++i) WRITE_LE_UINT16(pcm.data()+i*2,int16(i*997-7000));
		Common::ScopedPtr<Audio::SeekableAudioStream> stream(makeEffectStream(pcm,48000,true));TS_ASSERT(stream);if(!stream)return;
		memset(pcm.data(),0,pcm.size());pcm.clear();pcm.resize(65536);
		int16 output[16];TS_ASSERT_EQUALS(stream->readBuffer(output,7),7);TS_ASSERT_EQUALS(stream->readBuffer(output+7,9),9);
		for(uint i=0;i<16;++i)TS_ASSERT_EQUALS(output[i],int16(i*997-7000));
		TS_ASSERT(stream->endOfData());TS_ASSERT(stream->rewind());TS_ASSERT_EQUALS(stream->readBuffer(output,16),16);
		for(uint i=0;i<16;++i)TS_ASSERT_EQUALS(output[i],int16(i*997-7000));
	}
	void testEffectStreamRejectsMalformedOrOversizedPcm() {
		using namespace Reevengi::HD;Common::Array<byte> pcm;TS_ASSERT(!makeEffectStream(pcm,48000,false));
		pcm.resize(3);TS_ASSERT(!makeEffectStream(pcm,48000,false));pcm.resize(6);TS_ASSERT(!makeEffectStream(pcm,48000,true));
		pcm.resize(4);TS_ASSERT(!makeEffectStream(pcm,7999,false));TS_ASSERT(!makeEffectStream(pcm,192001,true));
		pcm.resize(4*1024*1024+4);TS_ASSERT(!makeEffectStream(pcm,48000,false));
	}
 void testAutomaticRoomMusicHonorsStartFlagsAndRejectsBadRequestsTransactionally() {
  using namespace Reevengi::HD;auto data=musicTable();data.resize(448);memset(data.data()+92,0,data.size()-92);
  WRITE_LE_UINT32(data.data()+56,400);memcpy(data.data()+400,"sound\\bgm\\wav\\test\\test",24);WRITE_LE_UINT32(data.data()+12,2);
  byte *p=data.data()+92;WRITE_LE_UINT32(p+4,1);WRITE_LE_UINT32(p+8,1);WRITE_LE_FLOAT32(p+0x24,-11);WRITE_LE_UINT32(p+0x5c,0);
  Common::Array<uint> streams;Common::Array<byte> gains;Common::String error;
  TS_ASSERT(automaticRoomMusic(data,streams,gains,error));TS_ASSERT_EQUALS(streams.size(),1U);TS_ASSERT_EQUALS(gains[0],71);
  WRITE_LE_UINT32(p+4,0);TS_ASSERT(automaticRoomMusic(data,streams,gains,error));TS_ASSERT(streams.empty());
  WRITE_LE_UINT32(p+4,1);TS_ASSERT(automaticRoomMusic(data,streams,gains,error));WRITE_LE_UINT32(p+0x5c,1);
  TS_ASSERT(!automaticRoomMusic(data,streams,gains,error));TS_ASSERT_EQUALS(streams.size(),1U);TS_ASSERT_EQUALS(streams[0],0U);
 }
	void testEventStreamMetadataRetainsNoLoopMarkersAndRequestIDs() {
		using namespace Reevengi::HD;
		Common::Array<byte> data; data.resize(384); memset(data.data(),0,data.size()); memcpy(data.data(),"STQR",4);
		WRITE_LE_UINT32(data.data()+4,2); WRITE_LE_UINT32(data.data()+8,1); WRITE_LE_UINT32(data.data()+12,2);
		WRITE_LE_UINT32(data.data()+32,56); WRITE_LE_UINT32(data.data()+36,92); for (uint i=0;i<4;++i) WRITE_LE_UINT32(data.data()+40+i*4,384);
		const uint32 track[]={384,1000,2400,2,48000,0xffffffff,0xffffffff,0x255d51cd,3};
		for (uint i=0;i<9;++i) WRITE_LE_UINT32(data.data()+56+i*4,track[i]);
		WRITE_LE_UINT32(data.data()+92+8,10); WRITE_LE_UINT32(data.data()+92+0x5c,0); WRITE_LE_UINT32(data.data()+92+0x88,0x12345678);
		WRITE_LE_UINT16(data.data()+232,2); WRITE_LE_UINT32(data.data()+232+0x5c,0xffffffff);
		const char *path="sound\\event\\eng\\fixture\\wav\\voice"; for (uint i=0;i<=strlen(path);++i) data.push_back(path[i]);
		EventAudioDefinition audio; Common::String error;
		TS_ASSERT(decodeEventAudio(data,audio,error)); TS_ASSERT(error.empty()); TS_ASSERT_EQUALS(audio.tracks.size(),1U); TS_ASSERT_EQUALS(audio.requests.size(),2U);
		TS_ASSERT_EQUALS(audio.tracks[0].stream.loopStart,0xffffffffU); TS_ASSERT_EQUALS(audio.tracks[0].stream.loopEnd,0xffffffffU); TS_ASSERT_EQUALS(audio.tracks[0].stream.path,path);
		TS_ASSERT_EQUALS(audio.requests[0].stream,0); TS_ASSERT_EQUALS(READ_LE_UINT32(audio.requests[0].raw+0x88),0x12345678U);
		TS_ASSERT(!eventAudioRequest(audio,1)); TS_ASSERT(eventAudioRequest(audio,2)==&audio.requests[1]);
		EventAudioState state; state.bound=true; state.request=1; TS_ASSERT(eventAudioReady(audio,state,0));
		for (uint failure=0;failure<5;++failure) {
			auto broken=data;
			if (failure==0) WRITE_LE_UINT32(broken.data()+36,56);
			if (failure==1) WRITE_LE_UINT32(broken.data()+56+20,0);
			if (failure==2) WRITE_LE_UINT32(broken.data()+92+0x5c,1);
			if (failure==3) WRITE_LE_UINT16(broken.data()+232,0);
			if (failure==4) broken.resize(broken.size()-1);
			TS_ASSERT(!decodeEventAudio(broken,audio,error)); TS_ASSERT_EQUALS(audio.requests.size(),2U); TS_ASSERT_EQUALS(audio.requests[1].id,2);
		}
	}
	void testEventAudioQueueReleasesCurrentAndPreparesNextWithoutWrapping() {
		using namespace Reevengi::HD; EventAudioDefinition audio;
		for (uint i=0;i<3;++i) { EventAudioRequest request; request.id=i; request.activity=i==1 ? 0 : 10; audio.requests.push_back(request); }
		EventAudioState state; state.stage=7; state.room=8; state.cut=9; EventAudioAction action;
		TS_ASSERT(beginEventAudio(audio,state,action)); TS_ASSERT(action.prepare); TS_ASSERT_EQUALS(action.prepared,0U); TS_ASSERT_EQUALS(state.stage,7U); TS_ASSERT_EQUALS(state.cut,9U);
		TS_ASSERT(!eventAudioReady(audio,state,0)); TS_ASSERT(eventAudioReady(audio,state,2));
		TS_ASSERT(advanceEventAudio(audio,7,8,10,false,false,0,state,action)); TS_ASSERT(!action.release); TS_ASSERT_EQUALS(state.cut,9U);
		TS_ASSERT(advanceEventAudio(audio,7,8,10,true,false,2,state,action)); TS_ASSERT(!action.release); TS_ASSERT_EQUALS(state.request,0U);
		TS_ASSERT(advanceEventAudio(audio,7,8,10,true,true,2,state,action)); TS_ASSERT(action.release); TS_ASSERT(action.prepare); TS_ASSERT_EQUALS(action.released,0U); TS_ASSERT_EQUALS(action.prepared,1U);
		TS_ASSERT(eventAudioReady(audio,state,0));
		TS_ASSERT(advanceEventAudio(audio,8,8,10,false,false,0,state,action)); TS_ASSERT(action.release); TS_ASSERT(action.prepare); TS_ASSERT_EQUALS(state.request,2U);
		TS_ASSERT(advanceEventAudio(audio,8,8,11,false,false,2,state,action)); TS_ASSERT(action.release); TS_ASSERT(!action.prepare); TS_ASSERT_EQUALS(action.released,2U); TS_ASSERT_EQUALS(state.request,2U);
		TS_ASSERT(advanceEventAudio(audio,8,9,11,false,false,2,state,action)); TS_ASSERT(action.release); TS_ASSERT(!action.prepare); TS_ASSERT_EQUALS(state.request,2U);
	}
	void testUnboundEventAudioAndFailedBeginPreserveState() {
		using namespace Reevengi::HD; EventAudioDefinition audio; EventAudioState state; state.request=7; state.stage=8;
		EventAudioAction action; action.prepare=true; action.prepared=9;
		TS_ASSERT(!beginEventAudio(audio,state,action)); TS_ASSERT_EQUALS(state.request,7U); TS_ASSERT_EQUALS(state.stage,8U); TS_ASSERT(action.prepare); TS_ASSERT_EQUALS(action.prepared,9U);
		TS_ASSERT(eventAudioReady(audio,state,0)); TS_ASSERT(advanceEventAudio(audio,1,2,3,false,true,2,state,action)); TS_ASSERT(!action.prepare); TS_ASSERT(!action.release); TS_ASSERT_EQUALS(state.stage,8U);
	}
	void testMusicMetadataAndLoopBounds() {
		using namespace Reevengi::HD;
		Common::Array<MusicTrack> tracks; Common::String error;
		TS_ASSERT(decodeMusicTracks(musicTable(),tracks,error)); TS_ASSERT(error.empty());
		TS_ASSERT_EQUALS(tracks.size(),1U); if (tracks.empty()) return;
		TS_ASSERT_EQUALS(tracks[0].channels,6U); TS_ASSERT_EQUALS(tracks[0].rate,48000U);
		TS_ASSERT_EQUALS(tracks[0].loopStart,200U); TS_ASSERT_EQUALS(tracks[0].loopEnd,47900U);
		TS_ASSERT_EQUALS(tracks[0].path,"sound\\bgm\\wav\\test\\test");
	}
	void testMalformedMusicRejectedWithoutPartialResults() {
		for (uint mode=0; mode<9; ++mode) {
			Common::Array<byte> data=musicTable();
			if (mode==0) data.resize(91);
			if (mode==1) WRITE_LE_UINT32(data.data()+56,0xfffffff0U);
			if (mode==2) WRITE_LE_UINT32(data.data()+56,0); // Path must follow table.
			if (mode==3) WRITE_LE_UINT32(data.data()+68,8); // Unsupported channels.
			if (mode==4) WRITE_LE_UINT32(data.data()+76,47901); // Reversed loop.
			if (mode==5) WRITE_LE_UINT32(data.data()+80,48001); // Beyond sample count.
			if (mode==6) memset(data.data()+92,'a',data.size()-92); // Unterminated path.
			if (mode==7) memcpy(data.data()+106,"..",2); // Traversal in path.
			if (mode==8) WRITE_LE_UINT32(data.data()+8,0xffffffffU);
			Common::Array<Reevengi::HD::MusicTrack> tracks; tracks.push_back(Reevengi::HD::MusicTrack()); Common::String error;
			TS_ASSERT(!Reevengi::HD::decodeMusicTracks(data,tracks,error)); TS_ASSERT(tracks.empty()); TS_ASSERT(!error.empty());
		}
	}
	void testOneShotMusicRetainsPairedSentinelAndStopsAtEnd() {
		using namespace Reevengi::HD;
		auto data=musicTable();Common::Array<MusicTrack> tracks;Common::String error;
		WRITE_LE_UINT32(data.data()+76,0xffffffffU);WRITE_LE_UINT32(data.data()+80,0xffffffffU);
		TS_ASSERT(decodeMusicTracks(data,tracks,error));TS_ASSERT_EQUALS(tracks[0].loopStart,0xffffffffU);TS_ASSERT_EQUALS(tracks[0].loopEnd,0xffffffffU);
		RegionLoopStream once(pcm(),tracks[0].loopStart,tracks[0].loopEnd);int16 output[40];
		TS_ASSERT_EQUALS(once.readBuffer(output,40),16);TS_ASSERT_EQUALS(output[0],100);TS_ASSERT_EQUALS(output[15],115);TS_ASSERT(once.endOfData());TS_ASSERT_EQUALS(once.readBuffer(output,40),0);
		WRITE_LE_UINT32(data.data()+76,0);TS_ASSERT(!decodeMusicTracks(data,tracks,error));
		WRITE_LE_UINT32(data.data()+76,0xffffffffU);WRITE_LE_UINT32(data.data()+80,47900);TS_ASSERT(!decodeMusicTracks(data,tracks,error));
	}
	void testCueWaveIDsAndGains() {
		Common::Array<Reevengi::HD::SoundCue> cues; Common::String error;
		TS_ASSERT(Reevengi::HD::decodeSoundCues(cueTable(),cues,error)); TS_ASSERT_EQUALS(cues.size(),2U); if (cues.size()!=2) return;
		TS_ASSERT_EQUALS(cues[1].id,0x7f400071U); TS_ASSERT_EQUALS(cues[1].wave,101U); TS_ASSERT_DELTA(cues[1].gainDb,-6,0.001f);
  auto changed=cueTable();WRITE_LE_FLOAT32(changed.data()+52+132+40,-7);
  TS_ASSERT(Reevengi::HD::decodeSoundCues(changed,cues,error));TS_ASSERT_EQUALS(cues[1].reverbGainDb,-7.f);TS_ASSERT_EQUALS(cues[1].gainDb,-6.f);
	}
	void testMalformedCueTablesAndNaNGain() {
		for (uint mode=0; mode<6; ++mode) {
			Common::Array<byte> data=cueTable();
			if (mode==0) data.resize(data.size()-1);
			if (mode==1) WRITE_LE_UINT32(data.data()+52+132,0x7f400070U); // Duplicate.
			if (mode==2) WRITE_LE_UINT32(data.data()+52+36,0x7fc00000U);
			if (mode==3) WRITE_LE_UINT32(data.data()+52+8,2); // Unsupported multi-wave cue.
			if (mode==4) WRITE_LE_UINT32(data.data()+32,52);
			if (mode==5) WRITE_LE_UINT32(data.data()+4,4);
			Common::Array<Reevengi::HD::SoundCue> cues; Common::String error;
			TS_ASSERT(!Reevengi::HD::decodeSoundCues(data,cues,error)); TS_ASSERT(cues.empty());
		}
	}
	void testVorbisChannelOrderAndHeadroom() {
		using namespace Reevengi::HD;
		int16 stereo[2], input[6]={0,0,0,0,0,0};
		for (uint c=0; c<6; ++c) {
			memset(input,0,sizeof(input)); input[c]=30000; downmixVorbisFrame(input,6,stereo);
			if (c==0 || c==3) { TS_ASSERT(stereo[0]>0); TS_ASSERT_EQUALS(stereo[1],0); }
			if (c==2 || c==4) { TS_ASSERT_EQUALS(stereo[0],0); TS_ASSERT(stereo[1]>0); }
			if (c==1 || c==5) { TS_ASSERT(stereo[0]>0); TS_ASSERT_EQUALS(stereo[0],stereo[1]); }
		}
		for (uint c=0; c<6; ++c) input[c]=32767;
		downmixVorbisFrame(input,6,stereo); TS_ASSERT(stereo[0]>=32765); TS_ASSERT_EQUALS(stereo[0],stereo[1]);
		for (uint c=0; c<6; ++c) input[c]=-32768;
		downmixVorbisFrame(input,6,stereo); TS_ASSERT(stereo[0]<=-32766); TS_ASSERT_EQUALS(stereo[0],stereo[1]);
		input[0]=-123; input[1]=456; downmixVorbisFrame(input,2,stereo); TS_ASSERT_EQUALS(stereo[0],-123); TS_ASSERT_EQUALS(stereo[1],456);
		downmixVorbisFrame(input,1,stereo); TS_ASSERT_EQUALS(stereo[0],-123); TS_ASSERT_EQUALS(stereo[1],-123);
	}
	void testLoopRetainsIntroAndOddStereoReadBoundary() {
		Reevengi::HD::RegionLoopStream loop(pcm(),2,5); int16 output[30];
		TS_ASSERT_EQUALS(loop.readBuffer(output,7),7); TS_ASSERT_EQUALS(loop.readBuffer(output+7,23),23);
		for (uint i=0; i<30; ++i) {
			const uint frame=i/2, original=frame<5?frame:2+(frame-5)%3;
			TS_ASSERT_EQUALS(output[i],100+original*2+i%2);
		}
		TS_ASSERT_EQUALS(loop.loops(),4U); TS_ASSERT(!loop.endOfData());
		TS_ASSERT(!loop.seek(Audio::Timestamp(0,6,8000)));
		TS_ASSERT(loop.seek(Audio::Timestamp(0,5,8000))); TS_ASSERT_EQUALS(loop.readBuffer(output,2),2);
		TS_ASSERT_EQUALS(output[0],104); TS_ASSERT_EQUALS(output[1],105);
	}
	void testInvalidLoopTerminatesAndNonloopStopsAtEOF() {
		Reevengi::HD::RegionLoopStream invalid(pcm(),2,9), reversed(pcm(),5,2), empty(pcm(),2,2), oneShot(pcm(),0,0);
		int16 output[40]; TS_ASSERT(invalid.endOfData()); TS_ASSERT_EQUALS(invalid.readBuffer(output,40),0);
		TS_ASSERT(!invalid.seek(Audio::Timestamp(0,0,8000))); TS_ASSERT(invalid.endOfData());
		TS_ASSERT(reversed.endOfData()); TS_ASSERT(empty.endOfData());
		TS_ASSERT_EQUALS(oneShot.readBuffer(output,40),16); TS_ASSERT(oneShot.endOfData());
		TS_ASSERT(oneShot.seek(Audio::Timestamp(0,0,8000))); TS_ASSERT_EQUALS(oneShot.readBuffer(output,2),2); TS_ASSERT_EQUALS(output[0],100);
	}
	void testInvalidVorbisFailsAndOwnsInput() {
		class Input : public Common::MemoryReadStream {
		public:
			Input(bool &destroyed) : Common::MemoryReadStream(nullptr,0), _destroyed(destroyed) {}
			~Input() override { _destroyed=true; }
		private: bool &_destroyed;
		};
		bool destroyed=false; Common::String error;
		TS_ASSERT(!Reevengi::HD::makeHDVorbisStream(new Input(destroyed),6,48000,100,error));
		TS_ASSERT(destroyed); TS_ASSERT(!error.empty());
	}
};
