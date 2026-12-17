/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_MATERIAL_H
#define REEVENGI_HD_MATERIAL_H

#include "common/array.h"
#include "common/str.h"
#include "engines/reevengi/hd/arc.h"
#include "engines/reevengi/hd/mfx.h"

namespace Reevengi {
namespace HD {

struct MaterialTexture {
	uint32 type=0;
	Common::String path;
	Common::Array<byte> record; // All 76 bytes, including synthetic-texture descriptors.
};
struct MaterialResource {
	uint32 command=0,value=0,symbolID=0;
	Common::String symbolName,valueName,texturePath;
	Common::Array<byte> constantData;
	uint kind() const { return command&15; }
};
struct MaterialDefinition {
	uint32 type=0,nameHash=0,blendState=0,depthStencilState=0,rasterizerState=0;
	uint32 flags=0,renderFlags=0,blendFactor[4]={0,0,0,0}; // Original float bits.
	Common::String blendName,depthStencilName,rasterizerName;
	Common::Array<MaterialResource> resources;
	Common::Array<byte> commandData,animationData;
};
struct MaterialLibrary {
	uint32 shaderChecksum=0;
	Common::Array<MaterialTexture> textures;
	Common::Array<MaterialDefinition> materials;
};
// Full MRL v34 serialized state/resource records, command/constant payloads and
// animation bytes. Readers preserve a previously published library on failure.
bool decodeMaterialLibrary(const Common::Array<byte> &data,MaterialLibrary &library,Common::String &error);
// Checks the MFX checksum, resolves shader names and extracts each authored
// constant buffer using its MFX word count. No state creation/shader execution.
bool resolveMaterialLibrary(const ShaderMetadata &metadata,MaterialLibrary &library,Common::String &error);

enum SourceAlphaDepthMode { kSourceAlphaDepthDefault, kSourceAlphaDepthNoWrite, kSourceAlphaDepthWrite };
struct SceneMaterial {
	uint32 shaderChecksum=0;
	MaterialDefinition definition;
	Common::String texturePath;
	int texture = -1;
	Common::String normalMapPath;
	int normalMap = -1;
	bool normalMapped=false,normalMapPrimaryUV=false;
	float diffuse[3]={1,1,1}; // CBMaterial.fDiffuse, linear RGB.
	bool bakedVertexLight = false; // Authored FDiffuseVertexColorOcclusion; BC software profile only.
	bool nullAlbedo = false; // Authored tAlbedoMap resource index 0; no asset path.
	bool sourceAlphaBlend = false; // Opt-in software profile; full shader execution remains separate.
	// Native polished-surface profile, opted in by the corridor cabinet only.
	int specularMap=-1,environmentMap=-1; // Environment occupies six consecutive faces.
	float specularStrength=0,glossPower=64,opacityScale=1;
	SourceAlphaDepthMode sourceAlphaDepth = kSourceAlphaDepthDefault; // Explicit authored override for supported blended profiles.
	bool alphaTest = false;
	byte alphaReference = 0;
	byte alphaFunction = 4; // Original zero-based comparison enum; 4 is GREATER.
	bool passesAlpha(byte alpha) const {
		if (!alphaTest) return true;
		switch (alphaFunction) {
		case 0: return false;
		case 1: return alpha<alphaReference;
		case 2: return alpha==alphaReference;
		case 3: return alpha<=alphaReference;
		case 4: return alpha>alphaReference;
		case 5: return alpha!=alphaReference;
		case 6: return alpha>=alphaReference;
		case 7: return true;
		default: return false;
		}
	}
};

struct SceneTexture {
	uint width = 0, height = 0;
	uint format = 0;
	uint32 shaderIdentity = 0;
	// Canonical 0xAARRGGBB colors; independent of the display pixel format.
	Common::Array<uint32> pixels;
};

// Name-hash matching and the renderer's albedo view of the complete records.
// Explicit null resources remain marked; shader default-color semantics are
// not supplied by this reader or the diagnostic flat-color rendering fallback.
bool decodeMaterials(const Common::Array<byte> &data, const Common::Array<Common::String> &names,
	Common::Array<SceneMaterial> &materials, Common::String &error);
// Shared original-model albedo loading for actors and world items.
bool loadModelMaterials(Common::SeekableReadStream &file, const ArcIndex &archive, const Common::String &model,
	const Common::Array<Common::String> &names, Common::Array<SceneMaterial> &materials,
	Common::Array<SceneTexture> &textures, Common::String &error, bool normalMaps = false);

} // namespace HD
} // namespace Reevengi
#endif
