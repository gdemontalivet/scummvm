#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/soundwavebindings.h"
#include "engines/reevengi/hd/sound.h"
#include "common/endian.h"
class OriginalSoundWaveBindingsTestSuite:public CxxTest::TestSuite{
 Common::Array<byte> table(const Common::Array<uint> &waves,const Common::Array<Common::String> &names){
  Common::Array<byte>b;b.resize(20+waves.size()*12);memset(b.data(),0,b.size());memcpy(b.data(),"SBKR",4);
  WRITE_LE_UINT32(b.data()+4,4);WRITE_LE_UINT32(b.data()+8,waves.size());WRITE_LE_UINT32(b.data()+12,names.size());WRITE_LE_UINT32(b.data()+16,1);
  for(uint i=0;i<waves.size();++i){WRITE_LE_UINT32(b.data()+20+i*12,0x20000|waves[i]);WRITE_LE_UINT32(b.data()+24+i*12,i);WRITE_LE_UINT32(b.data()+28+i*12,100);}
  for(const auto &name:names){const uint at=b.size();b.resize(at+name.size()+1+80);memset(b.data()+at,0,b.size()-at);memcpy(b.data()+at,name.c_str(),name.size());WRITE_LE_UINT32(b.data()+at+name.size()+1,0x724df879);}
  const uint at=b.size();b.resize(at+8);memset(b.data()+at,0,8);return b;
 }
public:
 void testRetailGardenShedKeepsUnboundFourthVariantAndThreeRealRecordings(){
  using namespace Reevengi::HD;Common::Array<uint>waves;Common::Array<Common::String>names;
  for(uint wave=536;wave<=544;++wave){waves.push_back(wave);names.push_back(Common::String::format("sound\\se\\r1\\r11b\\wav\\%u",wave));}
  Common::Array<SoundWaveBinding>bindings;Common::String error;TS_ASSERT(decodeSoundWaveBindings(table(waves,names),bindings,error));
  Common::Array<SoundCue>cues;for(uint i=0;i<4;++i){SoundCue c;c.id=0x7f400006+i;c.wave=542+i;cues.push_back(c);}
  const SoundWaveBinding *binding=nullptr;
  for(uint i=0;i<3;++i){TS_ASSERT_EQUALS(soundCueWaveBinding(cues,bindings,6+i,binding),kSoundWaveBound);TS_ASSERT(binding);if(binding)TS_ASSERT_EQUALS(binding->path,Common::String::format("sound\\se\\r1\\r11b\\wav\\%u",542+i));}
  TS_ASSERT_EQUALS(soundCueWaveBinding(cues,bindings,9,binding),kSoundWaveUnbound);TS_ASSERT(!binding);
  TS_ASSERT_EQUALS(soundCueWaveBinding(cues,bindings,10,binding),kSoundRequestAbsent);
 }
 void testActualAuthoredAliasesKeepTheirResourcePaths(){
  using namespace Reevengi::HD;Common::Array<uint>waves;waves.push_back(2523);waves.push_back(3676);Common::Array<Common::String>names;
  names.push_back("sound\\se\\r4\\r40c\\wav\\2523_J");names.push_back("sound\\se\\r5\\r511\\wav\\add_se");
  Common::Array<SoundWaveBinding>bindings;Common::String error;TS_ASSERT(decodeSoundWaveBindings(table(waves,names),bindings,error));
  Common::Array<SoundCue>cues;SoundCue c;c.id=0x7f400014;c.wave=2523;cues.push_back(c);c.id=0x7f400018;c.wave=3676;cues.push_back(c);
  const SoundWaveBinding *binding=nullptr;TS_ASSERT_EQUALS(soundCueWaveBinding(cues,bindings,20,binding),kSoundWaveBound);if(binding)TS_ASSERT_EQUALS(binding->path,names[0]);
  TS_ASSERT_EQUALS(soundCueWaveBinding(cues,bindings,24,binding),kSoundWaveBound);if(binding)TS_ASSERT_EQUALS(binding->path,names[1]);
 }
 void testOriginalOpaqueMixingTrailerIsRetainedWithoutEmptyArrayAssumption(){
  using namespace Reevengi::HD;Common::Array<uint>waves;waves.push_back(542);Common::Array<Common::String>names;names.push_back("sound\\se\\r1\\r11b\\wav\\542");
  auto b=table(waves,names);WRITE_LE_UINT32(b.data()+b.size()-8,0x3f800000);WRITE_LE_UINT32(b.data()+b.size()-4,0xcd00);
  Common::Array<SoundWaveBinding>bindings;Common::String error;TS_ASSERT(decodeSoundWaveBindings(b,bindings,error));TS_ASSERT_EQUALS(bindings.size(),1U);
 }
 void testMalformedBankDoesNotPublishPartialBindings(){
  using namespace Reevengi::HD;Common::Array<uint>waves;waves.push_back(542);Common::Array<Common::String>names;names.push_back("sound\\se\\r1\\r11b\\wav\\542");
  const auto valid=table(waves,names);Common::Array<SoundWaveBinding>bindings;SoundWaveBinding retained;retained.wave=77;retained.path="retained";bindings.push_back(retained);Common::String error;
  for(uint variant=0;variant<5;++variant){auto malformed=valid;
   if(variant==0)malformed.resize(malformed.size()-1);
   else if(variant==1)WRITE_LE_UINT32(malformed.data()+24,1); // Invalid descriptor index.
   else if(variant==2)WRITE_LE_UINT32(malformed.data()+20,0x30000|542); // Unsupported record kind.
   else if(variant==3)WRITE_LE_UINT32(malformed.data()+4,3);
   else WRITE_LE_UINT32(malformed.data()+20+12+names[0].size()+1,0); // Wrong resource type.
   TS_ASSERT(!decodeSoundWaveBindings(malformed,bindings,error));TS_ASSERT(!error.empty());TS_ASSERT_EQUALS(bindings.size(),1U);TS_ASSERT_EQUALS(bindings[0].wave,77);
  }
 }
};
