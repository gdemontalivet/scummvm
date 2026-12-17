/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/sound.h"
#include "engines/reevengi/hd/enemy.h"
#include "common/endian.h"
#include "common/system.h"
#include "common/util.h"
namespace Reevengi { namespace HD {

bool SoundSystem::prepareDogAudio(const Common::Array<uint> &cues,Common::String &error){
 // Original4E2E70: C2F17C[9]=0, C2F1B0[0]=9; no secondary+0x40.
 const Common::String path="nativePC/arcPC/sound/se/em/em00.arc";
 if(!_ready || !bank(path,error))return false;
 byte prepared[64]={};
 for(uint cue:cues){
  if(cue>=64){error="Invalid original Cerberus sound cue";return false;}
  const auto sample=clip(path,cue,error);if(!sample || sample->pcm.empty())return false;
  prepared[cue]=1;
 }
 // Publish preparation only after all requested original recordings validate.
 for(uint i=0;i<64;++i)_dogPrepared[i]|=prepared[i];
 error.clear();return true;
}
bool SoundSystem::prepareDogMotionAudio(const EnemyModel &model,Common::String &error){
 if((model.name!="em00" && model.name!="em002") || model.signals.empty()){error="Cerberus motion sound sequence is absent";return false;}
 Common::Array<uint> cues;bool seen[64]={};
 for(const auto &motion:model.signals)for(const auto &marker:motion)if(marker.sound){
  if(marker.sound>64){error="Invalid Cerberus motion sound request";return false;}
  const uint cue=marker.sound-1;if(!seen[cue]){cues.push_back(cue);seen[cue]=true;}
 }
 return prepareDogAudio(cues,error);
}
bool SoundSystem::dogCue(uint cue,byte gain,uint voiceSlot){
 if(!_ready || _paused || cue>=64 || !_dogPrepared[cue] || voiceSlot>=ARRAYSIZE(_dogVoices))return false;
 if(!effect("nativePC/arcPC/sound/se/em/em00.arc",cue,gain,&_dogVoices[voiceSlot]))return false;
 ++_dogAudioRequests;return true;
}
bool SoundSystem::dogMotionCue(uint actor,uint cue,float distance){
 if(!_ready || _paused || actor>=ARRAYSIZE(_dogMotionVoices)/2 || cue>=64 || !_dogPrepared[cue] || !(distance>=0 && distance<1800))return false;
 const byte gain=byte(255*CLIP(1-distance/1800.f,.15f,1.f));
 // Footfalls must not cut off this dog's bark, or another dog's voice.
 if(!effect("nativePC/arcPC/sound/se/em/em00.arc",cue,gain,&_dogMotionVoices[actor*2+(cue<4 ? 0:1)]))return false;
 if(cue<4)++_dogStepRequests;else ++_dogVocalRequests;
 ++_dogAudioRequests;return true;
}
void SoundSystem::stopDogAudio(){for(auto &voice:_dogVoices)_mixer->stopHandle(voice);for(auto &voice:_dogMotionVoices)_mixer->stopHandle(voice);}

// Run in a dedicated headless diagnostic task with dummy SDL audio, never
// the live campaign. No global or user volume changes.
bool SoundSystem::verifyDogAudio(Common::String &error){
 const auto fail=[&](const Common::String &message){error=message;return false;};
 if(!_ready || !_mixer->isReady() || _paused)return fail(Common::String::format("Cerberus proof needs ready unpaused native mixer (ready%u mixer%u paused%u)",uint(_ready),uint(_mixer->isReady()),uint(_paused)));
 struct Scope {SoundSystem &s;Audio::Mixer &m;Audio::SoundHandle sentinel;
  Scope(SoundSystem &ss,Audio::Mixer &mm):s(ss),m(mm){}
  ~Scope(){s.pause(false);s.stopDogAudio();m.stopHandle(sentinel);}
 } scope(*this,*_mixer);
 Common::Array<uint> cues;cues.push_back(11);cues.push_back(45);
 if(!prepareDogAudio(cues,error))return fail("Cerberus cue11/45 preparation failed: "+error);
 const auto sample=clip("nativePC/arcPC/sound/se/em/em00.arc",11,error);
 if(!sample)return fail("Original Cerberus cue11 PCM lookup failed: "+error);
 if(sample->rate!=47901 || sample->stereo || sample->volume!=255 || sample->pcm.size()!=27136)return fail(Common::String::format("Original Cerberus cue11 metadata differs (rate%u stereo%u volume%u bytes%u)",sample->rate,uint(sample->stereo),uint(sample->volume),sample->pcm.size()));
 uint peak=0;for(uint i=0;i+1<sample->pcm.size();i+=2)peak=MAX<uint>(peak,abs(int(READ_LE_INT16(sample->pcm.data()+i))));
 if(peak!=21572)return fail(Common::String::format("Original Cerberus cue11 PCM peak%u differs from21572",peak));
 // The unrelated sentinel survives dog stop and both room cleanup paths.
 Common::Array<byte> silent;silent.resize(22050*2*10);memset(silent.data(),0,silent.size());
 Audio::SeekableAudioStream *sentinel=makeEffectStream(silent,22050,false);if(!sentinel)return fail("Cerberus unrelated silent sentinel stream allocation failed");
 _mixer->playStream(Audio::Mixer::kSFXSoundType,&scope.sentinel,sentinel,-1,0);
 if(!_mixer->isSoundHandleActive(scope.sentinel))return fail("Cerberus unrelated silent sentinel did not acquire a native mixer channel");
 const uint before=_dogAudioRequests;
 if(dogCue(11,0,4))return fail("Cerberus invalid voice slot4 was accepted");
 if(dogCue(64,0))return fail("Cerberus invalid cue64 was accepted");
 if(dogCue(10,0))return fail("Cerberus unprepared cue10 was accepted");
 if(_dogAudioRequests!=before)return fail(Common::String::format("Cerberus rejected requests changed counter from%u to%u",before,_dogAudioRequests));
 if(!dogCue(11,0))return fail("Cerberus prepared cue11 failed to start in event voice slot0");
 const Audio::SoundHandle event=_dogVoices[0];
 if(!_mixer->isSoundHandleActive(event))return fail("Cerberus cue11 request did not acquire an active event mixer handle");
 if(_mixer->getChannelVolume(event)!=0)return fail(Common::String::format("Cerberus event proof channel is not muted (volume%u)",uint(_mixer->getChannelVolume(event))));
 g_system->delayMillis(40);if(!_mixer->getSoundElapsedTime(event))return fail(Common::String::format("Cerberus cue11 native elapsed remains0 after40ms (active%u paused%u)",uint(_mixer->isSoundHandleActive(event)),uint(_paused)));
 pause(true);pause(true);const uint stamp=_mixer->getSoundElapsedTime(event);
 g_system->delayMillis(60);const uint pausedStamp=_mixer->getSoundElapsedTime(event);
 if(stamp!=pausedStamp)return fail(Common::String::format("Cerberus cue11 advanced during repeated pause (%u to%u active%u)",stamp,pausedStamp,uint(_mixer->isSoundHandleActive(event))));
 if(dogCue(11,0))return fail("Cerberus cue11 restarted while SoundSystem was paused");
 if(_dogAudioRequests!=before+1)return fail(Common::String::format("Cerberus paused refusal changed request count (expected%u actual%u)",before+1,_dogAudioRequests));
 pause(false);g_system->delayMillis(40);const uint resumedStamp=_mixer->getSoundElapsedTime(event);
 if(resumedStamp<=stamp)return fail(Common::String::format("Cerberus cue11 did not resume after one unpause following repeated pause (%u to%u active%u paused%u; check recursive mixer pause before SoundSystem idempotency guard)",stamp,resumedStamp,uint(_mixer->isSoundHandleActive(event)),uint(_paused)));
 stopDogAudio();
 if(_mixer->isSoundHandleActive(event))return fail("Cerberus owner-only stop left the event handle active");
 if(!_mixer->isSoundHandleActive(scope.sentinel))return fail("Cerberus owner-only stop interrupted the unrelated sentinel handle");
 // Use authored ~1.99sec cue45 so natural expiry cannot fake room cleanup.
 if(!dogCue(45,0,1))return fail("Cerberus cue45 failed to start in normal-room proof slot1");const Audio::SoundHandle ordinary=_dogVoices[1];
 if(!_mixer->isSoundHandleActive(ordinary))return fail("Cerberus normal-room cue45 request has no active mixer handle");
 if(!enterRoom(1,6,error))return fail("Cerberus normal-room cleanup entry failed: "+error);
 if(_mixer->isSoundHandleActive(ordinary))return fail("Cerberus normal-room entry retained the previous dog handle");
 if(!_mixer->isSoundHandleActive(scope.sentinel))return fail("Cerberus normal-room entry interrupted the unrelated sentinel handle");
 if(!dogCue(45,0,2))return fail("Cerberus cue45 failed to start in custom-room proof slot2");const Audio::SoundHandle custom=_dogVoices[2];
 if(!_mixer->isSoundHandleActive(custom))return fail("Cerberus custom-room cue45 request has no active mixer handle");
 if(!enterCustomRoom(false,error))return fail("Cerberus custom-room cleanup entry failed: "+error);
 if(_mixer->isSoundHandleActive(custom))return fail("Cerberus custom-room entry retained the previous dog handle");
 if(!_mixer->isSoundHandleActive(scope.sentinel))return fail("Cerberus custom-room entry interrupted the unrelated sentinel handle");
 // Live dogs own independent voice/paw channels and share scripted cleanup.
 cues.push_back(0);if(!prepareDogAudio(cues,error))return false;
 for(bool customRoom:{false,true}){
  if(!dogMotionCue(0,45,100) || !dogMotionCue(1,45,400) || !dogMotionCue(0,0,100))return fail("Live Cerberus channels failed to start");
  const auto voice0=_dogMotionVoices[1],voice1=_dogMotionVoices[3],foot=_dogMotionVoices[0];
  if(!_mixer->isSoundHandleActive(voice0) || !_mixer->isSoundHandleActive(voice1) || !_mixer->isSoundHandleActive(foot))return fail("Cerberus paws interrupted a bark or another dog");
  pause(true);const uint time=_mixer->getSoundElapsedTime(voice0),requests=_dogAudioRequests;g_system->delayMillis(60);
  if(_mixer->getSoundElapsedTime(voice0)!=time || dogMotionCue(0,45,100) || requests!=_dogAudioRequests){pause(false);return fail("Live Cerberus voice advanced or submitted while paused");}pause(false);
  if(dogMotionCue(32,45,100) || dogMotionCue(0,64,100) || dogMotionCue(0,45,-1) || dogMotionCue(0,45,1800))return fail("Live Cerberus dispatcher accepted an invalid request");
  if(!(customRoom ? enterCustomRoom(false,error):enterRoom(1,6,error)))return false;
  if(_mixer->isSoundHandleActive(voice0) || _mixer->isSoundHandleActive(voice1) || !_mixer->isSoundHandleActive(scope.sentinel))return fail("Live Cerberus room cleanup leaked a dog or stopped unrelated audio");
 }
 error.clear();return true;
}

bool SoundSystem::prepareRoofedPassageAudio(Common::String &error){
 const Common::String path="nativePC/arcPC/sound/se/eng/r1/r11a.arc";
 for(uint cue:{0x14U,0x15U,0x29U,0x1aU,0x6aU,0x6bU})if(!clip(path,cue,error))return false;
 Common::Array<uint> dog;dog.push_back(0x0b);return prepareDogAudio(dog,error);
}
} }
