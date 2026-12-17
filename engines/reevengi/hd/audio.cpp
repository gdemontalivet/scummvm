/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/sound.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/arc.h"
#include "engines/reevengi/hd/lighting.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/file.h"
#include "common/fs.h"
#include "common/memstream.h"
#include "common/system.h"
#include "audio/decoders/raw.h"
#include "audio/decoders/wave.h"

namespace Reevengi {
namespace HD {
static const char *const kCore = "nativePC/arcPC/sound/se/eng/core/core01.arc";
static const char *const kInterface = "nativePC/arcPC/sound/se/eng/core/core00.arc";
static const char *const kZombie = "nativePC/arcPC/sound/se/em/em10.arc";
// Original idle vocalization requests cue 0x2c (0x5f3608). The custom
// encounter alternates the bank's corresponding voice variants explicitly.
static const uint kZombieVoices[] = {0x2c,0x6c,0xac};

SoundSystem::SoundSystem(Audio::Mixer *mixer, const Common::Path &game) : _mixer(mixer),_game(game) {}
SoundSystem::~SoundSystem() {
 kitchenMotor(false);
 _mixer->stopHandle(_outdoorVoice);stopForestEnvironment();
 fireplaceLoop(false);
 greenhousePump(0);ceilingMotor(false);
 stopCryptEnvironment();
	for(auto &voice:_enemyVoices)_mixer->stopHandle(voice);for(auto &voice:_enemyFootVoices)_mixer->stopHandle(voice);for(auto &voice:_thunderVoices)_mixer->stopHandle(voice);
	_mixer->stopHandle(_crowVoice);
 stopYawnAudio();stopBeeAudio();stopDogAudio();stopLisaAudio();stopGreenhouseAudio();
	_mixer->stopHandle(_playerCombatVoice);for(auto &voice:_enemyAttackVoices)_mixer->stopHandle(voice);
	stopDoorAudio();
	stopEventVoice();
	stopEventVoiceRequests();
	stopCustomZombieVoice();
	stopShelfCue();stopPianoGateCue();
	for (uint i = 0; i < ARRAYSIZE(_music); ++i) _mixer->stopHandle(_music[i].handle);
	for (uint i = 0; i < ARRAYSIZE(_effects); ++i) _mixer->stopHandle(_effects[i]);
}

bool SoundSystem::readEntry(const Common::String &path, const Common::String &resource, uint32 type, Common::Array<byte> &data, Common::String &error) {
	Common::File file; ArcIndex archive;
	if (!file.open(Common::FSNode(_game.join(path))) || !archive.load(file,error)) { error = "Cannot read audio archive: "+path; return false; }
	for (uint i = 0; i < archive.entries().size(); ++i)
		if (archive.entries()[i].path == resource && archive.entries()[i].type == type) return archive.readEntry(file,i,data,error);
	error = "Audio resource is missing: "+resource; return false;
}

bool SoundSystem::bank(const Common::String &path, Common::String &error) {
	for (uint i = 0; i < _banks.size(); ++i) if (_banks[i].path == path) return true;
	Common::File file; ArcIndex archive; Bank bank; bank.path = path; bool waveBankSeen=false;
	if (!file.open(Common::FSNode(_game.join(path))) || !archive.load(file,error)) { error = "Cannot read sound bank: "+path; return false; }
	for (uint i = 0; i < archive.entries().size(); ++i) {
		const ArcEntry &entry = archive.entries()[i];
		if (entry.type == 0x1bcc4966) {
			Common::Array<byte> data;
			if (!archive.readEntry(file,i,data,error) || !decodeSoundCues(data,bank.cues,error)) return false;
		} else if (entry.type == 0x15d782fb) {
			Common::Array<byte> data;
			if(waveBankSeen){error="Multiple original SE wave banks are unsupported";return false;}
			if(!archive.readEntry(file,i,data,error) || !decodeSoundWaveBindings(data,bank.waveBindings,error))return false;
			waveBankSeen=true;
		} else if (entry.type == 0x724df879 && bank.wavePrefix.empty()) {
			bank.wavePrefix = entry.path.substr(0,entry.path.findLastOf('\\')+1);
		}
	}
	if (bank.cues.empty() || bank.wavePrefix.empty() || !waveBankSeen) { error = "Sound bank has no supported cue/wave table"; return false; }
	_banks.push_back(bank); return true;
}

Common::SharedPtr<SoundSystem::Clip> SoundSystem::clip(const Common::String &path, uint cue, Common::String &error) {
	const Common::String key = path+Common::String::format(":%u",cue);
	for (uint i = 0; i < _clips.size(); ++i) if (_clips[i]->key == key) {
		const auto hit=_clips[i];_clips.remove_at(i);_clips.push_back(hit);return hit;
	}
	if (!bank(path,error)) return Common::SharedPtr<Clip>();
	const Bank *source = nullptr; const SoundCue *request = nullptr;
	for (uint i = 0; i < _banks.size(); ++i) if (_banks[i].path == path) source = &_banks[i];
	for (uint i = 0; i < source->cues.size(); ++i) if (source->cues[i].id == (0x7f400000U|cue)) request = &source->cues[i];
	if (!request || request->wave == 65535) { error = "Sound cue has no supported sample: "+key; return Common::SharedPtr<Clip>(); }
	Common::Array<byte> data;
	const SoundWaveBinding *binding=nullptr;
	if(soundCueWaveBinding(source->cues,source->waveBindings,cue,binding)!=kSoundWaveBound){error="Sound cue has no original wave binding: "+key;return Common::SharedPtr<Clip>();}
	if (!readEntry(path,binding->path,0x724df879,data,error)) return Common::SharedPtr<Clip>();
	// The temporary RIFF bytes outlive the decoder, and never enter the mixer.
	Audio::SeekableAudioStream *stream = Audio::makeWAVStream(new Common::MemoryReadStream(data.data(),data.size()),DisposeAfterUse::YES);
	if (!stream) { error = "Unsupported sound effect WAVE: "+key; return Common::SharedPtr<Clip>(); }
	Common::SharedPtr<Clip> result(new Clip()); result->key = key; result->rate = stream->getRate(); result->stereo = stream->isStereo();
	result->volume = byte(CLIP(255.0f*powf(10.0f,request->gainDb/20.0f),0.0f,255.0f));
	int16 samples[4096];
	while (!stream->endOfData()) {
		const int got = stream->readBuffer(samples,ARRAYSIZE(samples));
		if (got <= 0 || result->pcm.size()+got*2 > 4*1024*1024) { delete stream; error = "Effect decoding failed or exceeded its PCM limit"; return Common::SharedPtr<Clip>(); }
		const uint start = result->pcm.size(); result->pcm.resize(start+got*2);
		for (int i = 0; i < got; ++i) WRITE_LE_UINT16(result->pcm.data()+start+i*2,samples[i]);
	}
	delete stream;
	if (result->pcm.empty() || result->pcm.size()%(result->stereo ? 4 : 2) || result->rate < 8000 || result->rate > 192000) { error = "Invalid PCM sound effect: "+key; return Common::SharedPtr<Clip>(); }
	uint64 bytes=result->pcm.size();for (const auto &cached:_clips) bytes+=cached->pcm.size();
	// Cache pressure is normal after exploring several rooms. Keep recent
	// effects and evict older decoded samples, never refuse a valid door cue.
	// Every mixer stream owns its bytes independently, including looping audio.
	while (bytes>32*1024*1024 && !_clips.empty()) {
		bytes-=_clips[0]->pcm.size();_clips.remove_at(0);++_clipEvictions;
	}
	_clips.push_back(result); error.clear(); return result;
}

bool SoundSystem::selectPlayer(uint character,Common::String &error){
	if(character>1){error="Unsupported player audio";return false;}if(_audioCharacter==character)return true;
	Common::Array<byte> data;Common::Array<Common::Array<StepMarker>> markers,weapons[4];
	const Common::String player=Common::String::format("pl%02u",character),core=Common::String::format("nativePC/arcPC/sound/se/eng/core/core%02u.arc",character+1);
	if(!readEntry("nativePC/arc/pl/"+player+".arc","motseq\\pl\\"+player+"\\"+player+"_0cmn",0x54dc440a,data,error) || !decodeStepMarkers(data,markers,error,37,42))return false;
	for(uint bank=0;bank<4;++bank){const uint weapon=bank==3 ? 3:bank==2 ? 4:bank+1;
		if(!readEntry(Common::String::format("nativePC/arc/wep/wep%u%u.arc",character,weapon),Common::String::format("motseq\\pl\\%s\\%s_2w%02u",player.c_str(),player.c_str(),weapon),0x54dc440a,data,error) || !decodeStepMarkers(data,weapons[bank],error,1,9))return false;
	}
	for(uint cue=0;cue<4;++cue)if(!clip(core,cue,error))return false;
	_markers=markers;for(uint i=0;i<4;++i)_weaponMarkers[i]=weapons[i];_playerCore=core;_audioCharacter=character;return true;
}

bool SoundSystem::initialize(Common::String &error) {
	Common::Array<byte> data;
 if(!readEntry("nativePC/arc/common.arc","sound\\bio_HD",0x514e823d,data,error)||!decodeRoomReverb(data,_roomReverbEntries,error))return false;
	if (!readEntry("nativePC/arc/pl/pl00.arc","motseq\\pl\\pl00\\pl00_0cmn",0x54dc440a,data,error) || !decodeStepMarkers(data,_markers,error,37,42)) return false;
	for(uint bank=0;bank<4;++bank) {
		const Common::String path=Common::String::format("nativePC/arc/wep/wep%02u.arc",bank==3 ? 3:bank==2 ? 4 : bank+1);
		const Common::String name=Common::String::format("motseq\\pl\\pl00\\pl00_2w%02u",bank==3 ? 3:bank==2 ? 4 : bank+1);
		if(!readEntry(path,name,0x54dc440a,data,error) || !decodeStepMarkers(data,_weaponMarkers[bank],error,1,9))return false;
	}
	if (!readEntry("nativePC/arc/ingamecommon.arc","door\\doorinfo",0x27c5bf4c,data,error) || !decodeDoorSounds(data,_doors,error)) return false;
	if (!clip(kCore,112,error) || !clip(kCore,114,error) || !clip(kCore,0x28,error) || !clip(kInterface,0x10,error) || !clip(kInterface,0x11,error)) return false;
	for (uint cue=0;cue<3;++cue) if (!clip("nativePC/arcPC/sound/se/wep/wep02.arc",cue,error)) return false;
	for(uint cue=0;cue<4;++cue)if(!clip(kCore,cue,error))return false;
	if(!clip("nativePC/arcPC/sound/se/wep/wep01.arc",0,error))return false;
	_ready = true;
	debug("HD audio: initialized: original motion step markers, door cue table, MS ADPCM effects"); return true;
}

Audio::SeekableAudioStream *SoundSystem::openMusic(const MusicTrack &track,Common::String &error) {
	Common::String path = "nativePC/"+track.path; path.replace('\\','/'); path += ".sngw";
	Common::SeekableReadStream *file = Common::FSNode(_game.join(path)).createReadStream();
	if (!file || file->size() != track.bytes) { delete file; error = "Music file is missing or does not match STQR: "+path; return nullptr; }
	return makeHDVorbisStream(file,track.channels,track.rate,track.frames,error);
}

bool SoundSystem::music(const MusicTrack &track, byte volume, Common::String &error,bool fresh,Audio::SoundHandle *boundHandle) {
	for (uint i = 0; i < ARRAYSIZE(_music); ++i)
		if (!fresh && _music[i].path == track.path && _mixer->isSoundHandleActive(_music[i].handle)) { _music[i].target = volume;if(boundHandle)*boundHandle=_music[i].handle;return true; }
	Audio::SeekableAudioStream *stream = openMusic(track,error);
	if (!stream) return false;
	Audio::AudioStream *loop = new RegionLoopStream(stream,track.loopStart,track.loopEnd);
	uint slot = 0;
	for (uint i = 0; i < ARRAYSIZE(_music); ++i) {
		if (!_mixer->isSoundHandleActive(_music[i].handle)) { slot = i; break; }
		// Retire an outgoing room layer before a newly started quiet layer.
		if ((!_music[i].target && _music[slot].target) ||
		    ((_music[i].target==0)==(_music[slot].target==0) && _music[i].volume<_music[slot].volume)) slot=i;
	}
	MusicSlot &voice = _music[slot]; _mixer->stopHandle(voice.handle);
	voice.path = track.path; voice.volume = 0; voice.target = volume; voice.fullVolume = volume;voice.fadeMs=500;
	_mixer->playStream(Audio::Mixer::kMusicSoundType,&voice.handle,loop,-1,0);
	if(boundHandle)*boundHandle=voice.handle;
	if (_paused || _transitionMusicPaused) _mixer->pauseHandle(voice.handle,true);
	debug("HD audio: streaming %s: %u channels -> stereo, %u Hz, loop [%u,%u)",track.path.c_str(),track.channels,track.rate,track.loopStart,track.loopEnd);
	return true;
}

bool SoundSystem::enterCustomRoom(bool woodenFloor, Common::String &error) {
 _roomReverb=RoomReverbSetting();
 stopYawnAudio();stopBeeAudio();stopDogAudio();stopLisaAudio();stopGreenhouseAudio();
 _mixer->stopHandle(_outdoorVoice);stopForestEnvironment();_balconyEnvironment=false;_outdoorWait=0;
 fireplaceLoop(false);
 stopCryptEnvironment();
	_mixer->stopHandle(_playerCombatVoice);for(auto &voice:_enemyAttackVoices)_mixer->stopHandle(voice);
	_mixer->stopHandle(_crowVoice);
	stopDoorAudio();
	_roomThunder=false;
	for(auto &voice:_enemyVoices)_mixer->stopHandle(voice);for(auto &voice:_enemyFootVoices)_mixer->stopHandle(voice);for(auto &voice:_thunderVoices)_mixer->stopHandle(voice);
	// Cue numbers are local to each bank: dining cue 0 is wooden flooring,
	// while entrance hall cue 0 is tile. Decode all four variants on entry.
	if (!_ready) { error = "Audio is not initialized"; return false; }
	const Common::String path = woodenFloor ? "nativePC/arcPC/sound/se/eng/r1/r105.arc" : "nativePC/arcPC/sound/se/eng/r1/r106.arc";
	for (uint v = 0; v < 4; ++v) if (!clip(path,v,error)) return false;
	if (woodenFloor)
		for (uint i = 0; i < ARRAYSIZE(kZombieVoices); ++i) if (!clip(kZombie,kZombieVoices[i],error)) return false;
	stopCustomZombieVoice(); _customZombieVoiceEnabled = woodenFloor;
	for (uint i = 0; i < ARRAYSIZE(_music); ++i) { _mixer->stopHandle(_music[i].handle); _music[i].target = 0; _music[i].path.clear(); }
	for (uint i = 0; i < ARRAYSIZE(_effects); ++i) _mixer->stopHandle(_effects[i]);
	_roomBank = path; _variation = 0;
	_feet.clear(); FootRegion floor; floor.enabled = true; floor.floors = ~(uint64)0;
	floor.polygon.push_back(Math::Vector2d(-10000,-10000)); floor.polygon.push_back(Math::Vector2d(10000,-10000));
	floor.polygon.push_back(Math::Vector2d(10000,10000)); floor.polygon.push_back(Math::Vector2d(-10000,10000));
	_feet.push_back(floor);
	debug("HD custom audio: %s floor, original %s cues 0..3",woodenFloor ? "wood" : "tile",woodenFloor ? "r105" : "r106");
	error.clear(); return true;
}

bool SoundSystem::enterRoom(uint stage, uint room, Common::String &error) {
 if(!selectRoomReverb4E3C60(_roomReverbEntries,stage,room,_roomReverb)){error="Room reverb has no original table/stage owner";return false;}
 kitchenMotor(false);
 _atticMusicVariant=0;_atticMusicBound=false;_libraryMusicBound=false;_shelfMusicBound=false;
 stopYawnAudio();stopBeeAudio();stopDogAudio();stopLisaAudio();stopGreenhouseAudio();
 _mixer->stopHandle(_outdoorVoice);stopForestEnvironment();_balconyEnvironment=false;_outdoorWait=0;
 stopCryptEnvironment();
	_roomThunder=false;
	if (!_ready) { error = "Audio is not initialized"; return false; }
	_mixer->stopHandle(_crowVoice);
	_mixer->stopHandle(_playerCombatVoice);for(auto &voice:_enemyAttackVoices)_mixer->stopHandle(voice);
	stopCustomZombieVoice();stopPianoGateCue(); _customZombieVoiceEnabled = false;
	for(auto &voice:_enemyVoices)_mixer->stopHandle(voice);for(auto &voice:_enemyFootVoices)_mixer->stopHandle(voice);for(auto &voice:_thunderVoices)_mixer->stopHandle(voice);
	for (uint i = 0; i < ARRAYSIZE(_effects); ++i) _mixer->stopHandle(_effects[i]);
	// Retire the previous room's music even if the new audio data is missing.
	for (uint i = 0; i < ARRAYSIZE(_music); ++i) {_music[i].target = 0;_music[i].fadeMs=500;}
	fireplaceLoop(false);greenhousePump(0);ceilingMotor(false);_feet.clear(); _roomBank.clear(); ++_transitions;
	const Common::String name = Common::String::format("r%u%02x",stage,room);
	const Common::String archive = Common::String::format("nativePC/arc/room/st%02u/%s.arc",stage,name.c_str());
	Common::Array<byte> data;
	if (!readEntry(archive,"room\\fsp\\"+name,0x629082fa,data,error) || !decodeFootRegions(data,_feet,error)) return false;
	_roomBank = Common::String::format("nativePC/arcPC/sound/se/eng/r%u/%s.arc",stage,name.c_str());
 if(stage==2 && room==4)for(uint cue=32;cue<=36;++cue)if(!clip(_roomBank,cue,error))return false;
 if(stage==2 && room==3){
  for(uint cue:{0x6aU,0x6bU})if(!clip(_roomBank,cue,error))return false;
  _balconyEnvironment=true;
 }
 if(stage==3 && room==0x11 && !startForestEnvironment(error))return false;
 if(stage==1 && room==8 && !clip(_roomBank,0x2d,error))return false;
 if(stage==2 && room==0x0b && !clip(_roomBank,0x3e,error))return false;
 if(stage==1 && (room==0x15 || room==0x16))for(uint cue:room==0x15 ? Common::Array<uint>{0x16,0x17,0x18} : Common::Array<uint>{0x14,0x15})if(!clip(_roomBank,cue,error))return false;
	if(roomHasThunder(stage,room)){
		for(uint cue=0x30;cue<=0x32;++cue)if(!clip(_roomBank,cue,error))return false;
		_roomThunder=true;
	}
	// Predecode the authored surface variants outside the input/audio callbacks.
	for (uint i = 0; i < _feet.size(); ++i) {
		if (!_feet[i].enabled || !_feet[i].floors) continue;
		for (uint v = 0; v < 4; ++v) if (!prepareOptionalFootstepCue(_feet[i].cue+v,error)) return false;
	}
 if(stage==1 && room==0x0b){
  if(!readEntry(archive,"sound\\rms\\r10b",0x55e59d39,data,error) || !decodeRoomSoundMaps(data,_cryptSoundMaps,error) || _cryptSoundMaps.size()!=2)return false;
  for(uint i=0;i<2;++i){const uint cue=i ? 0x3e : 0x1c;
   if(_cryptSoundMaps[i].type!=1 || _cryptSoundMaps[i].cue!=cue){error="Original crypt machinery RMS bindings differ";return false;}
   const auto sample=clip(_roomBank,cue,error);if(!sample)return false;
   auto *raw=makeEffectStream(sample->pcm,sample->rate,sample->stereo);if(!raw)return false;
   _mixer->playStream(Audio::Mixer::kSFXSoundType,&_cryptMachinery[i],Audio::makeLoopingAudioStream(raw,0),-1,0);
   if(_paused)_mixer->pauseHandle(_cryptMachinery[i],true);
  }
  for(uint cue:{0x6aU,0x6bU,0x15U,0x16U})if(!clip(_roomBank,cue,error))return false;
  if(!readEntry(archive,"sound\\bgm\\chris\\bgm_C10b_0",0x167dbbff,data,error))return false;
  Common::Array<MusicTrack> tracks;if(!decodeMusicTracks(data,tracks,error) || tracks.size()!=4)return false;
  // Preserve the table's automatic-start flag. sg64 is initially dormant.
  const uint queue=READ_LE_UINT32(data.data()+36);
  if(READ_LE_UINT32(data.data()+12)!=4 || uint64(queue)+4*140>data.size()){error="Crypt stream request table differs";return false;}
  for(uint i=0;i<4;++i){if(!READ_LE_UINT32(data.data()+queue+i*140+4))continue;byte volume;
   if(!musicTrackVolume(data,i,volume) || !music(tracks[i],volume,error))return false;
  }
  _cryptRoom=true;_cryptHowlWait=0;updateCryptEnvironment(~0U,0);return true;
 }
	// Explicit exploration profiles for the implemented section. Story-driven
	// selection among the other authored variants is still unimplemented.
	// r210 has a recovered pre-arrival/retention owner. Request+4 does not
	// authorize starting its boss score;101 and4e3ec0 own those starts.
	if((stage==2 && (room==0x10 || room==0x16)) || (stage==1 && room==0x0f) || (stage==4&&room==6)){error.clear();return true;}
 // r10f profile0 contains the lesson's individual scripted piano cues, not
 // exploration music. The room host starts only the saved practice/ready
 // variants after bank0/70; a first visit must not start the whole cue table.
	if (stage != 1 || (room != 5 && room != 6)) {
  // Initial mansion profiles: play only stream requests marked automatic.
  // Event-driven replacement variants still belong to their room controllers.
  return roomMusicProfile(archive,Common::String::format("sound\\bgm\\chris\\bgm_C%u%02x_0",stage,room),error);
 }
	const uint variant = room == 6 ? 1 : 0;
	if (!readEntry(archive,Common::String::format("sound\\bgm\\chris\\bgm_C%u%02x_%u",stage,room,variant),0x167dbbff,data,error)) return false;
	Common::Array<MusicTrack> tracks;
	if (!decodeMusicTracks(data,tracks,error)) return false;
	const char *theme = room == 6 ? "sg02" : "sg0d";
	bool found = false,clock=room!=5;
	for (uint i = 0; i < tracks.size(); ++i) {
		const bool themeTrack=tracks[i].path.hasSuffix(Common::String("\\")+theme),wind=tracks[i].path.hasSuffix("\\sg65"),tick=room==5 && tracks[i].path.hasSuffix("\\sg01");
		if(!themeTrack && !wind && !tick)continue;
		byte volume=themeTrack ? 200 : 70;
		if(room==5 && !musicTrackVolume(data,i,volume)){error="Dining music/clock has no supported authored gain";return false;}
		if(!music(tracks[i],volume,error))return false;
		if(themeTrack)found=true;
		if(tick)clock=true;
	}
	if (!found || !clock) { error = "The exploration music/clock profile is absent from its original STQR table"; return false; }
	return true;
}

bool SoundSystem::prepareResidenceBathAudio(Common::String&error){
 if(!_ready||_roomBank.empty())return false;
 for(uint cue:{0x14U,0x16U,0x17U})if(!prepareRoomCue(cue,error))return false;
 Common::Array<byte> bytes;Common::Array<MusicTrack> tracks;
 const auto name=Common::String::format("sound\\bgm\\%s\\bgm_%c402_0",_audioCharacter?"jill":"chris",_audioCharacter?'J':'C');
 if(!readEntry("nativePC/arc/room/st04/r402.arc",name,0x167dbbff,bytes,error)||!decodeMusicTracks(bytes,tracks,error))return false;
 for(const auto&track:tracks){auto*stream=openMusic(track,error);if(!stream)return false;delete stream;}
 return true;
}
bool SoundSystem::roomMusicProfile(const Common::String &path,const Common::String &resource,Common::String &error) {
 Common::File file;ArcIndex archive;Common::Array<byte> bytes;
 if(!file.open(Common::FSNode(_game.join(path))) || !archive.load(file,error))return false;
 for(uint i=0;i<archive.entries().size();++i){const auto &entry=archive.entries()[i];
  if(entry.path!=resource || entry.type!=0x167dbbff)continue;
  Common::Array<MusicTrack> tracks;Common::Array<uint> streams;Common::Array<byte> volumes;
  if(!archive.readEntry(file,i,bytes,error) || !decodeMusicTracks(bytes,tracks,error) || !automaticRoomMusic(bytes,streams,volumes,error))return false;
  for(uint n=0;n<streams.size();++n)if(!music(tracks[streams[n]],volumes[n],error))return false;
  return true;
 }
 // An absent score table does not authorize borrowing a different room's song.
 error.clear();return true;
}
bool SoundSystem::verifyStorageMusic(Common::String &error) {
 MusicSlot *theme=nullptr,*wind=nullptr;
 for(auto &slot:_music)if(_mixer->isSoundHandleActive(slot.handle) && slot.target){
  if(slot.path.hasSuffix("\\sg31"))theme=&slot;
  if(slot.path.hasSuffix("\\sg65"))wind=&slot;
 }
 if(!theme || !wind || theme->target!=71 || wind->target!=71){error="Storage-room source theme/wind is not active at -11dB";return false;}
 update(100);g_system->delayMillis(120);
 if(!_mixer->getSoundElapsedTime(theme->handle)){error="Native mixer did not consume storage-room music";return false;}
 pause(true);const uint position=_mixer->getSoundElapsedTime(theme->handle);g_system->delayMillis(70);
 if(position!=_mixer->getSoundElapsedTime(theme->handle)){pause(false);error="Storage-room music advanced during pause";return false;}pause(false);
 debug("HD storage music: PASS: original sg31/sg65 streams, authored -11dB, native mixer consumption and pause/resume");return true;
}

bool SoundSystem::pianoMusicTrack(uint variant,MusicTrack &track,byte &volume,Common::String &error) {
	if(!_ready || (variant!=1 && variant!=2)){error="Unsupported piano music variant";return false;}
	Common::Array<byte> bytes;Common::Array<MusicTrack> tracks;
	if(!readEntry("nativePC/arc/room/st01/r10f.arc",Common::String::format("sound\\bgm\\chris\\bgm_C10f_%u",variant),0x167dbbff,bytes,error) || !decodeMusicTracks(bytes,tracks,error))return false;
	if(tracks.size()!=1 || !tracks[0].path.hasSuffix(variant==1 ? "\\sg11" : "\\sg2b") || !musicTrackVolume(bytes,0,volume)){error="Original piano practice music profile differs";return false;}
	track=tracks[0];return true;
}
bool SoundSystem::preparePianoMusic(uint variant,Common::String &error) {
	MusicTrack track;byte volume;if(!pianoMusicTrack(variant,track,volume,error))return false;
	Audio::SeekableAudioStream *stream=openMusic(track,error);if(!stream)return false;delete stream;return true;
}
bool SoundSystem::pianoMusic(uint variant,Common::String &error) {
	MusicTrack track;byte volume;
	if(!pianoMusicTrack(variant,track,volume,error) || !music(track,volume,error))return false;
	for(MusicSlot &slot:_music)if(slot.path!=track.path)slot.target=0;
	return true;
}
bool SoundSystem::verifyPianoRoomMusic(uint variant,Common::String &error){
 if(variant>2){error="Invalid piano room music stage";return false;}
 MusicTrack expected;byte volume=0;if(variant && !pianoMusicTrack(variant,expected,volume,error))return false;
 uint active=0;
 for(const auto &slot:_music)if(slot.target && _mixer->isSoundHandleActive(slot.handle)){
  ++active;if(!variant || slot.path!=expected.path || slot.target!=volume){error="Piano entry started an unrequested lesson/cinematic stream";return false;}
 }
 if(active!=(variant ? 1U:0U)){error="Piano entry music did not match its story stage";return false;}
 error.clear();return true;
}
bool SoundSystem::verifyPianoMusic(Common::String &error) {
	for(uint variant=1;variant<=2;++variant){
		MusicTrack track;byte volume;
		if(!pianoMusicTrack(variant,track,volume,error) || !preparePianoMusic(variant,error) || !pianoMusic(variant,error))return false;
		MusicSlot *voice=nullptr;for(MusicSlot &slot:_music)if(slot.path==track.path && _mixer->isSoundHandleActive(slot.handle))voice=&slot;
		if(!voice || voice->target!=volume || volume!=71){error="Original piano music is not active at its authored -11 dB gain";return false;}
		update(100);g_system->delayMillis(120);
		if(!_mixer->getSoundElapsedTime(voice->handle)){error="Native mixer did not consume the original piano stream";return false;}
		pause(true);const uint elapsed=_mixer->getSoundElapsedTime(voice->handle);g_system->delayMillis(70);
		if(_mixer->getSoundElapsedTime(voice->handle)!=elapsed){pause(false);error="Piano stream advanced during mixer pause";return false;}pause(false);
	}
	debug("HD piano music: PASS: original variants1/2, sg11 loop/sg2b one-shot metadata, source -11dB gain, native mixer consumption and pause/resume");return true;
}

bool SoundSystem::prepareAtticMusic(uint character,Common::String &error) {
	if(!_ready || character>1){error="Unsupported attic music owner";return false;}
	if(_atticMusicCharacter==character)return true;
	Common::Array<MusicTrack> tracks[2];Common::Array<RoomMusicRequest> requests[2];
	for(uint variant=0;variant<2;++variant){
		Common::Array<byte> bytes;
		const Common::String resource=Common::String::format("sound\\bgm\\%s\\bgm_%c210_%u",character ? "jill":"chris",character ? 'J':'C',variant);
		if(!readEntry("nativePC/arc/room/st02/r210.arc",resource,0x167dbbff,bytes,error) ||
			!decodeMusicTracks(bytes,tracks[variant],error) || !decodeRoomMusicRequests(bytes,requests[variant],error))return false;
		bool slot0=false;
		for(const auto &request:requests[variant])if(request.id==0 && request.activity==1){
			// Prepare the actual explicitly requested slot, including decoder/file
			// validation. Other authored requests are not implicit play commands.
			Audio::SeekableAudioStream *stream=openMusic(tracks[variant][request.stream],error);
			if(!stream)return false;delete stream;slot0=true;
		}
		if(!slot0){error="Original attic BGM slot0 is unavailable";return false;}
	}
	for(uint variant=0;variant<2;++variant){_atticMusicTracks[variant]=tracks[variant];_atticMusicRequests[variant]=requests[variant];}
	_atticMusicCharacter=character;error.clear();return true;
}

bool SoundSystem::enterAtticMusic(uint character,bool introSeen,bool defeated,Common::String &error) {
	if(!prepareAtticMusic(character,error))return false;
	//4b3c40 writes1 only on this branch. The current native room binding
	// starts from selector0; normal completed104 saves also retain that0.
	// This reconstructs valid native story states, not arbitrary retail
	// music-table contents from inconsistent flag fixtures.
	if(introSeen && !defeated)_atticMusicVariant=1;
	_atticBoundVariant=_atticMusicVariant;_atticMusicBound=true;
	for(const auto &request:_atticMusicRequests[_atticBoundVariant])if(request.id==0 && request.activity==1){
		const auto &track=_atticMusicTracks[_atticBoundVariant][request.stream];
		MusicSlot *old=nullptr;for(auto &voice:_music)if(voice.handle==_atticSourceVoice && voice.path==track.path && _mixer->isSoundHandleActive(voice.handle))old=&voice;
		const bool retain=(request.flags&15)!=0;
		if(retain && old){old->target=request.volume;old->fullVolume=request.volume;old->fadeMs=500;error.clear();return true;}
		//4e20c0 stops/rebinds a nonretained or changed source slot. Keep the
		// outgoing stream's bounded native fade independent of the new slot.
		if(old){old->target=0;old->fadeMs=old->volume>0 ? 2000.f*255.f/old->volume:2000;}
		_atticSourceVoice=Audio::SoundHandle();
		//4e3ec0 resumes only retained slots. C210_0 binds silently.
		if(retain)return music(track,request.volume,error,true,&_atticSourceVoice);
		error.clear();return true;
	}
	error="Attic room has no source BGM slot0";return false;
}

bool SoundSystem::atticEntryMusic(AtticEntryMusicOperation operation,uint character,Common::String &error) {
	if(character>1 || uint(operation)>uint(kAtticEntryMusic4e3960TwoSixteenOne)){error="Invalid attic entry BGM operation";return false;}
	// These are original character-gated wrappers, not two mixer slots.
	if((operation==kAtticEntryMusic4e3e80Zero && character!=0) ||
		(operation!=kAtticEntryMusic4e3e80Zero && character!=1)){error.clear();return true;}
	if(operation==kAtticEntryMusic4e3960TwoSixteenOne){_atticMusicVariant=1;error.clear();return true;}
	if(!_atticMusicBound || _atticMusicCharacter!=character){error="Attic explicit play has no bound source music owner";return false;}
	for(const auto &request:_atticMusicRequests[_atticBoundVariant])if(request.id==0 && request.activity==1){
		const MusicTrack &track=_atticMusicTracks[_atticBoundVariant][request.stream];
		// 4e3e10/4e2830 do not restart an already playing request. Native mixer
		// allocation is independent of the source request's slot number.
		if(_mixer->isSoundHandleActive(_atticSourceVoice)){error.clear();return true;}
		return music(track,request.volume,error,true,&_atticSourceVoice);
	}
	error="Attic source music request0 is absent";return false;
}

bool SoundSystem::atticDefeatMusic(uint character,Common::String &error) {
	if(!_atticMusicBound || _atticMusicCharacter!=character){error="Attic stop has no bound source music owner";return false;}
	for(const auto &request:_atticMusicRequests[_atticBoundVariant])if(request.id==0 && request.activity==1){
		for(auto &voice:_music)if(voice.handle==_atticSourceVoice && _mixer->isSoundHandleActive(voice.handle)){
			// 4e2190(0,0,3000,1) queues a timed STOP (76f300), not the gain
			// operation in its mode0 branch. Adapt the existing linear mixer
			// ramp's full-scale rate to three seconds from the current level.
			voice.target=0;voice.fadeMs=voice.volume>0 ? 3000.0f*255.0f/voice.volume : 3000;
		}
		// 3920/3960 only write the resource selector. They do not request
		// playback of variant0 or restart its unrelated streams.
		_atticMusicVariant=0;error.clear();return true;
	}
	error="Attic source music stop has no bound request0";return false;
}

bool SoundSystem::enterLibraryMusic(uint character,bool introSeen,bool defeated,Common::String &error) {
	if(!_ready || character>1 || _roomBank!="nativePC/arcPC/sound/se/eng/r2/r216.arc"){error="Library music has no current room owner";return false;}
	if(_libraryMusicCharacter!=character){
		Common::Array<MusicTrack> tracks[2];Common::Array<RoomMusicRequest> requests[2];
		for(uint variant=0;variant<2;++variant){Common::Array<byte> bytes;
			const auto resource=Common::String::format("sound\\bgm\\%s\\bgm_%c216_%u",character ? "jill":"chris",character ? 'J':'C',variant);
			if(!readEntry("nativePC/arc/room/st02/r216.arc",resource,0x167dbbff,bytes,error) || !decodeMusicTracks(bytes,tracks[variant],error) || !decodeRoomMusicRequests(bytes,requests[variant],error))return false;
			bool found=false;for(const auto &request:requests[variant])if(request.id==0 && request.activity==1){
				if((request.flags&15)!=variant || !tracks[variant][request.stream].path.hasSuffix("\\sg58")){error="Original library music binding differs";return false;}
				auto *stream=openMusic(tracks[variant][request.stream],error);if(!stream)return false;delete stream;found=true;
			}if(!found){error="Library has no original source music slot0";return false;}
		}
		for(uint variant=0;variant<2;++variant){_libraryMusicTracks[variant]=tracks[variant];_libraryMusicRequests[variant]=requests[variant];}
		_libraryMusicCharacter=character;
	}
	// Reconstruct the valid native save states:103 selected1 and102 reset0
	// after584. Arbitrary saved retail selector tables are not represented.
	_librarySelector5c83c=introSeen && !defeated ? 1:0;
	_libraryBoundVariant=_librarySelector5c83c;_libraryMusicBound=true;
	for(const auto &request:_libraryMusicRequests[_libraryBoundVariant])if(request.id==0 && request.activity==1){
		const auto &track=_libraryMusicTracks[_libraryBoundVariant][request.stream];MusicSlot *old=nullptr;
		for(auto &voice:_music)if(voice.handle==_librarySourceVoice && voice.path==track.path && _mixer->isSoundHandleActive(voice.handle))old=&voice;
		if((request.flags&15) && old){old->target=request.volume;old->fullVolume=request.volume;old->fadeMs=500;error.clear();return true;}
		if(old){old->target=0;old->fadeMs=old->volume>0 ? 2000.f*255.f/old->volume:2000;}
		_librarySourceVoice=Audio::SoundHandle();
		if(request.flags&15)return music(track,request.volume,error,true,&_librarySourceVoice);
		error.clear();return true;
	}error="Library source music slot0 is absent";return false;
}
bool SoundSystem::libraryMusicPlaySlot0(Common::String &error) {
	if(!_libraryMusicBound){error="Library music play has no bound source slot";return false;}
	if(_mixer->isSoundHandleActive(_librarySourceVoice)){error.clear();return true;}
	for(const auto &request:_libraryMusicRequests[_libraryBoundVariant])if(request.id==0 && request.activity==1)
		return music(_libraryMusicTracks[_libraryBoundVariant][request.stream],request.volume,error,true,&_librarySourceVoice);
	error="Library music play has no request0";return false;
}
bool SoundSystem::libraryMusicStopSlot0(uint milliseconds,Common::String &error) {
	if(!_libraryMusicBound || milliseconds!=3000){error="Unsupported library timed music stop";return false;}
	for(auto &voice:_music)if(voice.handle==_librarySourceVoice && _mixer->isSoundHandleActive(voice.handle)){
		voice.target=0;voice.fadeMs=voice.volume>0 ? milliseconds*255.f/voice.volume:milliseconds;
	}error.clear();return true;
}
bool SoundSystem::libraryMusicSelectorWrite(uint offset,uint value,Common::String &error) {
	if(!_libraryMusicBound || value>1 || (offset!=0x5c83c && offset!=0x5c7cc)){error="Invalid original library music selector write";return false;}
	// Preserve the original initializer's distinct raw5c7cc write. It does
	// not change this room's5c83c selector or rebind its currently playing slot.
	if(offset==0x5c83c)_librarySelector5c83c=value;else _libraryOtherSelector5c7cc=value;
	error.clear();return true;
}
bool SoundSystem::prepareLibraryAudio(Common::String &error) {
	if(!_ready || _roomBank!="nativePC/arcPC/sound/se/eng/r2/r216.arc"){error="Library sound has no current room owner";return false;}
	//4e1970 names bank2 Enemy SE Resource.26 maps to actual em0b.
	for(uint cue=37;cue<=41;++cue)if(!clip("nativePC/arcPC/sound/se/em/em0b.arc",cue,error))return false;
	for(uint cue:{0x62U,0x63U})if(!clip(_roomBank,cue,error))return false;
	error.clear();return true;
}
bool SoundSystem::libraryClimbCue(uint cue,const Math::Vector3d &position,const Math::Vector3d &listener) {
	if((cue!=0x62 && cue!=0x63) || _roomBank!="nativePC/arcPC/sound/se/eng/r2/r216.arc")return false;
	const float distance=(position-listener).length();if(!(distance>=0 && distance<1e18f))return false;
	const byte gain=distance>=1800 ? 0:byte(255*CLIP(1-distance/1800.f,0.f,1.f));
	if(!effect(_roomBank,cue,gain,&_libraryClimbVoice))return false;
	++_libraryClimbSounds;return true;
}
bool SoundSystem::libraryCeilingCue(uint cue,const Math::Vector3d &position,const Math::Vector3d &listener) {
	if(cue<37 || cue>41 || _roomBank!="nativePC/arcPC/sound/se/eng/r2/r216.arc")return false;
	const float distance=(position-listener).length();if(!(distance>=0 && distance<1e18f))return false;
	const byte gain=distance>=1800 ? 0:byte(255*CLIP(1-distance/1800.f,0.f,1.f));
	if(!effect("nativePC/arcPC/sound/se/em/em0b.arc",cue,gain,&_libraryCeilingVoice))return false;
	_libraryCeilingPosition=position;++_libraryCeilingSounds;return true;
}

bool SoundSystem::verifyLibraryAudio(Common::String &error) {
	for(uint character=0;character<2;++character){
		if(!enterRoom(2,0x16,error) || !enterLibraryMusic(character,false,false,error) || libraryMusicActive() || !prepareLibraryAudio(error))return false;
		if(!libraryMusicSelectorWrite(0x5c7cc,1,error) || _librarySelector5c83c || _libraryBoundVariant){error="Distinct original library selector write rebound the current room";return false;}
		if(!libraryMusicPlaySlot0(error))return false;
		MusicSlot *theme=nullptr;for(auto &voice:_music)if(voice.handle==_librarySourceVoice && _mixer->isSoundHandleActive(voice.handle))theme=&voice;
		if(!theme || theme->target!=71){error="Original SG58 did not reach the source slot0 owner";return false;}
		update(100);update(100);g_system->delayMillis(100);const auto retained=theme->handle;const uint elapsed=_mixer->getSoundElapsedTime(retained);
		if(!elapsed || !libraryMusicSelectorWrite(0x5c83c,1,error) || !libraryMusicPlaySlot0(error) || _libraryBoundVariant || _librarySourceVoice!=retained)return false;
		if(!enterRoom(2,0x16,error) || !enterLibraryMusic(character,true,false,error) || !libraryMusicActive() || _libraryBoundVariant!=1 || _librarySourceVoice!=retained || _mixer->getSoundElapsedTime(retained)<elapsed)return false;
		if(!libraryMusicStopSlot0(3000,error) || !libraryMusicSelectorWrite(0x5c83c,0,error))return false;
		pause(true);const float volume=theme->volume;const uint at=_mixer->getSoundElapsedTime(retained);update(100);g_system->delayMillis(60);
		if(volume!=theme->volume || at!=_mixer->getSoundElapsedTime(retained)){pause(false);error="Library timed stop advanced during focus pause";return false;}pause(false);
		for(uint i=0;i<29;++i)update(100);
		if(!libraryMusicActive() || theme->volume<=0 || theme->target){error="Library score stopped before its source three-second fade";return false;}
		update(100);update(100);
		if(libraryMusicActive() || !enterRoom(2,0x16,error) || !enterLibraryMusic(character,true,true,error) || libraryMusicActive())return false;
	}
	const Math::Vector3d bookFloor(-19,0,214);
	if(_feet.size()!=8 || _feet[6].cue!=86 || !setFootRegionEnabled(6,false,error) || footSurface(_feet,bookFloor)!=0 || !setFootRegionEnabled(6,true,error) || footSurface(_feet,bookFloor)!=86){error="Fallen books did not switch their actual FSP sound area";return false;}
	Audio::SoundHandle step;
	if(!effect(_roomBank,86,255,&step) || !libraryCeilingCue(37,Math::Vector3d(75,600,330),bookFloor) || !libraryClimbCue(0x62,Math::Vector3d(-220,200,-700),bookFloor))return false;
	g_system->delayMillis(100);
	if(!_mixer->getSoundElapsedTime(step) || !_mixer->getSoundElapsedTime(_libraryCeilingVoice) || !_mixer->getSoundElapsedTime(_libraryClimbVoice)){error="Library book-floor, climb or ceiling PCM was not consumed independently";return false;}
	pause(true);const uint ceiling=_mixer->getSoundElapsedTime(_libraryCeilingVoice),count=_libraryCeilingSounds;g_system->delayMillis(60);
	if(ceiling!=_mixer->getSoundElapsedTime(_libraryCeilingVoice) || libraryCeilingCue(38,Math::Vector3d(),bookFloor)){pause(false);error="Library ceiling sound advanced or started while paused";return false;}pause(false);
	if(libraryCeilingCue(36,Math::Vector3d(),bookFloor) || count!=_libraryCeilingSounds)return false;
	_mixer->stopHandle(step);stopYawnAudio();
	debug("HD library audio: PASS C/J SG58 metadata, silent fresh/dead arrivals, explicit slot0/retained living return, distinct raw selectors, paused three-second stop, actual FSP6 book-floor cue86, room climb and independent em0b ceiling PCM; spatial/fader curves remain native");return true;
}

bool SoundSystem::verifyAtticMusic(Common::String &error) {
	for(uint character=0;character<2;++character){
		if(!prepareAtticMusic(character,error))return false;
		for(uint variant=0;variant<2;++variant){
			const RoomMusicRequest *source=nullptr;
			for(const auto &request:_atticMusicRequests[variant])if(request.id==0)source=&request;
			if(!source || source->activity!=1 || source->volume!=71 || source->stream<0){error="Original attic source slot0 metadata differs";return false;}
			const auto &track=_atticMusicTracks[variant][source->stream];
			if(!track.path.hasSuffix("\\sg08") || track.channels!=6 || track.rate!=48000 ||
				track.frames!=2448000 || track.loopStart!=470899 || track.loopEnd!=2410841 || (source->flags&15)!=variant){error="Original attic sg08 metadata differs";return false;}
		}
	}
	if(!enterRoom(2,16,error) || !enterAtticMusic(0,false,false,error) || atticMusicActive()){error="Fresh attic arrival incorrectly auto-started its boss theme";return false;}
	if(!atticEntryMusic(kAtticEntryMusic4e3e80Zero,0,error))return false;
	MusicSlot *theme=nullptr;for(auto &voice:_music)if(voice.handle==_atticSourceVoice && _mixer->isSoundHandleActive(voice.handle))theme=&voice;
	if(!theme || theme->target!=71){error="Original attic theme did not reach the mixer";return false;}
	update(100);update(100);g_system->delayMillis(120);
	const uint position=_mixer->getSoundElapsedTime(theme->handle);
	if(!position){error="Attic theme has no native mixer consumption";return false;}
	if(!atticEntryMusic(kAtticEntryMusic4e3ea0Zero,0,error) || !atticEntryMusic(kAtticEntryMusic4e3960TwoSixteenOne,0,error) ||
		_atticMusicVariant || !atticEntryMusic(kAtticEntryMusic4e3e80Zero,0,error) || _mixer->getSoundElapsedTime(theme->handle)<position){error="Attic BGM character gates/repeated request changed the stream";return false;}
	const auto retained=theme->handle;
	if(!enterRoom(2,16,error) || !enterAtticMusic(0,true,false,error) || !atticMusicActive() || _atticMusicVariant!=1 ||
		_atticBoundVariant!=1 || _atticSourceVoice!=retained || theme->target!=71 || _mixer->getSoundElapsedTime(theme->handle)<position){error="Living attic return failed source retention/resume without a restart";return false;}
	if(!atticDefeatMusic(0,error))return false;
	pause(true);const float volume=theme->volume;const uint paused=_mixer->getSoundElapsedTime(theme->handle);
	update(100);g_system->delayMillis(70);
	if(volume!=theme->volume || paused!=_mixer->getSoundElapsedTime(theme->handle)){pause(false);error="Attic timed stop advanced during pause";return false;}pause(false);
	for(uint i=0;i<29;++i)update(100);
	if(!_mixer->isSoundHandleActive(theme->handle) || theme->volume<=0 || theme->target){error="Attic timed stop ended before three seconds";return false;}
	update(100);update(100);
	if(_mixer->isSoundHandleActive(theme->handle) || !theme->path.empty()){error="Attic timed stop did not retire its source stream";return false;}
	if(!enterRoom(2,16,error) || !enterAtticMusic(0,true,true,error) || atticMusicActive() || _atticMusicVariant){error="Defeated attic return restarted its boss theme";return false;}
	debug("HD attic music: PASS: source slot0 C/J metadata, silent fresh arrival, explicit sg08 play, character gates, living retention/resume, paused three-second stop and silent defeated return");return true;
}

void SoundSystem::update(uint elapsed) {
	if (_paused) return;
	for (uint i = 0; i < ARRAYSIZE(_music); ++i) {
		MusicSlot &voice = _music[i];
		const float amount = MIN<uint>(elapsed,100)*255.0f/voice.fadeMs;
		if (!_mixer->isSoundHandleActive(voice.handle)) continue;
		voice.volume = voice.volume < voice.target ? MIN<float>(voice.target,voice.volume+amount) : MAX<float>(voice.target,voice.volume-amount);
		_mixer->setChannelVolume(voice.handle,byte(voice.volume));
		// Crypt camera fades mute a continuing environmental stream. Keep its
		// position so walking back outside can restore it without a restart.
		const bool cryptLayer=_cryptRoom && (voice.path.hasSuffix("\\sg64") || voice.path.hasSuffix("\\sg6c"));
		if (!voice.target && voice.volume <= 0 && !cryptLayer) { _mixer->stopHandle(voice.handle); voice.path.clear(); }
	}
}
void SoundSystem::hallMusicSilence(bool fade){
 if(_roomBank!="nativePC/arcPC/sound/se/eng/r2/r204.arc")return;
 for(auto &voice:_music){voice.target=0;voice.fadeMs=fade ? 3000:500;if(!fade){voice.volume=0;_mixer->setChannelVolume(voice.handle,0);}}
}
bool SoundSystem::verifyHallwayAudio(Common::String &error){
 if(_roomBank!="nativePC/arcPC/sound/se/eng/r2/r204.arc"){error="Original hallway sound bank is not active";return false;}
 for(uint cue=32;cue<=36;++cue){
  const auto sample=clip(_roomBank,cue,error);if(!sample || !sample->volume)return false;
  uint peak=0;for(uint n=0;n<sample->pcm.size();n+=2)peak=MAX(peak,uint(ABS(int(int16(READ_LE_UINT16(sample->pcm.data()+n))))));
  if(peak<32 || !roomCue(cue)){error="Original hallway cue has no audible PCM";return false;}
  debug("HD hallway PCM: cue%u peak%u volume%u rate%u",cue,peak,sample->volume,sample->rate);
 }
 const auto handle=_effects[(_voice+ARRAYSIZE(_effects)-1)%ARRAYSIZE(_effects)];
 g_system->delayMillis(120);if(!_mixer->getSoundElapsedTime(handle)){error="Hallway cue did not reach the mixer";return false;}
 pause(true);const uint before=_mixer->getSoundElapsedTime(handle);g_system->delayMillis(60);
 if(_mixer->getSoundElapsedTime(handle)!=before){pause(false);error="Hallway cue advanced during focus pause";return false;}pause(false);
 return true;
}

bool SoundSystem::prepareOptionalFootstepCue(uint cue,Common::String &error){
 if(!bank(_roomBank,error))return false;
 for(const auto &source:_banks)if(source.path==_roomBank){
  const SoundWaveBinding *binding=nullptr;
  if(soundCueWaveBinding(source.cues,source.waveBindings,cue,binding)!=kSoundWaveBound){error.clear();return true;}
  // A real binding MUST decode. Never silently treat corruption as an omission.
  if(!clip(_roomBank,cue,error))return false;
  error.clear();return true;
 }
 error="Footstep bank was not retained after loading";return false;
}
bool SoundSystem::footstepCueBound(uint cue)const{
 for(const auto &source:_banks)if(source.path==_roomBank){const SoundWaveBinding *binding=nullptr;return soundCueWaveBinding(source.cues,source.waveBindings,cue,binding)==kSoundWaveBound;}
 return false;
}

bool SoundSystem::effect(const Common::String &path, uint cue, byte gain, Audio::SoundHandle *handle) {
	if (!_ready || _paused) return false;
	Common::String error; Common::SharedPtr<Clip> sample = clip(path,cue,error);
	if (!sample) { warning("HD audio: %s",error.c_str()); return false; }
	Audio::AudioStream *stream=makeEffectStream(sample->pcm,sample->rate,sample->stereo);
	if (!stream) return false;
	Audio::SoundHandle *voice = handle ? handle : &_effects[_voice];
	_mixer->stopHandle(*voice);
	_mixer->playStream(Audio::Mixer::kSFXSoundType,voice,stream,-1,uint(sample->volume)*gain/255);
	if (!handle) _voice = (_voice+1)%ARRAYSIZE(_effects);
	++_effectsPlayed; return true;
}

bool SoundSystem::customZombieVoice(uint variation, float distance) {
	if (!_customZombieVoiceEnabled || _paused || !(distance >= 0 && distance < 100000) || customZombieVoiceActive()) return false;
	const byte gain = byte(210*CLIP(1-distance/1000.0f,0.2f,1.0f));
	if (!effect(kZombie,kZombieVoices[variation%ARRAYSIZE(kZombieVoices)],gain,&_customZombieVoice)) return false;
	++_customZombieVoicesPlayed; return true;
}

void SoundSystem::stopCustomZombieVoice() { _mixer->stopHandle(_customZombieVoice); }
bool SoundSystem::thunderCue(uint cue){
	if(cue<0x30 || cue>0x32 || !_roomThunder || !effect(_roomBank,cue,255,&_thunderVoices[cue==0x31 ? 1 : 0]))return false;
	debug("HD thunder: %s cue%02x, effects volume%d",_roomBank.c_str(),cue,_mixer->getVolumeForSoundType(Audio::Mixer::kSFXSoundType));
	++_thunderSoundsPlayed;return true;
}
bool SoundSystem::prepareCrowAudio(Common::String &error){
 const Common::String bank="nativePC/arcPC/sound/se/em/em01.arc";
 for(uint cue=0x1d;cue<=0x20;++cue){const auto sample=clip(bank,cue,error);if(!sample)return false;uint peak=0;for(uint i=0;i+1<sample->pcm.size();i+=2)peak=MAX<uint>(peak,abs(int(READ_LE_INT16(sample->pcm.data()+i))));if(peak<100 || !sample->volume){error="Original crow sample is silent";return false;}}
 return true;
}
bool SoundSystem::crowCue(uint cue,float distance){
 if(cue<0x1d || cue>0x20 || !(distance>=0 && distance<1800) || _mixer->isSoundHandleActive(_crowVoice))return false;
 const byte gain=byte(255*CLIP(1-distance/1800.f,.15f,1.f));
 if(!effect("nativePC/arcPC/sound/se/em/em01.arc",cue,gain,&_crowVoice))return false;++_crowSoundsPlayed;return true;
}
bool SoundSystem::verifyCrowAudio(Common::String &error){
 if(!prepareCrowAudio(error) || !crowCue(0x1d,100)){error="Original crow voice could not start";return false;}
 g_system->delayMillis(100);if(!_mixer->getSoundElapsedTime(_crowVoice)){error="Native mixer did not consume crow PCM";return false;}
 if(crowCue(0x1e,100)){error="Crow calls overlapped their shared channel";return false;}
 pause(true);const uint position=_mixer->getSoundElapsedTime(_crowVoice);g_system->delayMillis(60);
 if(position!=_mixer->getSoundElapsedTime(_crowVoice)){pause(false);error="Crow voice advanced while paused";return false;}pause(false);_mixer->stopHandle(_crowVoice);return true;
}
bool SoundSystem::prepareEnemyFootsteps(bool crimson,Common::String &error){
 for(uint cue:{0U,1U}){const auto sample=clip(kZombie,cue+(crimson ? 0x80 : 0),error);if(!sample || !sample->volume)return false;}
 return true;
}
namespace {
const uint kBeeCues[]={8,18,19,28,29,30,31,32,34,35};
bool beeSoundBound(uint cue){for(uint bound:kBeeCues)if(cue==bound)return true;return false;}
}
bool SoundSystem::prepareBeeAudio(Common::String &error){
 // Original family12 -> bank3, whose primary family is12: no +0x40 offset.
 for(uint cue:kBeeCues){const auto sample=clip("nativePC/arcPC/sound/se/em/em03.arc",cue,error);if(!sample)return false;}
 return true;
}
bool SoundSystem::beeCue(uint cue,float distance){
 if(!beeSoundBound(cue) || !(distance>=0 && distance<1800) || !_ready || _paused)return false;
 // Native shared effect routing retains four owned voices for room cleanup.
 // This distance adapter is shared with other enemies; original spatial
 // mixer/voice allocation remains a separate fidelity boundary.
 const byte gain=byte(255*CLIP(1-distance/1800.f,.15f,1.f));
 if(!effect("nativePC/arcPC/sound/se/em/em03.arc",cue,gain,&_beeVoices[_beeVoice%4]))return false;
 ++_beeVoice;++_beeSoundsPlayed;++_beeCueCounts[cue];return true;
}
void SoundSystem::stopBeeAudio(){for(auto &voice:_beeVoices)_mixer->stopHandle(voice);}
bool SoundSystem::verifyBeeAudio(Common::String &error){
 if(!prepareBeeAudio(error))return false;
 uint audible=0;for(uint cue:kBeeCues){const auto sample=clip("nativePC/arcPC/sound/se/em/em03.arc",cue,error);if(!sample)return false;uint peak=0;
  for(uint i=0;i+1<sample->pcm.size();i+=2)peak=MAX<uint>(peak,abs(int(READ_LE_INT16(sample->pcm.data()+i))));audible+=peak>=100 && sample->volume;
 }
 if(audible!=ARRAYSIZE(kBeeCues)){error="Original bee cue corpus contains a silent recording";return false;}
 const uint voice=_beeVoice%4;if(!beeCue(28,100))return false;g_system->delayMillis(100);
 if(!_mixer->getSoundElapsedTime(_beeVoices[voice])){error="Native mixer did not consume original bee PCM";return false;}
 pause(true);const uint position=_mixer->getSoundElapsedTime(_beeVoices[voice]),count=_beeSoundsPlayed;g_system->delayMillis(60);
 if(position!=_mixer->getSoundElapsedTime(_beeVoices[voice]) || beeCue(29,100)){pause(false);error="Bee audio advanced or started while paused";return false;}pause(false);
 if(beeCue(0,100) || beeCue(28,-1) || _beeSoundsPlayed!=count){error="Unbound bee audio request was accepted";return false;}
 if(!enterRoom(2,10,error))return false;for(auto &v:_beeVoices)if(_mixer->isSoundHandleActive(v))return false;
 if(!beeCue(32,100) || !enterCustomRoom(false,error))return false;for(auto &v:_beeVoices)if(_mixer->isSoundHandleActive(v))return false;
 if(!enterRoom(2,10,error))return false;
 debug("HD bee audio: PASS family12/em03 original ten audible recordings, native PCM, pause/refusal and room cleanup; native voice/distance adapter, original spatial mixing remains separate");return true;
}
bool SoundSystem::prepareYawnAudio(Common::String &error){
 // Original4e2e70 maps family26 through c2f17c[26]=0b. The bank's
 // primary-family entry c2f1b0[0b]=26 means no secondary +0x40 offset.
 for(uint cue:{18U,19U,32U,33U,36U,37U,38U,39U,40U,41U,42U,46U,47U,49U,51U}){
  const auto sample=clip("nativePC/arcPC/sound/se/em/em0b.arc",cue,error);
  if(!sample || !sample->volume)return false;
 }
 return true;
}
bool SoundSystem::prepareYawnMotionAudio(const Common::Array<uint> &cues,Common::String &error){
 const Common::String path="nativePC/arcPC/sound/se/em/em0b.arc";
 if(!_ready || !bank(path,error))return false;
 for(uint cue:cues){
  if(cue>=64){error="Invalid original Yawn sequence cue";return false;}
  const SoundCue *request=nullptr;
  for(const auto &source:_banks)if(source.path==path)for(const auto &entry:source.cues)if(entry.id==(0x7f400000U|cue))request=&entry;
  if(!request){error=Common::String::format("Original Yawn sequence cue%u has no bank request",cue);return false;}
  // This concrete em0b bank has22 real, unity-gain wave requests. An
  // unexpected empty request is not a supported silent owner substitute.
  if(request->wave==65535){error="Original Yawn sequence request has no recording";return false;}
  if(!clip(path,cue,error))return false;
  _yawnMotionPrepared[cue]=1;
 }
 error.clear();return true;
}
bool SoundSystem::yawnMotionCue(uint cue,float distance){
 if(!_ready || _paused || cue>=64 || !_yawnMotionPrepared[cue] || !(distance>=0 && distance<1e18f))return false;
 // Spatial mixing remains a native approximation. A distant, valid source
 // request may be inaudible; distance does not invalidate its animation.
 const byte gain=distance>=1800 ? 0:byte(255*CLIP(1-distance/1800.f,0.f,1.f));
 if(!effect("nativePC/arcPC/sound/se/em/em0b.arc",cue,gain,&_yawnMotionVoices[_yawnMotionVoice++%3]))return false;
 ++_yawnSoundsPlayed;return true;
}
bool SoundSystem::yawnCue(uint cue,float distance){
 if(!((cue>=37 && cue<=42) || cue==51 || cue==32 || cue==33 || cue==36 || cue==49 || cue==18 || cue==19 || cue==46 || cue==47) || !(distance>=0 && distance<1e18f))return false;
 const byte gain=distance>=1800 ? 0:byte(255*CLIP(1-distance/1800.f,.15f,1.f));
 auto *voice=(cue==51 || cue==46 || cue==47 || cue==36) ? &_yawnHeadVoice:(cue>=37 && cue<=42) ? &_yawnMovementVoice:&_yawnCombatVoice;
 if(!effect("nativePC/arcPC/sound/se/em/em0b.arc",cue,gain,voice))return false;
 ++_yawnSoundsPlayed;return true;
}
void SoundSystem::stopYawnAudio(){_mixer->stopHandle(_yawnHeadVoice);_mixer->stopHandle(_yawnMovementVoice);_mixer->stopHandle(_yawnCombatVoice);_mixer->stopHandle(_libraryCeilingVoice);_mixer->stopHandle(_libraryClimbVoice);for(auto &voice:_yawnMotionVoices)_mixer->stopHandle(voice);}
bool SoundSystem::verifyYawnAudio(Common::String &error){
 if(!prepareYawnAudio(error))return false;
 for(uint cue:{18U,19U,32U,33U,36U,37U,38U,39U,40U,41U,42U,46U,47U,49U,51U}){
  const auto sample=clip("nativePC/arcPC/sound/se/em/em0b.arc",cue,error);uint peak=0;
  if(!sample)return false;for(uint i=0;i+1<sample->pcm.size();i+=2)peak=MAX<uint>(peak,abs(int(READ_LE_INT16(sample->pcm.data()+i))));
  if(peak<100){error="Original Yawn recording is silent";return false;}
 }
 if(!yawnCue(37,100) || !yawnCue(36,100) || !yawnCue(49,100))return false;
 g_system->delayMillis(100);
 if(!_mixer->getSoundElapsedTime(_yawnMovementVoice) || !_mixer->getSoundElapsedTime(_yawnHeadVoice) || !_mixer->getSoundElapsedTime(_yawnCombatVoice)){error="Original Yawn movement/head/combat PCM did not advance independently";return false;}
 pause(true);const uint move=_mixer->getSoundElapsedTime(_yawnMovementVoice),head=_mixer->getSoundElapsedTime(_yawnHeadVoice),combat=_mixer->getSoundElapsedTime(_yawnCombatVoice),count=_yawnSoundsPlayed;
 g_system->delayMillis(60);
 if(move!=_mixer->getSoundElapsedTime(_yawnMovementVoice) || head!=_mixer->getSoundElapsedTime(_yawnHeadVoice) || combat!=_mixer->getSoundElapsedTime(_yawnCombatVoice) || yawnCue(38,100)){pause(false);error="Yawn audio advanced or started while paused";return false;}pause(false);
 if(yawnCue(0,100) || yawnCue(51,-1) || _yawnSoundsPlayed!=count){error="Unbound Yawn audio request was accepted";return false;}
 if(!yawnCue(37,100000) || _yawnSoundsPlayed!=count+1){error="Distant original Yawn request incorrectly blocked its source owner";return false;}
 if(!enterRoom(2,16,error) || _mixer->isSoundHandleActive(_yawnMovementVoice) || _mixer->isSoundHandleActive(_yawnHeadVoice) || _mixer->isSoundHandleActive(_yawnCombatVoice))return false;
 if(!yawnCue(37,100) || !yawnCue(51,100) || !yawnCue(33,100) || !enterCustomRoom(false,error) || _mixer->isSoundHandleActive(_yawnMovementVoice) || _mixer->isSoundHandleActive(_yawnHeadVoice) || _mixer->isSoundHandleActive(_yawnCombatVoice))return false;
 if(!enterRoom(2,16,error))return false;
 debug("HD Yawn audio: PASS original family26/em0b mapping; fifteen non-silent recordings including damage cues18/19/46/47 contact cue36 and frame cue49, independent head/movement/combat PCM, pause, invalid-request and room-lifetime checks; source spatial mixing remains separate");return true;
}
bool SoundSystem::enemyFootstepCue(uint actor,uint cue,float distance){
 if(actor>=ARRAYSIZE(_enemyFootVoices) || (cue!=0 && cue!=1 && cue!=0x80 && cue!=0x81) || !(distance>=0 && distance<1800) || _paused)return false;
 const byte gain=byte(255*CLIP(1-distance/1800.f,.15f,1.f));
 if(!effect(kZombie,cue,gain,&_enemyFootVoices[actor]))return false;++_enemyStepsPlayed;return true;
}
bool SoundSystem::verifyEnemyFootsteps(Common::String &error){
 if(!prepareEnemyFootsteps(false,error) || !prepareEnemyFootsteps(true,error) || !enemyFootstepCue(0,0,100) || !zombieCue(0,0x2c,100,true))return false;
 g_system->delayMillis(100);
 if(!_mixer->getSoundElapsedTime(_enemyFootVoices[0]) || !_mixer->isSoundHandleActive(_enemyVoices[0])){error="Zombie step PCM was absent or interrupted its groan";return false;}
 pause(true);const uint at=_mixer->getSoundElapsedTime(_enemyFootVoices[0]);g_system->delayMillis(60);
 if(at!=_mixer->getSoundElapsedTime(_enemyFootVoices[0]) || enemyFootstepCue(0,1,100)){pause(false);error="Paused zombie footstep advanced";return false;}pause(false);
 _mixer->stopHandle(_enemyFootVoices[0]);_mixer->stopHandle(_enemyVoices[0]);return true;
}
bool SoundSystem::knifeSwingCue(){
 if(!effect("nativePC/arcPC/sound/se/wep/wep01.arc",0))return false;
 ++_knifeSwingsPlayed;return true;
}
bool SoundSystem::prepareCombatAudio(bool crimson,Common::String &error){
 for(uint cue:{0x23U,0x24U,0x25U,0x29U})if(!clip(kZombie,cue+(crimson ? 0x80 : 0),error))return false;
 // The ordinary bank has no2a/2f request. Keep those unbound; only the
 // source Crimson profile supplies the swipe/contact cues aa/af.
 if(crimson)for(uint cue:{0xaaU,0xafU})if(!clip(kZombie,cue,error))return false;
 return true;
}
bool SoundSystem::playerCombatCue(uint cue){
 if(cue>3 || !effect(_playerCore,cue,255,&_playerCombatVoice))return false;
 ++_playerCombatSoundsPlayed;return true;
}
bool SoundSystem::zombieAttackCue(uint actor,uint cue,float distance){
 if(actor>=ARRAYSIZE(_enemyAttackVoices) || (cue!=0x29 && cue!=0xa9 && cue!=0xaa && cue!=0xaf) || !(distance>=0 && distance<1800))return false;
 const byte gain=byte(255*CLIP(1-distance/1800.f,.15f,1.f));
 if(!effect(kZombie,cue,gain,&_enemyAttackVoices[actor]))return false;
 ++_zombieAttackSoundsPlayed;return true;
}
bool SoundSystem::verifyCombatAudio(Common::String &error){
 for(uint cue=0;cue<4;++cue){const auto sample=clip(kCore,cue,error);if(!sample || !sample->volume)return false;
  uint peak=0;for(uint i=0;i+1<sample->pcm.size();i+=2)peak=MAX<uint>(peak,abs(int(READ_LE_INT16(sample->pcm.data()+i))));
  if(peak<100){error="Original Chris combat recording is silent";return false;}}
 if(!prepareCombatAudio(false,error) || !prepareCombatAudio(true,error) || !playerCombatCue(0) || !zombieCue(0,0x23,100,true) || !zombieAttackCue(0,0x29,100))return false;
 g_system->delayMillis(100);
 if(!_mixer->getSoundElapsedTime(_playerCombatVoice) || !_mixer->getSoundElapsedTime(_enemyVoices[0]) || !_mixer->getSoundElapsedTime(_enemyAttackVoices[0])){error="Combat PCM channels did not advance independently";return false;}
 pause(true);const uint at=_mixer->getSoundElapsedTime(_playerCombatVoice),impact=_mixer->getSoundElapsedTime(_enemyAttackVoices[0]);
 const uint voices=_playerCombatSoundsPlayed,attacks=_zombieAttackSoundsPlayed;g_system->delayMillis(60);
 if(at!=_mixer->getSoundElapsedTime(_playerCombatVoice) || impact!=_mixer->getSoundElapsedTime(_enemyAttackVoices[0]) || playerCombatCue(1) || zombieAttackCue(0,0xaa,100)){pause(false);error="Paused combat audio advanced or started";return false;}pause(false);
 if(playerCombatCue(99) || zombieAttackCue(0,0x2a,100) || zombieAttackCue(0,0x2f,100) || zombieAttackCue(8,0x29,100) || voices!=_playerCombatSoundsPlayed || attacks!=_zombieAttackSoundsPlayed){error="Combat audio accepted an invalid or unbound request";return false;}
 for(uint cue:{1U,2U,3U})if(!playerCombatCue(cue))return false;
 if(!zombieAttackCue(0,0xaa,100) || !zombieAttackCue(0,0xaf,100))return false;
 if(!playerCombatCue(0) || !zombieAttackCue(0,0x29,100) || !enterRoom(1,6,error))return false;
 if(_mixer->isSoundHandleActive(_playerCombatVoice) || _mixer->isSoundHandleActive(_enemyAttackVoices[0])){error="Combat sound leaked across a room load";return false;}
 if(!playerCombatCue(0) || !zombieAttackCue(0,0x29,100) || !enterCustomRoom(false,error))return false;
 if(_mixer->isSoundHandleActive(_playerCombatVoice) || _mixer->isSoundHandleActive(_enemyAttackVoices[0])){error="Combat sound leaked into a custom room";return false;}
 for(auto &voice:_enemyVoices)_mixer->stopHandle(voice);
 debug("HD combat audio: PASS: four original Chris PCM cues; independent pain/bite/impact mixer playback, authored gain, pause and invalid/unbound request conservation");return true;
}
bool SoundSystem::zombieCue(uint actor,uint cue,float distance,bool interrupt){
	if(actor>=ARRAYSIZE(_enemyVoices) || !(distance>=0 && distance<1800) || (!interrupt && _mixer->isSoundHandleActive(_enemyVoices[actor])))return false;
	const byte gain=byte(255*CLIP(1-distance/1800.f,.15f,1.f));
	if(!effect(kZombie,cue,gain,&_enemyVoices[actor]))return false;++_ambientVoicesPlayed;return true;
}
bool SoundSystem::verifyRoomAmbienceAudio(Common::String &error){
	for(uint cue=0x30;cue<=0x32;++cue){
		const auto sample=clip(_roomBank,cue,error);if(!sample)return false;
		uint peak=0;for(uint i=0;i+1<sample->pcm.size();i+=2)peak=MAX<uint>(peak,abs(int(READ_LE_INT16(sample->pcm.data()+i))));
		if(peak<1000 || !sample->volume){error="Original thunder sample is silent or has zero authored gain";return false;}
		debug("HD thunder PCM: %s cue%02x peak%u gain%u",_roomBank.c_str(),cue,peak,sample->volume);
	}
	if(!thunderCue(0x30) || !zombieCue(0,0x2c,100,true)){error="Original thunder/zombie audio could not start";return false;}
	g_system->delayMillis(120);
	if(!_mixer->getSoundElapsedTime(_thunderVoices[0]) || !_mixer->getSoundElapsedTime(_enemyVoices[0])){error="Native mixer did not consume ambience samples";return false;}
	if(zombieCue(0,0x2c,100)){error="Idle zombie voice overlapped its current groan";return false;}
	pause(true);const uint thunder=_mixer->getSoundElapsedTime(_thunderVoices[0]),zombie=_mixer->getSoundElapsedTime(_enemyVoices[0]);g_system->delayMillis(60);
	if(thunder!=_mixer->getSoundElapsedTime(_thunderVoices[0]) || zombie!=_mixer->getSoundElapsedTime(_enemyVoices[0])){pause(false);error="Ambience advanced while paused";return false;}pause(false);
	if(!zombieCue(0,0x13,100,true) || !zombieCue(0,0x12,100,true) || !zombieCue(1,0xac,100,true) || !zombieCue(1,0x92,100,true)){error="Original normal/Crimson zombie voices are absent";return false;}
	for(auto &voice:_thunderVoices)_mixer->stopHandle(voice);for(auto &voice:_enemyVoices)_mixer->stopHandle(voice);for(auto &voice:_enemyFootVoices)_mixer->stopHandle(voice);
	return true;
}

bool SoundSystem::setFootRegionEnabled(uint index,bool enabled,Common::String &error) {
	//4d5100 indexes the FSP owner list, also queried by4d4f40 from the
	// player-footstep routine4e105e. It does not toggle an SBC group.
	if(!_ready || _roomBank.empty() || index>=_feet.size()){error="Footstep area has no current room owner";return false;}
	_feet[index].enabled=enabled;error.clear();return true;
}

void SoundSystem::footsteps(uint motion, float previous, float next, uint count, bool wrapped, const Math::Vector3d &position, uint weapon) {
	const auto &markers=motion>=0x200 ? _weaponMarkers[weapon==11 ? 3:weapon==6 ? 2 : weapon==3 ? 1 : 0] : _markers;
	const uint slot=motion>=0x200 ? motion-0x200 : motion;
	if (!_ready || _paused || slot >= markers.size() || _roomBank.empty()) return;
	const int surface = footSurface(_feet,position); if (surface < 0) return;
	for (uint i = 0; i < markers[slot].size(); ++i) {
		const StepMarker &marker = markers[slot][i];
		if (marker.frame >= count) continue;
		const bool crossed = wrapped ? (marker.frame > previous || marker.frame <= next) : (marker.frame > previous && marker.frame <= next);
		if(crossed){const uint cue=surface+(_variation++%4);if(footstepCueBound(cue) && effect(_roomBank,cue,170))++_stepsPlayed;}
	}
}
void SoundSystem::door(uint stage, uint room, uint nextStage, uint nextRoom) {
	for (uint i = 0; i < _doors.size(); ++i) {
		const DoorSound &door = _doors[i];
		if (door.stage == stage && door.room == room && door.destinationStage == nextStage && door.destinationRoom == nextRoom) {
			effect(kCore,door.cue,220); return;
		}
	}
}
bool SoundSystem::prepareDoorAudio(const RetailDoorTransition &door,Common::String &error){
	if(!_ready){error="Door audio mixer is not initialized";return false;}
	_mixer->stopHandle(_crowVoice);
	stopDoorAudio();if(!bank(kCore,error))return false;Common::Array<uint> cues;
	if(door.kind==3){cues.push_back(door.cue);cues.push_back(door.cue+1);if(door.flags==3)cues.push_back(0x4f);}
	else if(door.stage==3 && door.room==5 && door.destinationStage==5 && door.destinationRoom==0){cues.push_back(0xfa);cues.push_back(0xe3);cues.push_back(0xe2);}
	else {cues.push_back(door.cue+1);if(door.soundFrame!=0xffff)cues.push_back(door.cue);}
	for(uint cue:cues){
		// Some original lift rows name cues absent from the core bank. An
		// unbound request is silent; it must not prevent the room transfer.
		if(!doorCueBound(cue))continue;
		if(!clip(kCore,cue,error))return false;
	}
	error.clear();return true;
}
bool SoundSystem::doorCueBound(uint cue) const {
	for(const auto &source:_banks)if(source.path==kCore)for(const auto &request:source.cues)if(request.id==(0x7f400000U|cue))return request.wave!=65535;
	return false;
}
bool SoundSystem::doorCue(uint cue){
	if(!_ready || _paused)return false;
	if(!doorCueBound(cue))return true;
	if(!effect(kCore,cue,220,&_doorVoices[_doorVoice]))return false;
	_doorVoice=(_doorVoice+1)%ARRAYSIZE(_doorVoices);++_doorCuesPlayed;return true;
}
void SoundSystem::stopDoorAudio(){for(auto &voice:_doorVoices)_mixer->stopHandle(voice);}
bool SoundSystem::doorAudioActive() const {for(const auto &voice:_doorVoices)if(_mixer->isSoundHandleActive(voice))return true;return false;}
bool SoundSystem::verifyEffectCache(Common::String &error) {
	// Real decoded effects, rather than fake byte counts, reproduce a long
	// exploration session. Retain a playing/rewindable stream across eviction.
	_clips.clear();const uint before=_clipEvictions;
	auto first=clip(kCore,112,error);if(!first)return false;
	const uint length=MIN<uint>(first->pcm.size()/2,4096);
	Common::Array<int16> expected;expected.resize(length);
	for(uint i=0;i<length;++i)expected[i]=READ_LE_INT16(first->pcm.data()+i*2);
	Common::ScopedPtr<Audio::SeekableAudioStream> retained(makeEffectStream(first->pcm,first->rate,first->stereo));
	if(!retained)return false;first.reset();
	uint64 decoded=0;uint loaded=0;
	const auto warm=[&](const Common::String &path)->bool {
		if(!bank(path,error))return false;Common::Array<SoundCue> requests;Common::Array<SoundWaveBinding> bindings;
		for(const auto &source:_banks)if(source.path==path){requests=source.cues;bindings=source.waveBindings;}
		for(const auto &request:requests){
			if(request.wave==65535)continue;
			const uint cue=request.id&0x3fffff;
			const SoundWaveBinding *binding=nullptr;
			if(soundCueWaveBinding(requests,bindings,cue,binding)!=kSoundWaveBound)continue;
			// Keep the piano entry pair cold until after cache pressure.
			if(path==kCore && (cue==174 || cue==175 || cue==112))continue;
			const auto sample=clip(path,cue,error);if(!sample)return false;
			decoded+=sample->pcm.size();++loaded;
			uint64 resident=0;for(const auto &cached:_clips)resident+=cached->pcm.size();
			if(resident>32*1024*1024){error="PCM effect cache exceeded its memory bound";return false;}
			if(decoded>64*1024*1024)return true;
		}return true;
	};
	if(!warm(kCore))return false;
	for(uint stage=1;stage<=5 && decoded<=64*1024*1024;++stage)for(uint room=0;room<32 && decoded<=64*1024*1024;++room){
		const Common::String path=Common::String::format("nativePC/arcPC/sound/se/eng/r%u/r%u%02x.arc",stage,stage,room);
		if(Common::FSNode(_game.join(path)).exists() && !warm(path))return false;
	}
	if(decoded<=32*1024*1024 || _clipEvictions==before){error="Original PCM pressure fixture did not cross the old cache limit";return false;}
	for(const auto &cached:_clips)if(cached->key==Common::String(kCore)+":112"){error="Oldest effect was not evicted under pressure";return false;}
	Common::Array<int16> actual;actual.resize(length);
	if(!retained->rewind() || retained->readBuffer(actual.data(),length)!=int(length) || memcmp(actual.data(),expected.data(),length*2)){
		error="Active effect bytes changed after cache eviction";return false;
	}
	const auto reloaded=clip(kCore,112,error);if(!reloaded)return false;
	for(uint i=0;i<length;++i)if(READ_LE_INT16(reloaded->pcm.data()+i*2)!=expected[i]){error="Evicted original sound did not decode identically";return false;}
	// Repeated hits remain most recent without accumulating duplicate entries.
	const uint count=_clips.size();if(!clip(kCore,112,error) || _clips.size()!=count || _clips.back()->key!=reloaded->key){error="PCM cache hit did not refresh its recency";return false;}
	debug("HD effect cache: PASS: %u original effects/%llu decoded bytes, %u evictions; resident<=32MiB, retained stream unchanged, evicted cue reload and cache hits",loaded,(unsigned long long)decoded,_clipEvictions-before);
	error.clear();return true;
}
bool SoundSystem::verifyDoorAudio(Common::String &error){
	RetailDoorTransition door;door.cue=114;door.soundFrame=177;door.kind=2;
	if(!prepareDoorAudio(door,error) || !doorCue(115))return false;
	g_system->delayMillis(120);const auto &voice=_doorVoices[(_doorVoice+1)%2];
	if(!_mixer->getSoundElapsedTime(voice)){error="Door mixer did not consume the original opening sample";return false;}
	pause(true);const uint before=_mixer->getSoundElapsedTime(voice);g_system->delayMillis(80);
	if(before!=_mixer->getSoundElapsedTime(voice)){pause(false);error="Door sound advanced during focus pause";return false;}pause(false);
	stopDoorAudio();if(doorAudioActive()){error="Skipped door sound is still active";return false;}
	const uint played=_doorCuesPlayed;door.cue=184;door.kind=4;
	if(!prepareDoorAudio(door,error) || !doorCue(185) || doorAudioActive() || _doorCuesPlayed!=played){error="Unbound original lift cue blocked or invented audio";return false;}
	return true;
}
void SoundSystem::transitionMusic(bool paused) {
	const bool wasPaused=_paused || _transitionMusicPaused;
	_transitionMusicPaused=paused;
	// Mixer pause calls are reference counted. Only publish changes to the
	// combined state, so a focus pause inside a cinematic cannot add a debt.
	const bool nowPaused=_paused || _transitionMusicPaused;
	if (wasPaused!=nowPaused)
		for (uint i=0;i<ARRAYSIZE(_music);++i) _mixer->pauseHandle(_music[i].handle,nowPaused);
}
bool SoundSystem::handgunCue(uint cue) {
	return firearmCue(3,cue);
}
bool SoundSystem::firearmCue(uint item,uint cue) {
	return firearmItem(item) && (cue<3 || (item==6 && (cue==3 || cue==8))) && effect(item==11 ? "nativePC/arcPC/sound/se/wep/wep03.arc":item==6 ? "nativePC/arcPC/sound/se/wep/wep04.arc" : "nativePC/arcPC/sound/se/wep/wep02.arc",cue,255);
}
bool SoundSystem::verifyFirearmAudio(Common::String &error,uint item) {
	if(item!=6 && item!=11)return false;
	const Common::String path=item==11 ? "nativePC/arcPC/sound/se/wep/wep03.arc":"nativePC/arcPC/sound/se/wep/wep04.arc";
	for(uint cue:{0U,1U,2U,8U}){
		if(item==11 && cue==8)continue;const auto sample=clip(path,cue,error);if(!sample)return false;
		uint peak=0;for(uint i=0;i+1<sample->pcm.size();i+=2)peak=MAX<uint>(peak,abs(int(READ_LE_INT16(sample->pcm.data()+i))));
		if(!peak || !sample->volume){error="Original firearm effect is silent";return false;}
		debug("HD firearm PCM: item%u cue%u bytes%u peak%u gain%u",item,cue,sample->pcm.size(),peak,sample->volume);
	}
	if(!firearmCue(item,0)){error="Firearm discharge could not enter mixer";return false;}
	Audio::SoundHandle *voice=&_effects[(_voice+ARRAYSIZE(_effects)-1)%ARRAYSIZE(_effects)];g_system->delayMillis(60);
	if(!_mixer->getSoundElapsedTime(*voice)){error="Native mixer did not consume firearm samples";return false;}
	pause(true);const uint before=_mixer->getSoundElapsedTime(*voice);g_system->delayMillis(60);
	const bool stopped=_mixer->getSoundElapsedTime(*voice)==before && !firearmCue(item,1);pause(false);
	if(!stopped || !firearmCue(item,1) || !firearmCue(item,2) || firearmCue(2,0)){error="Firearm audio pause/cue gating failed";return false;}
	return true;
}
bool SoundSystem::lighterCue() {
	// Room6212d9 uses bank0/cue40. Ordinary room setup4e8d18 binds
	// core01 to bank0 through4e2db0; this is not the menu core00 bank.
	return _ready && !_paused && effect(kCore,0x28,255);
}
bool SoundSystem::corpseBurnCue() {
 //5f0620: bank0, common cue41 at burn timer90.
 return _ready && !_paused && effect(kCore,0x29,255);
}
bool SoundSystem::verifyCorpseBurnAudio(Common::String &error) {
 for(uint cue:{0x28U,0x29U}){
  const auto sample=clip(kCore,cue,error);if(!sample)return false;
  uint peak=0;for(uint i=0;i+1<sample->pcm.size();i+=2)peak=MAX<uint>(peak,abs(int(READ_LE_INT16(sample->pcm.data()+i))));
  if(!peak || !sample->volume){error="Original canteen ignition/burning cue is silent";return false;}
  debug("HD corpse burn PCM: core01 cue%u bytes%u peak%u gain%u",cue,sample->pcm.size(),peak,sample->volume);
 }
 pause(true);const bool refused=!corpseBurnCue() && !lighterCue();pause(false);
 if(!refused){error="Paused corpse-burning audio was accepted";return false;}return true;
}
bool SoundSystem::shelfCue() {
	// Source6a3ae0 and the motion-loop boundary6a3b30 use room bank1/45.
	return !_roomBank.empty() && effect(_roomBank,0x2d,255,&_shelfVoice);
}
bool SoundSystem::prepareGreenhouseAudio(Common::String &error){
 for(uint cue:{32U,33U,35U,36U,37U,38U,39U})if(!clip("nativePC/arcPC/sound/se/em/em05.arc",cue,error))return false;
 for(uint cue=0;cue<4;++cue)if(!clip(_playerCore,cue,error))return false;
 return true;
}
bool SoundSystem::greenhouseCue(uint cue,float distance){
 if(cue<32 || cue>39 || cue==34 || !(distance>=0 && distance<1800) || !_ready || _paused)return false;
 const byte gain=byte(255*CLIP(1-distance/1800.f,.15f,1.f));
 return effect("nativePC/arcPC/sound/se/em/em05.arc",cue,gain,&_greenhouseAttackVoices[_greenhouseAttackVoice++%4]);
}
void SoundSystem::stopGreenhouseAudio(){for(auto &voice:_greenhouseAttackVoices)_mixer->stopHandle(voice);}
bool SoundSystem::greenhousePump(uint valve) {
 _mixer->stopHandle(_greenhouseVoice);if(!valve)return true;
 if(valve>2 || !_ready || _paused || _roomBank!="nativePC/arcPC/sound/se/eng/r1/r10c.arc")return false;
 Common::String error;const auto sample=clip(_roomBank,valve==1 ? 0x14:0x15,error);if(!sample)return false;
 auto *raw=makeEffectStream(sample->pcm,sample->rate,sample->stereo);if(!raw)return false;
 _mixer->playStream(Audio::Mixer::kSFXSoundType,&_greenhouseVoice,Audio::makeLoopingAudioStream(raw,0),-1,sample->volume);++_effectsPlayed;return true;
}
bool SoundSystem::ceilingMotor(bool playing) {
 _mixer->stopHandle(_ceilingVoice);if(!playing)return true;
 if(!_ready || _paused || _roomBank!="nativePC/arcPC/sound/se/eng/r1/r115.arc")return false;
 Common::String error;const auto sample=clip(_roomBank,0x16,error);if(!sample)return false;
 auto *raw=makeEffectStream(sample->pcm,sample->rate,sample->stereo);if(!raw)return false;
 _mixer->playStream(Audio::Mixer::kSFXSoundType,&_ceilingVoice,Audio::makeLoopingAudioStream(raw,0),-1,sample->volume);++_effectsPlayed;return true;
}
bool SoundSystem::prepareFireplaceMount(Common::String &error){
 if(_roomBank!="nativePC/arcPC/sound/se/eng/r2/r20b.arc"){error="Wooden Mount room bank is not active";return false;}
 const auto sample=clip(_roomBank,0x14,error);return sample && !sample->pcm.empty() && sample->volume;
}
bool SoundSystem::fireplaceMountCue(){return _roomBank=="nativePC/arcPC/sound/se/eng/r2/r20b.arc" && effect(_roomBank,0x14,255);}
bool SoundSystem::fireplaceLoop(bool playing) {
 _mixer->stopHandle(_fireplaceVoice);if(!playing)return true;
 if(!_ready || _paused || _roomBank!="nativePC/arcPC/sound/se/eng/r2/r20b.arc")return false;
 Common::String error;const auto sample=clip(_roomBank,0x3e,error);if(!sample)return false;
 auto *raw=makeEffectStream(sample->pcm,sample->rate,sample->stereo);if(!raw)return false;
 _mixer->playStream(Audio::Mixer::kSFXSoundType,&_fireplaceVoice,Audio::makeLoopingAudioStream(raw,0),-1,sample->volume);++_effectsPlayed;return true;
}
bool SoundSystem::verifyFireplaceAudio(Common::String &error) {
 if(!_mixer->isSoundHandleActive(_fireplaceVoice)){error="Study fire loop is not active";return false;}
 const auto sample=clip(_roomBank,0x3e,error);if(!sample)return false;uint peak=0;
 for(uint i=0;i+1<sample->pcm.size();i+=2)peak=MAX<uint>(peak,abs(int(READ_LE_INT16(sample->pcm.data()+i))));
 if(peak<100){error="Study fire sample is silent";return false;}
 g_system->delayMillis(100);const uint at=_mixer->getSoundElapsedTime(_fireplaceVoice);if(!at){error="Fire PCM was not consumed";return false;}
 pause(true);g_system->delayMillis(60);if(at!=_mixer->getSoundElapsedTime(_fireplaceVoice)){pause(false);error="Fire crackling advanced during pause";return false;}pause(false);
 return true;
}
bool SoundSystem::verifyCeilingAudio(Common::String &error) {
 if(_roomBank!="nativePC/arcPC/sound/se/eng/r1/r115.arc" || !_mixer->isSoundHandleActive(_ceilingVoice)){error="Ceiling motor is not playing";return false;}
 for(uint cue:{0x16U,0x17U,0x18U}){const auto sample=clip(_roomBank,cue,error);if(!sample || !sample->volume)return false;
  uint peak=0;for(uint i=0;i+1<sample->pcm.size();i+=2)peak=MAX<uint>(peak,abs(int(READ_LE_INT16(sample->pcm.data()+i))));
  if(peak<100){error="Ceiling motor/impact sample is silent";return false;}
 }
 g_system->delayMillis(100);const uint before=_mixer->getSoundElapsedTime(_ceilingVoice);
 if(!before){error="Native mixer did not consume the ceiling motor";return false;}
 pause(true);g_system->delayMillis(60);if(before!=_mixer->getSoundElapsedTime(_ceilingVoice)){pause(false);error="Ceiling motor advanced while paused";return false;}pause(false);
 return true;
}
bool SoundSystem::pianoGateCue(uint cue) { return !_roomBank.empty() && effect(_roomBank,cue,255,&_pianoGateVoice); }
void SoundSystem::stopPianoGateCue(){_mixer->stopHandle(_pianoGateVoice);}
void SoundSystem::stopShelfCue() { _mixer->stopHandle(_shelfVoice); }
// Interface cue assignments are explicit prototype bindings; the original
// campaign/menu call sites have not all been recovered.
void SoundSystem::confirm() { effect(kInterface,0x10,190); }
void SoundSystem::pickup() { effect(kInterface,0x11,200); }
void SoundSystem::pause(bool paused) {
	if (_paused == paused) return;
 for(auto &voice:_dogVoices)_mixer->pauseHandle(voice,paused);
 for(auto &voice:_dogMotionVoices)_mixer->pauseHandle(voice,paused);
 for(auto &voice:_lisaVoices)_mixer->pauseHandle(voice,paused);
 _mixer->pauseHandle(_yawnHeadVoice,paused);_mixer->pauseHandle(_yawnMovementVoice,paused);_mixer->pauseHandle(_yawnCombatVoice,paused);_mixer->pauseHandle(_libraryCeilingVoice,paused);_mixer->pauseHandle(_libraryClimbVoice,paused);
	const bool wasMusicPaused=_paused || _transitionMusicPaused;
	_paused = paused;
 _mixer->pauseHandle(_outdoorVoice,paused);
 _mixer->pauseHandle(_forestWater,paused);for(auto &voice:_forestHowls)_mixer->pauseHandle(voice,paused);
 for(auto &voice:_cryptMachinery)_mixer->pauseHandle(voice,paused);for(auto &voice:_cryptHowls)_mixer->pauseHandle(voice,paused);
	_mixer->pauseHandle(_playerCombatVoice,paused);for(auto &voice:_enemyAttackVoices)_mixer->pauseHandle(voice,paused);
	for(auto &voice:_doorVoices)_mixer->pauseHandle(voice,paused);
	for(auto &voice:_enemyVoices)_mixer->pauseHandle(voice,paused);for(auto &voice:_thunderVoices)_mixer->pauseHandle(voice,paused);
	const bool musicPaused=_paused || _transitionMusicPaused;
	if (wasMusicPaused!=musicPaused)
		for (uint i = 0; i < ARRAYSIZE(_music); ++i) _mixer->pauseHandle(_music[i].handle,musicPaused);
	for (uint i = 0; i < ARRAYSIZE(_effects); ++i) _mixer->pauseHandle(_effects[i],paused);
	_mixer->pauseHandle(_customZombieVoice,paused);
	_mixer->pauseHandle(_shelfVoice,paused);
	_mixer->pauseHandle(_greenhouseVoice,paused);
 _mixer->pauseHandle(_kitchenMotor,paused);
	_mixer->pauseHandle(_ceilingVoice,paused);
	_mixer->pauseHandle(_fireplaceVoice,paused);
	_mixer->pauseHandle(_pianoGateVoice,paused);
 for(auto &voice:_beeVoices)_mixer->pauseHandle(voice,paused);
 for(auto &voice:_greenhouseAttackVoices)_mixer->pauseHandle(voice,paused);
 _mixer->pauseHandle(_crowVoice,paused);for(auto &voice:_enemyFootVoices)_mixer->pauseHandle(voice,paused);
	_mixer->pauseHandle(_eventVoice,paused);
	for (EventVoiceSlot &slot:_eventVoiceSlots) _mixer->pauseHandle(slot.handle,paused);
}
} // namespace HD
} // namespace Reevengi

namespace Reevengi {
namespace HD {
bool SoundSystem::verify(Common::String &error) {
	if (!_ready || !_mixer->isReady()) { error = "The native audio mixer is not ready"; return false; }
	if (_markers.size() != 256 || _markers[40].size() != 2 || _markers[40][0].frame != 8 || _markers[40][1].frame != 25 ||
	    _markers[41].size() != 2 || _markers[42].size() != 2) { error = "Original locomotion sound markers differ from the observed clips"; return false; }
	if (!enterRoom(1,6,error) || footSurface(_feet,Math::Vector3d(19,203,800)) != 6 || footSurface(_feet,Math::Vector3d(500,203,200)) != 0 ||
	    footSurface(_feet,Math::Vector3d(19,343,-300)) != 80) { error = "Original hall footstep surfaces did not resolve"; return false; }
	MusicTrack track;
	Common::Array<byte> data; Common::Array<MusicTrack> tracks;
	if (!readEntry("nativePC/arc/room/st01/r106.arc","sound\\bgm\\chris\\bgm_C106_1",0x167dbbff,data,error) || !decodeMusicTracks(data,tracks,error)) return false;
	Common::Array<MusicTrack> dining;
	if (!readEntry("nativePC/arc/room/st01/r105.arc","sound\\bgm\\chris\\bgm_C105_0",0x167dbbff,data,error) || !decodeMusicTracks(data,dining,error)) return false;
	if (!enterRoom(1,5,error))return false;
	int clock=-1;for(uint i=0;i<ARRAYSIZE(_music);++i)if(_music[i].path.hasSuffix("\\sg01") && _mixer->isSoundHandleActive(_music[i].handle))clock=i;
	if(clock<0 || _music[clock].target!=113){error="Original dining clock stream/gain is absent from the mixer";return false;}
	const Audio::SoundHandle clockHandle=_music[clock].handle;
	const uint32 clockBefore=_mixer->getSoundElapsedTime(clockHandle);g_system->delayMillis(120);
	if(_mixer->getSoundElapsedTime(clockHandle)<=clockBefore){error="Dining clock does not advance while Chris is idle";return false;}
	pause(true);const uint32 clockPaused=_mixer->getSoundElapsedTime(clockHandle);g_system->delayMillis(100);
	if(_mixer->getSoundElapsedTime(clockHandle)>clockPaused+30){pause(false);error="Dining clock ignored focus pause";return false;}
	pause(false);g_system->delayMillis(120);
	if(_mixer->getSoundElapsedTime(clockHandle)<=clockPaused){error="Dining clock did not resume";return false;}
	if(!enterRoom(1,6,error))return false;
	for(uint i=0;i<6;++i)update(100);
	if(_mixer->isSoundHandleActive(clockHandle)){error="Dining clock continued after leaving its room";return false;}
	debug("HD dining clock: PASS: original sg01 5.1 stream, authored -7 dB gain, idle playback, pause/resume, exact loop checked with source samples, retired on room exit");
	tracks.push_back(dining);
	bool sampled = false;
	for (uint t = 0; t < tracks.size(); ++t) {
		track = tracks[t];
		Common::String path = "nativePC/"+track.path; path.replace('\\','/'); path += ".sngw";
		Audio::SeekableAudioStream *stream = makeHDVorbisStream(Common::FSNode(_game.join(path)).createReadStream(),track.channels,track.rate,track.frames,error);
		if (!stream) return false;
		int16 samples[4096]; int64 energy = 0;
		for (uint s = 0; s < 16; ++s) {
			const int count = stream->readBuffer(samples,ARRAYSIZE(samples));
			if (count != ARRAYSIZE(samples)) { delete stream; error = "Vorbis stream was unexpectedly short"; return false; }
			for (int i = 0; i < count; ++i) energy += ABS(int(samples[i]));
		}
		if (!energy) { delete stream; error = "Original audio decoded to silence"; return false; }
		if (track.loopEnd) {
			int16 expected[32], actual[32];
			if (!stream->seek(Audio::Timestamp(0,track.loopStart,track.rate)) || stream->readBuffer(expected,32) != 32 ||
			    !stream->seek(Audio::Timestamp(0,track.loopEnd-8,track.rate))) { delete stream; error = "Vorbis sample-exact seeking failed"; return false; }
			RegionLoopStream *loop = new RegionLoopStream(stream,track.loopStart,track.loopEnd);
			if (!loop->seek(Audio::Timestamp(0,track.loopEnd-8,track.rate)) || loop->readBuffer(samples,16) != 16 || loop->readBuffer(actual,32) != 32 ||
			    memcmp(expected,actual,sizeof(expected)) || loop->loops() != 1) { delete loop; error = "Original music loop did not seek to its exact intro boundary"; return false; }
			delete loop;
		} else delete stream;
		sampled = true;
	}
	if (!sampled) { error = "No original multichannel tracks were sampled"; return false; }
	for (uint i = 0; i < _clips.size(); ++i) {
		bool nonzero = false;
		for (uint p = 0; p+1 < _clips[i]->pcm.size(); p += 2) if (READ_LE_UINT16(_clips[i]->pcm.data()+p)) { nonzero = true; break; }
		if (!nonzero) { error = "A selected effect decoded to silence"; return false; }
	}
	for (uint i = 0; i < 6; ++i) { update(100); g_system->delayMillis(20); }
	int channel = -1;
	for (uint i = 0; i < ARRAYSIZE(_music); ++i) if (_music[i].target && _mixer->isSoundHandleActive(_music[i].handle)) { channel = i; break; }
	if (channel < 0) { error = "Room music did not reach the mixer"; return false; }
	const Audio::SoundHandle handle = _music[channel].handle;
	const uint32 before = _mixer->getSoundElapsedTime(handle); g_system->delayMillis(120);
	if (_mixer->getSoundElapsedTime(handle) <= before) { error = "The audio device did not consume the music stream"; return false; }
	pause(true); const uint32 paused = _mixer->getSoundElapsedTime(handle); g_system->delayMillis(100);
	if (_mixer->getSoundElapsedTime(handle) > paused+30) { pause(false); error = "Music advanced while paused"; return false; }
	pause(false); g_system->delayMillis(120);
	if (_mixer->getSoundElapsedTime(handle) <= paused) { error = "Music did not resume after pausing"; return false; }
	transitionMusic(true); transitionMusic(true); pause(true); pause(false);
	const uint32 nested=_mixer->getSoundElapsedTime(handle); g_system->delayMillis(100);
	if (_mixer->getSoundElapsedTime(handle)>nested+30) { transitionMusic(false); error="Music advanced during overlapping focus/transition pause"; return false; }
	transitionMusic(false); transitionMusic(false); g_system->delayMillis(120);
	if (_mixer->getSoundElapsedTime(handle)<=nested) { error="Music remained paused after overlapping focus/transition pauses"; return false; }
	const uint oldVolume = _mixer->getVolumeForSoundType(Audio::Mixer::kMusicSoundType);
	_mixer->setVolumeForSoundType(Audio::Mixer::kMusicSoundType,0);
	if (_mixer->getVolumeForSoundType(Audio::Mixer::kMusicSoundType) != 0) { error = "Music volume cannot be controlled"; return false; }
	_mixer->setVolumeForSoundType(Audio::Mixer::kMusicSoundType,oldVolume);
	const uint effects = _effectsPlayed;
	door(1,6,1,5); pickup(); confirm();
	if (_effectsPlayed != effects+3) { error = "Door/pickup/interface effects did not start"; return false; }
	debug("HD audio: PASS: %u PCM effects, %u motion markers, 5.1 decode, intro/loop equality, native device consumed music; pause/resume/volume",_clips.size(),uint(_markers[40].size()+_markers[41].size()+_markers[42].size()));
	if (!verifyEventAudio(error)) { warning("HD event voices: %s",error.c_str()); return false; }
	error.clear(); return true;
}
} // namespace HD
} // namespace Reevengi

namespace Reevengi { namespace HD {
bool SoundSystem::kitchenCue(uint cue){return _ready && !_paused && (cue==0x6a || cue==0xf0) && effect(kCore,cue);}
bool SoundSystem::kitchenMotor(bool active){
 _mixer->stopHandle(_kitchenMotor);if(!active)return true;if(!_ready || _paused)return false;
 Common::String error;const auto sound=clip(kCore,0xf1,error);if(!sound)return false;
 auto *stream=makeEffectStream(sound->pcm,sound->rate,sound->stereo);if(!stream)return false;
 _mixer->playStream(Audio::Mixer::kSFXSoundType,&_kitchenMotor,Audio::makeLoopingAudioStream(stream,0),-1,sound->volume);++_effectsPlayed;return true;
}
} }
