#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/material.h"

class HDMaterialTestSuite : public CxxTest::TestSuite {
private:
	Common::Array<byte> fixture() {
		Common::Array<byte> data;
		data.resize(324);
		memset(data.data(), 0, data.size());
		memcpy(data.data(), "MRL", 3);
		WRITE_LE_UINT32(data.data() + 4, 34);
		WRITE_LE_UINT32(data.data() + 8, 2);
		WRITE_LE_UINT32(data.data() + 12, 2);
		WRITE_LE_UINT32(data.data() + 20, 28);
		WRITE_LE_UINT32(data.data() + 24, 180);
		WRITE_LE_UINT32(data.data() + 28, 0x241f5deb);
		WRITE_LE_UINT32(data.data() + 104, 0x241f5deb);
		memcpy(data.data() + 40, "fixture\\body", 13);
		memcpy(data.data() + 116, "fixture\\hair", 13);
		for (uint i = 0; i < 2; ++i) {
			byte *material = data.data() + 180 + i * 60;
			WRITE_LE_UINT32(material + 8, 12);
			WRITE_LE_UINT32(material + 24, 1);
			WRITE_LE_UINT32(material + 52, 300 + i * 12);
			WRITE_LE_UINT32(data.data() + 300 + i * 12, 3);
			WRITE_LE_UINT32(data.data() + 304 + i * 12, i + 1);
			WRITE_LE_UINT32(data.data() + 308 + i * 12, 0xcd06f000U);
		}
		return data;
	}

public:
	void testOriginalPrelitSelectorIsExplicit() {
		using namespace Reevengi::HD;auto data=fixture();data.resize(348);memset(data.data()+324,0,24);
		WRITE_LE_UINT32(data.data()+184,0xa7dc43dbU);WRITE_LE_UINT32(data.data()+188,24);WRITE_LE_UINT32(data.data()+204,2);WRITE_LE_UINT32(data.data()+232,324);memcpy(data.data()+324,data.data()+300,12);
		WRITE_LE_UINT32(data.data()+336,0);WRITE_LE_UINT32(data.data()+340,0xf90fb577);WRITE_LE_UINT32(data.data()+344,0xfdb6f56d);
		Common::Array<Common::String> names;names.push_back("fixture_body");Common::Array<SceneMaterial> materials;Common::String error;
		TS_ASSERT(decodeMaterials(data,names,materials,error));TS_ASSERT(materials[0].bakedVertexLight);
		WRITE_LE_UINT32(data.data()+340,0);TS_ASSERT(decodeMaterials(data,names,materials,error));TS_ASSERT(!materials[0].bakedVertexLight);
	}
	void testRealtimeMaterialKeepsNormalSelectorAndAuthoredDiffuse(){
		using namespace Reevengi::HD;auto data=fixture();data.resize(400);memset(data.data()+324,0,76);
		WRITE_LE_UINT32(data.data()+184,0xa7dc43dbU);WRITE_LE_UINT32(data.data()+188,76);WRITE_LE_UINT32(data.data()+204,5);WRITE_LE_UINT32(data.data()+232,324);
		memcpy(data.data()+324,data.data()+300,12);
		const uint values[][3]={{3,2,0x22660000},{0,0xb22d7000,0xffbd0000},{0,0x91272000,0x238e2000},{1,60,0x6c801000}};
		for(uint i=0;i<4;++i)for(uint j=0;j<3;++j)WRITE_LE_UINT32(data.data()+336+i*12+j*4,values[i][j]);
		for(uint c=0;c<4;++c)WRITE_LE_FLOAT32(data.data()+384+c*4,(c+1)*.25f);
		Common::Array<Common::String> names;names.push_back("fixture_body");Common::Array<SceneMaterial> materials;Common::String error;
		TS_ASSERT(decodeMaterials(data,names,materials,error));if(materials.empty())return;
		TS_ASSERT_EQUALS(materials[0].normalMapPath,"fixture\\hair");TS_ASSERT(materials[0].normalMapped);TS_ASSERT(materials[0].normalMapPrimaryUV);
		TS_ASSERT_EQUALS(materials[0].normalMap,-1);TS_ASSERT_EQUALS(materials[0].diffuse[0],.25f);TS_ASSERT_EQUALS(materials[0].diffuse[2],.75f);
		WRITE_LE_UINT32(data.data()+352,0xffbd0000);TS_ASSERT(decodeMaterials(data,names,materials,error));TS_ASSERT(!materials[0].normalMapped);
		WRITE_LE_UINT32(data.data()+376,70);TS_ASSERT(!decodeMaterials(data,names,materials,error));TS_ASSERT(materials.empty());
	}
	void testExplicitNullAlbedoIsRetainedWithoutInventingAnAsset() {
		using namespace Reevengi::HD; Common::Array<byte> data=fixture();
		WRITE_LE_UINT32(data.data()+184,0xa7dc43dbU); WRITE_LE_UINT32(data.data()+304,0);
		Common::Array<Common::String> names; names.push_back("fixture_body"); Common::Array<SceneMaterial> materials; Common::String error;
		TS_ASSERT(decodeMaterials(data,names,materials,error)); TS_ASSERT_EQUALS(materials.size(),1U);
		TS_ASSERT(materials[0].nullAlbedo); TS_ASSERT(materials[0].texturePath.empty()); TS_ASSERT_EQUALS(materials[0].texture,-1);
		// A second null binding is still a duplicate, not an unset first path.
		WRITE_LE_UINT32(data.data()+188,24); WRITE_LE_UINT32(data.data()+204,2);
		WRITE_LE_UINT32(data.data()+316,0); TS_ASSERT(!decodeMaterials(data,names,materials,error)); TS_ASSERT(materials.empty());
	}
	void testMaterialHashOrderAndAlpha() {
		Common::Array<byte> data = fixture();
		// Fixed JAMCRC values for these invented material names.
		WRITE_LE_UINT32(data.data() + 184, 0xa7dc43dbU);
		WRITE_LE_UINT32(data.data() + 244, 0xe0832970U);
		WRITE_LE_UINT32(data.data() + 268, (1 << 20) | (4 << 21) | (30 << 8));
		Common::Array<Common::String> names;
		names.push_back("fixture_hair"); names.push_back("fixture_body");
		Common::Array<Reevengi::HD::SceneMaterial> materials;
		Common::String error;
		TS_ASSERT(Reevengi::HD::decodeMaterials(data, names, materials, error));
		TS_ASSERT_EQUALS(materials.size(), 2U);
		if (materials.size() != 2) return;
		TS_ASSERT_EQUALS(materials[0].texturePath, "fixture\\hair");
		TS_ASSERT(materials[0].alphaTest);
		TS_ASSERT_EQUALS(materials[0].alphaReference, 30);
		TS_ASSERT_EQUALS(materials[0].alphaFunction, 4);
		TS_ASSERT_EQUALS(materials[0].definition.resources.size(), 1U);
		TS_ASSERT_EQUALS(materials[0].definition.commandData.size(), 12U);
		TS_ASSERT_EQUALS(materials[1].texturePath, "fixture\\body");
		TS_ASSERT(!materials[1].alphaTest);
	}
	void testOriginalAlphaComparisonFunctionsIncludeTheReferenceBoundary() {
		Reevengi::HD::SceneMaterial material; material.alphaReference=128;
		const bool expected[8][3]={{false,false,false},{true,false,false},{false,true,false},{true,true,false},
			{false,false,true},{true,false,true},{false,true,true},{true,true,true}};
		for (uint function=0;function<8;++function) {
			material.alphaFunction=function; material.alphaTest=false;
			for (uint alpha=127;alpha<=129;++alpha) TS_ASSERT(material.passesAlpha(alpha));
			material.alphaTest=true;
			for (uint alpha=127;alpha<=129;++alpha) TS_ASSERT_EQUALS(material.passesAlpha(alpha),expected[function][alpha-127]);
		}
		material.alphaFunction=4; material.alphaReference=0;
		TS_ASSERT(!material.passesAlpha(0)); TS_ASSERT(material.passesAlpha(1));
	}

	void testMaterialBoundsAndMissingBindings() {
		Common::Array<Common::String> names;
		names.push_back("fixture_body");
		for (uint mode = 0; mode < 8; ++mode) {
			Common::Array<byte> data = fixture();
			WRITE_LE_UINT32(data.data() + 184, 0xa7dc43dbU);
			switch (mode) {
			case 0: data.resize(27); break;
			case 1: WRITE_LE_UINT32(data.data() + 20, 0xfffffff0U); break;
			case 2: memset(data.data() + 40, 'x', 64); break;
			case 3: WRITE_LE_UINT32(data.data() + 232, 0xfffffff0U); break;
			case 4: WRITE_LE_UINT32(data.data() + 188, 8); break;
			case 5: WRITE_LE_UINT32(data.data() + 304, 3); break;
			case 6: WRITE_LE_UINT32(data.data() + 308, 0); break;
			case 7: WRITE_LE_UINT32(data.data() + 184, 0); break;
			}
			Common::Array<Reevengi::HD::SceneMaterial> materials;
			Common::String error;
			TS_ASSERT(!Reevengi::HD::decodeMaterials(data, names, materials, error));
			TS_ASSERT(materials.empty());
		}
	}
};
