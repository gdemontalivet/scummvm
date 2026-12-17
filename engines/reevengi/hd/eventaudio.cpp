/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/sound.h"
#include "engines/reevengi/hd/arc.h"
#include "engines/reevengi/hd/timeline.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/file.h"
#include "common/fs.h"
#include "common/system.h"
#include <cmath>

namespace Reevengi {
namespace HD {

static bool eventStreamPath(const MusicTrack &track,Common::String &path) {
	if (!track.path.hasPrefix("sound\\event\\") || !track.path.contains("\\wav\\") || track.path.contains("..") || track.path.size()>128 ||
		!track.bytes || track.bytes>64*1024*1024 || !track.frames || track.frames>0x3fffffff || track.channels!=2 || track.rate!=48000 ||
		track.loopStart!=0xffffffff || track.loopEnd!=0xffffffff) return false;
	for (char c:track.path) if (!(Common::isAlnum(c) || c=='_' || c=='\\')) return false;
	path="nativePC/"+track.path; path.replace('\\','/'); path+=".sngw"; return true;
}
Audio::SeekableAudioStream *SoundSystem::openEventVoice(const MusicTrack &track,Common::String &error) {
	Common::String path;
	if (!_ready || !eventStreamPath(track,path)) { error="Unsupported event voice metadata"; return nullptr; }
	Common::SeekableReadStream *file=Common::FSNode(_game.join(path)).createReadStream();
	if (!file || file->size()!=track.bytes) { delete file; error="Event voice file is missing or has a different size"; return nullptr; }
	return makeHDVorbisStream(file,track.channels,track.rate,track.frames,error);
}
bool SoundSystem::playEventVoice(const MusicTrack &track,Common::String &error) {
	Audio::SeekableAudioStream *stream=openEventVoice(track,error);
	if (!stream) return false;
	// Event streams use 0xffffffff no-loop markers. They go directly to the
	// speech mixer, without the background music intro/loop wrapper.
	stopEventVoice();
	_mixer->playStream(Audio::Mixer::kSpeechSoundType,&_eventVoice,stream,-1,255);
	if (_paused) _mixer->pauseHandle(_eventVoice,true);
	++_eventVoicesPlayed; error.clear(); return true;
}
void SoundSystem::stopEventVoice() { _mixer->stopHandle(_eventVoice); }

bool SoundSystem::prepareEventVoice(const EventAudioDefinition &audio,uint32 owner,uint32 id,Common::String &error) {
	const EventAudioRequest *request=eventAudioRequest(audio,id);
	// Original dispatch ignores missing IDs and activity-zero records. Neither
	// cancels another voice nor manufactures an always-ready mixer channel.
	if (!request || !request->activity) { error.clear(); return true; }
	const float gain=READ_LE_FLOAT32(request->raw+0x24);
	if (id>=0xffff || request->activity!=10 || request->stream<0 || uint(request->stream)>=audio.tracks.size() ||
		READ_LE_UINT32(request->raw+4)!=3 || !(gain>=-96 && gain<=0)) {
		error="Unsupported prepared event voice request"; return false;
	}
	EventVoiceSlot *target=nullptr;
	for (EventVoiceSlot &slot:_eventVoiceSlots)
		if (slot.owner==owner && slot.request==id && (slot.prepared || _mixer->isSoundHandleActive(slot.handle))) { target=&slot; break; }
	if (!target) for (EventVoiceSlot &slot:_eventVoiceSlots)
		if (!slot.prepared && !_mixer->isSoundHandleActive(slot.handle)) { target=&slot; break; }
	// Original priority/group eviction is not translated. Refuse saturation
	// explicitly instead of choosing an arbitrary voice to evict.
	if (!target) { error="Prepared event voice slots are full"; return false; }
	Audio::SeekableAudioStream *stream=openEventVoice(audio.tracks[request->stream].stream,error);
	if (!stream) return false;
	delete target->prepared; _mixer->stopHandle(target->handle);
	target->prepared=stream; target->owner=owner; target->request=id;
	// Original +0x24 is a dB gain. ScummVM's per-channel volume is eight-bit;
	// scene fades and the remaining original bus/effect gains remain separate.
	target->volume=byte(CLIP<int>(int(255*pow(10.0,double(gain)/20.0)),0,255));
	error.clear(); return true;
}
bool SoundSystem::releaseEventVoice(uint32 owner,uint32 request) {
	if (!_ready || !_mixer->isReady()) return false;
	for (EventVoiceSlot &slot:_eventVoiceSlots) {
		if (slot.owner!=owner || slot.request!=request || !slot.prepared) continue;
		_mixer->playStream(Audio::Mixer::kSpeechSoundType,&slot.handle,slot.prepared,-1,slot.volume);
		slot.prepared=nullptr;
		if (_paused) _mixer->pauseHandle(slot.handle,true);
		++_eventVoicesPlayed; return true;
	}
	return false;
}
void SoundSystem::stopEventVoice(uint32 owner,uint32 request) {
	for (EventVoiceSlot &slot:_eventVoiceSlots) if (slot.owner==owner && slot.request==request) {
		delete slot.prepared; slot.prepared=nullptr; _mixer->stopHandle(slot.handle);
	}
}
void SoundSystem::stopEventVoiceRequests() {
	for (EventVoiceSlot &slot:_eventVoiceSlots) {
		delete slot.prepared; slot.prepared=nullptr; _mixer->stopHandle(slot.handle);
	}
}
uint SoundSystem::eventVoiceState(uint32 owner,uint32 request) const {
	for (const EventVoiceSlot &slot:_eventVoiceSlots) if (slot.owner==owner && slot.request==request) {
		if (slot.prepared) return 2;
		if (_mixer->isSoundHandleActive(slot.handle)) return _paused ? 2 : 1;
	}
	return 0;
}
bool SoundSystem::beginEventAudioPlayback(const EventAudioDefinition &audio,uint32 owner,EventAudioState &state,Common::String &error) {
	EventAudioState next=state; EventAudioAction action;
	if (!beginEventAudio(audio,next,action)) { error="Cannot bind an empty event audio queue"; return false; }
	if (!prepareEventVoice(audio,owner,action.prepared,error)) return false;
	state=next; error.clear(); return true;
}
bool SoundSystem::advanceEventAudioPlayback(const EventAudioDefinition &audio,uint32 owner,uint32 stage,uint32 room,uint32 cut,
	bool pending,bool sceneReady,EventAudioState &state,Common::String &error) {
	if (_paused) { error.clear(); return true; }
	EventAudioState next=state; EventAudioAction action;
	if (!advanceEventAudio(audio,stage,room,cut,pending,sceneReady,eventVoiceState(owner,state.request),next,action)) {
		error="Cannot advance the event audio queue"; return false;
	}
	// Validate the next asset before starting this cut. Failure leaves the
	// current request prepared and the scene coordinates unchanged for retry.
	if (action.prepare && !prepareEventVoice(audio,owner,action.prepared,error)) return false;
	if (action.release) releaseEventVoice(owner,action.released);
	state=next; error.clear(); return true;
}

bool SoundSystem::verifyEventAudio(Common::String &error) {
	Common::FSList files;
	if (!Common::FSNode(_game.join("nativePC/arc/event")).getChildren(files,Common::FSNode::kListFilesOnly)) { error="Cannot enumerate event audio archives"; return false; }
	uint resources=0,tracks=0,requests=0,silent=0,samples=0; int64 energy=0;
	MusicTrack representative; EventAudioDefinition representativeAudio; SceneTimeline representativeScene; bool selected=false;
	for (const Common::FSNode &node:files) {
		if (!node.getName().hasSuffix(".arc")) continue;
		Common::File file; ArcIndex archive;
		if (!file.open(node) || !archive.load(file,error)) return false;
		for (uint i=0;i<archive.entries().size();++i) {
			const ArcEntry &entry=archive.entries()[i];
			if (entry.type==0x4c0db839 && node.getName()=="e100_00.arc") {
				Common::Array<byte> data;
				if (!archive.readEntry(file,i,data,error) || !decodeSceneTimeline(data,representativeScene,error)) return false;
			}
			if (entry.type!=0x167dbbff || !entry.path.hasPrefix("sound\\event\\eng\\")) continue;
			Common::Array<byte> data; EventAudioDefinition definition;
			if (!archive.readEntry(file,i,data,error) || !decodeEventAudio(data,definition,error)) return false;
			++resources; tracks+=definition.tracks.size(); requests+=definition.requests.size();
			if (node.getName()=="e100_00.arc") representativeAudio=definition;
			for (const EventAudioRequest &request:definition.requests) if (!request.activity) ++silent;
			for (const EventAudioTrack &track:definition.tracks) {
				Common::String path; if (!eventStreamPath(track.stream,path)) return false;
				Common::SeekableReadStream *source=Common::FSNode(_game.join(path)).createReadStream();
				if (!source || source->size()!=track.stream.bytes) { delete source; error="Original event stream file differs from STQR metadata"; return false; }
				Audio::SeekableAudioStream *stream=makeHDVorbisStream(source,track.stream.channels,track.stream.rate,track.stream.frames,error);
				if (!stream) return false;
				const uint positions[]={0,track.stream.frames/2,track.stream.frames>64 ? track.stream.frames-64 : 0};
				for (uint position:positions) {
					int16 pcm[128]; const uint count=MIN<uint>(128,(track.stream.frames-position)*2);
					if (!stream->seek(Audio::Timestamp(0,position,track.stream.rate)) || stream->readBuffer(pcm,count)!=int(count)) { delete stream; error="Original event stream seek/read disagreed with frame metadata"; return false; }
					for (uint sample=0;sample<count;++sample) energy+=ABS(int(pcm[sample]));
					samples+=count;
				}
				int16 extra[2]; if (stream->readBuffer(extra,2)!=0 || !stream->endOfData()) { delete stream; error="Finite event voice repeated at EOF"; return false; }
				delete stream;
				if (node.getName()=="e100_00.arc" && !selected) { representative=track.stream; selected=true; }
			}
		}
	}
	if (resources!=183 || tracks!=782 || requests!=2419 || silent!=1637 || !energy || !selected) { error="Original event audio profile changed or decoded to silence"; return false; }
	const uint played=_eventVoicesPlayed;
	if (!playEventVoice(representative,error)) return false;
	const uint32 before=_mixer->getSoundElapsedTime(_eventVoice); g_system->delayMillis(120);
	if (!eventVoiceActive() || _mixer->getSoundElapsedTime(_eventVoice)<=before) { stopEventVoice(); error="Native mixer did not consume the original event voice"; return false; }
	pause(true); const uint32 paused=_mixer->getSoundElapsedTime(_eventVoice); g_system->delayMillis(100);
	if (_mixer->getSoundElapsedTime(_eventVoice)>paused+30) { pause(false); stopEventVoice(); error="Event voice advanced during focus pause"; return false; }
	pause(false); g_system->delayMillis(120);
	if (_mixer->getSoundElapsedTime(_eventVoice)<=paused) { stopEventVoice(); error="Event voice failed to resume"; return false; }
	MusicTrack invalid=representative; invalid.path="sound\\event\\..\\bad"; Common::String expectedError;
	if (playEventVoice(invalid,expectedError) || !eventVoiceActive() || _eventVoicesPlayed!=played+1) { stopEventVoice(); error="Invalid event voice replaced the active stream"; return false; }
	stopEventVoice(); if (eventVoiceActive()) { error="Event voice did not stop"; return false; }
	if (!verifyEventVoiceRequests(representativeAudio,representativeScene,error)) return false;
	debug("HD event voices: PASS: %u English STQR resources, %u stereo streams/%u requests (%u silent); all original files match sizes/rates/frame counts, %u samples at start/middle/end and finite EOF; native speech mixer consumed original voice, pause/resume/stop and failed-request preservation; scene audio queue/controller integration still pending",resources,tracks,requests,silent,samples);
	error.clear(); return true;
}

bool SoundSystem::verifyEventVoiceRequests(const EventAudioDefinition &audio,const SceneTimeline &scene,Common::String &error) {
	uint cutTrack=0,stageTrack=0,roomTrack=0;
	if (!eventCutTrack(scene,cutTrack)) { error="Original event cut control is missing"; return false; }
	for (uint i=0;i<scene.tracks.size();++i) {
		const SceneTimelineTrack &track=scene.tracks[i];
		if (track.parentOrSlot!=scene.tracks[cutTrack].parentOrSlot || track.kind!=6) continue;
		if (track.name=="mEventStageNo") stageTrack=i;
		if (track.name=="mEventRoomNo") roomTrack=i;
	}
	uint32 stage=0,room=0,cut=0;
	if (!stageTrack || !roomTrack || scene.tracks[cutTrack].keys.size()!=2 ||
		!sceneTimelineUInt(scene.tracks[stageTrack],0,stage) || !sceneTimelineUInt(scene.tracks[roomTrack],0,room) ||
		!sceneTimelineUInt(scene.tracks[cutTrack],0,cut) || audio.requests.size()!=6 || audio.tracks.size()!=2) {
		error="Original e100_00 scene/audio profile changed"; return false;
	}
	const uint32 owner=0x100; const uint played=_eventVoicesPlayed;
	SceneTimelineClock sceneClock; SceneTimelineEvaluation evaluation;
	if (!beginSceneTimeline(scene,sceneClock) || !pauseSceneTimeline(sceneClock,false) || !advanceSceneTimeline(scene,1,sceneClock,evaluation) ||
		!evaluation.apply || evaluation.frame!=0) { error="Original scene clock did not evaluate its initial cut"; return false; }
	EventAudioState state;
	if (!beginEventAudioPlayback(audio,owner,state,error) || eventVoiceState(owner,0)!=2 || _eventVoicesPlayed!=played) return false;
	g_system->delayMillis(100);
	if (eventVoiceState(owner,0)!=2 || _eventVoicesPlayed!=played) { error="Prepared voice started before its scene cut"; return false; }
	EventAudioDefinition broken=audio; ++broken.tracks[1].stream.bytes; Common::String expected;
	if (advanceEventAudioPlayback(broken,owner,stage,room,cut,false,true,state,expected) || state.request!=0 || state.stage!=0 ||
		eventVoiceState(owner,0)!=2 || eventVoiceState(owner,1)!=0 || _eventVoicesPlayed!=played) { error="Failed next voice changed the queue or started this cut"; return false; }
	if (!advanceEventAudioPlayback(audio,owner,stage,room,cut,true,false,state,error) || state.request!=0 || _eventVoicesPlayed!=played ||
		!advanceEventAudioPlayback(audio,owner,stage,room,cut,true,true,state,error) || state.request!=1 ||
		eventVoiceState(owner,0)!=1 || eventVoiceState(owner,1)!=2 || _eventVoicesPlayed!=played+1) { error="Scene readiness did not release current voice and prepare the next"; return false; }
	EventVoiceSlot *first=nullptr;
	for (EventVoiceSlot &slot:_eventVoiceSlots) if (slot.owner==owner && slot.request==0) first=&slot;
	if (!first || first->volume!=151) { error="Original voice dB gain did not reach the speech channel"; return false; }
	const uint32 before=_mixer->getSoundElapsedTime(first->handle); g_system->delayMillis(120);
	if (_mixer->getSoundElapsedTime(first->handle)<=before ||
		!advanceEventAudioPlayback(audio,owner,stage,room,cut,false,true,state,error) || _eventVoicesPlayed!=played+1) { error="Native cut voice failed to play or repeated on an unchanged cut"; return false; }
	pause(true); const uint32 paused=_mixer->getSoundElapsedTime(first->handle);
	if (!advanceEventAudioPlayback(audio,owner,stage,room,cut+1,false,true,state,error) || state.cut!=cut || state.request!=1) { pause(false); error="Focus pause advanced the event audio queue"; return false; }
	g_system->delayMillis(100);
	if (_mixer->getSoundElapsedTime(first->handle)>paused+30 || eventVoiceState(owner,0)!=2 || eventVoiceState(owner,1)!=2) { pause(false); error="Focus pause consumed a prepared or playing voice"; return false; }
	pause(false); g_system->delayMillis(120);
	if (_mixer->getSoundElapsedTime(first->handle)<=paused || eventVoiceState(owner,0)!=1) { error="Cut voice did not resume after focus pause"; return false; }
	const float nextFrame=scene.tracks[cutTrack].keys[1].frame; uint rampSamples=0;
	for (uint step=1;step<=uint(nextFrame);++step) {
		if (!advanceSceneTimeline(scene,1,sceneClock,evaluation) || !evaluation.apply || evaluation.frame!=float(step) ||
			!sceneTimelineUInt(scene.tracks[cutTrack],evaluation.frame,cut) ||
			!advanceEventAudioPlayback(audio,owner,stage,room,cut,false,true,state,error)) return false;
		for (const SceneTimelineTrack &track:scene.tracks) if (track.kind==9 && track.name=="mFrame") {
			float frame=0; bool applied=false;
			if (!sceneTimelineFloat(track,evaluation.frame,evaluation.previous,frame,applied) || !applied || frame!=evaluation.frame) {
				error="Original actor/camera frame controls diverged from their scene clock"; return false;
			}
			++rampSamples;
		}
	}
	if (state.request!=2 || rampSamples!=1080 ||
		eventVoiceState(owner,0)!=1 || eventVoiceState(owner,1)!=1 || eventVoiceState(owner,2)!=0 || _eventVoicesPlayed!=played+2) {
		error="Next authored cut stopped the previous voice or failed to release its prepared voice"; return false;
	}
	if (!prepareEventVoice(audio,owner+1,0,error) || eventVoiceState(owner+1,0)!=2 || eventVoiceState(owner,0)!=1 || releaseEventVoice(owner+2,0)) {
		error="Event voice request IDs collided across owners"; return false;
	}
	stopEventVoice(owner+1,0);
	if (eventVoiceState(owner+1,0)!=0 || eventVoiceState(owner,0)!=1) { error="Stopping another owner cancelled this scene's voice"; return false; }
	broken=audio; ++broken.tracks[0].stream.bytes;
	if (prepareEventVoice(broken,owner,0,expected) || eventVoiceState(owner,0)!=1) { error="Failed preparation cancelled an already playing voice"; return false; }
	stopEventVoiceRequests();
	for (uint i=0;i<8;++i) if (!prepareEventVoice(audio,0x200+i,0,error)) return false;
	if (prepareEventVoice(audio,0x208,0,expected)) { error="Event voice slot capacity was exceeded"; return false; }
	for (uint i=0;i<8;++i) if (eventVoiceState(0x200+i,0)!=2) { error="Saturated preparation evicted an existing stream"; return false; }
	stopEventVoice(0x203,0);
	if (!prepareEventVoice(audio,0x208,0,error)) return false;
	stopEventVoiceRequests();
	if (!prepareEventVoice(audio,owner,0,error)) return false;
	for (EventVoiceSlot &slot:_eventVoiceSlots) if (slot.owner==owner && slot.request==0 && slot.prepared)
		if (!slot.prepared->seek(Audio::Timestamp(0,audio.tracks[0].stream.frames-1024,48000))) { error="Cannot seek original voice tail for EOF-state verification"; return false; }
	if (!releaseEventVoice(owner,0)) { error="Prepared tail voice did not release"; return false; }
	g_system->delayMillis(150);
	EventAudioState ended; ended.bound=true;
	if (eventVoiceState(owner,0)!=0 || eventAudioReady(audio,ended,eventVoiceState(owner,0))) { error="Voice EOF was incorrectly reported as prepared/ready"; return false; }
	stopEventVoiceRequests();
	debug("HD event audio queue: PASS: original e100_00 clock/cuts release two original voices and prepare their successors; 1080 actor/camera frame-control samples; pending/focus pause, independent owners, 8 slots, failed-next preservation, authored -4.5 dB gain and EOF != ready; explicit diagnostic source steps, campaign scene activation pending");
	error.clear(); return true;
}
} // namespace HD
} // namespace Reevengi
