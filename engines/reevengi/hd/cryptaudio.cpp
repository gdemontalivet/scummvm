/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/sound.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/system.h"
#include "audio/decoders/raw.h"
namespace Reevengi { namespace HD {
void SoundSystem::stopForestEnvironment(){
 _mixer->stopHandle(_forestWater);for(auto &voice:_forestHowls)_mixer->stopHandle(voice);
 _forestEnvironment=false;_forestHowlWait=0;
}
bool SoundSystem::startForestEnvironment(Common::String &error){
 // r311 event101/63ae60 binds room cue14 at(-379,538,-635).
 for(uint cue:{0x14U,0x6aU,0x6bU})if(!clip(_roomBank,cue,error))return false;
 const auto sample=clip(_roomBank,0x14,error);auto *raw=makeEffectStream(sample->pcm,sample->rate,sample->stereo);if(!raw)return false;
 _mixer->playStream(Audio::Mixer::kSFXSoundType,&_forestWater,Audio::makeLoopingAudioStream(raw,0),-1,sample->volume);
 if(_paused)_mixer->pauseHandle(_forestWater,true);
 _forestEnvironment=true;_forestHowlWait=0;return true;
}
void SoundSystem::updateForestEnvironment(uint elapsed,const Math::Vector3d &listener){
 if(!_forestEnvironment || _paused || !elapsed)return;
 const float distance=(listener-Math::Vector3d(-379,538,-635)).length();Common::String error;const auto water=clip(_roomBank,0x14,error);
 if(water)_mixer->setChannelVolume(_forestWater,uint(water->volume)*CLIP<int>(int(255*400/(distance+200)),24,255)/255);
 _forestHowlWait-=MIN<uint>(elapsed,100)*.03f;if(_forestHowlWait>0)return;
 // Original r311 event100/63a7a0: selectors0/1 request6a/6b,
 // selector2 is quiet; selector3 uses another word; wait90 source units.
 const auto word=[&](){uint32 x=_cryptAmbientRandom;x^=x<<13;x^=x>>17;x^=x<<5;_cryptAmbientRandom=x;return x;};
 const uint32 random=word();const int cue=cryptHowlCue(random,((random>>4)&3)==3 ? word():0);
 // Independent slots allow successive distant calls to finish naturally.
 if(cue>=0 && effect(_roomBank,cue,255,&_forestHowls[_forestHowlsPlayed%4]))++_forestHowlsPlayed;
 _forestHowlWait=90;
}
bool SoundSystem::verifyForestEnvironment(Common::String &error){
 if(!_forestEnvironment || !_mixer->isSoundHandleActive(_forestWater)){error="Forest water loop is absent";return false;}
 for(uint cue:{0x14U,0x6aU,0x6bU}){const auto sample=clip(_roomBank,cue,error);if(!sample || !sample->volume)return false;
  uint peak=0;for(uint i=0;i+1<sample->pcm.size();i+=2)peak=MAX<uint>(peak,abs(int(READ_LE_INT16(sample->pcm.data()+i))));
  if(peak<100){error="Original forest ambience sample is silent";return false;}
  debug("HD forest PCM cue%02x peak%u gain%u",cue,peak,sample->volume);
 }
 MusicSlot *wind=nullptr;for(auto &voice:_music)if(voice.path.hasSuffix("\\sg65") && voice.target && _mixer->isSoundHandleActive(voice.handle))wind=&voice;
 if(!wind || wind->target!=71){error="Original forest wind stream/gain is absent";return false;}
 const Math::Vector3d near(-379,538,-635);updateForestEnvironment(100,near);const uint loud=_mixer->getChannelVolume(_forestWater);
 updateForestEnvironment(100,Math::Vector3d(1000,0,-2000));if(_mixer->getChannelVolume(_forestWater)>=loud)return false;
 for(uint i=0;i<6;++i)update(100);g_system->delayMillis(100);
 if(!_mixer->getSoundElapsedTime(_forestWater) || !_mixer->getSoundElapsedTime(wind->handle)){error="Forest wind/water did not reach the mixer";return false;}
 const uint at=_mixer->getSoundElapsedTime(_forestWater);pause(true);const float wait=_forestHowlWait;g_system->delayMillis(60);updateForestEnvironment(100,near);
 if(at!=_mixer->getSoundElapsedTime(_forestWater) || wait!=_forestHowlWait){pause(false);return false;}pause(false);
 const uint before=_forestHowlsPlayed;for(uint i=0;i<600 && _forestHowlsPlayed<before+2;++i)updateForestEnvironment(100,near);
 if(_forestHowlsPlayed<before+2){error="Forest howl callback never repeated";return false;}
 // Both original howl wave variants must actually be consumed, not only queued.
 for(uint cue:{0x6aU,0x6bU})if(!effect(_roomBank,cue,255,&_forestHowls[cue==0x6b]))return false;
 g_system->delayMillis(100);for(uint i=0;i<2;++i)if(!_mixer->getSoundElapsedTime(_forestHowls[i]))return false;
 if(!enterRoom(1,6,error) || _mixer->isSoundHandleActive(_forestWater))return false;
 for(auto &voice:_forestHowls)if(_mixer->isSoundHandleActive(voice))return false;
 if(!enterRoom(3,0x11,error))return false;
 debug("HD forest environment audio: PASS original sg65 wind, room14 water loop/distance gain,6a/6b howls,90-unit callbacks, mixer consumption, pause and exit/re-entry cleanup");return true;
}
void SoundSystem::updateOutdoorEnvironment(uint elapsed){
 if(!_balconyEnvironment || _paused || !elapsed)return;
 _outdoorWait-=MIN<uint>(elapsed,100)*.03f;if(_outdoorWait>0)return;
 // r203 event112 (613cc0): room-bank6a/6b, then a60/90-unit
 // wait and a separate one-unit callback. Use an ambience-only RNG so
 // hearing a call cannot change weapon damage or encounter decisions.
 const auto word=[&](){uint32 x=_cryptAmbientRandom;x^=x<<13;x^=x>>17;x^=x<<5;_cryptAmbientRandom=x;return x;};
 const uint cue=0x6a+((word()>>4)&1);
 if(effect(_roomBank,cue,255,&_outdoorVoice))++_outdoorSoundsPlayed;
 _outdoorWait=((word()&0x10) ? 60 : 90)+1;
}
bool SoundSystem::verifyOutdoorAudio(Common::String &error){
 if(!_balconyEnvironment){error="Outdoor room callback is not bound";return false;}
 for(uint cue:{0x6aU,0x6bU}){
  const auto sample=clip(_roomBank,cue,error);if(!sample || !sample->volume)return false;
  uint peak=0;for(uint i=0;i+1<sample->pcm.size();i+=2)peak=MAX<uint>(peak,abs(int(READ_LE_INT16(sample->pcm.data()+i))));
  if(peak<100){error="Original outdoor cue is silent";return false;}
 }
 const uint before=_outdoorSoundsPlayed;updateOutdoorEnvironment(100);
 if(_outdoorSoundsPlayed!=before+1 || _outdoorWait<61 || _outdoorWait>91)return false;
 g_system->delayMillis(100);const uint at=_mixer->getSoundElapsedTime(_outdoorVoice);if(!at)return false;
 pause(true);const float wait=_outdoorWait;g_system->delayMillis(60);updateOutdoorEnvironment(100);
 if(at!=_mixer->getSoundElapsedTime(_outdoorVoice) || wait!=_outdoorWait){pause(false);return false;}pause(false);
 for(uint i=0;i<32;++i)updateOutdoorEnvironment(100);
 if(_outdoorSoundsPlayed<before+2){error="Outdoor callback did not repeat";return false;}
 if(!enterRoom(1,6,error) || _mixer->isSoundHandleActive(_outdoorVoice))return false;
 // Representative initial profiles in every previously skipped stage.
 for(uint stage:{3U,4U,5U}){
  if(!enterRoom(stage,stage==5 ? 2 : 0,error))return false;
  const char *suffix=stage==5 ? "\\sg1d" : "\\sg65";bool active=false;
  for(const auto &voice:_music)if(voice.path.hasSuffix(suffix) && voice.target && _mixer->isSoundHandleActive(voice.handle))active=true;
  if(!active){error="Later-stage automatic ambience did not reach the mixer";return false;}
 }
 debug("HD outdoor audio: PASS: original r203 event112 cues6a/6b, authored61/91-unit callbacks, mixer consumption, pause and room-exit cleanup");
 return enterRoom(2,3,error);
}
void SoundSystem::stopCryptEnvironment(){
 for(auto &voice:_cryptMachinery)_mixer->stopHandle(voice);
 for(auto &voice:_cryptHowls)_mixer->stopHandle(voice);
 _cryptRoom=false;_cryptSoundMaps.clear();_cryptHowlWait=0;
}
void SoundSystem::updateCryptEnvironment(uint cut,uint elapsed){
 if(!_cryptRoom || _paused)return;
 for(uint i=0;i<2;++i){RoomSoundSetting setting;
  if(i>=_cryptSoundMaps.size() || !roomSoundSetting(_cryptSoundMaps[i],cut,setting))continue;
  Common::String error;const auto sample=clip(_roomBank,_cryptSoundMaps[i].cue,error);if(!sample)continue;
  const byte gain=setting.gainDb<=-96 ? 0 : byte(CLIP<int>(int(sample->volume*pow(10.,setting.gainDb/20.)),0,255));
  _mixer->setChannelVolume(_cryptMachinery[i],gain);
  _mixer->setChannelBalance(_cryptMachinery[i],CLIP((int(setting.pan)-64)*2,-127,127));
 }
 // Source607080 scales sg64/sg6c by80% outside,40% on stair cut9,
 // zero in cuts10..13. Dormant streams are never implicitly started.
 const uint percentages[]={80,80,80,80,80,80,80,80,80,40,0,0,0,0,80};
 const uint percent=cut<ARRAYSIZE(percentages) ? percentages[cut] : 0;
 for(auto &voice:_music)if(voice.path.hasSuffix("\\sg64") || voice.path.hasSuffix("\\sg6c"))voice.target=voice.fullVolume*percent/100;
 if(!elapsed)return;
 float remaining=MIN<uint>(elapsed,100)*.03f;
 const auto ambientWord=[&](){uint32 x=_cryptAmbientRandom;x^=x<<13;x^=x>>17;x^=x<<5;_cryptAmbientRandom=x;return x;};
 while(remaining>0){
  if(_cryptHowlWait>0){const float used=MIN(remaining,_cryptHowlWait);remaining-=used;_cryptHowlWait-=used;if(_cryptHowlWait>0)break;}
  const uint32 word=ambientWord();
  if(cut!=0){_cryptHowlWait=1;continue;}
  const int cue=cryptHowlCue(word,((word>>4)&3)==3 ? ambientWord() : 0);
  // Native ambience uses an independent stream of random words. The retail
  // room task shares campaign RNG and has separate90+1-unit callbacks.
  // Preserve its interval/distribution here without perturbing combat RNG.
  if(cue>=0){auto &voice=_cryptHowls[cue==0x6b];if(!_mixer->isSoundHandleActive(voice) && effect(_roomBank,cue,255,&voice))++_cryptHowlsPlayed;}
  _cryptHowlWait=91;
 }
}
bool SoundSystem::verifyCryptAudio(Common::String &error){
 if(!_cryptRoom || _cryptSoundMaps.size()!=2){error="Crypt environment was not initialized";return false;}
 for(uint cue:{0x1cU,0x3eU,0x6aU,0x6bU}){const auto sample=clip(_roomBank,cue,error);if(!sample || !sample->volume)return false;
  uint peak=0;for(uint i=0;i+1<sample->pcm.size();i+=2)peak=MAX<uint>(peak,abs(int(READ_LE_INT16(sample->pcm.data()+i))));
  if(peak<100){error="Original crypt environment sample is silent";return false;}
  debug("HD crypt PCM cue%02x peak%u gain%u",cue,peak,sample->volume);
 }
 uint layers=0;for(const auto &voice:_music)if(_mixer->isSoundHandleActive(voice.handle) && (voice.path.hasSuffix("\\sg65") || voice.path.hasSuffix("\\sg6c") || voice.path.hasSuffix("\\sg54")))++layers;
 if(layers!=3){error="Crypt automatic room streams were evicted during transition";return false;}
 RoomSoundSetting a,b;
 if(!roomSoundSetting(_cryptSoundMaps[0],0,a) || a.gainDb!=-96 || !roomSoundSetting(_cryptSoundMaps[0],10,a) || a.pan!=52 || !roomSoundSetting(_cryptSoundMaps[1],11,b) || b.pan!=90)return false;
 for(uint cut=0;cut<24;++cut){updateCryptEnvironment(cut,0);
  for(uint i=0;i<2;++i){RoomSoundSetting setting;if(!roomSoundSetting(_cryptSoundMaps[i],cut,setting))return false;
   const auto sample=clip(_roomBank,_cryptSoundMaps[i].cue,error);if(!sample)return false;
   const byte expected=setting.gainDb<=-96 ? 0 : byte(CLIP<int>(int(sample->volume*pow(10.,setting.gainDb/20.)),0,255));
   if(_mixer->getChannelVolume(_cryptMachinery[i])!=expected || _mixer->getChannelBalance(_cryptMachinery[i])!=CLIP((int(setting.pan)-64)*2,-127,127)){error="Camera-specific machinery volume/pan did not reach the mixer";return false;}
  }
 }
 updateCryptEnvironment(10,0);for(uint i=0;i<6;++i)update(100);
 bool retained=false;for(const auto &voice:_music)if(voice.path.hasSuffix("\\sg6c"))retained=_mixer->isSoundHandleActive(voice.handle) && !voice.volume && !voice.target;
 if(!retained){error="Interior camera mute retired the outdoor environment stream";return false;}
 updateCryptEnvironment(0,0);for(uint i=0;i<6;++i)update(100);
 bool restored=false;for(const auto &voice:_music)if(voice.path.hasSuffix("\\sg6c"))restored=_mixer->isSoundHandleActive(voice.handle) && voice.volume>0;
 if(!restored){error="Returning outdoors failed to restore environmental audio";return false;}
 updateCryptEnvironment(10,0);g_system->delayMillis(120);
 for(auto &voice:_cryptMachinery)if(!_mixer->isSoundHandleActive(voice) || !_mixer->getSoundElapsedTime(voice)){error="Native mixer did not consume both machinery loops";return false;}
 const uint32 first=_mixer->getSoundElapsedTime(_cryptMachinery[0]),second=_mixer->getSoundElapsedTime(_cryptMachinery[1]);
 pause(true);const float wait=_cryptHowlWait;g_system->delayMillis(70);updateCryptEnvironment(0,100);
 if(first!=_mixer->getSoundElapsedTime(_cryptMachinery[0]) || second!=_mixer->getSoundElapsedTime(_cryptMachinery[1]) || wait!=_cryptHowlWait){pause(false);error="Crypt ambience advanced during pause";return false;}pause(false);
 const uint before=_cryptHowlsPlayed;
 updateCryptEnvironment(10,100);if(_cryptHowlsPlayed!=before){error="Outdoor howl played inside the crypt";return false;}
 for(uint i=0;i<100 && _cryptHowlsPlayed==before;++i)updateCryptEnvironment(0,100);
 if(_cryptHowlsPlayed==before){error="Original outdoor howl callback never fired";return false;}
 for(uint cue:{0x6aU,0x6bU})if(!effect(_roomBank,cue,255,&_cryptHowls[cue==0x6b]))return false;
 g_system->delayMillis(100);for(auto &voice:_cryptHowls)if(!_mixer->getSoundElapsedTime(voice)){error="Native mixer did not consume howl PCM";return false;}
 if(!enterRoom(1,6,error))return false;
 for(auto &voice:_cryptMachinery)if(_mixer->isSoundHandleActive(voice)){error="Crypt machinery leaked into the next room";return false;}
 for(auto &voice:_cryptHowls)if(_mixer->isSoundHandleActive(voice)){error="Crypt howl leaked into the next room";return false;}
 for(uint i=0;i<6;++i)update(100);
 for(const auto &voice:_music)if((voice.path.hasSuffix("\\sg6c") || voice.path.hasSuffix("\\sg54")) && _mixer->isSoundHandleActive(voice.handle)){error="Crypt background stream survived its room-exit fade";return false;}
 if(!enterRoom(1,0x0b,error) || !enterCustomRoom(false,error))return false;
 for(auto &voice:_cryptMachinery)if(_mixer->isSoundHandleActive(voice)){error="Crypt machinery leaked into a custom room";return false;}
 debug("HD crypt audio: PASS: original two machinery loops/RMS pan and gain; three automatic ambience streams, original howl samples/cut gate, mixer playback and pause");return true;
}
} }
