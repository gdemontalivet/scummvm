#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/material.h"

class HDShaderMetadataTestSuite : public CxxTest::TestSuite {
	Common::Array<byte> fixture() {
		const char *names[]={"FixtureBlend","FixtureDepth","FixtureRaster","FixtureTexture","FixtureSampler","FixtureFunction","FixtureFunctionImpl","FixtureCB"};
		const uint kinds[]={4,5,6,1,3,2,2,0};
		Common::Array<byte> data; data.resize(512); memset(data.data(),0,data.size()); memcpy(data.data(),"MFX",3);
		WRITE_LE_UINT16(data.data()+4,0x4035); WRITE_LE_UINT16(data.data()+6,0x21); WRITE_LE_UINT32(data.data()+8,0x12345678);
		WRITE_LE_UINT32(data.data()+12,9); WRITE_LE_UINT32(data.data()+16,328);
		uint text=1;
		for (uint i=0;i<8;++i) {
			const uint offsets[]={56,80,104,128,152,176,232,288};
			const uint at=offsets[i]; WRITE_LE_UINT32(data.data()+24+i*4,at);
			WRITE_LE_UINT32(data.data()+at,text); WRITE_LE_UINT32(data.data()+at+8,kinds[i]); WRITE_LE_UINT32(data.data()+at+12,(i+1)<<16);
			memcpy(data.data()+328+text,names[i],strlen(names[i])+1); text+=strlen(names[i])+1;
		}
		WRITE_LE_UINT16(data.data()+288+24,4); // Last record is a 40-byte constant-buffer record.
		WRITE_LE_UINT32(data.data()+140,(4<<16)|2); // Texture records also carry low-word flags.
		data.resize(328+text); return data;
	}
	Common::Array<byte> materialFixture(const Reevengi::HD::ShaderMetadata &metadata) {
		Common::Array<byte> data; data.resize(248); memset(data.data(),0,data.size()); memcpy(data.data(),"MRL",3);
		WRITE_LE_UINT32(data.data()+4,34); WRITE_LE_UINT32(data.data()+8,1); WRITE_LE_UINT32(data.data()+12,1);
		WRITE_LE_UINT32(data.data()+16,metadata.checksum); WRITE_LE_UINT32(data.data()+20,28); WRITE_LE_UINT32(data.data()+24,104);
		WRITE_LE_UINT32(data.data()+28,0x241f5deb); memcpy(data.data()+40,"fixture\\texture",16);
		byte *m=data.data()+104; WRITE_LE_UINT32(m,0x55667788); WRITE_LE_UINT32(m+4,0x87654321); WRITE_LE_UINT32(m+8,64);
		for (uint i=0;i<3;++i) WRITE_LE_UINT32(m+12+i*4,metadata.symbols[i+1].id);
		WRITE_LE_UINT32(m+24,0xaab00004); WRITE_LE_UINT32(m+28,0x12345678);
		for (uint i=0;i<4;++i) WRITE_LE_UINT32(m+32+i*4,0x3e800000+i);
		WRITE_LE_UINT32(m+48,8); WRITE_LE_UINT32(m+52,176); WRITE_LE_UINT32(m+56,240);
		const uint slots[]={6,8,5,4},values[]={metadata.symbols[7].id,48,metadata.symbols[5].id,1};
		for (uint i=0;i<4;++i) {
			byte *r=data.data()+176+i*12; WRITE_LE_UINT32(r,(slots[i]<<20)|0xdcdc0|i);
			WRITE_LE_UINT32(r+4,values[i]); WRITE_LE_UINT32(r+8,metadata.symbols[slots[i]].id);
		}
		for (uint i=224;i<248;++i) data[i]=i;
		return data;
	}
public:
	void testAuthoredConstantDefaultsUseTheirBoundedFilePointer() {
		using namespace Reevengi::HD; auto data=fixture(); const uint oldSize=data.size(); data.resize(oldSize+16);
		memmove(data.data()+344,data.data()+328,oldSize-328); WRITE_LE_UINT32(data.data()+16,344); WRITE_LE_UINT32(data.data()+288+36,328);
		for (uint i=0;i<16;++i) data[328+i]=i*13;
		ShaderMetadata metadata; Common::String error; TS_ASSERT(decodeShaderMetadata(data,metadata,error));
		TS_ASSERT_EQUALS(metadata.symbols[8].defaultConstants.size(),16U); TS_ASSERT_EQUALS(metadata.symbols[8].defaultConstants[15],195U);
		WRITE_LE_UINT32(data.data()+288+36,340); TS_ASSERT(!decodeShaderMetadata(data,metadata,error)); TS_ASSERT_EQUALS(metadata.symbols[8].defaultConstants[15],195U);
	}
	void testMetadataNamesNullSlotAndHashLookupIgnoreStaleOrdinals() {
		using namespace Reevengi::HD; ShaderMetadata metadata; Common::String error; auto data=fixture();
		TS_ASSERT(decodeShaderMetadata(data,metadata,error)); TS_ASSERT_EQUALS(metadata.symbols.size(),9U); TS_ASSERT_EQUALS(metadata.data.size(),data.size());
		TS_ASSERT(!findShaderSymbol(metadata,0)); TS_ASSERT(!findShaderSymbol(metadata,0xffffffff));
		const auto &symbol=metadata.symbols[8]; TS_ASSERT_EQUALS(symbol.name,"FixtureCB"); TS_ASSERT_EQUALS(symbol.constantWords,4U);
		TS_ASSERT_EQUALS(findShaderSymbol(metadata,(symbol.id&0xfffff000)|4095),&symbol);
		TS_ASSERT_EQUALS(findShaderSymbol(metadata,symbol.id&0xfffff000),&symbol);
		TS_ASSERT_EQUALS(metadata.symbols[4].indexFlags,0x40002U);
	}
	void testMalformedMetadataPreservesPublishedSymbols() {
		using namespace Reevengi::HD; ShaderMetadata metadata; Common::String error; TS_ASSERT(decodeShaderMetadata(fixture(),metadata,error));
		for (uint mode=0;mode<8;++mode) {
			auto data=fixture();
			if (!mode) data.resize(23);
			if (mode==1) WRITE_LE_UINT32(data.data()+16,0xffffffff);
			if (mode==2) WRITE_LE_UINT32(data.data()+24,55);
			if (mode==3) WRITE_LE_UINT32(data.data()+56,0xffffffff);
			if (mode==4) WRITE_LE_UINT32(data.data()+68,0);
			if (mode==5) WRITE_LE_UINT32(data.data()+80,1); // Duplicate truncated name hash.
			if (mode==6) WRITE_LE_UINT16(data.data()+288+26,1); // Missing constant parameter array.
			if (mode==7) WRITE_LE_UINT16(data.data()+6,0);
			TS_ASSERT(!decodeShaderMetadata(data,metadata,error)); TS_ASSERT_EQUALS(metadata.symbols.size(),9U);
			TS_ASSERT_EQUALS(metadata.symbols[8].name,"FixtureCB");
		}
	}
	void testCompleteMaterialBindingsConstantsAndAnimationAreRetained() {
		using namespace Reevengi::HD; ShaderMetadata metadata; MaterialLibrary library; Common::String error;
		TS_ASSERT(decodeShaderMetadata(fixture(),metadata,error)); auto data=materialFixture(metadata);
		TS_ASSERT(decodeMaterialLibrary(data,library,error)); TS_ASSERT(resolveMaterialLibrary(metadata,library,error));
		TS_ASSERT_EQUALS(library.textures.size(),1U); TS_ASSERT_EQUALS(library.textures[0].record.size(),76U);
		const auto &m=library.materials[0]; TS_ASSERT_EQUALS(m.flags,0xaab00004U); TS_ASSERT_EQUALS(m.renderFlags,0x12345678U);
		TS_ASSERT_EQUALS(m.blendFactor[2],0x3e800002U); TS_ASSERT_EQUALS(m.blendName,"FixtureBlend"); TS_ASSERT_EQUALS(m.depthStencilName,"FixtureDepth"); TS_ASSERT_EQUALS(m.rasterizerName,"FixtureRaster");
		TS_ASSERT_EQUALS(m.commandData.size(),64U); TS_ASSERT_EQUALS(m.animationData.size(),8U); TS_ASSERT_EQUALS(m.animationData[0],240U);
		TS_ASSERT_EQUALS(m.resources[0].symbolName,"FixtureFunction"); TS_ASSERT_EQUALS(m.resources[0].valueName,"FixtureFunctionImpl");
		TS_ASSERT_EQUALS(m.resources[1].constantData.size(),16U); TS_ASSERT_EQUALS(m.resources[1].constantData[0],224U);
		TS_ASSERT_EQUALS(m.resources[2].valueName,"FixtureSampler"); TS_ASSERT_EQUALS(m.resources[3].texturePath,"fixture\\texture");
	}
	void testMaterialResolutionRejectsWrongChecksumKindAndTruncatedBufferTransactionally() {
		using namespace Reevengi::HD; ShaderMetadata metadata; Common::String error; TS_ASSERT(decodeShaderMetadata(fixture(),metadata,error));
		for (uint mode=0;mode<5;++mode) {
			auto data=materialFixture(metadata);
			if (!mode) WRITE_LE_UINT32(data.data()+16,0);
			if (mode==1) WRITE_LE_UINT32(data.data()+116,metadata.symbols[2].id);
			if (mode==2) WRITE_LE_UINT32(data.data()+208,metadata.symbols[4].id); // Texture in a sampler slot.
			if (mode==3) WRITE_LE_UINT32(data.data()+192,60); // Constant overrun.
			if (mode==4) WRITE_LE_UINT32(data.data()+184,0xffffffff);
			MaterialLibrary library; TS_ASSERT(decodeMaterialLibrary(data,library,error));
			TS_ASSERT(!resolveMaterialLibrary(metadata,library,error)); TS_ASSERT(library.materials[0].blendName.empty());
			TS_ASSERT(library.materials[0].resources[1].constantData.empty());
		}
	}
	void testEmptyResourceListsAndExplicitNullConstantsAndTextures() {
		using namespace Reevengi::HD; ShaderMetadata metadata; MaterialLibrary library; Common::String error;
		TS_ASSERT(decodeShaderMetadata(fixture(),metadata,error)); auto data=materialFixture(metadata);
		WRITE_LE_UINT32(data.data()+192,0); WRITE_LE_UINT32(data.data()+216,0);
		TS_ASSERT(decodeMaterialLibrary(data,library,error)); TS_ASSERT(resolveMaterialLibrary(metadata,library,error));
		TS_ASSERT(library.materials[0].resources[1].constantData.empty()); TS_ASSERT(library.materials[0].resources[3].texturePath.empty());
		WRITE_LE_UINT32(data.data()+128,0); WRITE_LE_UINT32(data.data()+112,0); WRITE_LE_UINT32(data.data()+12,0);
		TS_ASSERT(decodeMaterialLibrary(data,library,error)); TS_ASSERT(library.materials[0].resources.empty());
	}
	void testMalformedMaterialReplacementPreservesPublishedLibrary() {
		using namespace Reevengi::HD; ShaderMetadata metadata; MaterialLibrary library; Common::String error;
		TS_ASSERT(decodeShaderMetadata(fixture(),metadata,error)); TS_ASSERT(decodeMaterialLibrary(materialFixture(metadata),library,error));
		for (uint mode=0;mode<5;++mode) {
			auto data=materialFixture(metadata);
			if (!mode) WRITE_LE_UINT32(data.data()+20,0xfffffff0);
			if (mode==1) memset(data.data()+40,'x',64);
			if (mode==2) WRITE_LE_UINT32(data.data()+160,0xfffffff0);
			if (mode==3) WRITE_LE_UINT32(data.data()+216,2);
			if (mode==4) WRITE_LE_UINT32(data.data()+176,15);
			TS_ASSERT(!decodeMaterialLibrary(data,library,error)); TS_ASSERT_EQUALS(library.materials.size(),1U);
			TS_ASSERT_EQUALS(library.materials[0].animationData.size(),8U);
		}
	}
};
