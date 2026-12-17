/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/soundwavebindings.h"
#include "engines/reevengi/hd/sound.h"
#include "common/endian.h"
namespace Reevengi { namespace HD {
bool decodeSoundWaveBindings(const Common::Array<byte> &data,Common::Array<SoundWaveBinding> &bindings,Common::String &error){
 error="Malformed or unsupported original SE SBKRv4 wave bindings";
 if(data.size()<28 || memcmp(data.data(),"SBKR",4) || READ_LE_UINT32(data.data()+4)!=4 || READ_LE_UINT32(data.data()+16)!=1)return false;
 const uint keys=READ_LE_UINT32(data.data()+8),paths=READ_LE_UINT32(data.data()+12);
 const uint64 begin=20+uint64(keys)*12;
 if(keys>65536 || paths>65536 || begin>data.size())return false;
 Common::Array<Common::String> names;uint at=uint(begin);
 for(uint i=0;i<paths;++i){
  if(at>=data.size())return false;
  const byte *nul=(const byte *)memchr(data.data()+at,0,MIN<uint>(1025,data.size()-at));
  if(!nul)return false;const uint end=uint(nul-data.data());
  // Each concrete WAV descriptor stores a nul-terminated resource path,
  // then an80-byte payload whose first word is the resource type.
  if(uint64(end)+1+80>data.size() || READ_LE_UINT32(nul+1)!=0x724df879)return false;
  Common::String name((const char *)data.data()+at,(const char *)nul);
  if(!name.hasPrefix("sound\\se\\") || name.size()>1024)return false;
  names.push_back(name);at=end+1+80;
 }
 // The concrete bank has an8-byte trailer. Its global mixing fields are
 // deliberately uninterpreted here; do not mistake them for empty arrays.
 if(uint64(at)+8!=data.size())return false;
 Common::Array<SoundWaveBinding> parsed;
 for(uint i=0;i<keys;++i){
  const byte *p=data.data()+20+i*12;const uint key=READ_LE_UINT32(p),index=READ_LE_UINT32(p+4);
  if((key>>16)!=2 || index>=names.size())return false;
  const uint16 wave=uint16(key);
  for(const auto &old:parsed)if(old.wave==wave)return false;
  SoundWaveBinding item;item.wave=wave;item.path=names[index];parsed.push_back(item);
 }
 bindings=parsed;error.clear();return true;
}
SoundWaveBindingState soundCueWaveBinding(const Common::Array<SoundCue> &cues,const Common::Array<SoundWaveBinding> &bindings,uint cue,const SoundWaveBinding *&binding){
 binding=nullptr;const SoundCue *request=nullptr;
 for(const auto &entry:cues)if(entry.id==(0x7f400000U|cue))request=&entry;
 if(!request)return kSoundRequestAbsent;
 if(request->wave==65535)return kSoundWaveUnbound;
 for(const auto &entry:bindings)if(entry.wave==request->wave){binding=&entry;return kSoundWaveBound;}
 return kSoundWaveUnbound;
}
} }
