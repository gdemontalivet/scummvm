#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/binding.h"
#include "engines/reevengi/hd/shadow.h"
class HDShaderBindingTestSuite : public CxxTest::TestSuite {
	Reevengi::HD::ShaderMetadata metadata() {
		using namespace Reevengi::HD; ShaderMetadata m; m.checksum=123; m.symbols.resize(8);
		const uint kinds[]={0,2,2,0,3,3,1,1};
		for (uint i=0;i<8;++i) { m.symbols[i].flags=kinds[i]; m.symbols[i].id=(i<<16)|i; }
		m.symbols[3].constantWords=4; m.symbols[3].defaultConstants.resize(16);
		for (uint i=0;i<16;++i) m.symbols[3].defaultConstants[i]=i;
		return m;
	}
	Reevengi::HD::ShaderMetadata modelMetadata() {
		using namespace Reevengi::HD; ShaderMetadata m; m.symbols.resize(13);
		const uint32 hashes[]={0,0x9e022000,0xc2c0f000,0x82815000,0x4acd7000,0x740b9000,0xf5a24000,0xa356e000,0x08c95000,0x8822b000,0x098b6000,0x6bba7000,0xc025c000};
		for (uint i=1;i<13;++i) { m.symbols[i].flags=kShaderFunction; m.symbols[i].id=hashes[i]|i; }
		return m;
	}
	Reevengi::HD::ModelStreamBatch modelBatch(uint selector,uint32 format=0xa8fab018) {
		Reevengi::HD::ModelStreamBatch batch; batch.format=format; batch.vertexCount=3; batch.stride=20;
		WRITE_LE_UINT16(batch.record+2,3); WRITE_LE_UINT32(batch.record+8,selector<<3); batch.record[10]=20; WRITE_LE_UINT32(batch.record+20,format); return batch;
	}

	Reevengi::HD::ShaderMetadata shadowMetadata() {
		using namespace Reevengi::HD; ShaderMetadata m; m.checksum=456; m.symbols.resize(9);
		// Deliberately shuffled ordinals: resolve by original upper hash bits.
		const uint32 hashes[]={0,0xa9708000U,0x45e67000U,0xb031f000U,0x00090000U,0xe42a5000U,0xed98e000U,0x4d0b2000U,0xbe2b0000U};
		for (uint i=1;i<9;++i) { m.symbols[i].flags=kShaderFunction; m.symbols[i].id=hashes[i]|i; }
		return m;
	}

	Reevengi::HD::ShaderMetadata passMetadata() {
		using namespace Reevengi::HD; ShaderMetadata m; m.checksum=789; m.symbols.resize(10);
		const uint32 hashes[]={0,0xe2133000U,0x82106000U,0x45e67000U,0xd88b4000U,0xb3d2a000U,0x4e157000U,0x00090000U,0x2cb25000U,0x12345000U};
		for(uint i=1;i<10;++i){m.symbols[i].flags=kShaderFunction;m.symbols[i].id=hashes[i]|i;}
		return m;
	}

public:
 void testReceiverZeroEntriesRetainPriorFunctionsAndLateSamplerFailureIsTransactional() {
  using namespace Reevengi::HD;ShaderMetadata m;m.checksum=101;m.symbols.resize(14);
  const uint32 hashes[]={0,0x4d27d000U,0xd2179000U,0xa97eb000U,0xada61000U,0x51056000U,0xf45c2000U,0x765c6000U,0x8187a000U,0x44a27000U,0x93bbf000U,0xf2b90000U,0x2da0e000U,0xc6bf7000U};
  for(uint i=1;i<14;++i){m.symbols[i].flags=i==9 || i==10?kShaderSampler:kShaderFunction;m.symbols[i].id=hashes[i]|i;}
  ShaderBindingContext defaults,c;Common::String error;TS_ASSERT(createShaderBindingContext(m,defaults,error));c=defaults;c.slots[5].id=123;c.slots[5].objectSymbol=13;
  ShadowReceiverState state;const auto functions=selectShadowReceiverFunctions(true,state);
  // A deliberately unavailable point-filter implementation causes rollback.
  TS_ASSERT(!applyShadowReceiverFunctions(m,functions,true,defaults,c,error));TS_ASSERT_EQUALS(c.slots[1].objectSymbol,1U);TS_ASSERT_EQUALS(c.slots[5].id,123U);
  auto selected=functions;selected.words[4]=0;TS_ASSERT(applyShadowReceiverFunctions(m,selected,true,defaults,c,error));
  TS_ASSERT_EQUALS(c.slots[5].id,123U);TS_ASSERT_EQUALS(c.slots[5].objectSymbol,13U);TS_ASSERT_EQUALS(c.slots[3].objectSymbol,11U);TS_ASSERT_EQUALS(c.slots[9].objectSymbol,10U);
  c.slots[3].id=777;TS_ASSERT(applyShadowReceiverFunctions(m,selected,true,defaults,c,error));TS_ASSERT_EQUALS(c.slots[3].id,777U);
  m.symbols[10].id=0x1234500aU;const auto before=c;TS_ASSERT(!applyShadowReceiverFunctions(m,selected,false,defaults,c,error));
  TS_ASSERT_EQUALS(c.slots[1].id,before.slots[1].id);TS_ASSERT_EQUALS(c.slots[3].id,777U);TS_ASSERT_EQUALS(c.slots[9].objectSymbol,10U);
 }

	void testDrawNormalUsesOnlyTheRecoveredModeRasterAndRendererBits() {
		using namespace Reevengi::HD;auto m=passMetadata();ShaderBindingContext defaults,c;Common::String error;
		TS_ASSERT(createShaderBindingContext(m,defaults,error));
		struct Case {uint16 mode;uint32 raster,flags;uint object;};
		const Case cases[]={
			{0,0,0,8},{1,1,128,8},{65535,0,0,8},
			{1,8,0,4},{1,16,0,4},{1,32,0,4},{1,0,256,4},
			{1,0xffffffffU,0,4},{1,0,0xffffffffU,4},
			{2,0,0,6},{2,8,0,6},{2,0,256,6},{2,0xffffffffU,0xffffffffU,6}
		};
		for(const auto &sample:cases){
			ShaderFrontFaceState state;state.renderMode=sample.mode;state.rasterizerFlags=sample.raster;state.rendererFlags=sample.flags;c=defaults;
			TS_ASSERT(applyShaderFrontFaceFunction(m,state,defaults,c,error));
			TS_ASSERT_EQUALS(c.slots[4].objectSymbol,sample.object);TS_ASSERT_EQUALS(c.slots[9].objectSymbol,9U);
		}
	}
	void testModeTwoIntermediateBindingRefreshesTheFinalObjectsCachedID() {
		using namespace Reevengi::HD;auto m=passMetadata();ShaderBindingContext defaults,c;Common::String error;
		TS_ASSERT(createShaderBindingContext(m,defaults,error));ShaderFrontFaceState state;state.renderMode=2;state.rasterizerFlags=8;c=defaults;
		TS_ASSERT(applyShaderFrontFaceFunction(m,state,defaults,c,error));TS_ASSERT_EQUALS(c.slots[4].id,0x969e3006U);
		c.slots[4].id=123;TS_ASSERT(applyShaderFrontFaceFunction(m,state,defaults,c,error));TS_ASSERT_EQUALS(c.slots[4].id,123U);
		state.rasterizerFlags=0;TS_ASSERT(applyShaderFrontFaceFunction(m,state,defaults,c,error));TS_ASSERT_EQUALS(c.slots[4].objectSymbol,6U);TS_ASSERT_EQUALS(c.slots[4].id,0x969e3006U);
	}
	void testColorFlagBindsLinearColorAndAttenuationWithIndependentCacheHits() {
		using namespace Reevengi::HD;auto m=passMetadata();ShaderBindingContext defaults,c;Common::String error;
		TS_ASSERT(createShaderBindingContext(m,defaults,error));c=defaults;
		TS_ASSERT(applyShaderColorFunctions(m,true,defaults,c,error));TS_ASSERT_EQUALS(c.slots[7].objectSymbol,3U);TS_ASSERT_EQUALS(c.slots[7].id,0x45ef7003U);TS_ASSERT_EQUALS(c.slots[5].objectSymbol,2U);TS_ASSERT_EQUALS(c.slots[5].id,0x31c2c002U);
		c.slots[7].id=77;c.slots[5].id=55;TS_ASSERT(applyShaderColorFunctions(m,true,defaults,c,error));TS_ASSERT_EQUALS(c.slots[7].id,77U);TS_ASSERT_EQUALS(c.slots[5].id,55U);
		TS_ASSERT(applyShaderColorFunctions(m,false,defaults,c,error));TS_ASSERT_EQUALS(c.slots[7].id,7U);TS_ASSERT_EQUALS(c.slots[5].id,5U);
	}
	void testDrawNormalAndColorFailuresPreserveTheEntirePriorContext() {
		using namespace Reevengi::HD;auto m=passMetadata();ShaderBindingContext defaults,c;Common::String error;
		TS_ASSERT(createShaderBindingContext(m,defaults,error));c=defaults;ShaderFrontFaceState state;state.renderMode=2;
		m.symbols[6].id=0x87654006U;TS_ASSERT(!applyShaderFrontFaceFunction(m,state,defaults,c,error));TS_ASSERT_EQUALS(c.slots[4].id,4U);TS_ASSERT_EQUALS(c.slots[4].objectSymbol,4U);
		m=passMetadata();m.symbols[2].id=0x87654002U;TS_ASSERT(!applyShaderColorFunctions(m,true,defaults,c,error));TS_ASSERT_EQUALS(c.slots[7].id,7U);TS_ASSERT_EQUALS(c.slots[5].id,5U);
		m=passMetadata();m.symbols[1].id=0x87654001U;TS_ASSERT(!applyShaderFrontFaceFunction(m,state,defaults,c,error));state.rasterizerFlags=8;TS_ASSERT(applyShaderFrontFaceFunction(m,state,defaults,c,error));
	}

	void testCastBiasFollowsTheSharedDepthBiasSignWithoutChangingCasterCache() {
		using namespace Reevengi::HD;auto m=shadowMetadata();ShaderBindingContext defaults,c;Common::String error;
		TS_ASSERT(createShaderBindingContext(m,defaults,error));c=defaults;
		TS_ASSERT(applyLocalShadowCasterFunction(m,true,0,defaults,c,error));c.slots[3].id=42;
		for(float bias:{-2.f,0.f,2.f}){TS_ASSERT(applyShadowCastBiasFunction(m,bias,defaults,c,error));TS_ASSERT_EQUALS(c.slots[7].objectSymbol,bias>0 ? 6U : 1U);TS_ASSERT_EQUALS(c.slots[3].id,42U);}
		c.slots[7].id=99;TS_ASSERT(applyShadowCastBiasFunction(m,3,defaults,c,error));TS_ASSERT_EQUALS(c.slots[7].id,99U);
		TS_ASSERT(!applyShadowCastBiasFunction(m,1e30f,defaults,c,error));TS_ASSERT_EQUALS(c.slots[7].id,99U);
	}
	void testPointAndSpotCasterPreserveTheIndependentlySelectedBias() {
		using namespace Reevengi::HD;auto m=shadowMetadata();ShaderBindingContext defaults,c;Common::String error;
		TS_ASSERT(createShaderBindingContext(m,defaults,error));c=defaults;TS_ASSERT(applyShadowDepthShaderFunctions(m,true,defaults,c,error));const auto bias=c.slots[7];
		TS_ASSERT(applyLocalShadowCasterFunction(m,true,0,defaults,c,error));TS_ASSERT_EQUALS(c.slots[3].objectSymbol,8U);TS_ASSERT_EQUALS(c.slots[3].id,0x0e1af008U);
		TS_ASSERT_EQUALS(c.slots[7].id,bias.id);c.slots[3].id=42;TS_ASSERT(applyLocalShadowCasterFunction(m,false,1,defaults,c,error));TS_ASSERT_EQUALS(c.slots[3].id,42U);
		TS_ASSERT(applyLocalShadowCasterFunction(m,false,0,defaults,c,error));TS_ASSERT_EQUALS(c.slots[3].objectSymbol,5U);TS_ASSERT_EQUALS(c.slots[3].id,0x541ba005U);
		m.symbols[8].id=0x12345008U;TS_ASSERT(!applyLocalShadowCasterFunction(m,true,0,defaults,c,error));TS_ASSERT_EQUALS(c.slots[3].objectSymbol,5U);TS_ASSERT_EQUALS(c.slots[7].id,bias.id);
	}
	void testShadowPassAndLinearColorAreIndependentAndRestoreTheOriginalDefault() {
		using namespace Reevengi::HD; auto m=shadowMetadata(); ShaderBindingContext defaults,c; Common::String error;
		TS_ASSERT(createShaderBindingContext(m,defaults,error)); c=defaults; c.slots[8].id=99;
		TS_ASSERT(applyShaderLinearColorFunction(m,true,defaults,c,error));
		TS_ASSERT_EQUALS(c.slots[4].objectSymbol,2U); TS_ASSERT_EQUALS(c.slots[4].id,0x45ef7002U);
		TS_ASSERT(applyShadowDepthShaderFunctions(m,true,defaults,c,error));
		TS_ASSERT_EQUALS(c.slots[3].objectSymbol,5U); TS_ASSERT_EQUALS(c.slots[3].id,0x541ba005U);
		TS_ASSERT_EQUALS(c.slots[7].objectSymbol,1U); TS_ASSERT_EQUALS(c.slots[7].id,0xe47ba001U);
		TS_ASSERT_EQUALS(c.slots[4].id,0x45ef7002U); TS_ASSERT_EQUALS(c.slots[8].id,99U);
		TS_ASSERT(applyShadowDepthShaderFunctions(m,false,defaults,c,error));
		TS_ASSERT_EQUALS(c.slots[7].objectSymbol,6U); TS_ASSERT_EQUALS(c.slots[7].id,0xa093c006U);
		TS_ASSERT(applyShaderLinearColorFunction(m,false,defaults,c,error));
		TS_ASSERT_EQUALS(c.slots[4].objectSymbol,4U); TS_ASSERT_EQUALS(c.slots[4].id,4U);
	}
	void testShadowFunctionCacheHitsPreserveExistingIDs() {
		using namespace Reevengi::HD; auto m=shadowMetadata(); ShaderBindingContext defaults,c; Common::String error;
		TS_ASSERT(createShaderBindingContext(m,defaults,error)); c=defaults;
		TS_ASSERT(applyShadowDepthShaderFunctions(m,true,defaults,c,error));
		TS_ASSERT(applyShaderLinearColorFunction(m,true,defaults,c,error));
		c.slots[3].id=13; c.slots[7].id=17; c.slots[4].id=14;
		TS_ASSERT(applyShadowDepthShaderFunctions(m,true,defaults,c,error));
		TS_ASSERT(applyShaderLinearColorFunction(m,true,defaults,c,error));
		TS_ASSERT_EQUALS(c.slots[3].id,13U); TS_ASSERT_EQUALS(c.slots[7].id,17U); TS_ASSERT_EQUALS(c.slots[4].id,14U);
	}
	void testShadowFunctionFailuresDoNotPublishEarlierSlotChanges() {
		using namespace Reevengi::HD; auto m=shadowMetadata(); ShaderBindingContext defaults,c; Common::String error;
		TS_ASSERT(createShaderBindingContext(m,defaults,error)); c=defaults;
		m.symbols[1].id=0x87654001U;
		TS_ASSERT(!applyShadowDepthShaderFunctions(m,true,defaults,c,error));
		TS_ASSERT_EQUALS(c.slots[3].id,3U); TS_ASSERT_EQUALS(c.slots[3].objectSymbol,3U);
		TS_ASSERT_EQUALS(c.slots[7].id,7U);
		m=shadowMetadata(); m.symbols[2].id=0x87654002U;
		TS_ASSERT(!applyShaderLinearColorFunction(m,true,defaults,c,error)); TS_ASSERT_EQUALS(c.slots[4].id,4U);
		c.checksum=0;
		TS_ASSERT(!applyShadowDepthShaderFunctions(m,false,defaults,c,error)); TS_ASSERT_EQUALS(c.slots[3].id,3U);
	}

	void testModelLightMaskRequiresAnIntersectionOfModelAndMeshFlags() {
		using namespace Reevengi::HD; auto batch=modelBatch(1); ModelLightMaskState state; state.hasLightContext=true; state.modelFlags=0x104; state.lightContextFlags=4;
		ModelLightMaskBinding binding; Common::String error;
		TS_ASSERT(selectModelLightMask(batch,state,binding,error)); TS_ASSERT_EQUALS(binding.function,0xea1ac560U); TS_ASSERT(!binding.writeConstants);
		WRITE_LE_UINT16(batch.record,0x100); state.modelFlags=4;
		TS_ASSERT(selectModelLightMask(batch,state,binding,error)); TS_ASSERT_EQUALS(binding.function,0xea1ac560U);
		state.modelFlags=0x104; state.hasLightContext=false;
		TS_ASSERT(selectModelLightMask(batch,state,binding,error)); TS_ASSERT_EQUALS(binding.function,0xea1ac560U);
		state.hasLightContext=true;
		TS_ASSERT(selectModelLightMask(batch,state,binding,error)); TS_ASSERT_EQUALS(binding.function,0x795f9567U); TS_ASSERT(binding.writeConstants);
	}
	void testModelLightMaskSelectsOriginalRenderTargetAndShadowFunctions() {
		using namespace Reevengi::HD; auto batch=modelBatch(1); WRITE_LE_UINT16(batch.record,0x104); ModelLightMaskState state; state.hasLightContext=true;
		ModelLightMaskBinding binding; Common::String error;
		const uint32 expected[]={0x1d40c6bc,0x6e49a6bb,0xcaf746be,0xb9fe26bd};
		for (uint i=0;i<4;++i) {
			state.modelFlags=(i&1) ? 4 : 0x100; state.renderPass=(i&2) ? 17 : 0;
			TS_ASSERT(selectModelLightMask(batch,state,binding,error)); TS_ASSERT_EQUALS(binding.function,expected[i]); TS_ASSERT(!binding.writeConstants);
		}
		state.lightContextFlags=4; state.renderPass=49; state.modelFlags=0x104;
		TS_ASSERT(selectModelLightMask(batch,state,binding,error)); TS_ASSERT_EQUALS(binding.function,0x795f9567U); TS_ASSERT_EQUALS(binding.constantWords[2],0x3f800000U);
		state.modelRenderFlags=16;
		TS_ASSERT(selectModelLightMask(batch,state,binding,error)); TS_ASSERT_EQUALS(binding.function,0xd4a8575eU); TS_ASSERT_EQUALS(binding.constantWords[2],0U);
		state.modelFlags=4;
		TS_ASSERT(selectModelLightMask(batch,state,binding,error)); TS_ASSERT_EQUALS(binding.function,0x6ae3d75cU); TS_ASSERT_EQUALS(binding.constantWords[0],0x3f800000U); TS_ASSERT_EQUALS(binding.constantWords[1],0U);
		state.modelFlags=0x100;
		TS_ASSERT(selectModelLightMask(batch,state,binding,error)); TS_ASSERT_EQUALS(binding.function,0x19eab75dU); TS_ASSERT_EQUALS(binding.constantWords[0],0U); TS_ASSERT_EQUALS(binding.constantWords[1],0x3f800000U);
	}
	void testModelLightMaskObjectCacheAndMalformedReplacementAreTransactional() {
		using namespace Reevengi::HD; ShaderMetadata m; m.symbols.resize(3);
		m.symbols[1].flags=m.symbols[2].flags=kShaderFunction; m.symbols[1].id=0xea1ac001; m.symbols[2].id=0x6e49a002;
		ShaderBindingContext defaults,c; Common::String error; TS_ASSERT(createShaderBindingContext(m,defaults,error)); c=defaults;
		ModelLightMaskBinding binding; binding.function=0x6e49a6bb;
		TS_ASSERT(applyModelLightMaskFunction(m,binding,defaults,c,error)); TS_ASSERT_EQUALS(c.slots[1].objectSymbol,2U); TS_ASSERT_EQUALS(c.slots[1].id,0x84536002U);
		c.slots[1].id=1234; TS_ASSERT(applyModelLightMaskFunction(m,binding,defaults,c,error)); TS_ASSERT_EQUALS(c.slots[1].id,1234U);
		binding.function=0x11111000; TS_ASSERT(!applyModelLightMaskFunction(m,binding,defaults,c,error)); TS_ASSERT_EQUALS(c.slots[1].id,1234U);
		auto bad=modelBatch(0); bad.stride=1; ModelLightMaskState state;
		TS_ASSERT(!selectModelLightMask(bad,state,binding,error)); TS_ASSERT_EQUALS(binding.function,0x11111000U);
	}
	void testModelFlagsSelectOriginalSkinningFamiliesAndSpecialMorphBinding() {
		using namespace Reevengi::HD; const uint32 skin[]={0,0x740b94e0,0xf5a244e1,0xa356e4e3,0xa356e4e3,0x08c954e5}; ModelShaderFunctions f; Common::String error;
		for (uint selector=0;selector<6;++selector) { TS_ASSERT(selectModelShaderFunctions(modelBatch(selector),f,error)); TS_ASSERT_EQUALS(f.skinning,skin[selector]); TS_ASSERT_EQUALS(f.morph,0x9e0225eeU); }
		TS_ASSERT(selectModelShaderFunctions(modelBatch(31),f,error)); TS_ASSERT_EQUALS(f.skinning,0x08c954e5U);
		TS_ASSERT(selectModelShaderFunctions(modelBatch(31,0x2f55c03d),f,error)); TS_ASSERT_EQUALS(f.skinning,0xa356e4e3U); TS_ASSERT_EQUALS(f.skinningPF,0x6bba74ebU); TS_ASSERT_EQUALS(f.morph,0xc2c0f5efU);
		TS_ASSERT(selectModelShaderFunctions(modelBatch(0,0x4325a03e),f,error)); TS_ASSERT_EQUALS(f.skinning,0U); TS_ASSERT_EQUALS(f.morph,0xc2c0f5efU);
	}
	void testModelBindingRetainsZeroSelectorAndCachedObjectIdentity() {
		using namespace Reevengi::HD; auto m=modelMetadata(); ShaderBindingContext defaults,c; Common::String error; TS_ASSERT(createShaderBindingContext(m,defaults,error)); c=defaults;
		TS_ASSERT(applyModelShaderFunctions(m,modelBatch(1),defaults,c,error)); TS_ASSERT_EQUALS(c.slots[3].objectSymbol,5U); TS_ASSERT_EQUALS(c.slots[3].id,0xf68ac005U); TS_ASSERT_EQUALS(c.slots[4].id,0xc2efc009U);
		c.slots[3].id=0x76543210; TS_ASSERT(applyModelShaderFunctions(m,modelBatch(1),defaults,c,error)); TS_ASSERT_EQUALS(c.slots[3].id,0x76543210U);
		TS_ASSERT(applyModelShaderFunctions(m,modelBatch(0,0x2f55c03d),defaults,c,error)); TS_ASSERT_EQUALS(c.slots[1].objectSymbol,2U); TS_ASSERT_EQUALS(c.slots[1].id,0x5cc2d002U); TS_ASSERT_EQUALS(c.slots[3].id,0x76543210U);
		TS_ASSERT(applyModelShaderFunctions(m,modelBatch(0),defaults,c,error)); TS_ASSERT_EQUALS(c.slots[1].id,1U); TS_ASSERT_EQUALS(c.slots[3].objectSymbol,5U);
	}
	void testModelBindingRejectsMalformedRecordsAndMissingFunctionsAtomically() {
		using namespace Reevengi::HD; auto m=modelMetadata(); ShaderBindingContext defaults,c; Common::String error; TS_ASSERT(createShaderBindingContext(m,defaults,error)); c=defaults;
		m.symbols[12].id=0x1111100c; TS_ASSERT(!applyModelShaderFunctions(m,modelBatch(5,0x4325a03e),defaults,c,error)); TS_ASSERT_EQUALS(c.slots[1].id,1U); TS_ASSERT_EQUALS(c.slots[3].objectSymbol,3U);
		ModelShaderFunctions f; TS_ASSERT(selectModelShaderFunctions(modelBatch(1),f,error)); auto bad=modelBatch(2); bad.record[10]=0;
		TS_ASSERT(!selectModelShaderFunctions(bad,f,error)); TS_ASSERT_EQUALS(f.skinning,0x740b94e0U);
	}

	void testInitialContextRetainsAuthoredConstantsNullTexturesAndFunctionOrdinals() {
		using namespace Reevengi::HD; auto m=metadata(); ShaderBindingContext c; Common::String error;
		TS_ASSERT(createShaderBindingContext(m,c,error)); TS_ASSERT_EQUALS(c.slots[1].id,1U); TS_ASSERT_EQUALS(c.slots[2].objectSymbol,2U);
		TS_ASSERT_EQUALS(c.slots[3].value.constantData[15],15U); TS_ASSERT_EQUALS(c.slots[4].objectSymbol,4U);
		TS_ASSERT(!c.slots[6].texture.present); TS_ASSERT_EQUALS(c.slots[6].id,0U);
		m.symbols[3].defaultConstants.pop_back(); TS_ASSERT(!createShaderBindingContext(m,c,error)); TS_ASSERT_EQUALS(c.slots[3].value.constantData.size(),16U);
	}
	void testMaterialOverridesComposeFunctionSamplerConstantAndTextureBindings() {
		using namespace Reevengi::HD; auto m=metadata(); ShaderBindingContext defaults,c; Common::String error;
		TS_ASSERT(createShaderBindingContext(m,defaults,error)); defaults.slots[5].id=0x12345678; c=defaults; c.slots[7].id=0xaabbccdd;
		MaterialDefinition material; material.commandData.resize(64); memset(material.commandData.data(),0x5a,64);
		const uint slots[]={1,3,4,6},values[]={m.symbols[2].id,48,m.symbols[5].id,1};
		for (uint i=0;i<4;++i) {
			MaterialResource r; r.command=i; r.symbolID=m.symbols[slots[i]].id; r.value=values[i];
			if (!i) { r.symbolID=(r.symbolID&0xfffff000U)|4095; r.value=(r.value&0xfffff000U)|4095; } // Stale cached ordinals.
			material.resources.push_back(r);
		}
		Common::Array<ShaderTextureValue> textures; textures.resize(1); textures[0].present=true; textures[0].identity=128; textures[0].width=64; textures[0].packedHeight=32; textures[0].packedDepth=1; textures[0].source=12;
		TS_ASSERT(applyMaterialShaderBindings(m,material,textures,defaults,c,error));
		TS_ASSERT_EQUALS(c.slots[1].id,0x30002U); TS_ASSERT_EQUALS(c.slots[1].objectSymbol,2U); TS_ASSERT_EQUALS(c.slots[4].id,0x12345678U); TS_ASSERT_EQUALS(c.slots[4].objectSymbol,5U);
		TS_ASSERT_EQUALS(c.slots[3].value.constantData[0],0x5aU); TS_ASSERT_EQUALS(c.slots[3].id,0U);
		TS_ASSERT_EQUALS(c.slots[6].id,0x60080U); TS_ASSERT_EQUALS(c.slots[6].texture.source,12); TS_ASSERT_EQUALS(c.slots[7].id,0xaabbccddU);
		ShaderPipeline p; p.symbols.push_back(3); p.symbols.push_back(4); p.symbols.push_back(6); Common::Array<ShaderBindingValue> stage;
		TS_ASSERT(shaderPipelineValues(m,p,c,stage,error)); TS_ASSERT_EQUALS(stage[2].width,64U); TS_ASSERT_EQUALS(stage[0].constantData.size(),16U);
		ShaderStageBindings commands; ShaderBindingCommand command; command.kind=kShaderBindFloat; command.registerCount=1; commands.commands.push_back(command); ShaderBindingUploads uploads;
		TS_ASSERT(prepareShaderBindingUploads(commands,stage,uploads,error)); TS_ASSERT_EQUALS(uploads.constants[0].words[0],0x5a5a5a5aU);
		Common::Array<uint32> ids; TS_ASSERT(shaderContextIDs(m,c,ids,error)); TS_ASSERT_EQUALS(ids[1],0x30002U);
	}
	void testExplicitNullAndAbsentTexturesHaveDistinctOriginalSemantics() {
		using namespace Reevengi::HD; auto m=metadata(); ShaderBindingContext defaults,c; Common::String error; TS_ASSERT(createShaderBindingContext(m,defaults,error));
		defaults.slots[6].id=0x99999080; defaults.slots[6].texture.present=true; c=defaults;
		MaterialDefinition material; MaterialResource r; r.command=3; r.symbolID=m.symbols[6].id; material.resources.push_back(r); Common::Array<ShaderTextureValue> textures; textures.resize(1);
		TS_ASSERT(applyMaterialShaderBindings(m,material,textures,defaults,c,error)); TS_ASSERT_EQUALS(c.slots[6].id,0x99999080U);
		material.resources[0].value=1; TS_ASSERT(applyMaterialShaderBindings(m,material,textures,defaults,c,error)); TS_ASSERT_EQUALS(c.slots[6].id,0U); TS_ASSERT(!c.slots[6].texture.present);
		material.resources[0].command=1; material.resources[0].symbolID=m.symbols[3].id; material.resources[0].value=0;
		TS_ASSERT(applyMaterialShaderBindings(m,material,textures,defaults,c,error)); TS_ASSERT(c.slots[3].value.constantData.empty());
	}
	void testBadOverridesPreserveExistingContextAndPipelineValues() {
		using namespace Reevengi::HD; auto m=metadata(); ShaderBindingContext defaults,c; Common::String error; TS_ASSERT(createShaderBindingContext(m,defaults,error)); c=defaults;
		MaterialDefinition material; MaterialResource r; r.command=0; r.symbolID=m.symbols[1].id; r.value=m.symbols[2].id; material.resources.push_back(r); r.command=3; r.symbolID=m.symbols[6].id; r.value=2; material.resources.push_back(r);
		Common::Array<ShaderTextureValue> textures; textures.resize(1); TS_ASSERT(!applyMaterialShaderBindings(m,material,textures,defaults,c,error)); TS_ASSERT_EQUALS(c.slots[1].id,1U);
		ShaderPipeline p; p.symbols.push_back(3); Common::Array<ShaderBindingValue> values; TS_ASSERT(shaderPipelineValues(m,p,c,values,error)); p.symbols.push_back(8);
		TS_ASSERT(!shaderPipelineValues(m,p,c,values,error)); TS_ASSERT_EQUALS(values.size(),1U);
		c.checksum=0; TS_ASSERT(!applyMaterialShaderBindings(m,material,textures,defaults,c,error));
	}
	void testTextureIdentityIncludesOriginalAutomaticColorSpaceAndExplicitOverrides() {
		using namespace Reevengi::HD;
		TS_ASSERT_EQUALS(shaderTextureIdentity(19,0,0),0U); TS_ASSERT_EQUALS(shaderTextureIdentity(20,0,0),128U); TS_ASSERT_EQUALS(shaderTextureIdentity(24,0,0),128U);
		TS_ASSERT_EQUALS(shaderTextureIdentity(31,0,0),3U); TS_ASSERT_EQUALS(shaderTextureIdentity(35,0,0),136U);
		TS_ASSERT_EQUALS(shaderTextureIdentity(24,0,2),0U); TS_ASSERT_EQUALS(shaderTextureIdentity(9,0,2),128U);
		TS_ASSERT_EQUALS(shaderTextureIdentity(35,0x7000,0),135U); TS_ASSERT_EQUALS(shaderTextureIdentity(35,0x7000,2),7U);
	}
};
