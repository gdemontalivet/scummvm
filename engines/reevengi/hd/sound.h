/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_SOUND_H
#define REEVENGI_HD_SOUND_H
#include "audio/audiostream.h"
#include "audio/mixer.h"
#include "common/array.h"
#include "common/path.h"
#include "common/ptr.h"
#include "common/str.h"
#include "math/vector3d.h"
#include "math/vector2d.h"
#include "engines/reevengi/hd/atticentry.h"
#include "engines/reevengi/hd/soundwavebindings.h"

namespace Reevengi {
namespace HD {
struct EnemyModel;
struct MusicTrack {
	Common::String path;
	uint32 bytes = 0, frames = 0, rate = 0, channels = 0, loopStart = 0, loopEnd = 0;
};
struct EventAudioTrack { MusicTrack stream; uint32 format=0,flags=0; };
struct EventAudioRequest {
	uint16 id=0;
	uint32 activity=0;
	int32 stream=-1;
	byte raw[140]={}; // Includes serialized pointer words; never dereferenced.
};
struct EventAudioDefinition {
	Common::Array<EventAudioTrack> tracks;
	Common::Array<EventAudioRequest> requests;
};
bool decodeEventAudio(const Common::Array<byte> &data,EventAudioDefinition &audio,Common::String &error);
const EventAudioRequest *eventAudioRequest(const EventAudioDefinition &audio,uint32 id);
struct EventAudioState {
	bool bound=false;
	uint32 request=0,stage=0,room=0,cut=0;
};
struct EventAudioAction {
	bool release=false,prepare=false;
	uint32 released=0,prepared=0;
};
// The successful resource-bind path prepares request zero and preserves previous
// scene coordinates, as original 0x493f90 does. No resource I/O is executed.
bool beginEventAudio(const EventAudioDefinition &audio,EventAudioState &state,EventAudioAction &action);
// Original 0x494050/0x494090 readiness and cut-change queue advancement.
// backendState is the original stream queue state value; 2 permits progress.
// The original pending/ready scene flags gate advancement, not EOF inference.
bool eventAudioReady(const EventAudioDefinition &audio,const EventAudioState &state,uint32 backendState);
bool advanceEventAudio(const EventAudioDefinition &audio,uint32 stage,uint32 room,uint32 cut,
	bool pending,bool sceneReady,uint32 backendState,EventAudioState &state,EventAudioAction &action);
// Mixer streams own their PCM so cache eviction cannot invalidate playing effects.
Audio::SeekableAudioStream *makeEffectStream(const Common::Array<byte> &pcm,uint rate,bool stereo);
struct SoundCue { uint32 id = 0; uint wave = 0; float gainDb = 0,reverbGainDb=-96; };
struct RoomReverbEntry { uint32 preset=0;float outputGain=0; };
struct RoomReverbSetting:RoomReverbEntry { bool present=false;uint32 sourceIndex=~0U; };
//Actual common.arc sound\\bio_HD rSoundReverbParam,126 inline XFS objects.
bool decodeRoomReverb(const Common::Array<byte>&,Common::Array<RoomReverbEntry>&,Common::String&);
//4CE770 converts serialized OutputLevel dB to runtime+8 linear gain.
bool roomReverbGain4CE770(float db,float &gain);
//4E3C60 flattened stage offsets,not a stage-local room-count admission gate.
bool selectRoomReverb4E3C60(const Common::Array<RoomReverbEntry>&,uint32 stage,uint32 room,RoomReverbSetting&);
struct RoomSoundSetting { int cut=-1;float gainDb=-96;uint pan=64; };
struct RoomSoundMap { uint type=0,cue=0;Common::Array<RoomSoundSetting> settings; };
bool decodeRoomSoundMaps(const Common::Array<byte> &data,Common::Array<RoomSoundMap> &maps,Common::String &error);
bool roomSoundSetting(const RoomSoundMap &map,uint cut,RoomSoundSetting &setting);
int cryptHowlCue(uint32 word,uint32 alternate);
struct FootRegion {
	bool enabled = false;
	uint cue = 0;
	uint64 floors = 0;
	Common::Array<Math::Vector2d> polygon;
};
struct StepMarker { uint frame = 0; byte feet = 0; };
struct DoorSound { uint stage = 0, room = 0, destinationStage = 0, destinationRoom = 0, cue = 0; };
struct RetailDoorTransition : DoorSound {
	Common::String model;
	uint motion=0, kind=0, view=0, camera=0, soundFrame=0, flags=0;
	float angle=0;
};
// Original47c740 sound events use the same motion frame as the door model.
struct DoorAudioState { uint phase=0,lastStep=~0U;bool finished=false; };
bool doorAudioCues(const RetailDoorTransition &door,float frame,float lastFrame,bool finished,
	DoorAudioState &state,Common::Array<uint> &cues);
bool decodeDoorTransitions(const Common::Array<byte> &data, Common::Array<RetailDoorTransition> &doors, Common::String &error);

bool decodeMusicTracks(const Common::Array<byte> &data, Common::Array<MusicTrack> &tracks, Common::String &error);
// Extract an active BGM request's authored dB gain for its stream index.
bool automaticRoomMusic(const Common::Array<byte> &data,Common::Array<uint> &streams,Common::Array<byte> &volumes,Common::String &error);
bool musicTrackVolume(const Common::Array<byte> &data,uint stream,byte &volume);
// Source request IDs name BGM slots; they are not stream-array or mixer indices.
struct RoomMusicRequest {
	uint32 id=0,activity=0,flags=0;
	int32 stream=-1;
	byte volume=0;
};
bool decodeRoomMusicRequests(const Common::Array<byte> &data,Common::Array<RoomMusicRequest> &requests,Common::String &error);
bool decodeSoundCues(const Common::Array<byte> &data, Common::Array<SoundCue> &cues, Common::String &error);
bool decodeFootRegions(const Common::Array<byte> &data, Common::Array<FootRegion> &regions, Common::String &error);
bool decodeStepMarkers(const Common::Array<byte> &data, Common::Array<Common::Array<StepMarker> > &markers, Common::String &error, uint first=40, uint last=42);
bool decodeDoorSounds(const Common::Array<byte> &data, Common::Array<DoorSound> &doors, Common::String &error);
int footSurface(const Common::Array<FootRegion> &regions, const Math::Vector3d &position);
void downmixVorbisFrame(const int16 *input, uint channels, int16 *stereo);
Audio::SeekableAudioStream *makeHDVorbisStream(Common::SeekableReadStream *source, uint expectedChannels, uint expectedRate, uint32 expectedFrames, Common::String &error);

// Owns the source. Retains the intro, then repeats [loopStart,loopEnd).
class RegionLoopStream : public Audio::SeekableAudioStream {
public:
	RegionLoopStream(Audio::SeekableAudioStream *source, uint32 loopStart, uint32 loopEnd);
	~RegionLoopStream() override;
	int readBuffer(int16 *buffer, int samples) override;
	bool isStereo() const override { return _source->isStereo(); }
	int getRate() const override { return _source->getRate(); }
	bool endOfData() const override { return !_valid || _failed || (!_loopEnd && _source->endOfData()); }
	bool seek(const Audio::Timestamp &where) override;
	Audio::Timestamp getLength() const override { return _source->getLength(); }
	uint loops() const { return _loops; }
private:
	Audio::SeekableAudioStream *_source;
	uint32 _loopStart, _loopEnd, _loops = 0;
	uint64 _position = 0;
	bool _valid = true, _failed = false;
};

class SoundSystem {
public:
	SoundSystem(Audio::Mixer *mixer, const Common::Path &game);
	~SoundSystem();
	bool initialize(Common::String &error);
	bool selectPlayer(uint character,Common::String &error);
	bool playEventVoice(const MusicTrack &track,Common::String &error);
	void stopEventVoice();
	bool eventVoiceActive() const { return _mixer->isSoundHandleActive(_eventVoice); }
	uint eventVoicesPlayed() const { return _eventVoicesPlayed; }
	// Type-10 STQR requests prepare a stream without consuming it. The scene's
	// separate release command starts it. Owner distinguishes bound event banks.
	bool prepareEventVoice(const EventAudioDefinition &audio,uint32 owner,uint32 request,Common::String &error);
	bool releaseEventVoice(uint32 owner,uint32 request);
	void stopEventVoice(uint32 owner,uint32 request);
	void stopEventVoiceRequests();
	// Source queue states: 0 absent, 1 started, 2 prepared/suspended. EOF is 0.
	uint eventVoiceState(uint32 owner,uint32 request) const;
	bool beginEventAudioPlayback(const EventAudioDefinition &audio,uint32 owner,EventAudioState &state,Common::String &error);
	bool advanceEventAudioPlayback(const EventAudioDefinition &audio,uint32 owner,uint32 stage,uint32 room,uint32 cut,
		bool pending,bool sceneReady,EventAudioState &state,Common::String &error);
	bool enterRoom(uint stage, uint room, Common::String &error);
 bool roomReverb(RoomReverbSetting &out)const;
 bool verifyRoomReverb(Common::String &error)const;
 void updateCryptEnvironment(uint cut,uint elapsed);
 void updateOutdoorEnvironment(uint elapsed);
 void updateForestEnvironment(uint elapsed,const Math::Vector3d &listener);
 bool verifyForestEnvironment(Common::String &error);
 bool verifyOutdoorAudio(Common::String &error);
 bool verifyCryptAudio(Common::String &error);
 bool verifyStorageMusic(Common::String &error);
 uint cryptHowlsPlayed() const { return _cryptHowlsPlayed; }
	bool preparePianoMusic(uint variant,Common::String &error);
	bool pianoMusic(uint variant,Common::String &error);
	bool verifyPianoMusic(Common::String &error);
 bool verifyPianoRoomMusic(uint variant,Common::String &error);
	bool atticEntryMusic(AtticEntryMusicOperation operation,uint character,Common::String &error);
	bool enterAtticMusic(uint character,bool introSeen,bool defeated,Common::String &error);
	bool atticDefeatMusic(uint character,Common::String &error);
	bool verifyAtticMusic(Common::String &error);
	bool atticMusicActive() const { return _atticMusicBound && _mixer->isSoundHandleActive(_atticSourceVoice); }
	bool enterLibraryMusic(uint character,bool introSeen,bool defeated,Common::String &error);
	bool libraryMusicPlaySlot0(Common::String &error);
	bool libraryMusicStopSlot0(uint milliseconds,Common::String &error);
	bool libraryMusicSelectorWrite(uint offset,uint value,Common::String &error);
	bool prepareResidenceShelfAudio(uint character,Common::String &error);
	bool residenceShelfMusic(uint slot,bool stop,uint milliseconds,Common::String &error);
	bool residenceShelfSelector(uint offset,uint value,Common::String &error);
	bool libraryMusicActive() const { return _libraryMusicBound && _mixer->isSoundHandleActive(_librarySourceVoice); }
	bool prepareLibraryAudio(Common::String &error);
	bool verifyLibraryAudio(Common::String &error);
	bool libraryCeilingCue(uint cue,const Math::Vector3d &position,const Math::Vector3d &listener);
	bool libraryClimbCue(uint cue,const Math::Vector3d &position,const Math::Vector3d &listener);
	uint libraryCeilingSounds() const { return _libraryCeilingSounds; }
	uint libraryClimbSounds() const { return _libraryClimbSounds; }
	const Math::Vector3d &libraryCeilingPosition() const { return _libraryCeilingPosition; }
	bool enterCustomRoom(bool woodenFloor, Common::String &error);
	bool customZombieVoice(uint variation, float distance);
	void stopCustomZombieVoice();
	uint customZombieVoicesPlayed() const { return _customZombieVoicesPlayed; }
	bool customZombieVoiceActive() const { return _mixer->isSoundHandleActive(_customZombieVoice); }
	void update(uint elapsed);
	void footsteps(uint motion, float previous, float next, uint frameCount, bool wrapped, const Math::Vector3d &position, uint weapon=2);
	void door(uint stage, uint room, uint destinationStage, uint destinationRoom);
	bool prepareDoorAudio(const RetailDoorTransition &door,Common::String &error);
	bool doorCue(uint cue);
	void stopDoorAudio();
	bool doorAudioActive() const;
	uint doorCuesPlayed() const { return _doorCuesPlayed; }
	bool verifyDoorAudio(Common::String &error);
	bool verifyEffectCache(Common::String &error);
	void transitionMusic(bool paused);
	bool handgunCue(uint cue);
	bool firearmCue(uint item,uint cue);
	bool verifyFirearmAudio(Common::String &error,uint item=6);
	bool knifeSwingCue();
	uint knifeSwingsPlayed() const { return _knifeSwingsPlayed; }
	bool lighterCue();
 bool corpseBurnCue();
 bool kitchenCue(uint cue);
 bool kitchenMotor(bool active);
 bool verifyCorpseBurnAudio(Common::String &error);
	bool shelfCue();
	bool ceilingMotor(bool playing);
 bool greenhousePump(uint valve);
 bool prepareGreenhouseAudio(Common::String &error);
 bool greenhouseCue(uint cue,float distance);
 void stopGreenhouseAudio();
 bool greenhousePumpActive() const { return _mixer->isSoundHandleActive(_greenhouseVoice); }
	bool verifyCeilingAudio(Common::String &error);
	bool fireplaceLoop(bool playing);
 bool prepareFireplaceMount(Common::String &error);
 bool fireplaceMountCue();
	bool verifyFireplaceAudio(Common::String &error);
	bool fireplaceActive() const { return _mixer->isSoundHandleActive(_fireplaceVoice); }
	void stopShelfCue();
	bool pianoGateCue(uint cue);
	void stopPianoGateCue();
	bool shelfCueActive() const { return _mixer->isSoundHandleActive(_shelfVoice); }
	void confirm();
	void pickup();
	bool roomCue(uint cue) { return _ready && !_paused && !_roomBank.empty() && effect(_roomBank,cue); }
	void hallMusicSilence(bool fade);
	bool verifyHallwayAudio(Common::String &error);
	bool thunderCue(uint cue);
	bool prepareEnemyFootsteps(bool crimson,Common::String &error);
 bool enemyFootstepCue(uint actor,uint cue,float distance);
 uint enemyStepsPlayed() const { return _enemyStepsPlayed; }
 bool verifyEnemyFootsteps(Common::String &error);
 bool prepareCombatAudio(bool crimson,Common::String &error);
 bool playerCombatCue(uint cue);
 bool zombieAttackCue(uint actor,uint cue,float distance);
 uint playerCombatSoundsPlayed() const { return _playerCombatSoundsPlayed; }
 uint zombieAttackSoundsPlayed() const { return _zombieAttackSoundsPlayed; }
 bool verifyCombatAudio(Common::String &error);
 bool zombieCue(uint actor,uint cue,float distance,bool interrupt=false);
 bool prepareDogAudio(const Common::Array<uint> &cues,Common::String &error);
 bool prepareDogMotionAudio(const EnemyModel &model,Common::String &error);
 bool dogCue(uint cue,byte gain,uint voiceSlot=0);
 bool dogMotionCue(uint actor,uint cue,float distance);
 uint dogStepsPlayed()const{return _dogStepRequests;}
 uint dogVoicesPlayed()const{return _dogVocalRequests;}
 void stopDogAudio();
 bool verifyDogAudio(Common::String &error);
 bool prepareLisaChildAudio(Common::String &error);
 bool lisaChildCue(uint cue,const Math::Vector3d &position,bool &lookupMiss);
 uint lisaChildRequests()const{return _lisaChildRequests;}
 uint lisaChildMisses()const{return _lisaChildMisses;}
 bool prepareCabinEncounterAudio(Common::String &error);
 bool cabinEncounterSound(uint bank,uint cue,Common::String &error);
 bool cabinEncounterMusic(uint variant,Common::String &error);
 bool prepareLisaAudio(const Common::Array<uint> &cues,Common::String &error);
 // Actual bank2 request ID, after the source marker FIFO/byte decrement.
 // Raw seq_se bytes must not be passed here as cue IDs.
 bool lisaCue(uint cue,byte gain,uint voiceSlot=0);
 void stopLisaAudio();
 bool verifyLisaAudio(Common::String &error);
 bool prepareRoofedPassageAudio(Common::String &error);
 uint dogSoundsPlayed() const { return _dogAudioRequests; }
 bool verifyGardenShedAudio(Common::String &error);
 bool prepareCrowAudio(Common::String &error);
 bool crowCue(uint cue,float distance);
 uint crowSoundsPlayed() const { return _crowSoundsPlayed; }
 bool crowVoiceActive() const { return _mixer->isSoundHandleActive(_crowVoice); }
 bool verifyCrowAudio(Common::String &error);
 bool prepareBeeAudio(Common::String &error);
 bool beeCue(uint cue,float distance);
 void stopBeeAudio();
 bool verifyBeeAudio(Common::String &error);
 uint beeSoundsPlayed() const { return _beeSoundsPlayed; }
 uint beeCueCount(uint cue) const { return cue<36 ? _beeCueCounts[cue]:0; }
 bool prepareYawnAudio(Common::String &error);
 bool prepareYawnMotionAudio(const Common::Array<uint> &cues,Common::String &error);
 bool yawnMotionCue(uint cue,float distance);
 bool yawnCue(uint cue,float distance);
 void stopYawnAudio();
 uint yawnSoundsPlayed() const { return _yawnSoundsPlayed; }
 bool verifyYawnAudio(Common::String &error);
	uint ambientVoicesPlayed() const { return _ambientVoicesPlayed; }
	uint thunderSoundsPlayed() const { return _thunderSoundsPlayed; }
	bool verifyRoomAmbienceAudio(Common::String &error);
	bool preparePlayerCoreCue(uint cue,Common::String &error){return _ready&&bool(clip(_playerCore,cue,error));}
 bool prepareResidenceBathAudio(Common::String &error);
 bool prepareRoomCue(uint cue,Common::String &error) { return _ready && !_roomBank.empty() && bool(clip(_roomBank,cue,error)); }
	void pause(bool paused);
	bool verify(Common::String &error);
	const Common::Array<FootRegion> &feet() const { return _feet; }
	bool setFootRegionEnabled(uint index,bool enabled,Common::String &error);
	const Common::String &footstepBank() const { return _roomBank; }
	uint stepsPlayed() const { return _stepsPlayed; }
	uint effectsPlayed() const { return _effectsPlayed; }
	uint transitions() const { return _transitions; }
	bool ready() const { return _ready; }
private:
 Audio::SoundHandle _dogVoices[4];
 Audio::SoundHandle _dogMotionVoices[64]; // Separate paws and voice for each scene actor.
 byte _dogPrepared[64]={};
 uint _dogAudioRequests=0;
 uint _dogStepRequests=0,_dogVocalRequests=0;
 Audio::SoundHandle _lisaVoices[4];
 byte _lisaPrepared[64]={};
 uint _lisaAudioRequests=0,_lisaChildRequests=0,_lisaChildMisses=0;
 bool _lisaChildBankBound=false;
 bool _cryptRoom=false;
 float _cryptHowlWait=0;
 uint _cryptHowlsPlayed=0;
 Audio::SoundHandle _cryptMachinery[2],_cryptHowls[2];
 Common::Array<RoomSoundMap> _cryptSoundMaps;
 uint32 _cryptAmbientRandom=0x1105;
 bool _forestEnvironment=false;float _forestHowlWait=0;uint _forestHowlsPlayed=0;
 Audio::SoundHandle _forestWater,_forestHowls[4];
 bool startForestEnvironment(Common::String &error);
 void stopForestEnvironment();
 bool _balconyEnvironment=false;
 float _outdoorWait=0;
 uint _outdoorSoundsPlayed=0;
 Audio::SoundHandle _outdoorVoice;
 void stopCryptEnvironment();
	Audio::SoundHandle _enemyVoices[8],_enemyFootVoices[8],_thunderVoices[2];
 Audio::SoundHandle _kitchenMotor;
 Audio::SoundHandle _playerCombatVoice,_enemyAttackVoices[8];
 uint _audioCharacter=~0U;
 Common::String _playerCore="nativePC/arcPC/sound/se/eng/core/core01.arc";
 uint _playerCombatSoundsPlayed=0,_zombieAttackSoundsPlayed=0,_knifeSwingsPlayed=0;
 uint _enemyStepsPlayed=0;
	uint _ambientVoicesPlayed=0,_thunderSoundsPlayed=0;
	bool _roomThunder=false;
	struct Bank { Common::String path, wavePrefix; Common::Array<SoundCue> cues; Common::Array<SoundWaveBinding> waveBindings; };
	struct Clip { Common::String key; uint rate = 0; bool stereo = false; Common::Array<byte> pcm; byte volume = 255; };
	struct MusicSlot { Audio::SoundHandle handle; Common::String path; float volume = 0,fadeMs=500; byte target = 0, fullVolume = 0; };
	Audio::Mixer *_mixer;
	Common::Path _game;
	Common::Array<Bank> _banks;
 Common::Array<RoomReverbEntry> _roomReverbEntries;
 RoomReverbSetting _roomReverb;
	Common::Array<Common::SharedPtr<Clip> > _clips; // Oldest use first, bounded to32MiB.
	uint _clipEvictions=0;
	Common::Array<FootRegion> _feet;
	Common::Array<Common::Array<StepMarker> > _markers;
	Common::Array<Common::Array<StepMarker> > _weaponMarkers[4];
	Common::Array<DoorSound> _doors;
	Common::String _roomBank;
	MusicSlot _music[4];
	uint _shelfMusicCharacter=~0U,_shelfBoundVariant=0,_shelfSelectors[2]={};
	bool _shelfMusicBound=false;
	Audio::SoundHandle _shelfMusicVoices[4];
	Common::Array<MusicTrack> _shelfMusicTracks[2];
	Common::Array<RoomMusicRequest> _shelfMusicRequests[2];
	uint _atticMusicCharacter=~0U,_atticMusicVariant=0;
	uint _atticBoundVariant=0;
	bool _atticMusicBound=false;
	Audio::SoundHandle _atticSourceVoice;
	uint _libraryMusicCharacter=~0U,_libraryBoundVariant=0;
	bool _libraryMusicBound=false;
	uint _librarySelector5c83c=0,_libraryOtherSelector5c7cc=0;
	Audio::SoundHandle _librarySourceVoice,_libraryCeilingVoice;
	Audio::SoundHandle _libraryClimbVoice;
	Common::Array<MusicTrack> _libraryMusicTracks[2];
	Common::Array<RoomMusicRequest> _libraryMusicRequests[2];
	uint _libraryCeilingSounds=0;
	uint _libraryClimbSounds=0;
	Math::Vector3d _libraryCeilingPosition;
	Common::Array<MusicTrack> _atticMusicTracks[2];
	Common::Array<RoomMusicRequest> _atticMusicRequests[2];
	Audio::SoundHandle _effects[12],_doorVoices[2];
	uint _doorVoice=0,_doorCuesPlayed=0;
	Audio::SoundHandle _customZombieVoice;
	Audio::SoundHandle _crowVoice;
 Audio::SoundHandle _beeVoices[4];
 uint _beeVoice=0,_beeSoundsPlayed=0;
 uint _beeCueCounts[36]={};
 Audio::SoundHandle _yawnHeadVoice,_yawnMovementVoice,_yawnCombatVoice;
 Audio::SoundHandle _yawnMotionVoices[3];
 uint _yawnMotionVoice=0;
 byte _yawnMotionPrepared[64]={};
 uint _yawnSoundsPlayed=0;
 uint _crowSoundsPlayed=0;
	Audio::SoundHandle _shelfVoice;
	Audio::SoundHandle _greenhouseVoice,_greenhouseAttackVoices[4];uint _greenhouseAttackVoice=0;
 Audio::SoundHandle _ceilingVoice;
	Audio::SoundHandle _fireplaceVoice;
	Audio::SoundHandle _pianoGateVoice;
	Audio::SoundHandle _eventVoice;
	struct EventVoiceSlot {
		Audio::SeekableAudioStream *prepared=nullptr;
		Audio::SoundHandle handle;
		uint32 owner=0,request=0;
		byte volume=255;
	};
	EventVoiceSlot _eventVoiceSlots[8];
	uint _eventVoicesPlayed=0;
	uint _customZombieVoicesPlayed = 0;
	bool _customZombieVoiceEnabled = false;
	uint _voice = 0, _variation = 0, _stepsPlayed = 0, _effectsPlayed = 0, _transitions = 0;
	bool _ready = false, _paused = false, _transitionMusicPaused = false;
	bool readEntry(const Common::String &archive, const Common::String &resource, uint32 type, Common::Array<byte> &data, Common::String &error);
	bool bank(const Common::String &path, Common::String &error);
	Common::SharedPtr<Clip> clip(const Common::String &bankPath, uint cue, Common::String &error);
	bool prepareOptionalFootstepCue(uint cue,Common::String &error);
	bool footstepCueBound(uint cue) const;
	bool doorCueBound(uint cue) const;
	bool effect(const Common::String &bankPath, uint cue, byte gain = 255, Audio::SoundHandle *handle = nullptr);
	bool music(const MusicTrack &track, byte volume, Common::String &error,bool fresh=false,Audio::SoundHandle *boundHandle=nullptr);
 bool roomMusicProfile(const Common::String &archive,const Common::String &resource,Common::String &error);
	Audio::SeekableAudioStream *openMusic(const MusicTrack &track,Common::String &error);
	bool pianoMusicTrack(uint variant,MusicTrack &track,byte &volume,Common::String &error);
	bool prepareAtticMusic(uint character,Common::String &error);
	Audio::SeekableAudioStream *openEventVoice(const MusicTrack &track,Common::String &error);
	bool verifyEventAudio(Common::String &error);
	bool verifyEventVoiceRequests(const EventAudioDefinition &audio,const struct SceneTimeline &scene,Common::String &error);
};
} // namespace HD
} // namespace Reevengi
#endif
