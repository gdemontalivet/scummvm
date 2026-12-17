/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/pipeline.h"
#include "common/endian.h"
namespace Reevengi {
namespace HD {
static bool appendPipelineWord(Common::Array<uint32> &words,uint32 value) {
	if (words.size()>=256) return false;
	words.push_back(value); return true;
}
static bool appendPipelineFunction(const ShaderMetadata &metadata,const Common::Array<uint32> &context,uint32 id,
		Common::Array<byte> &visiting,Common::Array<uint32> &words,uint depth) {
	const uint index=id&4095;
	if (index>=metadata.symbols.size() || depth>=256 || visiting[index]) return false;
	if ((id&0xfffff000U) && !appendPipelineWord(words,id&0xfffff000U)) return false;
	if (!index) return true; // Original null registry entry has no dependencies.
	const ShaderSymbol &symbol=metadata.symbols[index];
	if (symbol.kind()!=kShaderFunction) return false;
	visiting[index]=1;
	for (uint slot:symbol.functionDependencies)
		if (slot>=context.size() || !appendPipelineFunction(metadata,context,context[slot],visiting,words,depth+1)) return false;
	for (uint slot:symbol.resourceDependencies)
		if (slot>=context.size() || (context[slot] && !appendPipelineWord(words,context[slot]))) return false;
	visiting[index]=0; return true;
}
bool buildShaderPipelineKey(const ShaderMetadata &metadata,const ShaderTechniquePass &pass,const Common::Array<uint32> &context,
		const uint32 layouts[4],uint32 extra,ShaderPipelineKey &key,Common::String &error) {
	error="Invalid or excessive shader permutation dependencies";
	if (metadata.symbols.empty() || metadata.symbols.size()>4096) return false;
	ShaderPipelineKey parsed;
	for (uint i=0;i<4;++i) if (layouts[i]) parsed.words.push_back((layouts[i]&0xfffff000U)|i);
	parsed.words.push_back(extra);
	Common::Array<byte> visiting; visiting.resize(metadata.symbols.size()); memset(visiting.data(),0,visiting.size());
	const uint order[]={0,3,4,2,1,5};
	for (uint i:order) if (pass.functions[i] && !appendPipelineFunction(metadata,context,pass.functions[i],visiting,parsed.words,0)) return false;
	parsed.primary=0x811c9dc5U; parsed.secondary=0xffffffffU;
	for (uint32 word:parsed.words) {
		const uint32 salted=word^0x14da14daU;
		for (uint b=0;b<4;++b) parsed.primary=(parsed.primary*0x1000193U)^((salted>>(b*8))&255);
		// Original CRC consumes each word most-significant byte first, retains
		// the running remainder and applies no final complement.
		for (int b=3;b>=0;--b) {
			parsed.secondary^=(word>>(b*8))&255;
			for (uint bit=0;bit<8;++bit) parsed.secondary=(parsed.secondary>>1)^((parsed.secondary&1) ? 0xedb88320U : 0);
		}
	}
	key=parsed; error.clear(); return true;
}
static bool stageBindings(const byte *words,uint count,uint &cursor,uint32 flags,uint symbols,bool pixel,ShaderStageBindings &stage) {
	const uint groups[]={(flags>>8)&15,(flags>>12)&127,(flags>>19)&15,(flags>>23)&31,flags>>28};
	uint total=0; for (uint group:groups) total+=group;
	if (total!=(flags&255) || uint64(cursor)+total>count) return false;
	stage.flags=flags;
	for (uint kind=0;kind<5;++kind) for (uint i=0;i<groups[kind];++i) {
		ShaderBindingCommand command; command.kind=ShaderBindingKind(kind); command.packed=READ_LE_UINT32(words+cursor++*4);
		const uint32 word=command.packed;
		if (kind==kShaderBindSampler) {
			command.resource=(word>>12)&1023; command.textureResource=word>>22; command.registerIndex=word&4095;
			if (command.resource>=symbols || command.textureResource>=symbols || command.registerIndex>(pixel ? 15U : 3U)) return false;
		} else {
			command.registerIndex=(word>>16)&255; command.registerCount=word>>24;
			if (kind==kShaderBindTextureInfo) {
				command.resource=(word>>1)&127; command.textureProperty=(word>>8)&255;
				if (command.textureProperty!=3 && command.textureProperty!=7) return false;
			} else {
				command.resource=(word>>1)&31; command.wordOffset=(word>>6)&1023;
				command.integerToFloat=(word&1)!=0;
			}
			const uint registers=kind==kShaderBindInteger || kind==kShaderBindBoolean ? 16 : pixel ? 224 : 256;
			if (command.resource>=symbols || !command.registerCount || command.registerIndex+command.registerCount>registers) return false;
		}
		stage.commands.push_back(command);
	}
	return true;
}
static bool codeDescriptors(const ShaderPackage &package,const byte *body,uint offset,uint count,uint first,bool pixel,Common::Array<ShaderCodeDescriptor> &result) {
	for (uint i=0;i<count;++i) {
		const byte *entry=body+offset+i*12; ShaderCodeDescriptor descriptor;
		descriptor.packed=READ_LE_UINT32(entry); descriptor.reserved=READ_LE_UINT32(entry+4); descriptor.offset=READ_LE_UINT32(entry+8);
		const ShaderProgram &program=package.programs[first+i];
		if (program.pixel!=pixel || uint64(package.indexData.size())+descriptor.offset!=program.offset ||
			(descriptor.packed>>10)!=program.bytecode.size()) return false;
		result.push_back(descriptor);
	}
	return true;
}
bool decodeShaderPipelineTable(const ShaderPackage &package,ShaderPipelineTable &table,Common::String &error) {
	error="Unsupported or malformed SPK shader pipeline tables";
	const Common::Array<byte> &data=package.indexData;
	if (data.size()<36+16412 || data.size()>32*1024*1024 || READ_BE_UINT32(data.data())!=MKTAG('S','P','K',0) ||
		READ_LE_UINT16(data.data()+8)!=36 || READ_LE_UINT32(data.data()+32)!=data.size() || READ_LE_UINT32(data.data()+4)!=package.checksum) return false;
	const uint pipelines=READ_LE_UINT16(data.data()+10),vertices=READ_LE_UINT16(data.data()+12),pixels=READ_LE_UINT16(data.data()+14);
	const uint states=READ_LE_UINT16(data.data()+18),nodes=READ_LE_UINT32(data.data()+20),symbols=READ_LE_UINT32(data.data()+24);
	if (!pipelines || pipelines>8192 || !states || !nodes || nodes>65536 || package.vertexPrograms!=vertices || package.pixelPrograms!=pixels ||
		package.programs.size()!=vertices+pixels) return false;
	const byte *body=data.data()+36; const uint size=data.size()-36;
	uint offsets[7]; for (uint i=0;i<7;++i) { offsets[i]=READ_LE_UINT32(body+i*4); if (offsets[i]>size || offsets[i]%4) return false; }
	if (offsets[0]!=16412+pipelines*36 || offsets[1]<offsets[0] ||
		uint64(offsets[1])+uint64(symbols)*4!=offsets[2] || uint64(offsets[2])+states*24!=offsets[3] ||
		uint64(offsets[3])+vertices*12!=offsets[4] || uint64(offsets[4])+pixels*12!=offsets[5] || offsets[5]!=offsets[6] ||
		uint64(offsets[6])+uint64(nodes)*16!=size) return false;
	ShaderPipelineTable parsed; parsed.checksum=package.checksum;
	if (!codeDescriptors(package,body,offsets[3],vertices,0,false,parsed.vertices) ||
		!codeDescriptors(package,body,offsets[4],pixels,vertices,true,parsed.pixels)) return false;
	for (uint i=0;i<states;++i) {
		const byte *record=body+offsets[2]+i*24; ShaderInputState state;
		for (uint j=0;j<4;++j) state.layouts[j]=READ_LE_UINT32(record+j*4);
		state.hash=READ_LE_UINT32(record+16); state.reserved=READ_LE_UINT32(record+20); parsed.inputStates.push_back(state);
	}
	const uint commands=(offsets[1]-offsets[0])/4; uint expanded=0;
	for (uint i=0;i<pipelines;++i) {
		const byte *record=body+16412+i*36; ShaderPipeline pipeline;
		pipeline.flags=READ_LE_UINT32(record); pipeline.commandOffset=READ_LE_UINT32(record+4);
		pipeline.vertex=READ_LE_UINT32(record+16); pipeline.pixel=READ_LE_UINT32(record+20); pipeline.inputState=READ_LE_UINT32(record+24);
		pipeline.symbolOffset=READ_LE_UINT32(record+28); const uint count=READ_LE_UINT32(record+32);
		if (pipeline.vertex>=vertices || pipeline.pixel>=pixels || pipeline.inputState>=states || count>4096 || uint64(pipeline.symbolOffset)+count>symbols) return false;
		for (uint j=0;j<count;++j) pipeline.symbols.push_back(READ_LE_UINT32(body+offsets[1]+(pipeline.symbolOffset+j)*4));
		uint cursor=pipeline.commandOffset;
		if (!stageBindings(body+offsets[0],commands,cursor,READ_LE_UINT32(record+8),count,false,pipeline.vertexBindings) ||
			!stageBindings(body+offsets[0],commands,cursor,READ_LE_UINT32(record+12),count,true,pipeline.pixelBindings)) return false;
		expanded+=cursor-pipeline.commandOffset; if (expanded>1024*1024) return false;
		parsed.pipelines.push_back(pipeline);
	}
	for (uint i=0;i<nodes;++i) {
		const byte *record=body+offsets[6]+i*16; ShaderPipelineNode node;
		node.key=READ_LE_UINT32(record); node.secondary=READ_LE_UINT32(record+4); node.next=READ_LE_UINT32(record+8); node.pipeline=READ_LE_UINT32(record+12);
		if (node.next>=nodes || (node.pipeline&0x7fffffffU)>=pipelines) return false;
		parsed.nodes.push_back(node);
	}
	// Validate all chains, including orphaned nodes, before following a lookup.
	Common::Array<byte> colors; colors.resize(nodes); memset(colors.data(),0,colors.size());
	for (uint i=0;i<nodes;++i) {
		Common::Array<uint> path; uint current=i;
		while (!colors[current]) {
			colors[current]=1; path.push_back(current); const uint next=parsed.nodes[current].next;
			if (!next) break;
			if ((parsed.nodes[next].key&4095)!=(parsed.nodes[current].key&4095) || colors[next]==1) return false;
			current=next;
		}
		for (uint index:path) colors[index]=2;
	}
	for (uint i=0;i<4096;++i) {
		const uint node=READ_LE_UINT32(body+28+i*4); parsed.buckets[i]=node;
		if (node>=nodes || ((node || !i) && (parsed.nodes[node].key&4095)!=i)) return false;
	}
	table=parsed; error.clear(); return true;
}
bool validateShaderPipelineSymbols(const ShaderMetadata &metadata,const ShaderPipelineTable &table,Common::String &error) {
	error="SPK pipeline bindings do not match MFX symbols or constant-buffer bounds";
	if (metadata.checksum!=table.checksum) return false;
	for (const ShaderInputState &state:table.inputStates) for (uint id:state.layouts) {
		if (!id) continue;
		const ShaderSymbol *layout=findShaderSymbol(metadata,id); if (!layout || layout->kind()!=kShaderInputLayout) return false;
	}
	for (const ShaderPipeline &pipeline:table.pipelines) {
		for (uint symbol:pipeline.symbols) if (!symbol || symbol>=metadata.symbols.size()) return false;
		for (const ShaderStageBindings *stage:{&pipeline.vertexBindings,&pipeline.pixelBindings}) for (const ShaderBindingCommand &command:stage->commands) {
			if (command.resource>=pipeline.symbols.size()) return false;
			const ShaderSymbol &resource=metadata.symbols[pipeline.symbols[command.resource]];
			if (command.kind==kShaderBindSampler) {
				if (command.textureResource>=pipeline.symbols.size() || (resource.kind()!=kShaderSampler && resource.kind()!=kShaderComparisonSampler) ||
					metadata.symbols[pipeline.symbols[command.textureResource]].kind()!=kShaderTexture) return false;
			} else if (command.kind==kShaderBindTextureInfo) {
				if (resource.kind()!=kShaderTexture) return false;
			} else {
				const uint words=command.registerCount*(command.kind==kShaderBindBoolean ? 1 : 4);
				if (resource.kind()!=kShaderConstantBuffer || command.wordOffset+words>resource.constantWords) return false;
			}
		}
	}
	error.clear(); return true;
}
static uint32 shaderFloatBits(float value) { uint32 bits; memcpy(&bits,&value,4); return bits; }
bool prepareShaderBindingUploads(const ShaderStageBindings &stage,const Common::Array<ShaderBindingValue> &values,ShaderBindingUploads &uploads,Common::String &error) {
	error="Shader register input is missing, unsupported or outside its constant buffer";
	ShaderBindingUploads prepared;
	for (const ShaderBindingCommand &command:stage.commands) {
		if (command.resource>=values.size()) return false;
		const ShaderBindingValue &value=values[command.resource];
		if (command.kind==kShaderBindSampler) {
			if (command.registerIndex>15 || command.textureResource>=values.size() || (value.kind!=kShaderSampler && value.kind!=kShaderComparisonSampler) || values[command.textureResource].kind!=kShaderTexture) return false;
			ShaderSamplerUpload sampler; sampler.registerIndex=command.registerIndex; sampler.samplerResource=command.resource; sampler.textureResource=command.textureResource;
			prepared.samplers.push_back(sampler); continue;
		}
		ShaderConstantUpload upload; upload.kind=command.kind; upload.registerIndex=command.registerIndex; upload.registerCount=command.registerCount;
		if (!upload.registerCount || uint(upload.registerIndex)+upload.registerCount>(command.kind==kShaderBindInteger || command.kind==kShaderBindBoolean ? 16U : 256U)) return false;
		if (command.kind==kShaderBindTextureInfo) {
			if (value.kind!=kShaderTexture || upload.registerCount!=1 || (command.textureProperty!=3 && command.textureProperty!=7)) return false;
			const uint dimensions[]={value.width,uint(value.packedHeight&0x3fff),uint(value.packedDepth&0x7ff)};
			upload.kind=kShaderBindFloat;
			for (uint dimension:dimensions) upload.words.push_back(shaderFloatBits(command.textureProperty==3 ? 1.0f/float(dimension) : float(dimension)));
			upload.words.push_back(0); prepared.constants.push_back(upload); continue;
		}
		if (command.kind!=kShaderBindFloat && command.kind!=kShaderBindInteger && command.kind!=kShaderBindBoolean) return false;
		if (value.kind!=kShaderConstantBuffer || value.vectorLimitTag>15) return false;
		if (command.kind==kShaderBindFloat && value.vectorLimitTag) upload.registerCount=MIN<uint>(upload.registerCount,value.vectorLimitTag*16);
		const uint stride=command.kind==kShaderBindBoolean ? 1 : 4,words=upload.registerCount*stride;
		if ((uint64(command.wordOffset)+words)*4>value.constantData.size()) return false;
		const byte *source=value.constantData.data()+command.wordOffset*4;
		if (command.kind==kShaderBindFloat && command.integerToFloat) {
			// Source issues one API upload per converted vector, rather than
			// interpreting integer storage as IEEE float bits.
			const uint count=upload.registerCount; upload.registerCount=1;
			for (uint vector=0;vector<count;++vector) {
				upload.words.clear(); upload.registerIndex=command.registerIndex+vector;
				for (uint i=0;i<4;++i) upload.words.push_back(shaderFloatBits(float(int32(READ_LE_UINT32(source+(vector*4+i)*4)))));
				prepared.constants.push_back(upload);
			}
		} else {
			for (uint i=0;i<words;++i) upload.words.push_back(READ_LE_UINT32(source+i*4));
			prepared.constants.push_back(upload);
		}
	}
	uploads=prepared; error.clear(); return true;
}
static const ShaderPipeline *pipelineLookup(const ShaderPipelineTable &table,uint32 key,uint32 secondary,bool pair) {
	if (pair ? !(key|secondary) : !key) return nullptr;
	uint node=table.buckets[key&4095];
	if (!node && (key&4095)) return nullptr;
	for (uint steps=0;steps<table.nodes.size() && node<table.nodes.size();++steps) {
		const ShaderPipelineNode &candidate=table.nodes[node];
		if (candidate.key==key && (!pair || candidate.secondary==secondary))
			return candidate.pipeline<table.pipelines.size() ? &table.pipelines[candidate.pipeline] : nullptr;
		if (!candidate.next) break;
		node=candidate.next;
	}
	return nullptr;
}
const ShaderPipeline *findShaderPipeline(const ShaderPipelineTable &table,uint32 key) { return pipelineLookup(table,key,0,false); }
const ShaderPipeline *findShaderPipeline(const ShaderPipelineTable &table,uint32 key,uint32 secondary) { return pipelineLookup(table,key,secondary,true); }
} // namespace HD
} // namespace Reevengi
