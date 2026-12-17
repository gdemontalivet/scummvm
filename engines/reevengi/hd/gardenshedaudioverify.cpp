/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Staged diagnostic only. Caller must reach r11b through the actual ADR;
 * this method never enters/reloads a room or changes user/global volume.
 */
#include "engines/reevengi/hd/sound.h"
#include "engines/reevengi/hd/soundwavebindings.h"
#include "audio/decoders/wave.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/memstream.h"
#include "common/system.h"
namespace Reevengi { namespace HD {
bool SoundSystem::verifyGardenShedAudio(Common::String &error){
 const auto fail=[&](const Common::String &message){error=message;return false;};
 const Common::String expectedBank="nativePC/arcPC/sound/se/eng/r1/r11b.arc";
 if(!_ready || !_mixer->isReady() || _paused || _transitionMusicPaused)return fail("Garden Shed audio proof requires ready, unpaused mixer and existing room entry");
 if(_roomBank!=expectedBank)return fail("Garden Shed audio proof was not called after actual r11b audio entry");
 const uint transitions=_transitions;
 uint bankIndex=_banks.size();
 for(uint i=0;i<_banks.size();++i)if(_banks[i].path==expectedBank)bankIndex=i;
 if(bankIndex==_banks.size())return fail("Garden Shed entry did not retain its original SE bank");
 auto &source=_banks[bankIndex];
 const SoundWaveBinding *binding=nullptr;
 if(soundCueWaveBinding(source.cues,source.waveBindings,9,binding)!=kSoundWaveUnbound || binding || footstepCueBound(9))return fail("Garden Shed original cue9/wave545 was aliased or admitted despite its absent SBKR binding");
 uint fixtureIndex=source.waveBindings.size();
 for(uint cue=6;cue<=8;++cue){
  if(soundCueWaveBinding(source.cues,source.waveBindings,cue,binding)!=kSoundWaveBound || !binding || binding->wave!=536+cue ||
     binding->path!=Common::String::format("sound\\se\\r1\\r11b\\wav\\%u",536+cue) || !footstepCueBound(cue))return fail(Common::String::format("Garden Shed original footstep cue%u lost its actual SBKR wave/path binding",cue));
 }
 for(uint i=0;i<source.waveBindings.size();++i)if(source.waveBindings[i].wave==542)fixtureIndex=i;
 if(fixtureIndex==source.waveBindings.size())return fail("Garden Shed bound-resource failure fixture has no original wave542 owner");
 // A reference remains stable: all following clip/preflight calls use this
 // already-retained bank; this proof never loads another bank or reenters room.
 struct Scope {
  SoundWaveBinding &binding;Common::String originalPath;uint &variation;uint originalVariation;
  Audio::Mixer &mixer;Audio::SoundHandle voice;
  Scope(SoundWaveBinding &b,uint &v,Audio::Mixer &m):binding(b),originalPath(b.path),variation(v),originalVariation(v),mixer(m){}
  void restoreBinding(){binding.path=originalPath;}
  ~Scope(){restoreBinding();variation=originalVariation;mixer.stopHandle(voice);}
 } scope(source.waveBindings[fixtureIndex],_variation,*_mixer);

 // enterRoom must have reached its original automatic STQR profile. A leftover
 // outgoing sg65 handle with target0 cannot satisfy this check.
 uint windSlot=ARRAYSIZE(_music),windLayers=0;
 for(uint i=0;i<ARRAYSIZE(_music);++i){
  const auto &voice=_music[i];
  if(voice.path.hasSuffix("\\sg73") && voice.target)return fail("Garden Shed dormant sg73 stream was started automatically");
  if(voice.path.hasSuffix("\\sg65") && voice.target){windSlot=i;++windLayers;}
 }
 if(windLayers!=1 || windSlot>=ARRAYSIZE(_music) || _music[windSlot].target!=71 || !_mixer->isSoundHandleActive(_music[windSlot].handle))return fail("Garden Shed original automatic sg65 stream did not start at its -11dB/native71 target");
 const Audio::SoundHandle windHandle=_music[windSlot].handle;

 uint audible=0;
 for(uint cue=6;cue<=8;++cue){
  if(!prepareOptionalFootstepCue(cue,error))return fail(Common::String::format("Garden Shed bound footstep cue%u failed normal preflight: %s",cue,error.c_str()));
  const auto sample=clip(expectedBank,cue,error);
  if(!sample || sample->pcm.empty() || !sample->volume)return fail(Common::String::format("Garden Shed original cue%u has no audible decoded PCM: %s",cue,error.c_str()));
  uint peak=0;for(uint i=0;i+1<sample->pcm.size();i+=2)peak=MAX<uint>(peak,abs(int(READ_LE_INT16(sample->pcm.data()+i))));
  if(peak<32)return fail(Common::String::format("Garden Shed original cue%u PCM is silent (peak%u)",cue,peak));
  const uint played=_effectsPlayed;
  if(!effect(expectedBank,cue,0,&scope.voice) || _effectsPlayed!=played+1 || !_mixer->isSoundHandleActive(scope.voice))return fail(Common::String::format("Garden Shed cue%u did not acquire its muted native mixer voice",cue));
  if(_mixer->getChannelVolume(scope.voice)!=0)return fail(Common::String::format("Garden Shed cue%u proof voice was not muted",cue));
  g_system->delayMillis(60);
  if(!_mixer->getSoundElapsedTime(scope.voice))return fail(Common::String::format("Garden Shed cue%u native mixer did not consume original PCM (active%u)",cue,uint(_mixer->isSoundHandleActive(scope.voice))));
  _mixer->stopHandle(scope.voice);++audible;
  debug("HD Garden Shed footstep PCM: cue%u wave%u rate%u bytes%u peak%u authoredGain%u; muted native consumption PASS",cue,536+cue,sample->rate,sample->pcm.size(),peak,uint(sample->volume));
 }

 // Exercise the actual public footstep submission path with a real loaded MSL
 // marker and original FSP region0. This checks admission for the CURRENT
 // native variation adapter; it does not claim original joint/mode selection.
 const Math::Vector3d floor(0,100,130);
 if(footSurface(_feet,floor)!=6 || _markers.size()<=40 || _markers[40].empty())return fail("Garden Shed silent-variant fixture has no actual base6 floor or player MSL marker40");
 const uint frame=_markers[40][0].frame;
 const uint effects=_effectsPlayed,steps=_stepsPlayed,voiceCursor=_voice;
 Common::String expected;
 if(!prepareOptionalFootstepCue(9,expected) || !expected.empty())return fail("Garden Shed optional unbound cue9 aborted preflight: "+expected);
 _variation=3;
 footsteps(40,float(frame)-1,float(frame),frame+1,false,floor,0);
 if(_variation!=4 || _effectsPlayed!=effects || _stepsPlayed!=steps || _voice!=voiceCursor)return fail(Common::String::format("Garden Shed selected unbound cue9 played/aliased or failed native cycle advancement (variation%u effects%u/%u steps%u/%u cursor%u/%u)",_variation,_effectsPlayed,effects,_stepsPlayed,steps,_voice,voiceCursor));

 // Distinguish absent SBKR binding from a present binding whose actual asset
 // cannot be read. Only this diagnostic's in-memory path is temporarily changed.
 // Evict the exact decoded key so a cache hit cannot conceal the broken binding.
 const Common::String fixtureKey=expectedBank+":6";
 for(int i=int(_clips.size())-1;i>=0;--i)if(_clips[i]->key==fixtureKey)_clips.remove_at(i);
 scope.binding.path="sound\\se\\r1\\r11b\\wav\\__missing_garden_shed_diagnostic";
 const SoundWaveBinding *broken=nullptr;
 if(soundCueWaveBinding(source.cues,source.waveBindings,6,broken)!=kSoundWaveBound || !broken)return fail("Garden Shed broken bound-resource fixture was incorrectly reclassified as unbound");
 expected.clear();const bool skipped=prepareOptionalFootstepCue(6,expected);
 scope.restoreBinding();
 if(skipped || expected.empty())return fail("Garden Shed optional preflight silently accepted a broken PRESENT wave binding");
 if(!prepareOptionalFootstepCue(6,error))return fail("Garden Shed original wave542 failed after RAII mapping restoration: "+error);
 if(scope.binding.path!=scope.originalPath)return fail("Garden Shed diagnostic did not restore the exact original resource path");

 // Expected negative decoder fixture, entirely in memory. The native decoder
 // emits its precise 'fmt header is too short' warning for this20-byte input;
 // that expected warning is distinct from an actual missing545 resource error.
 byte malformed[20]={};memcpy(malformed,"RIFF",4);WRITE_LE_UINT32(malformed+4,12);memcpy(malformed+8,"WAVEfmt ",8);
 debug("HD Garden Shed negative WAVE fixture: expecting zero-length fmt rejection");
 Common::ScopedPtr<Audio::SeekableAudioStream> invalid(Audio::makeWAVStream(new Common::MemoryReadStream(malformed,sizeof(malformed)),DisposeAfterUse::YES));
 if(invalid)return fail("Garden Shed malformed in-memory WAVE was accepted by the native decoder");

 if(_roomBank!=expectedBank || _transitions!=transitions)return fail("Garden Shed proof changed room entry rather than checking the existing ADR result");
 if(_music[windSlot].handle!=windHandle || _music[windSlot].target!=71 || !_mixer->isSoundHandleActive(windHandle) || !_mixer->getSoundElapsedTime(windHandle))return fail("Garden Shed actual automatic sg65 stream was absent, restarted or failed native mixer consumption");
 for(const auto &voice:_music)if(voice.path.hasSuffix("\\sg73") && voice.target)return fail("Garden Shed diagnostic activated dormant sg73");
 debug("HD Garden Shed audio: PASS already-entered r11b, %u original audible cue6/7/8 recordings with muted native PCM consumption, actual FSP/MSL selected9 silent without alias, source sg65 target71 active/consumed and sg73 dormant, bound-but-missing strict failure/RAII path restoration, malformed WAVE rejection; original async absent-bank playback and joint/mode integration remain separate",audible);
 error.clear();return true;
}
} }
