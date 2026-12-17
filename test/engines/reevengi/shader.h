#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/shader.h"
#include "engines/reevengi/hd/pipeline.h"
class HDShaderTestSuite : public CxxTest::TestSuite {
	Common::Array<byte> fixture() {
		Common::Array<byte> b; b.resize(172); memset(b.data(),0,b.size()); memcpy(b.data(),"SPK",3);
		WRITE_LE_UINT32(b.data()+4,0x244bbc26); WRITE_LE_UINT16(b.data()+8,36); WRITE_LE_UINT16(b.data()+12,1); WRITE_LE_UINT32(b.data()+28,136); WRITE_LE_UINT32(b.data()+32,36);
		WRITE_LE_UINT32(b.data()+36,0xfffe0300); WRITE_LE_UINT32(b.data()+40,(28<<16)|0xfffe); memcpy(b.data()+44,"CTAB",4);
		byte *t=b.data()+48; WRITE_LE_UINT32(t,28); WRITE_LE_UINT32(t+4,80); WRITE_LE_UINT32(t+8,0xfffe0300);
		WRITE_LE_UINT32(t+12,1); WRITE_LE_UINT32(t+16,28); WRITE_LE_UINT32(t+24,85);
		WRITE_LE_UINT32(t+28,93); WRITE_LE_UINT16(t+32,2); WRITE_LE_UINT16(t+34,7); WRITE_LE_UINT16(t+36,1);
		WRITE_LE_UINT32(t+40,48); WRITE_LE_UINT32(t+44,64);
		WRITE_LE_UINT16(t+48,1); WRITE_LE_UINT16(t+50,3); WRITE_LE_UINT16(t+52,1); WRITE_LE_UINT16(t+54,4); WRITE_LE_UINT16(t+56,1);
		memcpy(t+80,"test",5); memcpy(t+85,"vs_3_0",8); memcpy(t+93,"sLightParam0",13);
		WRITE_LE_UINT32(b.data()+156,0x02000001); WRITE_LE_UINT32(b.data()+160,0x800f0000); WRITE_LE_UINT32(b.data()+164,0xa0e40000); WRITE_LE_UINT32(b.data()+168,0xffff);
		return b;
	}
	Common::Array<byte> pipelineFixture() {
		auto shader=fixture(); Common::Array<byte> b; const uint code=16648;
		b.resize(code+272); memset(b.data(),0,b.size()); memcpy(b.data(),shader.data(),36);
		WRITE_LE_UINT16(b.data()+10,2); WRITE_LE_UINT16(b.data()+14,1); WRITE_LE_UINT16(b.data()+18,1);
		WRITE_LE_UINT32(b.data()+20,3); WRITE_LE_UINT32(b.data()+24,3); WRITE_LE_UINT32(b.data()+28,272); WRITE_LE_UINT32(b.data()+32,code);
		byte *body=b.data()+36; const uint offsets[]={16484,16504,16516,16540,16552,16564,16564};
		for (uint i=0;i<7;++i) WRITE_LE_UINT32(body+i*4,offsets[i]);
		WRITE_LE_UINT32(body+28+0x678*4,1);
		for (uint i=0;i<2;++i) {
			byte *row=body+16412+i*36; WRITE_LE_UINT32(row,1+i*256);
			WRITE_LE_UINT32(row+8,5|(1<<8)|(1<<12)|(1<<19)|(1<<23)|(1<<28)); WRITE_LE_UINT32(row+32,3);
		}
		const uint commands[]={(1<<12)|(2<<22)|2,(1<<24)|(7<<16)|(4<<6)|1,
			(1<<24)|(2<<16)|(8<<6),(1<<24)|(3<<16)|(12<<6),(1<<24)|(8<<16)|(3<<8)|(2<<1)};
		for (uint i=0;i<5;++i) WRITE_LE_UINT32(body+offsets[0]+i*4,commands[i]);
		for (uint i=0;i<3;++i) WRITE_LE_UINT32(body+offsets[1]+i*4,i+1);
		WRITE_LE_UINT32(body+offsets[3],136<<10); WRITE_LE_UINT32(body+offsets[4],136<<10); WRITE_LE_UINT32(body+offsets[4]+8,136);
		for (uint i=1;i<3;++i) {
			byte *node=body+offsets[6]+i*16; WRITE_LE_UINT32(node,0x12345678);
			WRITE_LE_UINT32(node+4,i==1 ? 7 : 9); WRITE_LE_UINT32(node+8,i==1 ? 2 : 0); WRITE_LE_UINT32(node+12,i-1);
		}
		memcpy(b.data()+code,shader.data()+36,136); memcpy(b.data()+code+136,shader.data()+36,136);
		WRITE_LE_UINT32(b.data()+code+136,0xffff0300); WRITE_LE_UINT32(b.data()+code+136+20,0xffff0300); memcpy(b.data()+code+136+12+85,"ps_3_0",8);
		return b;
	}
public:
	void testTechniqueAndFunctionMetadataDecodeAndPreservePublishedDataOnFailure() {
		using namespace Reevengi::HD; Common::Array<byte> b; b.resize(220); memset(b.data(),0,b.size()); memcpy(b.data(),"MFX",3);
		WRITE_LE_UINT16(b.data()+4,0x4035); WRITE_LE_UINT16(b.data()+6,0x21); WRITE_LE_UINT32(b.data()+12,4); WRITE_LE_UINT32(b.data()+16,196);
		const uint offsets[]={40,104,128}; const uint kinds[]={2,1,7}; const uint names[]={1,5,9};
		for (uint i=0;i<3;++i) {
			WRITE_LE_UINT32(b.data()+24+i*4,offsets[i]); byte *r=b.data()+offsets[i];
			WRITE_LE_UINT32(r,names[i]); WRITE_LE_UINT32(r+8,kinds[i]); WRITE_LE_UINT32(r+12,(i+1)<<16);
		}
		memcpy(b.data()+197,"fun\0tex\0tech\0pass",18);
		WRITE_LE_UINT32(b.data()+40+28,2<<10); WRITE_LE_UINT32(b.data()+40+52,96); WRITE_LE_UINT16(b.data()+96,2); WRITE_LE_UINT16(b.data()+98,1);
		WRITE_LE_UINT16(b.data()+128+24,1); WRITE_LE_UINT32(b.data()+156,1); WRITE_LE_UINT32(b.data()+180,0x123); WRITE_LE_UINT32(b.data()+184,0x456); WRITE_LE_UINT32(b.data()+188,14);
		ShaderMetadata metadata; Common::String error; TS_ASSERT(decodeShaderMetadata(b,metadata,error));
		TS_ASSERT_EQUALS(metadata.symbols[1].functionDependencies.size(),1U); TS_ASSERT_EQUALS(metadata.symbols[1].functionDependencies[0],1U);
		TS_ASSERT_EQUALS(metadata.symbols[1].resourceDependencies[0],2U); TS_ASSERT_EQUALS(metadata.symbols[3].passes[0].functions[0],1U);
		TS_ASSERT_EQUALS(metadata.symbols[3].passes[0].state,0x123U); TS_ASSERT_EQUALS(metadata.symbols[3].passes[0].flags,0x456U); TS_ASSERT_EQUALS(metadata.symbols[3].passes[0].name,"pass");
		for (uint mode=0;mode<4;++mode) {
			auto bad=b;
			if (!mode) WRITE_LE_UINT32(bad.data()+92,0xfffffff0);
			if (mode==1) WRITE_LE_UINT16(bad.data()+96,4);
			if (mode==2) WRITE_LE_UINT16(bad.data()+152,2);
			if (mode==3) WRITE_LE_UINT32(bad.data()+156,2);
			TS_ASSERT(!decodeShaderMetadata(bad,metadata,error)); TS_ASSERT_EQUALS(metadata.symbols[3].passes.size(),1U);
		}
	}
	void testPermutationKeysTraverseFunctionsBeforeResourcesInOriginalPassOrder() {
		using namespace Reevengi::HD; ShaderMetadata metadata; metadata.symbols.resize(8);
		for (uint i=1;i<7;++i) metadata.symbols[i].flags=kShaderFunction;
		metadata.symbols[1].functionDependencies.push_back(2); metadata.symbols[1].resourceDependencies.push_back(7);
		metadata.symbols[3].functionDependencies.push_back(4); metadata.symbols[5].resourceDependencies.push_back(7);
		Common::Array<uint32> context; context.resize(8); for (auto &v:context) v=0;
		context[2]=0xabcde003; context[4]=5; context[7]=0x11223789;
		ShaderTechniquePass pass; pass.functions[0]=0xaaaaa001; pass.functions[1]=0xbbbbb006; pass.functions[3]=0xccccc006;
		const uint32 layouts[]={0x11111009,0,0x22222008,0x33333007}; ShaderPipelineKey key; Common::String error;
		TS_ASSERT(buildShaderPipelineKey(metadata,pass,context,layouts,0x99887766,key,error));
		const uint32 expected[]={0x11111000,0x22222002,0x33333003,0x99887766,0xaaaaa000,0xabcde000,0x11223789,0x11223789,0xccccc000,0xbbbbb000};
		TS_ASSERT_EQUALS(key.words.size(),ARRAYSIZE(expected));
		for (uint i=0;i<ARRAYSIZE(expected) && i<key.words.size();++i) TS_ASSERT_EQUALS(key.words[i],expected[i]);
		// Fixed pair measured by executing the original key routine on this fixture.
		TS_ASSERT_EQUALS(key.primary,0x32432cfcU); TS_ASSERT_EQUALS(key.secondary,0x5130755eU);
		const uint32 primary=key.primary,secondary=key.secondary;
		context[2]=0xabcde001; TS_ASSERT(!buildShaderPipelineKey(metadata,pass,context,layouts,0,key,error));
		TS_ASSERT_EQUALS(key.primary,primary); TS_ASSERT_EQUALS(key.secondary,secondary);
		context[2]=8; TS_ASSERT(!buildShaderPipelineKey(metadata,pass,context,layouts,0,key,error));
		context.resize(7); context[2]=3; TS_ASSERT(!buildShaderPipelineKey(metadata,pass,context,layouts,0,key,error));
	}
	void testPermutationKeyCapacityRejectsOverflowWithoutPublishingPartialKeys() {
		using namespace Reevengi::HD; ShaderMetadata metadata; metadata.symbols.resize(2); metadata.symbols[1].flags=kShaderFunction;
		Common::Array<uint32> context; context.push_back(0x12345678); ShaderTechniquePass pass; pass.functions[0]=1;
		const uint32 layouts[]={0,0,0,0}; ShaderPipelineKey key; Common::String error;
		for (uint i=0;i<255;++i) metadata.symbols[1].resourceDependencies.push_back(0);
		TS_ASSERT(buildShaderPipelineKey(metadata,pass,context,layouts,0,key,error)); TS_ASSERT_EQUALS(key.words.size(),256U);
		metadata.symbols[1].resourceDependencies.push_back(0); TS_ASSERT(!buildShaderPipelineKey(metadata,pass,context,layouts,0,key,error)); TS_ASSERT_EQUALS(key.words.size(),256U);
	}
	void testDeepFunctionTraversalReachesResourceLeavesAtTheWordCapacity() {
		using namespace Reevengi::HD; ShaderMetadata metadata; metadata.symbols.resize(256);
		Common::Array<uint32> context; context.resize(256); for (uint i=0;i<256;++i) context[i]=0x10000000U|i;
		context[255]=0xfeed1234;
		for (uint i=1;i<255;++i) {
			metadata.symbols[i].flags=kShaderFunction;
			if (i<254) metadata.symbols[i].functionDependencies.push_back(i+1);
			else metadata.symbols[i].resourceDependencies.push_back(255);
		}
		ShaderTechniquePass pass; pass.functions[0]=0xaaaaa001; const uint32 layouts[]={0,0,0,0}; ShaderPipelineKey key; Common::String error;
		TS_ASSERT(buildShaderPipelineKey(metadata,pass,context,layouts,0,key,error)); TS_ASSERT_EQUALS(key.words.size(),256U);
		TS_ASSERT_EQUALS(key.words[1],0xaaaaa000U); TS_ASSERT_EQUALS(key.words[254],0x10000000U); TS_ASSERT_EQUALS(key.words[255],0xfeed1234U);
		metadata.symbols[254].resourceDependencies.push_back(255);
		TS_ASSERT(!buildShaderPipelineKey(metadata,pass,context,layouts,0,key,error)); TS_ASSERT_EQUALS(key.words.size(),256U);
	}
	void testSerializedPipelineTablesRetainSharedCommandsAndTypedRegisterMappings() {
		using namespace Reevengi::HD; ShaderPackage p; ShaderPipelineTable table; Common::String error;
		TS_ASSERT(decodeShaderPackage(pipelineFixture(),p,error)); TS_ASSERT(decodeShaderPipelineTable(p,table,error));
		TS_ASSERT_EQUALS(table.pipelines.size(),2U); TS_ASSERT_EQUALS(table.inputStates.size(),1U); TS_ASSERT_EQUALS(table.vertices.size(),1U); TS_ASSERT_EQUALS(table.nodes.size(),3U);
		if (table.pipelines.empty()) return;
		const auto &row=table.pipelines[0]; TS_ASSERT_EQUALS(row.symbols.size(),3U); TS_ASSERT_EQUALS(row.vertexBindings.commands.size(),5U); TS_ASSERT(row.pixelBindings.commands.empty());
		const auto &sampler=row.vertexBindings.commands[0]; TS_ASSERT_EQUALS(sampler.kind,kShaderBindSampler); TS_ASSERT_EQUALS(sampler.resource,1U); TS_ASSERT_EQUALS(sampler.textureResource,2U); TS_ASSERT_EQUALS(sampler.registerIndex,2U);
		const auto &constant=row.vertexBindings.commands[1]; TS_ASSERT_EQUALS(constant.kind,kShaderBindFloat); TS_ASSERT_EQUALS(constant.wordOffset,4U); TS_ASSERT_EQUALS(constant.registerIndex,7U); TS_ASSERT_EQUALS(constant.registerCount,1U); TS_ASSERT(constant.integerToFloat);
		TS_ASSERT_EQUALS(row.vertexBindings.commands[2].kind,kShaderBindInteger); TS_ASSERT_EQUALS(row.vertexBindings.commands[3].kind,kShaderBindBoolean);
		TS_ASSERT_EQUALS(row.vertexBindings.commands[4].textureProperty,3U); TS_ASSERT_EQUALS(table.pipelines[1].flags,257U);
	}
	void testPipelineLookupUsesBothKeysAndRejectsMissingDisabledOrCyclicCandidates() {
		using namespace Reevengi::HD; ShaderPackage p; ShaderPipelineTable table; Common::String error;
		TS_ASSERT(decodeShaderPackage(pipelineFixture(),p,error)); TS_ASSERT(decodeShaderPipelineTable(p,table,error));
		TS_ASSERT_EQUALS(findShaderPipeline(table,0x12345678),&table.pipelines[0]);
		TS_ASSERT_EQUALS(findShaderPipeline(table,0x12345678,7),&table.pipelines[0]); TS_ASSERT_EQUALS(findShaderPipeline(table,0x12345678,9),&table.pipelines[1]);
		TS_ASSERT(!findShaderPipeline(table,0)); TS_ASSERT(!findShaderPipeline(table,0,0)); TS_ASSERT(!findShaderPipeline(table,0x22345678)); TS_ASSERT(!findShaderPipeline(table,0x12345678,8));
		table.nodes[1].pipeline=0x80000000; TS_ASSERT(!findShaderPipeline(table,0x12345678));
		table.nodes[2].next=1; TS_ASSERT(!findShaderPipeline(table,0x12345678,8));
		table.buckets[0x678]=0xffffffff; TS_ASSERT(!findShaderPipeline(table,0x12345678));
	}
	void testPipelineMFXValidationChecksResourceKindsAndConstantSpans() {
		using namespace Reevengi::HD; ShaderPackage p; ShaderPipelineTable table; Common::String error;
		TS_ASSERT(decodeShaderPackage(pipelineFixture(),p,error)); TS_ASSERT(decodeShaderPipelineTable(p,table,error));
		ShaderMetadata metadata; metadata.checksum=p.checksum; metadata.symbols.resize(4);
		metadata.symbols[1].flags=kShaderConstantBuffer; metadata.symbols[1].constantWords=16;
		metadata.symbols[2].flags=kShaderSampler; metadata.symbols[3].flags=kShaderTexture;
		TS_ASSERT(validateShaderPipelineSymbols(metadata,table,error)); metadata.symbols[1].constantWords=12;
		TS_ASSERT(!validateShaderPipelineSymbols(metadata,table,error)); metadata.symbols[1].constantWords=16;
		metadata.symbols[2].flags=kShaderTexture; TS_ASSERT(!validateShaderPipelineSymbols(metadata,table,error));
		metadata.symbols[2].flags=kShaderSampler; metadata.checksum=0; TS_ASSERT(!validateShaderPipelineSymbols(metadata,table,error));
	}
	void testMalformedPipelineReplacementPreservesPublishedTables() {
		using namespace Reevengi::HD; ShaderPackage p; ShaderPipelineTable table; Common::String error;
		TS_ASSERT(decodeShaderPackage(pipelineFixture(),p,error)); TS_ASSERT(decodeShaderPipelineTable(p,table,error));
		for (uint mode=0;mode<9;++mode) {
			auto b=pipelineFixture(); byte *body=b.data()+36;
			if (!mode) WRITE_LE_UINT32(body,0xfffffff0);
			if (mode==1) WRITE_LE_UINT32(body+16412+8,1); // Count/type groups disagree.
			if (mode==2) WRITE_LE_UINT32(body+16540+8,4); // Descriptor no longer matches decoded program.
			if (mode==3) WRITE_LE_UINT32(body+16564+16+8,1); // Self cycle.
			if (mode==4) WRITE_LE_UINT32(body+16564+32+12,2); // Invalid pipeline.
			if (mode==5) WRITE_LE_UINT32(body+28+0x678*4,3); // Invalid hash bucket.
			if (mode==6) WRITE_LE_UINT32(body+16484,(3<<12)|(2<<22)|2); // Sampler outside binding list.
			if (mode==7) WRITE_LE_UINT32(body+16412+28,1); // Binding-list span overrun.
			if (mode==8) WRITE_LE_UINT32(body+16564+32,0x12345679); // Cross-bucket chain.
			ShaderPackage bad; TS_ASSERT(decodeShaderPackage(b,bad,error)); TS_ASSERT(!decodeShaderPipelineTable(bad,table,error));
			TS_ASSERT_EQUALS(table.pipelines.size(),2U); TS_ASSERT_EQUALS(table.nodes.size(),3U);
		}
	}
	void testRegisterUploadsPreserveBitsConversionsAndTextureDimensionMasks() {
		using namespace Reevengi::HD; ShaderPackage p; ShaderPipelineTable table; Common::String error;
		TS_ASSERT(decodeShaderPackage(pipelineFixture(),p,error)); TS_ASSERT(decodeShaderPipelineTable(p,table,error));
		Common::Array<ShaderBindingValue> values; values.resize(3); values[0].constantData.resize(64);
		for (uint i=0;i<16;++i) WRITE_LE_UINT32(values[0].constantData.data()+i*4,i);
		WRITE_LE_UINT32(values[0].constantData.data()+4*4,0xffffffff); WRITE_LE_UINT32(values[0].constantData.data()+5*4,16777217);
		values[1].kind=kShaderSampler; values[2].kind=kShaderTexture; values[2].width=8; values[2].packedHeight=0xc010; values[2].packedDepth=0xf802;
		ShaderBindingUploads uploads; TS_ASSERT(prepareShaderBindingUploads(table.pipelines[0].vertexBindings,values,uploads,error));
		TS_ASSERT_EQUALS(uploads.samplers.size(),1U); TS_ASSERT_EQUALS(uploads.samplers[0].textureResource,2U); TS_ASSERT_EQUALS(uploads.constants.size(),4U);
		TS_ASSERT_EQUALS(uploads.constants[0].words[0],0xbf800000U); TS_ASSERT_EQUALS(uploads.constants[0].words[1],0x4b800000U); // -1, rounded 16777217.
		TS_ASSERT_EQUALS(uploads.constants[1].kind,kShaderBindInteger); TS_ASSERT_EQUALS(uploads.constants[1].words[0],8U);
		TS_ASSERT_EQUALS(uploads.constants[2].kind,kShaderBindBoolean); TS_ASSERT_EQUALS(uploads.constants[2].words.size(),1U); TS_ASSERT_EQUALS(uploads.constants[2].words[0],12U);
		TS_ASSERT_EQUALS(uploads.constants[3].kind,kShaderBindFloat); TS_ASSERT_EQUALS(uploads.constants[3].words[0],0x3e000000U); TS_ASSERT_EQUALS(uploads.constants[3].words[1],0x3d800000U); TS_ASSERT_EQUALS(uploads.constants[3].words[2],0x3f000000U); TS_ASSERT_EQUALS(uploads.constants[3].words[3],0U);
		auto invalid=table.pipelines[0].vertexBindings; invalid.commands[0].registerIndex=16;
		TS_ASSERT(!prepareShaderBindingUploads(invalid,values,uploads,error)); TS_ASSERT_EQUALS(uploads.constants.size(),4U);
		auto stage=table.pipelines[0].vertexBindings; stage.commands.remove_at(0); stage.commands.remove_at(0); stage.commands.remove_at(0); stage.commands.remove_at(0);
		stage.commands[0].textureProperty=7; TS_ASSERT(prepareShaderBindingUploads(stage,values,uploads,error)); TS_ASSERT_EQUALS(uploads.constants[0].words[1],0x41800000U);
	}
	void testDynamicArrayLimitsKeepUnconvertedBitsAndConvertedVectorOrder() {
		using namespace Reevengi::HD; Common::Array<ShaderBindingValue> values; values.resize(1); values[0].vectorLimitTag=1; values[0].constantData.resize(64*4);
		for (uint i=0;i<64;++i) WRITE_LE_UINT32(values[0].constantData.data()+i*4,i==0 ? 0x7fc12345U : i);
		ShaderStageBindings stage; ShaderBindingCommand command; command.kind=kShaderBindFloat; command.registerIndex=7; command.registerCount=20; stage.commands.push_back(command);
		ShaderBindingUploads uploads; Common::String error; TS_ASSERT(prepareShaderBindingUploads(stage,values,uploads,error));
		TS_ASSERT_EQUALS(uploads.constants.size(),1U); TS_ASSERT_EQUALS(uploads.constants[0].registerCount,16U); TS_ASSERT_EQUALS(uploads.constants[0].words[0],0x7fc12345U);
		stage.commands[0].integerToFloat=true; TS_ASSERT(prepareShaderBindingUploads(stage,values,uploads,error)); TS_ASSERT_EQUALS(uploads.constants.size(),16U);
		TS_ASSERT_EQUALS(uploads.constants[15].registerIndex,22U); TS_ASSERT_EQUALS(uploads.constants[15].registerCount,1U);
		values[0].vectorLimitTag=0; TS_ASSERT(!prepareShaderBindingUploads(stage,values,uploads,error)); TS_ASSERT_EQUALS(uploads.constants.size(),16U);
		values[0].vectorLimitTag=16; TS_ASSERT(!prepareShaderBindingUploads(stage,values,uploads,error));
	}
	void testOriginalBytecodeAndTopLevelConstantBindingsAreRetained() {
		using namespace Reevengi::HD; auto b=fixture(); ShaderPackage p; Common::String error; TS_ASSERT(decodeShaderPackage(b,p,error));
		TS_ASSERT_EQUALS(p.vertexPrograms,1U); TS_ASSERT_EQUALS(p.programs.size(),1U); if (p.programs.empty()) return;
		TS_ASSERT_EQUALS(p.indexData.size(),36U); TS_ASSERT_EQUALS(READ_LE_UINT32(p.indexData.data()+28),136U);
		const auto &s=p.programs[0]; TS_ASSERT(!s.pixel); TS_ASSERT_EQUALS(s.bytecode.size(),136U); TS_ASSERT_EQUALS(s.instructions,1U);
		TS_ASSERT_EQUALS(s.constantTableOffset,12U); TS_ASSERT_EQUALS(s.constants.size(),1U); if (s.constants.empty()) return;
		TS_ASSERT_EQUALS(s.constants[0].name,"sLightParam0"); TS_ASSERT_EQUALS(s.constants[0].registerSet,2U); TS_ASSERT_EQUALS(s.constants[0].registerIndex,7U);
		TS_ASSERT_EQUALS(s.constants[0].columns,4U); TS_ASSERT_EQUALS(s.constants[0].defaultOffset,64U);
	}
	void testContiguousVertexPixelProgramsAndZeroOperandFlowInstructions() {
		using namespace Reevengi::HD; auto b=fixture(); b.resize(308); memcpy(b.data()+172,b.data()+36,136);
		WRITE_LE_UINT16(b.data()+14,1); WRITE_LE_UINT32(b.data()+28,272); WRITE_LE_UINT32(b.data()+172,0xffff0300); WRITE_LE_UINT32(b.data()+192,0xffff0300); memcpy(b.data()+172+12+85,"ps_3_0",8);
		// Replace MOV plus operands with three zero-operand flow instructions.
		for (uint i=0;i<3;++i) WRITE_LE_UINT32(b.data()+292+i*4,0);
		ShaderPackage p; Common::String error; TS_ASSERT(decodeShaderPackage(b,p,error)); TS_ASSERT_EQUALS(p.programs.size(),2U);
		if (p.programs.size()==2) { TS_ASSERT(p.programs[1].pixel); TS_ASSERT_EQUALS(p.programs[1].instructions,3U); }
	}
	void testMalformedShaderReplacementPreservesPublishedPrograms() {
		using namespace Reevengi::HD; ShaderPackage p; Common::String error; TS_ASSERT(decodeShaderPackage(fixture(),p,error));
		for (uint mode=0;mode<6;++mode) {
			auto b=fixture();
			if (!mode) WRITE_LE_UINT32(b.data()+40,0x7ffffffe);
			if (mode==1) WRITE_LE_UINT32(b.data()+156,0x0f000001);
			if (mode==2) WRITE_LE_UINT32(b.data()+76,0xfffffffe);
			if (mode==3) WRITE_LE_UINT32(b.data()+168,0);
			if (mode==4) WRITE_LE_UINT32(b.data()+32,35);
			if (mode==5) b.push_back(0);
			TS_ASSERT(!decodeShaderPackage(b,p,error)); TS_ASSERT_EQUALS(p.checksum,0x244bbc26U); TS_ASSERT_EQUALS(p.programs.size(),1U);
		}
	}
};
