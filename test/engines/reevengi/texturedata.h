#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/texturedata.h"
#include "engines/reevengi/hd/sampler.h"
class HDTextureDataTestSuite:public CxxTest::TestSuite {
	Common::Array<byte> cube() {
		Common::Array<byte>b;b.resize(484);memset(b.data(),0xcc,b.size());memcpy(b.data(),"TEX\0",4);
		WRITE_LE_UINT32(b.data()+4,0x6000209d);WRITE_LE_UINT32(b.data()+8,3|(8<<6)|(8<<19));WRITE_LE_UINT32(b.data()+12,6|(20<<8)|(1<<16));
		const uint starts[]={196,228,236,244,276,284,292,324,332,340,372,380,388,420,428,436,468,476};
		for(uint i=0;i<18;++i)WRITE_LE_UINT32(b.data()+124+i*4,starts[i]);return b;
	}
	Common::Array<byte> sampler(uint32 flags) {
		Common::Array<byte>b;b.resize(32);memset(b.data(),0,32);WRITE_LE_UINT32(b.data(),flags);WRITE_LE_UINT32(b.data()+12,0x7f7fffff);return b;
	}
public:
	void testCubePreservesOriginalFaceOrderMipSpansMetadataAndImmutableOwnership() {
		using namespace Reevengi::HD;auto b=cube();TextureImage image;Common::String error;TS_ASSERT(decodeTextureImage(b,image,error));
		TS_ASSERT_EQUALS(image.faces,6U);TS_ASSERT_EQUALS(image.mipCount,3U);TS_ASSERT_EQUALS(image.mips.size(),18U);
		TS_ASSERT_EQUALS(image.mips[0].offset,196U);TS_ASSERT_EQUALS(image.mips[0].size,32U);TS_ASSERT_EQUALS(image.mips[0].rowPitch,16U);
		TS_ASSERT_EQUALS(image.mips[3].face,1U);TS_ASSERT_EQUALS(image.mips[3].level,0U);TS_ASSERT_EQUALS(image.mips[3].offset,244U);
		TS_ASSERT_EQUALS(image.mips[17].face,5U);TS_ASSERT_EQUALS(image.mips[17].width,2U);TS_ASSERT_EQUALS(image.mips[17].offset,476U);TS_ASSERT_EQUALS(image.mips[17].size,8U);
		b[16]=0;b[196]=0;TS_ASSERT_EQUALS((*image.bytes)[16],0xcc);TS_ASSERT_EQUALS((*image.bytes)[196],0xcc);
		auto copy=image;TS_ASSERT_EQUALS(copy.bytes.get(),image.bytes.get());
	}
	void testPartialBC3BlocksAndUncompressedStorageRetainTheirSerializedBytes() {
		using namespace Reevengi::HD;Common::Array<byte>b;b.resize(104);memset(b.data(),0,b.size());memcpy(b.data(),"TEX\0",4);
		WRITE_LE_UINT32(b.data()+4,0x2000209d);WRITE_LE_UINT32(b.data()+8,2|(7<<6)|(5<<19));WRITE_LE_UINT32(b.data()+12,1|(31<<8)|(1<<16));WRITE_LE_UINT32(b.data()+16,24);WRITE_LE_UINT32(b.data()+20,88);
		TextureImage image;Common::String error;TS_ASSERT(decodeTextureImage(b,image,error));TS_ASSERT_EQUALS(image.storage,kTextureBC3);TS_ASSERT_EQUALS(image.mips[0].rowPitch,32U);TS_ASSERT_EQUALS(image.mips[0].rows,2U);TS_ASSERT_EQUALS(image.mips[1].size,16U);
		b[13]=43;TS_ASSERT(decodeTextureImage(b,image,error));TS_ASSERT_EQUALS(image.storage,kTextureBC3);
		b.resize(148);WRITE_LE_UINT32(b.data()+8,1|(8<<6)|(4<<19));b[13]=40;WRITE_LE_UINT32(b.data()+16,20);
		TS_ASSERT(decodeTextureImage(b,image,error));TS_ASSERT_EQUALS(image.storage,kTextureBGRA8);TS_ASSERT_EQUALS(image.mips[0].rowPitch,32U);TS_ASSERT_EQUALS(image.mips[0].size,128U);
		b[13]=14;WRITE_LE_UINT32(b.data()+20,0xff800000);TS_ASSERT(decodeTextureImage(b,image,error));TS_ASSERT_EQUALS(image.storage,kTextureR32F);TS_ASSERT_EQUALS(READ_LE_UINT32(image.bytes->data()+20),0xff800000U);
	}
	void testMalformedLateMipAndCubeHeadersNeverReplaceAnExistingImage() {
		using namespace Reevengi::HD;TextureImage image;Common::String error;TS_ASSERT(decodeTextureImage(cube(),image,error));const auto old=image.bytes;
		for(uint mode=0;mode<9;++mode){auto b=cube();switch(mode){
		case 0:WRITE_LE_UINT32(b.data()+124+17*4,0xffffffffU);break;
		case 1:WRITE_LE_UINT32(b.data()+124+17*4,468);break;
		case 2:b.pop_back();break;
		case 3:WRITE_LE_UINT32(b.data()+124,16);break;
		case 4:b[12]=1;break;
		case 5:WRITE_LE_UINT32(b.data()+8,3|(8<<6)|(7<<19));break;
		case 6:b[5]=0xa0;break;
		case 7:b[13]=18;break;
		case 8:WRITE_LE_UINT32(b.data()+8,5|(8<<6)|(8<<19));break;}
		TS_ASSERT(!decodeTextureImage(b,image,error));TS_ASSERT_EQUALS(image.bytes.get(),old.get());TS_ASSERT_EQUALS(image.mips[17].offset,476U);}
	}
	void testSamplerDescriptorPackingHasTheRecoveredD3D9Words() {
		using namespace Reevengi::HD;struct Case{uint32 flags,state;float minLod;};
		const Case cases[]={{0x209200,0x020222db,0},{0x200007,0x02044449,0},{0x200006,0x02024449,0},{0x200008,0x02046449,0},{0x209207,0x020444db,0},{0x209207,0x060444db,1},{0x120920f,0x020244db,0}};
		ShaderSamplerState state;Common::String error;for(const auto &c:cases){auto b=sampler(c.flags);WRITE_LE_FLOAT32(b.data()+8,c.minLod);TS_ASSERT(prepareShaderSamplerState(b,state,error));TS_ASSERT_EQUALS(state.words[0],c.state);TS_ASSERT_EQUALS(state.words[1],0U);TS_ASSERT_EQUALS(state.words[2],0U);}
	}
	void testSamplerBorderConversionAndRawBiasKeepSourceTruncationSemantics() {
		using namespace Reevengi::HD;auto b=sampler(0x209208);WRITE_LE_UINT32(b.data()+4,0x80000000);WRITE_LE_FLOAT32(b.data()+8,-4.5f);
		const float color[]={1,.5f,-.1f,1.2f};for(uint i=0;i<4;++i)WRITE_LE_FLOAT32(b.data()+16+i*4,color[i]);ShaderSamplerState state;Common::String error;
		TS_ASSERT(prepareShaderSamplerState(b,state,error));TS_ASSERT_EQUALS(state.words[0],0x320464dbU);TS_ASSERT_EQUALS(state.words[1],0x32ff7fe7U);TS_ASSERT_EQUALS(state.words[2],0x80000000U);
		WRITE_LE_UINT32(b.data()+8,0x7fc12345);WRITE_LE_UINT32(b.data()+16,0x7f800000);TS_ASSERT(prepareShaderSamplerState(b,state,error));TS_ASSERT_EQUALS(state.words[0],0x020464dbU);TS_ASSERT_EQUALS(state.words[1],0x32007fe7U);
	}
	void testSamplerMetadataUsesOnlyItsDescriptorAndRejectsInvalidReplacements() {
		using namespace Reevengi::HD;ShaderMetadata m;m.symbols.resize(2);m.data.resize(128);memset(m.data.data(),0x5a,m.data.size());auto b=sampler(0x209200);memcpy(m.data.data()+40,b.data(),32);
		auto&s=m.symbols[1];s.id=0x12345001;s.flags=kShaderSampler;s.offset=16;s.bytes=112;ShaderSamplerState state;Common::String error;TS_ASSERT(shaderSamplerState(m,0x12345fff,state,error));TS_ASSERT_EQUALS(state.words[0],0x020222dbU);
		for(uint mode=0;mode<5;++mode){auto bad=b;switch(mode){case 0:bad.pop_back();break;case 1:bad[0]=18;break;case 2:bad[1]=5;break;case 3:bad[1]=40;break;case 4:bad[2]=1;break;}TS_ASSERT(!prepareShaderSamplerState(bad,state,error));TS_ASSERT_EQUALS(state.words[0],0x020222dbU);}
		s.bytes=55;TS_ASSERT(!shaderSamplerState(m,s.id,state,error));TS_ASSERT_EQUALS(state.words[0],0x020222dbU);s.bytes=112;s.flags=kShaderComparisonSampler;TS_ASSERT(shaderSamplerState(m,s.id,state,error));
	}
};
