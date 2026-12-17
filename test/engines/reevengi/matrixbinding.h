#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/binding.h"
class HDMatrixBindingTestSuite : public CxxTest::TestSuite {
	Reevengi::HD::ShaderMetadata metadata() {
		using namespace Reevengi::HD; ShaderMetadata m; m.checksum=321; m.symbols.resize(7);
		const uint32 ids[]={0,0xe06ea001,0x7c770002,0xab962003,0x4e7f5004,0x57b29005,0x18096006};
		for (uint i=1;i<7;++i) { m.symbols[i].id=ids[i]; m.symbols[i].flags=i<3 ? kShaderTexture : kShaderConstantBuffer; }
		m.symbols[3].constantWords=4; m.symbols[4].constantWords=m.symbols[6].constantWords=384; m.symbols[5].constantWords=1020; return m;
	}
	Reevengi::HD::ShaderTextureValue texture(int source,uint identity) {
		Reevengi::HD::ShaderTextureValue t; t.present=true; t.source=source; t.identity=identity; t.width=1024; t.packedHeight=64; t.packedDepth=1; return t;
	}
	Reevengi::HD::ShaderBufferValue buffer(int source,uint32 salt) {
		Reevengi::HD::ShaderBufferValue b; b.source=source; b.data.resize(16384*64);
		for (uint i=0;i<b.data.size();i+=4) WRITE_LE_UINT32(b.data.data()+i,salt^i); return b;
	}
	Common::Array<byte> scratch() { Common::Array<byte> b; b.resize(16); memset(b.data(),0xcd,16); return b; }
public:
	void testTailSnapshotKeepsOffsetUploadsInsideTheProvidedStorage() {
		using namespace Reevengi::HD; auto m=metadata(); auto a=buffer(10,0x3f000000); ShaderBufferValue absent; ShaderTextureValue t; ShaderBindingContext c; Common::String e; TS_ASSERT(createShaderBindingContext(m,c,e));
		TS_ASSERT(applyModelMatrixMapBindings(m,0x0101b03f,16384,t,t,a,absent,scratch(),c,e)); TS_ASSERT_EQUALS(c.slots[4].value.constantData.size(),832U);
		Common::Array<ShaderBindingValue> values; values.push_back(c.slots[4].value); ShaderStageBindings stage; ShaderBindingCommand cmd; cmd.kind=kShaderBindFloat; cmd.registerCount=96; cmd.wordOffset=16; stage.commands.push_back(cmd);
		ShaderBindingUploads uploads; TS_ASSERT(prepareShaderBindingUploads(stage,values,uploads,e)); TS_ASSERT_EQUALS(uploads.constants[0].registerCount,48);
		const uint offset=63*16384+27*576+64; TS_ASSERT_EQUALS(uploads.constants[0].words[0],0x3f000000U^offset);
		stage.commands[0].wordOffset=17; TS_ASSERT(!prepareShaderBindingUploads(stage,values,uploads,e)); TS_ASSERT_EQUALS(uploads.constants[0].words[0],0x3f000000U^offset);
	}
	void testOriginalMapTexturesConstantsAndBufferViewsReachTypedContext() {
		using namespace Reevengi::HD; auto m=metadata(); auto a=buffer(10,0x3f000000),b=buffer(11,0x40000000); auto t=texture(1,128),p=texture(2,3); ShaderBindingContext c; Common::String e;
		TS_ASSERT(createShaderBindingContext(m,c,e)); c.slots[3].id=123;
		TS_ASSERT(applyModelMatrixMapBindings(m,0x01003002,16384,t,p,a,b,scratch(),c,e)); const uint offset=2*16384+3*576;
		TS_ASSERT_EQUALS(c.slots[1].id,0xe06ea080U); TS_ASSERT_EQUALS(c.slots[2].id,0x7c770003U); TS_ASSERT_EQUALS(c.slots[1].texture.source,1);
		TS_ASSERT_EQUALS(c.slots[3].id,123U); TS_ASSERT_EQUALS(READ_LE_UINT32(c.slots[3].value.constantData.data()),0x3b400000U); TS_ASSERT_EQUALS(READ_LE_UINT32(c.slots[3].value.constantData.data()+12),0xcdcdcdcdU);
		for (uint i=4;i<7;++i) { TS_ASSERT_EQUALS(c.slots[i].bufferOffset,offset); TS_ASSERT_EQUALS(c.slots[i].value.vectorLimitTag,3); TS_ASSERT_EQUALS(c.slots[i].value.constantData.size(),m.symbols[i].constantWords*4U); TS_ASSERT_EQUALS(c.slots[i].id,0U); }
		TS_ASSERT_EQUALS(c.slots[4].bufferSource,10); TS_ASSERT_EQUALS(c.slots[5].bufferSource,10); TS_ASSERT_EQUALS(c.slots[6].bufferSource,11);
		TS_ASSERT_EQUALS(READ_LE_UINT32(c.slots[4].value.constantData.data()),0x3f000000U^offset); TS_ASSERT_EQUALS(READ_LE_UINT32(c.slots[6].value.constantData.data()),0x40000000U^offset);
	}
	void testCacheHitsRetainIDsAndOldTagsWhileBackingDataRefreshes() {
		using namespace Reevengi::HD; auto m=metadata(); auto a=buffer(10,0x3f000000),b=buffer(11,0x40000000); auto t=texture(1,128); ShaderBindingContext c; Common::String e; TS_ASSERT(createShaderBindingContext(m,c,e));
		TS_ASSERT(applyModelMatrixMapBindings(m,0x01000000,16384,t,t,a,b,scratch(),c,e));
		c.slots[1].id=999; c.slots[4].value.vectorLimitTag=1; c.slots[5].value.vectorLimitTag=2; c.slots[6].id=888;
		t.identity=3; t.width=512; WRITE_LE_UINT32(a.data.data(),0x12345678);
		TS_ASSERT(applyModelMatrixMapBindings(m,0x02000000,16384,t,t,a,b,scratch(),c,e));
		TS_ASSERT_EQUALS(c.slots[1].id,999U); TS_ASSERT_EQUALS(c.slots[1].value.width,512); TS_ASSERT_EQUALS(c.slots[4].value.vectorLimitTag,1); TS_ASSERT_EQUALS(c.slots[5].value.vectorLimitTag,2); TS_ASSERT_EQUALS(c.slots[6].value.vectorLimitTag,5);
		TS_ASSERT_EQUALS(c.slots[4].value.constantData.size(),1536U); TS_ASSERT_EQUALS(READ_LE_UINT32(c.slots[4].value.constantData.data()),0x12345678U);
		a.source=12; TS_ASSERT(applyModelMatrixMapBindings(m,0x02000000,16384,t,t,a,b,scratch(),c,e)); TS_ASSERT_EQUALS(c.slots[4].value.vectorLimitTag,5); TS_ASSERT_EQUALS(c.slots[4].bufferSource,12);
	}
	void testSkippedViewsRefreshOnlyProvidedOwnersAndAbsentTexturesClear() {
		using namespace Reevengi::HD; auto m=metadata(); auto a=buffer(10,0x3f000000),b=buffer(11,0x40000000); auto t=texture(1,0); ShaderBindingContext c; Common::String e; TS_ASSERT(createShaderBindingContext(m,c,e));
		TS_ASSERT(applyModelMatrixMapBindings(m,0x01000000,16384,t,t,a,b,scratch(),c,e));
		WRITE_LE_UINT32(a.data.data(),0x55555555); ShaderBufferValue absent; ShaderTextureValue noTexture;
		TS_ASSERT(applyModelMatrixMapBindings(m,0x07000000,16384,noTexture,noTexture,a,absent,scratch(),c,e));
		TS_ASSERT_EQUALS(c.slots[4].value.vectorLimitTag,3); TS_ASSERT_EQUALS(READ_LE_UINT32(c.slots[4].value.constantData.data()),0x55555555U);
		TS_ASSERT_EQUALS(c.slots[6].bufferSource,11); TS_ASSERT_EQUALS(READ_LE_UINT32(c.slots[6].value.constantData.data()),0x40000000U); TS_ASSERT_EQUALS(c.slots[1].id,0U); TS_ASSERT(!c.slots[1].texture.present);
	}
	void testLateInvalidBufferAndMalformedScratchPreserveWholeContext() {
		using namespace Reevengi::HD; auto m=metadata(); auto a=buffer(10,0x3f000000),b=buffer(11,0x40000000); auto t=texture(1,0); ShaderBindingContext c; Common::String e; TS_ASSERT(createShaderBindingContext(m,c,e));
		c.slots[1].id=111; c.slots[3].id=222; b.data.resize(12);
		TS_ASSERT(!applyModelMatrixMapBindings(m,0x01000000,16384,t,t,a,b,scratch(),c,e)); TS_ASSERT_EQUALS(c.slots[1].id,111U); TS_ASSERT_EQUALS(c.slots[3].id,222U); TS_ASSERT_EQUALS(c.slots[4].bufferSource,-1);
		ShaderBufferValue absent; auto small=scratch(); small.pop_back(); TS_ASSERT(!applyModelMatrixMapBindings(m,0x01000000,16384,t,t,a,absent,small,c,e));
		b=a; b.data[0]^=1; TS_ASSERT(!applyModelMatrixMapBindings(m,0x01000000,16384,t,t,a,b,scratch(),c,e)); TS_ASSERT_EQUALS(c.slots[1].id,111U);
		c.slots[4].bufferSource=10; c.slots[4].bufferOffset=~uint64(0); c.slots[4].value.vectorLimitTag=3;
		TS_ASSERT(!applyModelMatrixMapBindings(m,0x07000000,16384,t,t,a,absent,scratch(),c,e)); TS_ASSERT_EQUALS(c.slots[1].id,111U);
	}
	void testMatrixSnapshotsPrepareOriginalBoundedRegisterUploads() {
		using namespace Reevengi::HD; auto m=metadata(); auto a=buffer(10,0x3f000000),b=buffer(11,0x40000000); auto t=texture(1,0); ShaderBindingContext c; Common::String e; TS_ASSERT(createShaderBindingContext(m,c,e));
		TS_ASSERT(applyModelMatrixMapBindings(m,0x01000000,16384,t,t,a,b,scratch(),c,e));
		ShaderPipeline pipeline; for (uint i:{3U,4U,5U,6U}) pipeline.symbols.push_back(i); Common::Array<ShaderBindingValue> values;
		TS_ASSERT(shaderPipelineValues(m,pipeline,c,values,e)); ShaderStageBindings commands;
		for (uint i=0;i<4;++i) { ShaderBindingCommand x; x.kind=kShaderBindFloat; x.resource=i; x.registerCount=!i ? 1 : i==2 ? 255 : 96; x.registerIndex=!i ? 0 : 1; commands.commands.push_back(x); }
		ShaderBindingUploads uploads; TS_ASSERT(prepareShaderBindingUploads(commands,values,uploads,e)); TS_ASSERT_EQUALS(uploads.constants.size(),4U); TS_ASSERT_EQUALS(uploads.constants[0].words[3],0xcdcdcdcdU);
		for (uint i=1;i<4;++i) TS_ASSERT_EQUALS(uploads.constants[i].registerCount,48);
		TS_ASSERT_EQUALS(uploads.constants[1].words[0],0x3f000000U); TS_ASSERT_EQUALS(uploads.constants[3].words[0],0x40000000U);
	}
	void testMaterialConstantOverrideDropsOldMatrixBackingIdentity() {
		using namespace Reevengi::HD; auto m=metadata(); auto a=buffer(10,0x3f000000); ShaderBufferValue absent; ShaderTextureValue t; ShaderBindingContext defaults,c; Common::String e; TS_ASSERT(createShaderBindingContext(m,defaults,e)); c=defaults;
		TS_ASSERT(applyModelMatrixMapBindings(m,0x01000000,16384,t,t,a,absent,scratch(),c,e));
		MaterialDefinition mat; MaterialResource r; r.command=1; r.symbolID=m.symbols[4].id; r.value=16; mat.resources.push_back(r); mat.commandData.resize(16+384*4); memset(mat.commandData.data(),0x66,mat.commandData.size()); Common::Array<ShaderTextureValue> textures;
		TS_ASSERT(applyMaterialShaderBindings(m,mat,textures,defaults,c,e)); TS_ASSERT_EQUALS(c.slots[4].bufferSource,-1); TS_ASSERT_EQUALS(c.slots[4].bufferOffset,0U); TS_ASSERT_EQUALS(c.slots[4].value.vectorLimitTag,0); TS_ASSERT_EQUALS(c.slots[4].value.constantData.size(),1536U);
	}
};
