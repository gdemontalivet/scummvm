#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/vertex.h"
class HDVertexDeclarationTestSuite : public CxxTest::TestSuite {
	void field(Reevengi::HD::ShaderSymbol &layout,uint type,uint count,uint offset,bool flag=false) {
		Reevengi::HD::ShaderVertexField f; f.packed=(type<<6)|(count<<11)|(offset<<22)|(flag ? 0x80000000U : 0); layout.vertexFields.push_back(f);
	}
public:
	void testAdjacentNamedFieldsCoalesceIntoTheOriginalShaderRegisters() {
		using namespace Reevengi::HD; ShaderSymbol layout; layout.flags=kShaderInputLayout; layout.vertexStride=28;
		field(layout,1,3,0); field(layout,1,4,12); layout.vertexFields[0].name="Position"; layout.vertexFields[1].name="Color";
		ShaderVertexDeclaration d; Common::String error; TS_ASSERT(buildShaderVertexDeclaration(layout,d,error)); TS_ASSERT_EQUALS(d.stride,28U); TS_ASSERT_EQUALS(d.elements.size(),2U);
		TS_ASSERT_EQUALS(d.elements[0].offset,0U); TS_ASSERT_EQUALS(d.elements[0].type,3U); TS_ASSERT_EQUALS(d.elements[0].usage,0U);
		TS_ASSERT_EQUALS(d.elements[1].offset,16U); TS_ASSERT_EQUALS(d.elements[1].type,2U); TS_ASSERT_EQUALS(d.elements[1].usage,3U);
	}
	void testShortByteAndHalfStorageKeepOriginalTypesAndGeneratedUsages() {
		using namespace Reevengi::HD; ShaderSymbol layout; layout.flags=kShaderInputLayout; layout.vertexStride=16;
		field(layout,3,4,0); field(layout,9,4,8); field(layout,2,2,12);
		ShaderVertexDeclaration d; Common::String error; TS_ASSERT(buildShaderVertexDeclaration(layout,d,error)); TS_ASSERT_EQUALS(d.elements.size(),3U);
		TS_ASSERT_EQUALS(d.elements[0].type,7U); TS_ASSERT_EQUALS(d.elements[1].type,8U); TS_ASSERT_EQUALS(d.elements[2].type,15U);
		TS_ASSERT_EQUALS(d.elements[2].offset,12U); TS_ASSERT_EQUALS(d.elements[2].usage,6U);
	}
	void testGapsAndLaterOverlappingFieldsFollowOriginalStorageClassification() {
		using namespace Reevengi::HD; ShaderSymbol layout; layout.flags=kShaderInputLayout; layout.vertexStride=16;
		field(layout,1,1,4); field(layout,9,4,12,true); ShaderVertexDeclaration d; Common::String error;
		TS_ASSERT(buildShaderVertexDeclaration(layout,d,error)); TS_ASSERT_EQUALS(d.flag,1U); TS_ASSERT_EQUALS(d.elements[0].offset,4U); TS_ASSERT_EQUALS(d.elements[1].offset,12U);
		layout.vertexFields.clear(); field(layout,1,4,0); field(layout,7,4,4);
		TS_ASSERT(buildShaderVertexDeclaration(layout,d,error)); TS_ASSERT_EQUALS(d.elements.size(),3U); TS_ASSERT_EQUALS(d.elements[0].type,0U); TS_ASSERT_EQUALS(d.elements[1].type,5U); TS_ASSERT_EQUALS(d.elements[2].type,1U); TS_ASSERT_EQUALS(d.elements[2].offset,8U);
	}
	void testBadLayoutsDoNotReplaceAPublishedDeclaration() {
		using namespace Reevengi::HD; ShaderSymbol layout; layout.flags=kShaderInputLayout; layout.vertexStride=16; field(layout,1,4,0);
		ShaderVertexDeclaration d; Common::String error; TS_ASSERT(buildShaderVertexDeclaration(layout,d,error));
		for (uint mode=0;mode<4;++mode) {
			auto bad=layout;
			if (!mode) bad.vertexFields[0].packed=31<<6;
			if (mode==1) bad.vertexFields[0].packed=(1<<6)|(4<<11)|(255U<<22);
			if (mode==2) bad.vertexStride=12;
			if (mode==3) { bad.vertexStride=0; bad.vertexFields.clear(); for (uint i=0;i<20;++i) field(bad,i%2 ? 2 : 1,i%2 ? 2 : 1,i*4); }
			TS_ASSERT(!buildShaderVertexDeclaration(bad,d,error)); TS_ASSERT_EQUALS(d.stride,16U); TS_ASSERT_EQUALS(d.elements.size(),1U);
		}
	}
	void testPipelineStreamsRenumberUsagesWithoutLosingOffsetsOrStrides() {
		using namespace Reevengi::HD; ShaderMetadata m; m.symbols.resize(3);
		for (uint i=1;i<3;++i) { m.symbols[i].flags=kShaderInputLayout; m.symbols[i].id=(i<<16)|i; m.symbols[i].vertexStride=16; field(m.symbols[i],1,4,0); }
		const uint32 layouts[]={m.symbols[1].id,0,m.symbols[2].id,0}; ShaderInputDeclaration d; Common::String error;
		TS_ASSERT(buildShaderInputDeclaration(m,layouts,d,error)); TS_ASSERT_EQUALS(d.elements.size(),2U); TS_ASSERT_EQUALS(d.elements[1].stream,2U); TS_ASSERT_EQUALS(d.elements[1].usage,3U); TS_ASSERT_EQUALS(d.elements[1].offset,0U);
		TS_ASSERT_EQUALS(d.strides[0],16U); TS_ASSERT_EQUALS(d.strides[1],0U); TS_ASSERT_EQUALS(d.strides[2],16U);
		uint32 bad[]={m.symbols[1].id,0,0x12345fff,0}; TS_ASSERT(!buildShaderInputDeclaration(m,bad,d,error)); TS_ASSERT_EQUALS(d.elements[1].stream,2U);
		const uint32 empty[]={0,0,0,0}; TS_ASSERT(buildShaderInputDeclaration(m,empty,d,error)); TS_ASSERT(d.elements.empty());
	}
	void testCombinedDeclarationChecksTheGlobalRegisterLimit() {
		using namespace Reevengi::HD; ShaderMetadata m; m.symbols.resize(2); m.symbols[1].flags=kShaderInputLayout; m.symbols[1].id=0x10001; m.symbols[1].vertexStride=128; field(m.symbols[1],1,32,0);
		uint32 layouts[]={0x10001,0x10001,0,0}; ShaderInputDeclaration d; Common::String error; TS_ASSERT(buildShaderInputDeclaration(m,layouts,d,error)); TS_ASSERT_EQUALS(d.elements.size(),16U); TS_ASSERT_EQUALS(d.elements[15].usage,5U); TS_ASSERT_EQUALS(d.elements[15].index,11U);
		layouts[2]=0x10001; TS_ASSERT(!buildShaderInputDeclaration(m,layouts,d,error)); TS_ASSERT_EQUALS(d.elements.size(),16U);
	}

	void testMetadataRetainsBoundedFieldNamesAndPackedDeclarations() {
		using namespace Reevengi::HD; Common::Array<byte> b; b.resize(104); memset(b.data(),0,b.size()); memcpy(b.data(),"MFX",3);
		WRITE_LE_UINT16(b.data()+4,0x4035); WRITE_LE_UINT16(b.data()+6,0x21); WRITE_LE_UINT32(b.data()+12,2); WRITE_LE_UINT32(b.data()+16,76); WRITE_LE_UINT32(b.data()+24,28);
		byte *r=b.data()+28; WRITE_LE_UINT32(r,1); WRITE_LE_UINT32(r+8,kShaderInputLayout); WRITE_LE_UINT32(r+12,1<<16); WRITE_LE_UINT16(r+24,2); WRITE_LE_UINT16(r+26,28);
		WRITE_LE_UINT32(r+32,8); WRITE_LE_UINT32(r+36,(1<<6)|(3<<11)); WRITE_LE_UINT32(r+40,17); WRITE_LE_UINT32(r+44,(1<<6)|(4<<11)|(12<<22)); memcpy(b.data()+77,"Layout\0Position\0Color",22);
		ShaderMetadata m; Common::String error; TS_ASSERT(decodeShaderMetadata(b,m,error)); TS_ASSERT_EQUALS(m.symbols[1].vertexFields[1].name,"Color"); ShaderVertexDeclaration d; TS_ASSERT(buildShaderVertexDeclaration(m.symbols[1],d,error)); TS_ASSERT_EQUALS(d.elements.size(),2U);
		WRITE_LE_UINT32(r+40,0xffffffffU); TS_ASSERT(!decodeShaderMetadata(b,m,error)); TS_ASSERT_EQUALS(m.symbols[1].vertexStride,28U);
	}
};
