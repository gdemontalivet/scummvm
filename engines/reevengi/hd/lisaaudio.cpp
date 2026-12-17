/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/sound.h"
#include "common/debug.h"
#include "common/system.h"
#include <cmath>
namespace Reevengi { namespace HD {
namespace {
const char *const kLisaBank="nativePC/arcPC/sound/se/em/em0a.arc";
}
bool SoundSystem::prepareCabinEncounterAudio(Common::String &error){
 Common::Array<uint> cues;for(uint c:{0x20U,0x29U,0x32U,0x3cU})cues.push_back(c);
 if(!prepareLisaAudio(cues,error))return false;
 for(uint c:{4U,5U,0x14U,0x15U})if(!clip(_roomBank,c,error))return false;
 for(uint c:{0x7cU,0x7dU})if(!clip(_playerCore,c,error))return false;
 for(uint v=0;v<2;++v){Common::Array<byte> data;Common::Array<MusicTrack> tracks;
  if(!readEntry("nativePC/arc/room/st03/r314.arc",Common::String::format("sound\\bgm\\%s\\bgm_%c314_%u",_audioCharacter==1?"jill":"chris",_audioCharacter==1?'J':'C',v),0x167dbbff,data,error)||!decodeMusicTracks(data,tracks,error))return false;
  for(const auto&t:tracks){auto *stream=openMusic(t,error);if(!stream)return false;delete stream;}
 }
 error.clear();return true;
}
bool SoundSystem::cabinEncounterSound(uint source,uint cue,Common::String &error){
 const Common::String path=source==0?_playerCore:source==1?_roomBank:source==2?kLisaBank:"";
 if(path.empty()||!clip(path,cue,error))return false;
 return effect(path,cue);
}
bool SoundSystem::cabinEncounterMusic(uint variant,Common::String &error){
 if(variant>1)return false;
 return roomMusicProfile("nativePC/arc/room/st03/r314.arc",Common::String::format("sound\\bgm\\%s\\bgm_%c314_%u",_audioCharacter==1?"jill":"chris",_audioCharacter==1?'J':'C',variant),error);
}
bool SoundSystem::roomReverb(RoomReverbSetting&out)const{
 if(!_ready||_roomReverbEntries.size()!=126)return false;out=_roomReverb;return true;
}
bool SoundSystem::verifyRoomReverb(Common::String&error)const{
 if(!_ready||_roomReverbEntries.size()!=126){error="Actual room reverb resource is unbound";return false;}
 for(const auto&entry:_roomReverbEntries)if(!std::isfinite(entry.outputGain)||entry.outputGain<0){error="Original reverb runtime output is invalid";return false;}
 RoomReverbSetting cabin,hall,outside,absent;
 if(!selectRoomReverb4E3C60(_roomReverbEntries,3,0x14,cabin)||!selectRoomReverb4E3C60(_roomReverbEntries,1,0,hall)||!selectRoomReverb4E3C60(_roomReverbEntries,3,0x11,outside)||!selectRoomReverb4E3C60(_roomReverbEntries,6,0,absent)||
    cabin.sourceIndex!=78||cabin.preset!=1||fabsf(cabin.outputGain-.5011872053f)>1e-7f||hall.preset!=1||fabsf(hall.outputGain-.1778279394f)>1e-7f||outside.preset!=0||fabsf(outside.outputGain-.2511886358f)>1e-7f||absent.present||absent.preset||absent.outputGain){error="Installed reverb settings do not match their actual source room rows";return false;}
 debug("HD room reverb: PASS actual126 runtime rows; cabin preset1/-6dB, hall1/-15dB, vanes0/-12dB and out-of-table defaults. Mixer wet-bus/DSP binding is separate");error.clear();return true;
}
bool SoundSystem::prepareLisaChildAudio(Common::String&error){
 if(!_ready||!bank(kLisaBank,error))return false;
 const Bank*source=nullptr;for(const auto&b:_banks)if(b.path==kLisaBank)source=&b;
 if(!source||source->cues.empty()){error="Lisa child em0a source SRQR is unbound";return false;}
 // Original family9 differs from em0a primary19:4E0E20 adds40(hex).
 // Read the actual bank rather than invent a parent's substitute recording.
 for(const auto&cue:source->cues)if((cue.id&0xffff)>=64&&cue.wave!=65535){error="Lisa child bank contains a reached alternate recording without its spatial owner";return false;}
 _lisaChildBankBound=true;error.clear();return true;
}
bool SoundSystem::lisaChildCue(uint cue,const Math::Vector3d&position,bool&miss){
 if(cue>=64||!_ready||_paused||!_lisaChildBankBound||!std::isfinite(position.x())||!std::isfinite(position.y())||!std::isfinite(position.z()))return false;
 const uint32 routed=uint32(cue)+0x40;const Bank*source=nullptr;for(const auto&b:_banks)if(b.path==kLisaBank)source=&b;if(!source)return false;
 for(const auto&c:source->cues)if((c.id&0xffff)==routed&&c.wave!=65535)return false;
 ++_lisaChildRequests;++_lisaChildMisses;miss=true;return true; //Actual SRQR lookup miss, not a submitted mixer voice.
}
bool SoundSystem::prepareLisaAudio(const Common::Array<uint> &cues,Common::String &error) {
 // Original4e2e70: C2F17C[19]=0A, C2F1B0[0A]=19. Selector0A does
 // not enable the secondary+40 bank;4e0e20 uses the exact request ID.
 if(!_ready || !bank(kLisaBank,error))return false;
 byte prepared[64]={};
 for(uint cue:cues){
  if(cue>=64){error="Invalid original Lisa sound request";return false;}
  const auto sample=clip(kLisaBank,cue,error);
  if(!sample || sample->pcm.empty())return false;
  prepared[cue]=1;
 }
 for(uint i=0;i<64;++i)_lisaPrepared[i]|=prepared[i];
 error.clear();return true;
}
bool SoundSystem::lisaCue(uint cue,byte gain,uint voiceSlot) {
 if(!_ready || _paused || cue>=64 || !_lisaPrepared[cue] || voiceSlot>=ARRAYSIZE(_lisaVoices))return false;
 if(!effect(kLisaBank,cue,gain,&_lisaVoices[voiceSlot]))return false;
 ++_lisaAudioRequests;return true;
}
void SoundSystem::stopLisaAudio(){for(auto &voice:_lisaVoices)_mixer->stopHandle(voice);}

// Dedicated silent diagnostic: all submitted voices have gain0. This proves
// actual recording/mixer ownership, not source MSL FIFO or spatial dispatch.
bool SoundSystem::verifyLisaAudio(Common::String &error) {
 const auto fail=[&](const Common::String &message){error=message;return false;};
 if(!_ready || !_mixer->isReady() || _paused)return fail("Lisa audio proof requires a ready, unpaused native mixer");
 struct Scope {
  SoundSystem &s;Audio::Mixer &m;Audio::SoundHandle sentinel;
  Scope(SoundSystem &ss,Audio::Mixer &mm):s(ss),m(mm){}
  ~Scope(){s.pause(false);s.stopLisaAudio();m.stopHandle(sentinel);}
 } scope(*this,*_mixer);
 // All40 sparse requests in the installed em0a SRQR have authored WAV
 // bindings. The holes are not silent recordings or invented aliases.
 const uint original[]={0,1,2,3,8,14,18,19,23,32,33,34,35,36,37,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63};
 Common::Array<uint> cues;for(uint cue:original)cues.push_back(cue);
 if(!prepareLisaAudio(cues,error))return false;
 const uint before=_lisaAudioRequests;
 if(lisaCue(64,0) || lisaCue(4,0) || lisaCue(0,0,4) || _lisaAudioRequests!=before)return fail("Lisa invalid cue/voice request was accepted or changed accounting");
 uint64 bytes=0;
 for(uint cue:cues){
  const auto sample=clip(kLisaBank,cue,error);
  if(!sample || !sample->rate || sample->pcm.empty())return fail("Lisa original PCM recording is absent");
  bytes+=sample->pcm.size();
  if(!lisaCue(cue,0) || !_mixer->isSoundHandleActive(_lisaVoices[0]) || _mixer->getChannelVolume(_lisaVoices[0])!=0)return fail("Lisa authored request failed to acquire a silent native mixer voice");
  stopLisaAudio();
 }
 Common::Array<byte> silence;silence.resize(22050*2*10);memset(silence.data(),0,silence.size());
 auto *stream=makeEffectStream(silence,22050,false);if(!stream)return fail("Lisa unrelated sentinel allocation failed");
 _mixer->playStream(Audio::Mixer::kSFXSoundType,&scope.sentinel,stream,-1,0);
 if(!_mixer->isSoundHandleActive(scope.sentinel))return fail("Lisa unrelated sentinel has no native mixer voice");
 // Cabin100's explicit bank2/3c is a real long recording, so natural
 // expiry cannot masquerade as pause or room cleanup.
 if(!lisaCue(0x3c,0,1))return fail("Lisa Cabin encounter request3c did not play");
 const auto voice=_lisaVoices[1];
 g_system->delayMillis(40);const uint stamp=_mixer->getSoundElapsedTime(voice);
 if(!stamp)return fail("Lisa native playback clock did not advance");
 pause(true);pause(true);const uint pausedStamp=_mixer->getSoundElapsedTime(voice);
 g_system->delayMillis(60);
 if(_mixer->getSoundElapsedTime(voice)!=pausedStamp || lisaCue(0x3c,0))return fail("Lisa repeated pause failed to freeze/refuse playback");
 pause(false);g_system->delayMillis(40);
 if(_mixer->getSoundElapsedTime(voice)<=pausedStamp)return fail("Lisa native playback did not resume after repeated pause");
 stopLisaAudio();
 if(_mixer->isSoundHandleActive(voice) || !_mixer->isSoundHandleActive(scope.sentinel))return fail("Lisa owner stop leaked its voice or stopped unrelated audio");
 if(!lisaCue(0x3c,0,2))return fail("Lisa normal-room cleanup fixture did not play");const auto ordinary=_lisaVoices[2];
 if(!enterRoom(1,6,error) || _mixer->isSoundHandleActive(ordinary) || !_mixer->isSoundHandleActive(scope.sentinel))return fail("Lisa normal-room entry did not conserve independent audio owners");
 if(!lisaCue(0x3c,0,3))return fail("Lisa custom-room cleanup fixture did not play");const auto custom=_lisaVoices[3];
 if(!enterCustomRoom(false,error) || _mixer->isSoundHandleActive(custom) || !_mixer->isSoundHandleActive(scope.sentinel))return fail("Lisa custom-room entry did not conserve independent audio owners");
 if(_lisaAudioRequests!=before+43)return fail("Lisa native request accounting differs");
 debug("HD Lisa audio: PASS all40 original em0a sparse requests (%llu decoded PCM bytes), exact family19 bank with no+40 alias, gain0 native mixer voices, repeated pause/resume and owner/normal/custom-room cleanup. Source MSL FIFO, child identities and spatial dispatch remain separate",(unsigned long long)bytes);
 error.clear();return true;
}
} }
