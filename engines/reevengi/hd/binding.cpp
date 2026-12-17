/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/binding.h"
#include "engines/reevengi/hd/shadow.h"
#include "engines/reevengi/hd/modeluniform.h"
#include "common/endian.h"
namespace Reevengi {
namespace HD {
uint32 shaderTextureIdentity(uint format,uint32 flags,uint resourceKind) {
	if (!(flags&0xff000)) {
		uint property=0;
		switch (format) {
		case 15: property=10; break;
		case 25: property=5; break;
		case 30: property=1; break;
		case 31: property=3; break;
		case 32: case 35: property=8; break;
		case 33: case 36: property=9; break;
		case 37: property=15; break;
		case 41: property=20; break;
		case 42: property=21; break;
		case 43: property=22; break;
		case 47: property=24; break;
		default: break;
		}
		flags|=property<<12;
	}
	// The descriptor's automatic channel mapping occupies bits 20..23 and
	// cannot change its identity byte. Color-space handling can change bit 19.
	const bool colorSpace=format==9 || format==20 || format==22 || format==24 ||
		format==35 || format==36 || format==40 || format==47;
	if (colorSpace && (resourceKind!=2 || format==9 || format==40)) flags|=0x80000;
	return (flags>>12)&255;
}
static bool contextMatches(const ShaderMetadata &metadata,const ShaderBindingContext &context) {
	if (metadata.symbols.empty() || metadata.symbols.size()>4096 || context.checksum!=metadata.checksum || context.slots.size()!=metadata.symbols.size()) return false;
	for (uint i=0;i<context.slots.size();++i) if (context.slots[i].value.kind!=metadata.symbols[i].kind()) return false;
	return true;
}
bool createShaderBindingContext(const ShaderMetadata &metadata,ShaderBindingContext &context,Common::String &error) {
	error="Invalid MFX binding context";
	if (metadata.symbols.empty() || metadata.symbols.size()>4096) return false;
	ShaderBindingContext parsed; parsed.checksum=metadata.checksum; parsed.slots.resize(metadata.symbols.size());
	for (uint i=0;i<metadata.symbols.size();++i) {
		const ShaderSymbol &symbol=metadata.symbols[i]; ShaderContextSlot &slot=parsed.slots[i]; slot.value.kind=symbol.kind();
		if (symbol.kind()==kShaderFunction) { slot.id=i; slot.objectSymbol=i; }
		else if (symbol.kind()==kShaderConstantBuffer) {
			if (!symbol.defaultConstants.empty() && symbol.defaultConstants.size()!=symbol.constantWords*4U) return false;
			slot.value.constantData=symbol.defaultConstants;
		} else if (i && symbol.kind()!=kShaderTexture) slot.objectSymbol=i;
	}
	context=parsed; error.clear(); return true;
}
bool applyMaterialShaderBindings(const ShaderMetadata &metadata,const MaterialDefinition &material,
		const Common::Array<ShaderTextureValue> &textures,const ShaderBindingContext &defaults,ShaderBindingContext &context,Common::String &error) {
	error="Invalid original material binding context";
	if (!contextMatches(metadata,defaults) || !contextMatches(metadata,context)) return false;
	ShaderBindingContext parsed=context;
	for (const MaterialResource &resource:material.resources) {
		const ShaderSymbol *symbol=findShaderSymbol(metadata,resource.symbolID);
		const uint kinds[]={kShaderFunction,kShaderConstantBuffer,kShaderSampler,kShaderTexture};
		if (resource.kind()>3 || !symbol || symbol->kind()!=kinds[resource.kind()]) return false;
		const uint index=symbol-metadata.symbols.data(); ShaderContextSlot &slot=parsed.slots[index];
		if (resource.kind()==0 || resource.kind()==2) {
			const ShaderSymbol *value=findShaderSymbol(metadata,resource.value);
			if (!value || value->kind()!=symbol->kind()) return false;
			const uint implementation=value-metadata.symbols.data(); slot=defaults.slots[implementation];
			if (!resource.kind()) slot.id=((symbol->id^value->id)&0xfffff000U)|implementation;
		} else if (resource.kind()==1) {
			slot.id=0; slot.objectSymbol=0; slot.bufferSource=-1; slot.bufferOffset=0; slot.value.constantData.clear(); slot.value.vectorLimitTag=0;
			if (resource.value) {
				const uint size=symbol->constantWords*4U;
				if (!size || resource.value<material.resources.size()*12 || uint64(resource.value)+size>material.commandData.size()) return false;
				slot.value.constantData.resize(size); memcpy(slot.value.constantData.data(),material.commandData.data()+resource.value,size);
			}
		} else if (!resource.value) slot=defaults.slots[index];
		else {
			if (resource.value>textures.size()) return false;
			slot=ShaderContextSlot(); slot.value.kind=kShaderTexture; slot.texture=textures[resource.value-1];
			if (slot.texture.present) {
				if (slot.texture.identity>255) return false;
				slot.id=(symbol->id&0xfffff000U)|slot.texture.identity;
				slot.value.width=slot.texture.width; slot.value.packedHeight=slot.texture.packedHeight; slot.value.packedDepth=slot.texture.packedDepth;
			}
		}
	}
	context=parsed; error.clear(); return true;
}
bool selectModelShaderFunctions(const ModelStreamBatch &batch,ModelShaderFunctions &functions,Common::String &error) {
	error="Original model draw record disagrees with retained batch";
	if (READ_LE_UINT32(batch.record+20)!=batch.format || READ_LE_UINT16(batch.record+2)!=batch.vertexCount || batch.record[10]!=batch.stride) return false;
	ModelShaderFunctions parsed; parsed.selector=(READ_LE_UINT32(batch.record+8)>>3)&31;
	parsed.morph=(batch.format==0x2f55c03dU || batch.format==0x4325a03eU) ? 0xc2c0f5efU : 0x9e0225eeU;
	if (parsed.selector==1) { parsed.skinning=0x740b94e0U; parsed.skinningPF=0x8822b4e8U; }
	else if (parsed.selector==2) { parsed.skinning=0xf5a244e1U; parsed.skinningPF=0x098b64e9U; }
	else if (parsed.selector) {
		if (parsed.selector<=4 || batch.format==0x2f55c03dU) { parsed.skinning=0xa356e4e3U; parsed.skinningPF=0x6bba74ebU; }
		else { parsed.skinning=0x08c954e5U; parsed.skinningPF=0xc025c4edU; }
	}
	functions=parsed; error.clear(); return true;
}
static bool bindShaderFunction(const ShaderMetadata &metadata,uint32 targetID,uint32 implementationID,
		const ShaderBindingContext &defaults,ShaderBindingContext &context,Common::String &error) {
	const ShaderSymbol *target=findShaderSymbol(metadata,targetID),*implementation=findShaderSymbol(metadata,implementationID);
	if (!target || !implementation || target->kind()!=kShaderFunction || implementation->kind()!=kShaderFunction) { error="Missing original shader function"; return false; }
	ShaderContextSlot &slot=context.slots[target-metadata.symbols.data()]; const uint index=implementation-metadata.symbols.data();
	const ShaderContextSlot &value=defaults.slots[index];
	// The original skips both writes when the selected object already matches.
	if (slot.objectSymbol!=value.objectSymbol) { slot=value; slot.id=((target->id^implementation->id)&0xfffff000U)|index; }
	return true;
}
bool applyShaderLinearColorFunction(const ShaderMetadata &metadata,bool srgb,const ShaderBindingContext &defaults,
		ShaderBindingContext &context,Common::String &error) {
	error="Invalid original renderer color context";
	if (!contextMatches(metadata,defaults) || !contextMatches(metadata,context)) return false;
	ShaderBindingContext parsed=context;
	if (!bindShaderFunction(metadata,0x000903d6U,srgb ? 0x45e673d7U : 0x000903d6U,defaults,parsed,error)) return false;
	context=parsed; error.clear(); return true;
}
bool applyShaderColorFunctions(const ShaderMetadata &metadata,bool srgb,const ShaderBindingContext &defaults,
		ShaderBindingContext &context,Common::String &error) {
	error="Invalid original renderer color context";
	if (!contextMatches(metadata,defaults) || !contextMatches(metadata,context)) return false;
	ShaderBindingContext parsed=context;
	if (!bindShaderFunction(metadata,0x000903d6U,srgb ? 0x45e673d7U : 0x000903d6U,defaults,parsed,error) ||
		!bindShaderFunction(metadata,0xb3d2a4f1U,srgb ? 0x821064f2U : 0xb3d2a4f1U,defaults,parsed,error)) return false;
	context=parsed; error.clear(); return true;
}
bool applyShaderFrontFaceFunction(const ShaderMetadata &metadata,const ShaderFrontFaceState &state,const ShaderBindingContext &defaults,
		ShaderBindingContext &context,Common::String &error) {
	error="Invalid original draw-pass normal context";
	if (!contextMatches(metadata,defaults) || !contextMatches(metadata,context)) return false;
	ShaderBindingContext parsed=context;
	const bool twoSided=!(state.rasterizerFlags&0x38) && !(state.rendererFlags&0x100);
	uint32 implementation=twoSided ? 0x2cb253d9U : 0xd88b43d8U;
	if (state.renderMode==2) {
		if (twoSided && !bindShaderFunction(metadata,0xd88b43d8U,0xe21333dbU,defaults,parsed,error)) return false;
		implementation=0x4e1573daU;
	}
	if (!bindShaderFunction(metadata,0xd88b43d8U,implementation,defaults,parsed,error)) return false;
	context=parsed; error.clear(); return true;
}
bool applyShadowCastBiasFunction(const ShaderMetadata &metadata,float bias,
		const ShaderBindingContext &defaults,ShaderBindingContext &context,Common::String &error) {
	error="Invalid original shadow-cast bias context";
	if(!(bias>=-1000000 && bias<=1000000) || !contextMatches(metadata,defaults) || !contextMatches(metadata,context))return false;
	auto next=context;
	if(!bindShaderFunction(metadata,0x4d0b272bU,bias>0 ? 0xed98e72cU : 0xa970872dU,defaults,next,error))return false;
	context=next;error.clear();return true;
}
bool applyLocalShadowCasterFunction(const ShaderMetadata &metadata,bool point,uint mapType,
		const ShaderBindingContext &defaults,ShaderBindingContext &context,Common::String &error) {
	error="Invalid original local-shadow caster context";
	if(!contextMatches(metadata,defaults) || !contextMatches(metadata,context))return false;
	auto next=context;
	if(!bindShaderFunction(metadata,0xb031f72fU,(point || mapType) ? 0xbe2b0731U : 0xe42a5730U,defaults,next,error))return false;
	context=next;error.clear();return true;
}
bool applyShadowReceiverFunctions(const ShaderMetadata &metadata,const ShadowReceiverFunctions &functions,bool outOfRange,
		const ShaderBindingContext &defaults,ShaderBindingContext &context,Common::String &error) {
	error="Invalid original shadow receiver context";
	if(!contextMatches(metadata,defaults) || !contextMatches(metadata,context))return false;
	auto next=context;
	if(!bindShaderFunction(metadata,0x4d27d683U,outOfRange ? 0xd2179684U : 0x4d27d683U,defaults,next,error))return false;
	const uint32 targets[]={0xa97eb6a1U,0xada616a2U,0,0x51056689U,0xf45c2699U,0x765c669eU,0x8187a67cU};
	for(uint i=0;i<ARRAYSIZE(targets);++i)if(targets[i] && functions.words[i] && !bindShaderFunction(metadata,targets[i],functions.words[i],defaults,next,error))return false;
	if(functions.words[7]){
		const auto *target=findShaderSymbol(metadata,0x44a2724fU),*sampler=findShaderSymbol(metadata,functions.words[7]);
		if(!target || !sampler || target->kind()!=kShaderSampler || sampler->kind()!=kShaderSampler){error="Missing original shadow receiver sampler";return false;}
		next.slots[target-metadata.symbols.data()]=defaults.slots[sampler-metadata.symbols.data()];
	}
	context=next;error.clear();return true;
}
bool applyShadowDepthShaderFunctions(const ShaderMetadata &metadata,bool disableBias,const ShaderBindingContext &defaults,
		ShaderBindingContext &context,Common::String &error) {
	error="Invalid original shadow depth context";
	if (!contextMatches(metadata,defaults) || !contextMatches(metadata,context)) return false;
	ShaderBindingContext parsed=context;
	if (!bindShaderFunction(metadata,0xb031f72fU,0xe42a5730U,defaults,parsed,error) ||
		!bindShaderFunction(metadata,0x4d0b272bU,disableBias ? 0xa970872dU : 0xed98e72cU,defaults,parsed,error)) return false;
	context=parsed; error.clear(); return true;
}
bool applyModelShaderFunctions(const ShaderMetadata &metadata,const ModelStreamBatch &batch,const ShaderBindingContext &defaults,
		ShaderBindingContext &context,Common::String &error) {
	error="Invalid original model shader context";
	if (!contextMatches(metadata,defaults) || !contextMatches(metadata,context)) return false;
	ModelShaderFunctions functions; if (!selectModelShaderFunctions(batch,functions,error)) return false;
	ShaderBindingContext parsed=context;
	if (!bindShaderFunction(metadata,0x9e0225eeU,functions.morph,defaults,parsed,error)) return false;
	if (functions.skinning && (!bindShaderFunction(metadata,0x828154deU,functions.skinning,defaults,parsed,error) ||
		!bindShaderFunction(metadata,0x4acd74e6U,functions.skinningPF,defaults,parsed,error))) return false;
	context=parsed; error.clear(); return true;
}
bool selectModelLightMask(const ModelStreamBatch &batch,const ModelLightMaskState &state,ModelLightMaskBinding &binding,Common::String &error) {
	ModelShaderFunctions functions;
	if (!selectModelShaderFunctions(batch,functions,error)) return false;
	ModelLightMaskBinding parsed; parsed.function=0xea1ac560U;
	if (state.hasLightContext && (state.modelFlags&READ_LE_UINT32(batch.record)&0x104)) {
		if (!(state.lightContextFlags&4)) {
			if ((state.renderPass&31)==17) parsed.function=(state.modelFlags&4) ? 0xb9fe26bdU : 0xcaf746beU;
			else parsed.function=(state.modelFlags&4) ? 0x6e49a6bbU : 0x1d40c6bcU;
		} else {
			uint index=0; bool third=false;
			if ((state.renderPass&31)==17) {
				if (!(state.modelRenderFlags&16)) third=true;
				else if (!(state.modelFlags&4)) index=2;
				else index=((state.modelFlags&0x100U)|0x80U)>>7;
			}
			const uint32 ids[]={0x795f9567U,0x6ae3d75cU,0x19eab75dU,0xd4a8575eU};
			parsed.function=ids[index]; parsed.writeConstants=true;
			parsed.constantWords[0]=(state.modelFlags&4) ? 0x3f800000U : 0;
			parsed.constantWords[1]=(state.modelFlags&0x100) ? 0x3f800000U : 0;
			parsed.constantWords[2]=third ? 0x3f800000U : 0;
		}
	}
	binding=parsed; error.clear(); return true;
}
bool applyModelLightMaskFunction(const ShaderMetadata &metadata,const ModelLightMaskBinding &binding,
		const ShaderBindingContext &defaults,ShaderBindingContext &context,Common::String &error) {
	error="Invalid original model light-mask context";
	if (!contextMatches(metadata,defaults) || !contextMatches(metadata,context)) return false;
	const uint32 ids[]={0xea1ac560U,0xb9fe26bdU,0xcaf746beU,0x6e49a6bbU,0x1d40c6bcU,0x795f9567U,0x6ae3d75cU,0x19eab75dU,0xd4a8575eU};
	bool supported=false; for (uint32 id:ids) if (binding.function==id) supported=true;
	if (!supported) return false;
	ShaderBindingContext parsed=context;
	if (!bindShaderFunction(metadata,0xea1ac560U,binding.function,defaults,parsed,error)) return false;
	context=parsed; error.clear(); return true;
}
bool shaderContextIDs(const ShaderMetadata &metadata,const ShaderBindingContext &context,Common::Array<uint32> &ids,Common::String &error) {
	error="Shader binding context does not match MFX metadata";
	if (!contextMatches(metadata,context)) return false;
	Common::Array<uint32> parsed; parsed.reserve(context.slots.size());
	for (const ShaderContextSlot &slot:context.slots) parsed.push_back(slot.id);
	ids=parsed; error.clear(); return true;
}
bool selectModelJointFunctions(uint jointCount,uint constantBufferLimit,ModelJointFunctions &functions,Common::String &error) {
	error="Original model joint count exceeds supported MOD range";
	if (jointCount>256) return false;
	ModelJointFunctions parsed;
	if (jointCount) {
		parsed.matrix=0x4a1024d9U; parsed.matrixPF=0x364a94daU;
		if (jointCount<=constantBufferLimit) {
			if (jointCount>32) parsed.matrix=0xbb29d4ddU;
			else { parsed.matrix=0x6ade24dbU; parsed.matrixPF=0xfe3714dcU; }
		}
	}
	functions=parsed; error.clear(); return true;
}
bool applyModelJointFunctions(const ShaderMetadata &metadata,const ModelJointFunctions &functions,
		const ShaderBindingContext &defaults,ShaderBindingContext &context,Common::String &error) {
	error="Invalid original model joint-function context";
	if (!contextMatches(metadata,defaults) || !contextMatches(metadata,context)) return false;
	if (!functions.matrix && !functions.matrixPF) { error.clear(); return true; }
	if (!((functions.matrix==0x4a1024d9U && functions.matrixPF==0x364a94daU) ||
		(functions.matrix==0x6ade24dbU && functions.matrixPF==0xfe3714dcU) ||
		(functions.matrix==0xbb29d4ddU && functions.matrixPF==0x364a94daU))) return false;
	ShaderBindingContext parsed=context;
	if (!bindShaderFunction(metadata,0x4a1024d9U,functions.matrix,defaults,parsed,error) ||
		!bindShaderFunction(metadata,0x364a94daU,functions.matrixPF,defaults,parsed,error)) return false;
	context=parsed; error.clear(); return true;
}
static void bindMatrixTexture(const ShaderSymbol &symbol,const ShaderTextureValue &texture,ShaderContextSlot &slot) {
	const bool same=slot.texture.present==texture.present && (!texture.present || slot.texture.source==texture.source);
	if (!same) { slot.id=texture.present ? (symbol.id&0xfffff000U)|texture.identity : 0; slot.objectSymbol=0; }
	slot.texture=texture.present ? texture : ShaderTextureValue();
	slot.value.width=slot.texture.width; slot.value.packedHeight=slot.texture.packedHeight; slot.value.packedDepth=slot.texture.packedDepth;
}
static void bindMatrixBuffer(const ShaderBufferValue &buffer,const ModelMatrixMapPlan &plan,ShaderContextSlot &slot) {
	if (buffer.source<0 || plan.vectorLimitTag>=16) return;
	if (slot.bufferSource!=buffer.source || slot.bufferOffset!=plan.byteOffset || slot.id) {
		slot.bufferSource=buffer.source; slot.bufferOffset=plan.byteOffset; slot.id=0; slot.objectSymbol=0;
		slot.value.vectorLimitTag=plan.vectorLimitTag;
	}
}
static bool refreshMatrixBuffer(const ShaderSymbol &symbol,const ShaderBufferValue &current,const ShaderBufferValue &previous,
		ShaderContextSlot &slot) {
	const ShaderBufferValue *buffer=nullptr;
	if (slot.bufferSource>=0 && slot.bufferSource==current.source) buffer=&current;
	else if (slot.bufferSource>=0 && slot.bufferSource==previous.source) buffer=&previous;
	if (!buffer) return true;
	if (!symbol.constantWords || slot.value.vectorLimitTag>15) return false;
	const uint full=symbol.constantWords*4U,tag=slot.value.vectorLimitTag;
	const uint active=tag ? MIN(full,tag*256U) : full;
	if (slot.bufferOffset>buffer->data.size() || active>buffer->data.size()-slot.bufferOffset) return false;
	// Preserve the available declared span too: individual upload commands
	// can have nonzero offsets. The upload preparer applies the retained tag.
	const uint bytes=MIN<uint64>(full,buffer->data.size()-slot.bufferOffset);
	slot.value.constantData.resize(bytes); memcpy(slot.value.constantData.data(),buffer->data.data()+slot.bufferOffset,bytes);
	return true;
}
bool applyModelMatrixMapBindings(const ShaderMetadata &metadata,uint32 handle,uint32 rowPitch,
		const ShaderTextureValue &currentTexture,const ShaderTextureValue &previousTexture,
		const ShaderBufferValue &currentBuffer,const ShaderBufferValue &previousBuffer,const Common::Array<byte> &scratch,
		ShaderBindingContext &context,Common::String &error) {
	error="Invalid original matrix resource context";
	if (!contextMatches(metadata,context)) return false;
	ModelMatrixMapPlan plan; if (!planModelMatrixMap(handle,rowPitch,plan,error)) return false;
	error="Invalid original matrix resource input";
	for (const ShaderTextureValue *texture:{&currentTexture,&previousTexture})
		if (texture->present && (texture->source<0 || texture->identity>255)) return false;
	if (currentBuffer.source< -1 || previousBuffer.source< -1 ||
		(currentBuffer.source>=0 && currentBuffer.source==previousBuffer.source && currentBuffer.data!=previousBuffer.data)) return false;
	const uint32 ids[]={0xe06ea332U,0x7c770333U,0xab962201U,0x4e7f5202U,0x57b29204U,0x18096203U};
	uint slots[6];
	for (uint i=0;i<6;++i) {
		const ShaderSymbol *symbol=findShaderSymbol(metadata,ids[i]);
		if (!symbol || symbol->kind()!=(i<2 ? kShaderTexture : kShaderConstantBuffer)) return false;
		slots[i]=symbol-metadata.symbols.data();
	}
	const ShaderSymbol &skinning=metadata.symbols[slots[2]];
	if (skinning.constantWords<3 || scratch.size()!=skinning.constantWords*4U) return false;
	ShaderBindingContext parsed=context;
	bindMatrixTexture(metadata.symbols[slots[0]],currentTexture,parsed.slots[slots[0]]);
	bindMatrixTexture(metadata.symbols[slots[1]],previousTexture,parsed.slots[slots[1]]);
	ShaderContextSlot &map=parsed.slots[slots[2]];
	map.objectSymbol=0; map.bufferSource=-1; map.bufferOffset=0; map.value.vectorLimitTag=0; map.value.constantData=scratch;
	for (uint i=0;i<3;++i) WRITE_LE_UINT32(map.value.constantData.data()+i*4,plan.constantWords[i]);
	bindMatrixBuffer(currentBuffer,plan,parsed.slots[slots[3]]);
	bindMatrixBuffer(currentBuffer,plan,parsed.slots[slots[4]]);
	bindMatrixBuffer(previousBuffer,plan,parsed.slots[slots[5]]);
	for (uint i=3;i<6;++i)
		if (!refreshMatrixBuffer(metadata.symbols[slots[i]],currentBuffer,previousBuffer,parsed.slots[slots[i]])) return false;
	context=parsed; error.clear(); return true;
}
bool shaderPipelineValues(const ShaderMetadata &metadata,const ShaderPipeline &pipeline,const ShaderBindingContext &context,
		Common::Array<ShaderBindingValue> &values,Common::String &error) {
	error="Shader pipeline resources do not match binding context";
	if (!contextMatches(metadata,context)) return false;
	Common::Array<ShaderBindingValue> parsed; parsed.reserve(pipeline.symbols.size());
	for (uint symbol:pipeline.symbols) {
		if (!symbol || symbol>=context.slots.size()) return false;
		parsed.push_back(context.slots[symbol].value);
	}
	values=parsed; error.clear(); return true;
}
} // namespace HD
} // namespace Reevengi
