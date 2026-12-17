/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/material.h"
#include "common/crc.h"
#include "common/endian.h"
#include "engines/reevengi/hd/texture.h"
#include "engines/reevengi/hd/binding.h"

namespace Reevengi {
namespace HD {

bool loadModelMaterials(Common::SeekableReadStream &file, const ArcIndex &archive, const Common::String &model,
		const Common::Array<Common::String> &names, Common::Array<SceneMaterial> &materials,
		Common::Array<SceneTexture> &textures, Common::String &error, bool normalMaps) {
	materials.clear(); textures.clear();
	Common::Array<SceneMaterial> bindings;
	Common::Array<SceneTexture> images;
	for (uint i = 0; i < archive.entries().size(); ++i) {
		if (archive.entries()[i].path != model || archive.entries()[i].type != 0x2749c8a8) continue;
		Common::Array<byte> data;
		if (!archive.readEntry(file,i,data,error) || !decodeMaterials(data,names,bindings,error)) return false;
		break;
	}
	if (bindings.empty()) { error = "Model materials were not found: "+model; return false; }
	for (uint m = 0; m < bindings.size(); ++m) {
		if (bindings[m].nullAlbedo) continue;
		for (uint previous = 0; previous < m; ++previous)
			if (bindings[previous].texturePath == bindings[m].texturePath) bindings[m].texture = bindings[previous].texture;
		if (bindings[m].texture >= 0) continue;
		for (uint i = 0; i < archive.entries().size(); ++i) {
			if (archive.entries()[i].path != bindings[m].texturePath || archive.entries()[i].type != 0x241f5deb) continue;
			Common::Array<byte> data; Graphics::Surface surface;
			if (!archive.readEntry(file,i,data,error) || !decodeTexture(data,surface,error)) return false;
			SceneTexture texture; texture.width = surface.w; texture.height = surface.h;
			texture.format=(READ_LE_UINT32(data.data()+12)>>8)&255;
			texture.shaderIdentity=shaderTextureIdentity(texture.format,0,0);
			texture.pixels.resize(texture.width*texture.height);
			for (uint y = 0; y < texture.height; ++y) for (uint x = 0; x < texture.width; ++x) {
				byte a,r,g,b; surface.format.colorToARGB(READ_UINT32(surface.getBasePtr(x,y)),a,r,g,b);
				texture.pixels[y*texture.width+x] = (uint32(a)<<24)|(uint32(r)<<16)|(uint32(g)<<8)|b;
			}
			surface.free(); bindings[m].texture = images.size(); images.push_back(texture); break;
		}
		if (bindings[m].texture < 0) { error = "Model albedo texture was not found: "+bindings[m].texturePath; return false; }
	}
	// The realtime scenery profile uses its authored tangent-space normal maps.
	// Keep this opt-in while other material passes still use the diffuse profile.
	Common::Array<Common::String> normalPaths;
	Common::Array<int> normalIndices;
	if(normalMaps)for(auto &binding:bindings){
		if(binding.normalMapPath.empty() || !binding.normalMapped)continue;
		if(!binding.normalMapPrimaryUV){error="Unsupported normal-map UV selector: "+model;return false;}
		for(uint i=0;i<normalPaths.size();++i)if(normalPaths[i]==binding.normalMapPath)binding.normalMap=normalIndices[i];
		if(binding.normalMap>=0)continue;
		for(uint i=0;i<archive.entries().size();++i){
			if(archive.entries()[i].path!=binding.normalMapPath || archive.entries()[i].type!=0x241f5deb)continue;
			Common::Array<byte> bytes;Graphics::Surface surface;
			if(!archive.readEntry(file,i,bytes,error) || !decodeTexture(bytes,surface,error))return false;
			SceneTexture texture;texture.width=surface.w;texture.height=surface.h;texture.format=(READ_LE_UINT32(bytes.data()+12)>>8)&255;
			texture.shaderIdentity=shaderTextureIdentity(texture.format,0,0);texture.pixels.resize(texture.width*texture.height);
			for(uint y=0;y<texture.height;++y)for(uint x=0;x<texture.width;++x){byte a,r,g,b;surface.format.colorToARGB(READ_UINT32(surface.getBasePtr(x,y)),a,r,g,b);texture.pixels[y*texture.width+x]=(uint32(a)<<24)|(uint32(r)<<16)|(uint32(g)<<8)|b;}
			surface.free();binding.normalMap=images.size();images.push_back(texture);normalPaths.push_back(binding.normalMapPath);normalIndices.push_back(binding.normalMap);break;
		}
		if(binding.normalMap<0){error="Model normal texture was not found: "+binding.normalMapPath;return false;}
	}
	materials = bindings; textures = images; error.clear(); return true;
}

static void materialBytes(const Common::Array<byte> &data,uint offset,uint size,Common::Array<byte> &result) {
	result.resize(size);
	if (size) memcpy(result.data(),data.data()+offset,size);
}
bool decodeMaterialLibrary(const Common::Array<byte> &data,MaterialLibrary &library,Common::String &error) {
	error="Unsupported or malformed MRL v34 material library";
	if (data.size()<28 || data.size()>16*1024*1024 || READ_BE_UINT32(data.data())!=MKTAG('M','R','L',0) || READ_LE_UINT32(data.data()+4)!=34) return false;
	const uint count=READ_LE_UINT32(data.data()+8),textures=READ_LE_UINT32(data.data()+12);
	const uint textureOffset=READ_LE_UINT32(data.data()+20),materialOffset=READ_LE_UINT32(data.data()+24);
	if (!count || count>1024 || textures>1024 || textureOffset<28 || materialOffset<28 ||
		uint64(textureOffset)+uint64(textures)*76>data.size() || uint64(materialOffset)+uint64(count)*60>data.size()) return false;
	MaterialLibrary parsed; parsed.shaderChecksum=READ_LE_UINT32(data.data()+16);
	for (uint t=0;t<textures;++t) {
		const uint offset=textureOffset+t*76; const byte *record=data.data()+offset; MaterialTexture texture;
		texture.type=READ_LE_UINT32(record); materialBytes(data,offset,76,texture.record);
		if (texture.type) {
			const char *start=(const char *)record+12,*end=(const char *)memchr(start,0,64);
			if (!end || end==start) return false;
			texture.path=Common::String(start,end);
		}
		parsed.textures.push_back(texture);
	}
	for (uint m=0;m<count;++m) {
		const byte *record=data.data()+materialOffset+m*60; MaterialDefinition material;
		material.type=READ_LE_UINT32(record); material.nameHash=READ_LE_UINT32(record+4);
		material.blendState=READ_LE_UINT32(record+12); material.depthStencilState=READ_LE_UINT32(record+16); material.rasterizerState=READ_LE_UINT32(record+20);
		material.flags=READ_LE_UINT32(record+24); material.renderFlags=READ_LE_UINT32(record+28);
		for (uint i=0;i<4;++i) material.blendFactor[i]=READ_LE_UINT32(record+32+i*4);
		const uint resources=material.flags&4095,size=READ_LE_UINT32(record+8),start=READ_LE_UINT32(record+52);
		const uint animationSize=READ_LE_UINT32(record+48),animationStart=READ_LE_UINT32(record+56);
		if (uint64(start)+size>data.size() || uint64(animationStart)+animationSize>data.size() || resources*12>size) return false;
		materialBytes(data,start,size,material.commandData); materialBytes(data,animationStart,animationSize,material.animationData);
		for (uint r=0;r<resources;++r) {
			const byte *binding=data.data()+start+r*12; MaterialResource resource;
			resource.command=READ_LE_UINT32(binding); resource.value=READ_LE_UINT32(binding+4); resource.symbolID=READ_LE_UINT32(binding+8);
			if (resource.kind()>4) return false;
			if (resource.kind()==3) {
				if (resource.value>textures) return false;
				if (resource.value) resource.texturePath=parsed.textures[resource.value-1].path;
			}
			material.resources.push_back(resource);
		}
		parsed.materials.push_back(material);
	}
	library=parsed; error.clear(); return true;
}
bool resolveMaterialLibrary(const ShaderMetadata &metadata,MaterialLibrary &library,Common::String &error) {
	error="MRL material bindings do not match MFX shader metadata";
	if (metadata.symbols.empty() || library.shaderChecksum!=metadata.checksum) return false;
	MaterialLibrary parsed=library;
	for (MaterialDefinition &material:parsed.materials) {
		const ShaderSymbol *blend=findShaderSymbol(metadata,material.blendState),*depth=findShaderSymbol(metadata,material.depthStencilState),*raster=findShaderSymbol(metadata,material.rasterizerState);
		if (!blend || blend->kind()!=kShaderBlendState || !depth || depth->kind()!=kShaderDepthStencilState || !raster || raster->kind()!=kShaderRasterizerState) return false;
		material.blendName=blend->name; material.depthStencilName=depth->name; material.rasterizerName=raster->name;
		for (MaterialResource &resource:material.resources) {
			const ShaderSymbol *symbol=findShaderSymbol(metadata,resource.symbolID);
			const uint kinds[]={kShaderFunction,kShaderConstantBuffer,kShaderSampler,kShaderTexture};
			// Command 4's runtime-generated resource is not used by installed MRLs.
			if (resource.kind()>3 || !symbol || symbol->kind()!=kinds[resource.kind()]) return false;
			resource.symbolName=symbol->name; resource.valueName.clear(); resource.constantData.clear();
			if (resource.kind()==0 || resource.kind()==2) {
				const ShaderSymbol *value=findShaderSymbol(metadata,resource.value);
				if (!value || value->kind()!=symbol->kind()) return false;
				resource.valueName=value->name;
			} else if (resource.kind()==1 && resource.value) {
				const uint size=symbol->constantWords*4;
				if (!size || resource.value<material.resources.size()*12 || uint64(resource.value)+size>material.commandData.size()) return false;
				materialBytes(material.commandData,resource.value,size,resource.constantData);
			}
		}
	}
	library=parsed; error.clear(); return true;
}
bool decodeMaterials(const Common::Array<byte> &data,const Common::Array<Common::String> &names,
		Common::Array<SceneMaterial> &materials,Common::String &error) {
	materials.clear(); MaterialLibrary library;
	if (!decodeMaterialLibrary(data,library,error)) return false;
	error="Missing or duplicate MRL v34 model/albedo binding";
	if (names.empty() || names.size()>1024) return false;
	Common::Array<SceneMaterial> result; const Common::CRC32 crc;
	for (const Common::String &name:names) {
		const uint32 hash=crc.crcFast((const byte *)name.c_str(),name.size())^0xffffffffU;
		SceneMaterial material; bool found=false,albedo=false;
		for (const MaterialDefinition &definition:library.materials) {
			if (definition.nameHash!=hash) continue;
			if (found) return false;
			found=true; material.definition=definition; material.shaderChecksum=library.shaderChecksum;
			material.alphaTest=(definition.renderFlags&(1<<20))!=0; material.alphaReference=(definition.renderFlags>>8)&255;
			material.alphaFunction=(definition.renderFlags>>21)&7;
			for (const MaterialResource &resource:definition.resources) {
				if(resource.kind()==0 && (resource.symbolID>>12)==0xfdb6f)material.bakedVertexLight=(resource.value>>12)==0xf90fb;
				if(resource.kind()==0 && (resource.symbolID>>12)==0xffbd0)material.normalMapped=(resource.value>>12)==0xb22d7;
				if(resource.kind()==0 && (resource.symbolID>>12)==0x238e2)material.normalMapPrimaryUV=(resource.value>>12)==0x91272;
				if(resource.kind()==1 && (resource.symbolID>>12)==0x6c801 && resource.value){
					if(resource.value<definition.resources.size()*12 || uint64(resource.value)+16>definition.commandData.size())return false;
					for(uint c=0;c<3;++c){material.diffuse[c]=READ_LE_FLOAT32(definition.commandData.data()+resource.value+c*4);if(!(material.diffuse[c]>=0 && material.diffuse[c]<=1000000))return false;}
				}
				if(resource.kind()==3 && (resource.symbolID>>12)==0x22660){material.normalMapPath=resource.texturePath;continue;}
				if (resource.kind()!=3 || (resource.symbolID>>12)!=0xcd06f) continue;
				if (albedo) return false;
				albedo=true; material.nullAlbedo=resource.value==0; material.texturePath=resource.texturePath;
			}
		}
		if (!found || !albedo) return false;
		result.push_back(material);
	}
	materials=result; error.clear(); return true;
}

} // namespace HD
} // namespace Reevengi
