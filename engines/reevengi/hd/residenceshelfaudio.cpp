/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sound.h"
namespace Reevengi { namespace HD {
bool SoundSystem::prepareResidenceShelfAudio(uint character,Common::String&error){
 if(!_ready||character>1||_roomBank!="nativePC/arcPC/sound/se/eng/r4/r406.arc"){error="Residence shelf audio has no current room/player owner";return false;}
 if(!clip(_roomBank,0x14,error))return false;
 Common::Array<uint> automatic[2];Common::Array<byte> volumes[2];
 for(uint variant=0;variant<2;++variant){Common::Array<byte> bytes;
  const auto resource=Common::String::format("sound\\bgm\\%s\\bgm_%c406_%u",character?"jill":"chris",character?'J':'C',variant);
  if(!readEntry("nativePC/arc/room/st04/r406.arc",resource,0x167dbbff,bytes,error)||!decodeMusicTracks(bytes,_shelfMusicTracks[variant],error)||!decodeRoomMusicRequests(bytes,_shelfMusicRequests[variant],error)||!automaticRoomMusic(bytes,automatic[variant],volumes[variant],error))return false;
  if(_shelfMusicTracks[variant].size()!=2||_shelfMusicRequests[variant].size()!=4)return false;
  for(const auto&track:_shelfMusicTracks[variant]){auto*stream=openMusic(track,error);if(!stream)return false;delete stream;}
 }
 _shelfMusicCharacter=character;_shelfBoundVariant=_shelfSelectors[character];_shelfMusicBound=true;
 for(auto&voice:_shelfMusicVoices)voice=Audio::SoundHandle();
 for(uint n=0;n<automatic[_shelfBoundVariant].size();++n){const uint stream=automatic[_shelfBoundVariant][n];
  bool bound=false;for(const auto&request:_shelfMusicRequests[_shelfBoundVariant])if(request.activity==1&&request.stream==int32(stream)&&request.id<4){
   if(!music(_shelfMusicTracks[_shelfBoundVariant][stream],volumes[_shelfBoundVariant][n],error,false,&_shelfMusicVoices[request.id]))return false;bound=true;
  }if(!bound){error="Residence automatic music request has no source slot";return false;}
 }
 error.clear();return true;
}
bool SoundSystem::residenceShelfSelector(uint offset,uint value,Common::String&error){
 if(!_shelfMusicBound||value>1||(offset!=0x5c8e4&&offset!=0x5c8e8)){error="Invalid original Residence music selector write";return false;}
 //These are distinct retained profile selectors. A write does not restart
 //or rebind the already loaded current-room slot descriptors at5C71C/5C730.
 _shelfSelectors[offset==0x5c8e4?0:1]=value;error.clear();return true;
}
bool SoundSystem::residenceShelfMusic(uint slot,bool stop,uint milliseconds,Common::String&error){
 if(!_shelfMusicBound||slot>=4||(stop?milliseconds!=3000:milliseconds!=0)){error="Unsupported Residence source music slot operation";return false;}
 const RoomMusicRequest *selected=nullptr;for(const auto&r:_shelfMusicRequests[_shelfBoundVariant])if(r.id==slot)selected=&r;
 if(!selected){error="Residence source music slot is absent";return false;}
 if(!selected->activity){error.clear();return true;} //Actual inactive descriptor4E3DC0 gate.
 if(stop){
  for(auto&voice:_music)if(voice.handle==_shelfMusicVoices[slot]&&_mixer->isSoundHandleActive(voice.handle)){voice.target=0;voice.fadeMs=voice.volume>0?milliseconds*255.f/voice.volume:milliseconds;}
  error.clear();return true;
 }
 if(_mixer->isSoundHandleActive(_shelfMusicVoices[slot])){error.clear();return true;}
 return music(_shelfMusicTracks[_shelfBoundVariant][selected->stream],selected->volume,error,false,&_shelfMusicVoices[slot]);
}
} }
