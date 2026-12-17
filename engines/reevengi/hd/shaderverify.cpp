/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/shader.h"
#include "engines/reevengi/hd/material.h"
#include "engines/reevengi/hd/pipeline.h"
#include "engines/reevengi/hd/binding.h"
#include "engines/reevengi/hd/vertex.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/fs.h"
namespace Reevengi {
namespace HD {
static bool verifyOriginalMaterialsAndModels(const Common::Path &game,const ShaderMetadata &metadata,Common::String &error) {
	ShaderBindingContext defaults;
	if (!createShaderBindingContext(metadata,defaults,error)) return false;
	Common::FSList directories; directories.push_back(Common::FSNode(game.join("nativePC/arc")));
	uint libraries=0,materials=0,textures=0,commands=0,constantBytes=0,animated=0,animationBytes=0;
	uint kinds[4]={0,0,0,0};
	uint models=0,modelBatches=0,modelVertices=0,modelIndices=0,modelVertexBytes=0,modelIndexBytes=0,modelMetadataBytes=0;
	uint modelJoints=0;
	ModelMatrixMapAllocator matrixMap; ShaderBufferValue matrixBuffer; matrixBuffer.source=17;
	matrixBuffer.data.resize(16384*64); memset(matrixBuffer.data.data(),0xcd,matrixBuffer.data.size());
	ShaderBufferValue absentBuffer; ShaderTextureValue absentTexture; Common::Array<byte> matrixScratch; matrixScratch.resize(16); memset(matrixScratch.data(),0xcd,16);
	uint matrixBlocks=0,matrixAllocations=0;
	for (uint d=0;d<directories.size();++d) {
		Common::FSList children;
		if (directories.size()>512 || !directories[d].getChildren(children,Common::FSNode::kListAll)) { error="Cannot enumerate original material archives"; return false; }
		for (const Common::FSNode &node:children) {
			if (node.isDirectory()) { directories.push_back(node); continue; }
			if (!node.getName().hasSuffix(".arc")) continue;
			Common::File file; ArcIndex archive;
			if (!file.open(node) || !archive.load(file,error)) return false;
			for (uint i=0;i<archive.entries().size();++i) {
				if (archive.entries()[i].type==0x58a15856) {
					Common::Array<byte> data; SceneMesh mesh; Common::Array<uint> groups;
					if (!archive.readEntry(file,i,data,error) || data.size()<132) return false;
					const uint count=READ_LE_UINT16(data.data()+8),start=READ_LE_UINT32(data.data()+48);
					if (!count || count>1024 || uint64(start)+count*48>data.size()) return false;
					bool selected[4096]={};
					for (uint b=0;b<count;++b) {
						const uint group=READ_LE_UINT32(data.data()+start+b*48+4)&4095;
						if (!selected[group]) { groups.push_back(group); selected[group]=true; }
					}
					if (!decodePlayerMesh(data,mesh,error,&groups) || !mesh.streams) {
						warning("HD original model streams: %s: %s",archive.entries()[i].path.c_str(),error.c_str()); return false;
					}
					++models; modelMetadataBytes+=mesh.streams->metadata.size();
					Common::Array<Math::Matrix4> jointPose; jointPose.resize(READ_LE_UINT16(data.data()+6)); ModelJointRows jointRows;
					if (!prepareModelJointRows(*mesh.streams,jointPose,jointRows,error)) return false;
					modelJoints+=jointRows.count;
					if (jointRows.count) {
						uint32 handle; ModelMatrixMapPlan plan;
						if (!allocateModelMatrixMap(matrixMap,jointRows.count,handle,error) || !planModelMatrixMap(handle,16384,plan,error) ||
							!writeModelMatrixMap(matrixMap,handle,16384,jointRows,matrixBuffer.data,error)) return false;
						if (memcmp(matrixBuffer.data.data()+plan.byteOffset,jointRows.data.data(),jointRows.data.size())) { error="Original matrix-map placement changed joint rows"; return false; }
						ShaderBindingContext context=defaults;
						if (!applyModelMatrixMapBindings(metadata,handle,16384,absentTexture,absentTexture,matrixBuffer,absentBuffer,matrixScratch,context,error)) return false;
						++matrixAllocations; matrixBlocks+=plan.blocks;
					}
					for (uint limit:{32U,64U}) {
						ModelJointFunctions functions; ShaderBindingContext context=defaults;
						if (!selectModelJointFunctions(jointRows.count,limit,functions,error) || !applyModelJointFunctions(metadata,functions,defaults,context,error)) return false;
					}
					for (const ModelStreamBatch &batch:mesh.streams->batches) {
						ShaderModelInput input;
						if (!prepareModelShaderInput(metadata,batch,input,error)) return false;
						ShaderBindingContext context=defaults;
						if (!applyModelShaderFunctions(metadata,batch,defaults,context,error)) return false;
						for (uint flags:{4U,0x100U,0x104U}) for (uint light:{0U,4U}) for (uint pass:{0U,17U}) {
							ModelLightMaskState state; state.hasLightContext=true; state.modelFlags=flags; state.lightContextFlags=light; state.renderPass=pass; state.modelRenderFlags=16;
							ModelLightMaskBinding binding;
							if (!selectModelLightMask(batch,state,binding,error) || !applyModelLightMaskFunction(metadata,binding,defaults,context,error)) return false;
						}
						++modelBatches; modelVertices+=batch.vertexCount; modelIndices+=input.indices.size(); modelVertexBytes+=batch.vertices.size(); modelIndexBytes+=batch.indices.size();
						for (uint index=0;index<input.indices.size();++index) {
							const SceneTriangle &triangle=mesh.triangles[(batch.firstIndex+index)/3];
							if (triangle.vertex[index%3]!=batch.firstVertex+input.indices[index] || triangle.material!=int(batch.material)) { error="Packed model draw indices differ from decoded mesh"; return false; }
						}
					}
					continue;
				}
				if (archive.entries()[i].type!=0x2749c8a8) continue;
				Common::Array<byte> data; MaterialLibrary library;
				if (!archive.readEntry(file,i,data,error) || !decodeMaterialLibrary(data,library,error) || !resolveMaterialLibrary(metadata,library,error)) {
					warning("HD material metadata: %s: %s",archive.entries()[i].path.c_str(),error.c_str()); return false;
				}
				++libraries; materials+=library.materials.size(); textures+=library.textures.size();
				for (const MaterialDefinition &material:library.materials) {
					commands+=material.resources.size(); animationBytes+=material.animationData.size();
					if (!material.animationData.empty()) ++animated;
					for (const MaterialResource &resource:material.resources) {
						if (resource.kind()>3) return false;
						++kinds[resource.kind()]; constantBytes+=resource.constantData.size();
					}
				}
			}
		}
	}
	if (libraries!=1541 || materials!=4201 || textures!=8119 || commands!=122689 || constantBytes!=1744032 ||
		animated!=264 || animationBytes!=25176 || kinds[0]!=89586 || kinds[1]!=8466 || kinds[2]!=12246 || kinds[3]!=12391) {
		error="Original MRL material profile differs"; return false;
	}
	debug("HD original materials: PASS: %u MRL libraries, %u materials, %u texture records, %u resolved commands, %u authored constant bytes, %u animated materials/%u retained animation bytes; shader execution and material-animation evaluation remain pending",libraries,materials,textures,commands,constantBytes,animated,animationBytes);
	if (models!=1541 || modelBatches!=15240 || modelVertices!=4380108 || modelIndices!=14007957 || modelVertexBytes!=94225976 || modelIndexBytes!=28015914 || modelMetadataBytes!=6863068) { error="Original packed model profile differs"; return false; }
	debug("HD original model streams: PASS: %u models/%u batches/%u vertices/%u indices, %u packed vertex/%u index/%u metadata bytes; all authored groups and 17 formats map to original MFX declarations; CPU geometry/UV/skin loading and rebased draw indices validated; model GPU draws and live palette/uniform setup remain pending",models,modelBatches,modelVertices,modelIndices,modelVertexBytes,modelIndexBytes,modelMetadataBytes);
	debug("HD original model functions: PASS: morph/skinning/PF bindings and 12 controlled light-mask states resolve for all %u mesh records; live draw state, palettes, light-mask buffer allocation and GPU rendering remain pending",modelBatches);
	if (modelJoints!=7813) { error="Original model joint profile differs"; return false; }
	debug("HD original joint rows: PASS: %u models/%u original inverse-bind matrices/%u packed row bytes with identity poses; generic joint function selection resolves at controlled 32/64-joint limits; live texture/constant-buffer upload and transformed-texture path remain pending",models,modelJoints,modelJoints*48);
	if (matrixAllocations!=1033 || matrixBlocks!=1419) { error="Original matrix-map allocation profile differs"; return false; }
	debug("HD original matrix map: PASS: %u skeletal models/%u twelve-joint blocks in original 64x28 first-fit grid; all %u row bytes retain their exact packed values and claimed addresses; native GPU allocation/upload and frame lifecycle remain pending",matrixAllocations,matrixBlocks,modelJoints*48);
	debug("HD original matrix contexts: PASS: %u staged skeletal models bind CBSkinning and original current/extended buffer snapshots; controlled absent texture/PF inputs preserve defaults; GPU objects, frame lifecycle and model pipeline scheduling remain pending",matrixAllocations);
	return true;
}
bool ProbeEngine::verifyShaderPackages() {
	const Common::Path game=ConfMan.getPath("path"); Common::File metadata;
	if (!metadata.open(Common::FSNode(game.join("nativePC/shader/BHDShaderPackage.mfx"))) || metadata.size()<24 || metadata.size()>16*1024*1024) { _status="Original shader metadata is missing"; return false; }
	Common::Array<byte> data; data.resize(metadata.size()); ShaderMetadata symbols;
	if (metadata.read(data.data(),data.size())!=data.size() || !decodeShaderMetadata(data,symbols,_status)) return false;
	if (symbols.symbols.size()!=2744 || !verifyOriginalMaterialsAndModels(game,symbols,_status)) return false;
	uint functionCount=0,functionDeps=0,resourceDeps=0,techniqueCount=0,passCount=0,constantDefaults=0,constantDefaultBytes=0,layouts=0,vertexFields=0,vertexElements=0,vertexStride=0;
	ShaderBindingContext initialContext;
	Common::Array<uint32> registryContext;
	if (!createShaderBindingContext(symbols,initialContext,_status) || !shaderContextIDs(symbols,initialContext,registryContext,_status)) return false;
	for (uint i=0;i<symbols.symbols.size();++i) {
		const ShaderSymbol &symbol=symbols.symbols[i];
		if (!symbol.defaultConstants.empty()) { ++constantDefaults; constantDefaultBytes+=symbol.defaultConstants.size(); }
		if (symbol.kind()==kShaderFunction) { ++functionCount; functionDeps+=symbol.functionDependencies.size(); resourceDeps+=symbol.resourceDependencies.size(); }
		if (symbol.kind()==kShaderTechnique) { ++techniqueCount; passCount+=symbol.passes.size(); }
		if (symbol.kind()==kShaderInputLayout) {
			ShaderVertexDeclaration declaration;
			if (!buildShaderVertexDeclaration(symbol,declaration,_status)) return false;
			++layouts; vertexFields+=symbol.vertexFields.size(); vertexElements+=declaration.elements.size(); vertexStride+=declaration.stride;
		}
	}
	if (functionCount!=1704 || functionDeps!=1215 || resourceDeps!=706 || techniqueCount!=62 || passCount!=226 || constantDefaults!=186 || constantDefaultBytes!=26784) { _status="Original MFX function/technique/default profile differs"; return false; }
	const uint32 noLayouts[4]={};
	for (const ShaderSymbol &symbol:symbols.symbols)
		for (const ShaderTechniquePass &pass:symbol.passes) {
			ShaderPipelineKey key;
			if (!buildShaderPipelineKey(symbols,pass,registryContext,noLayouts,0,key,_status)) return false;
		}
	debug("HD original shader metadata: PASS: %u named MFX symbols, %u functions/%u function dependencies/%u resource dependencies, %u techniques/%u passes; original key traversal accepts the registry's initial function bindings; live draw contexts and GPU states remain pending",symbols.symbols.size()-1,functionCount,functionDeps,resourceDeps,techniqueCount,passCount);
	debug("HD original shader defaults: PASS: %u authored constant buffers/%u bytes; original function ordinals, sampler symbols and null textures retained; live global setters and material texture objects remain pending",constantDefaults,constantDefaultBytes);
	if (layouts!=109 || vertexFields!=730 || vertexElements!=400 || vertexStride!=2924) { _status="Original vertex declaration profile differs"; return false; }
	debug("HD original vertex declarations: PASS: %u input layouts/%u semantic fields/%u generated elements; original storage coalescing, types, offsets and register usages; GPU model stream binding remains pending",layouts,vertexFields,vertexElements);
	const uint32 checksum=symbols.checksum;
	uint vertices=0,pixels=0,instructions=0,bindings=0,bytes=0,litPrograms=0,pipelines=0,states=0,nodes=0,commands[5]={0,0,0,0,0},lookups=0,contextReferences=0,inputElements=0;
	for (const char *name:{"Game","root","Ending","Viewer"}) {
		Common::File file; ArcIndex archive;
		if (!file.open(Common::FSNode(game.join(Common::String::format("nativePC/sa/DX9/%s.arc",name)))) || !archive.load(file,_status) ||
			archive.entries().size()!=1 || archive.entries()[0].type!=0x02358e1a || archive.entries()[0].path!=Common::String::format("sc\\DX9\\%s",name)) { _status="Original DX9 shader archive differs"; return false; }
		Common::Array<byte> packageData; ShaderPackage package;
		if (!archive.readEntry(file,0,packageData,_status) || !decodeShaderPackage(packageData,package,_status)) return false;
		if (package.checksum!=checksum) { _status="Shader bytecode and MFX metadata checksums differ"; return false; }
		ShaderPipelineTable table;
		if (!decodeShaderPipelineTable(package,table,_status) || !validateShaderPipelineSymbols(symbols,table,_status)) return false;
		for (const ShaderInputState &state:table.inputStates) {
			ShaderInputDeclaration declaration;
			if (!buildShaderInputDeclaration(symbols,state.layouts,declaration,_status)) return false;
			inputElements+=declaration.elements.size();
		}
		pipelines+=table.pipelines.size(); states+=table.inputStates.size(); nodes+=table.nodes.size();
		for (const ShaderPipeline &pipeline:table.pipelines) {
			Common::Array<ShaderBindingValue> values;
			if (!shaderPipelineValues(symbols,pipeline,initialContext,values,_status)) return false;
			contextReferences+=values.size();
			for (const ShaderStageBindings *stage:{&pipeline.vertexBindings,&pipeline.pixelBindings})
				for (const ShaderBindingCommand &command:stage->commands) ++commands[command.kind];
		}
		for (const ShaderPipelineNode &node:table.nodes) {
			if (!(node.key|node.secondary)) continue;
			if (findShaderPipeline(table,node.key,node.secondary)!=&table.pipelines[node.pipeline]) { _status="Original two-key shader lookup differs"; return false; }
			++lookups;
		}
		vertices+=package.vertexPrograms; pixels+=package.pixelPrograms;
		for (const ShaderProgram &program:package.programs) {
			instructions+=program.instructions; bindings+=program.constants.size(); bytes+=program.bytecode.size();
			bool lit=false; for (const ShaderConstant &constant:program.constants) if (constant.name.hasPrefix("sLightParam")) lit=true;
			if (lit) ++litPrograms;
		}
	}
	if (vertices!=293 || pixels!=2881 || instructions!=568190 || bindings!=54830 || bytes!=13004252 || !litPrograms) { _status="Original shader profile differs"; return false; }
	if (pipelines!=6492 || states!=50 || inputElements!=233 || nodes!=6811 || lookups!=6807 || contextReferences!=136583 || commands[0]!=40259 || commands[1]!=111155 || commands[2] || commands[3] || commands[4]!=9547) { _status="Original shader pipeline/register profile differs"; return false; }
	debug("HD original shader pipelines: PASS: %u permutations, %u input states, %u hash nodes/%u two-key lookups, %u sampler/%u float/%u texture-info commands; every shader descriptor matches its original bytecode and all MFX resource kinds/constant spans validate; runtime technique selection and GPU binding remain pending",pipelines,states,nodes,lookups,commands[0],commands[1],commands[4]);
	debug("HD original input streams: PASS: %u combined elements across %u input states; stream numbers and generated register usages retained",inputElements,states);
	debug("HD original shaders: PASS: 4 DX9 SPK packages, %u vertex/%u pixel programs, %u instructions, %u CTAB bindings, %u bytecode bytes, %u programs with original dynamic-light registers; MFX checksum matches; bytecode translation, technique selection and GPU execution remain pending",vertices,pixels,instructions,bindings,bytes,litPrograms);
	return true;
}
} // namespace HD
} // namespace Reevengi
