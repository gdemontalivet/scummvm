#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/geometry.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/texture.h"
#include "engines/reevengi/hd/backdrop.h"

class HDSceneTestSuite : public CxxTest::TestSuite {
private:
	Common::Array<byte> modelFixture() {
		Common::Array<byte> data;
		data.resize(374);
		memset(data.data(), 0, data.size());
		memcpy(data.data(), "MOD", 3);
		data[4] = 210;
		WRITE_LE_UINT16(data.data() + 8, 1);
		WRITE_LE_UINT16(data.data() + 10, 1);
		WRITE_LE_UINT32(data.data() + 12, 3);
		WRITE_LE_UINT32(data.data() + 16, 3);
		WRITE_LE_UINT32(data.data() + 24, 60);
		WRITE_LE_UINT32(data.data() + 44, 132);
		WRITE_LE_UINT32(data.data() + 48, 260);
		WRITE_LE_UINT32(data.data() + 52, 308);
		WRITE_LE_UINT32(data.data() + 56, 368);
		for (uint i = 0; i < 3; ++i) WRITE_LE_FLOAT32(data.data() + 96 + i * 4, 3);
		memcpy(data.data() + 132, "S035_skin__fixture", 18);
		WRITE_LE_UINT16(data.data() + 262, 3);
		data[270] = 20;
		data[271] = 3;
		WRITE_LE_UINT32(data.data() + 280, 0xa8fab018);
		WRITE_LE_UINT32(data.data() + 288, 3);
		WRITE_LE_UINT16(data.data() + 328, 32767);
		WRITE_LE_UINT16(data.data() + 350, 32767);
		WRITE_LE_UINT16(data.data() + 370, 1);
		WRITE_LE_UINT16(data.data() + 372, 2);
		return data;
	}

	Common::Array<byte> collisionFixture() {
		Common::Array<byte> data;
		data.resize(372);
		memset(data.data(), 0, data.size());
		memcpy(data.data(), "SBC\xff", 4);
		WRITE_LE_UINT16(data.data() + 16, 1);
		WRITE_LE_UINT32(data.data() + 24, 1);
		WRITE_LE_UINT32(data.data() + 28, 3);
		// Two empty BVH headers start at 164 and 228, then face at 292.
		WRITE_LE_UINT16(data.data() + 306, 1);
		WRITE_LE_UINT16(data.data() + 308, 2);
		WRITE_LE_FLOAT32(data.data() + 340, 5);
		WRITE_LE_FLOAT32(data.data() + 356 + 8, 5);
		return data;
	}

public:
	void testCinematicBackdropFailurePreservesThePublishedComposition() {
		using namespace Reevengi::HD; Graphics::Surface image; image.create(1,1,Graphics::PixelFormat::createFormatRGBA32());
		const uint32 color=image.format.RGBToColor(12,34,56); image.fillRect(image.getRect(),color);
		Common::Array<float> depth; depth.push_back(0.25f); CutScreenParams params; params.layers=7; params.offsetY=33;
		Common::String error; const uint coordinates[][3]={{0,0,0},{10,0,0},{1,256,0},{1,0,100}};
		Common::Array<byte> alternate; alternate.push_back(19);
		for (const auto &point:coordinates) {
			TS_ASSERT(!loadSceneBackdrop(Common::Path(),point[0],point[1],point[2],image,depth,params,error,&alternate));
			TS_ASSERT_EQUALS(image.w,1); TS_ASSERT_EQUALS(READ_UINT32(image.getBasePtr(0,0)),color);
			TS_ASSERT_EQUALS(depth.size(),1U); TS_ASSERT_EQUALS(depth[0],0.25f); TS_ASSERT_EQUALS(params.layers,7U); TS_ASSERT_EQUALS(params.offsetY,33);
			TS_ASSERT_EQUALS(alternate.size(),1U); TS_ASSERT_EQUALS(alternate[0],19);
		}
		image.free();
	}
	void testEightWeightTexturedCinematicVerticesAndMalformedWeights() {
		using namespace Reevengi::HD; Common::Array<byte> data=modelFixture();
		data.resize(422); memset(data.data()+308,0,114);
		WRITE_LE_UINT16(data.data()+6,8); WRITE_LE_UINT32(data.data()+24,108); WRITE_LE_UINT32(data.data()+56,416);
		data[270]=36; WRITE_LE_UINT32(data.data()+280,0xbb424024);
		for (uint v=0;v<3;++v) {
			byte *p=data.data()+308+v*36; WRITE_LE_UINT16(p+6,4096);
			for (uint w=0;w<8;++w) p[16+w]=w;
			for (uint w=0;w<4;++w) p[12+w]=32;
			WRITE_LE_UINT16(p+24,0x3800); WRITE_LE_UINT16(p+26,0x3400);
			WRITE_LE_UINT16(p+28,0x3000); WRITE_LE_UINT16(p+30,0x3000);
			WRITE_LE_UINT16(data.data()+416+v*2,v);
		}
		SceneMesh mesh; Common::String error; TS_ASSERT(decodePlayerMesh(data,mesh,error)); TS_ASSERT_EQUALS(mesh.skin.size(),3U);
		if (mesh.skin.size()!=3) return;
		TS_ASSERT_DELTA(mesh.skin[0].weight[0],4096/32767.0f,0.000001f);
		TS_ASSERT_DELTA(mesh.skin[0].weight[4],32/255.0f,0.000001f);
		TS_ASSERT_EQUALS(mesh.skin[0].weight[5],0.125f); TS_ASSERT_EQUALS(mesh.skin[0].weight[6],0.125f);
		TS_ASSERT_DELTA(mesh.skin[0].weight[7],1-4096/32767.0f-4*(32/255.0f)-0.25f,0.000001f);
		TS_ASSERT_EQUALS(mesh.skin[0].bone[7],7U); TS_ASSERT(mesh.uv[0].valid); TS_ASSERT_EQUALS(mesh.uv[0].u,0.5f); TS_ASSERT_EQUALS(mesh.uv[0].v,0.25f);
		data[331]=8; TS_ASSERT(!decodePlayerMesh(data,mesh,error)); TS_ASSERT(mesh.vertices.empty());
		data[331]=7; WRITE_LE_UINT16(data.data()+336,0x7c00); TS_ASSERT(!decodePlayerMesh(data,mesh,error));
		WRITE_LE_UINT16(data.data()+336,0x3c00); TS_ASSERT(!decodePlayerMesh(data,mesh,error)); // Negative remaining eighth weight.
		WRITE_LE_UINT16(data.data()+336,0x3000); data[270]=35; TS_ASSERT(!decodePlayerMesh(data,mesh,error));
	}
	void testEightWeightCinematicBridgeVerticesRetainEveryInfluence() {
		using namespace Reevengi::HD; Common::Array<byte> data=modelFixture();
		data.resize(398); memset(data.data()+308,0,90);
		WRITE_LE_UINT16(data.data()+6,8); WRITE_LE_UINT32(data.data()+24,84); WRITE_LE_UINT32(data.data()+56,392);
		data[270]=28; WRITE_LE_UINT32(data.data()+280,0xa320c016);
		for (uint v=0;v<3;++v) {
			byte *p=data.data()+308+v*28;
			for (uint w=0;w<8;++w) { p[8+w]=w; p[16+w]=w==7 ? 31 : 32; }
			WRITE_LE_UINT16(data.data()+392+v*2,v);
		}
		SceneMesh mesh; Common::String error; TS_ASSERT(decodePlayerMesh(data,mesh,error)); TS_ASSERT_EQUALS(mesh.skin.size(),3U);
		if (mesh.skin.size()!=3) return;
		for (uint w=0;w<8;++w) { TS_ASSERT_EQUALS(mesh.skin[0].bone[w],w); TS_ASSERT_DELTA(mesh.skin[0].weight[w],(w==7 ? 31 : 32)/255.0f,0.000001f); }
		TS_ASSERT(!mesh.uv[0].valid); // This bridge stream has no UV coordinates.
		data[323]=8; TS_ASSERT(!decodePlayerMesh(data,mesh,error)); TS_ASSERT(mesh.vertices.empty());
		data[323]=7; data[270]=27; TS_ASSERT(!decodePlayerMesh(data,mesh,error));
		data[270]=28; data[331]=0; TS_ASSERT(!decodePlayerMesh(data,mesh,error)); // Weight sum below valid range.
	}
	void testPhotographicPrincipalPointMovesImageWithoutChangingDepthOrScale() {
		using namespace Reevengi::HD;
		RoomCamera camera = {}; camera.position[1] = 160; camera.position[2] = 600;
		camera.target[1] = 100; camera.fovY = 40;
		RoomProjection centered(camera,800,600);
		camera.offsetX = 23; camera.offsetY = -196;
		RoomProjection shifted(camera,800,600);
		for (uint i = 0; i < 3; ++i) {
			ProjectedPoint a,b; Math::Vector3d point(50,85*i,20);
			TS_ASSERT(centered.project(point,a)); TS_ASSERT(shifted.project(point,b));
			TS_ASSERT_DELTA(b.x-a.x,23,0.001f); TS_ASSERT_DELTA(b.y-a.y,-196,0.001f);
			TS_ASSERT_DELTA(b.z,a.z,0.001f); TS_ASSERT_DELTA(shifted.depth(b.z),centered.depth(a.z),0.000001f);
		}
	}
	void testExplicitMeshGroupsLoadEnemyBodyWithoutChangingDefaultPlayerSelection() {
		using namespace Reevengi::HD;
		Common::Array<byte> data=modelFixture(); SceneMesh mesh; Common::String error;
		TS_ASSERT(decodePlayerMesh(data,mesh,error));
		WRITE_LE_UINT32(data.data()+264,10); // Enemy head/body group, same material.
		TS_ASSERT(!decodePlayerMesh(data,mesh,error)); TS_ASSERT(mesh.vertices.empty());
		Common::Array<uint> groups; groups.push_back(1); groups.push_back(10);
		TS_ASSERT(decodePlayerMesh(data,mesh,error,&groups)); TS_ASSERT_EQUALS(mesh.vertices.size(),3U); TS_ASSERT_EQUALS(mesh.triangles.size(),1U);
		groups.clear(); groups.push_back(1); TS_ASSERT(!decodePlayerMesh(data,mesh,error,&groups));
		WRITE_LE_UINT32(data.data()+264,0); TS_ASSERT(!decodePlayerMesh(data,mesh,error,&groups));
		TS_ASSERT(decodePlayerMesh(data,mesh,error));
	}
	void testWorldItemOneWeightVertexLayout() {
		using namespace Reevengi::HD;
		Common::Array<byte> data = modelFixture(); data.resize(410);
		WRITE_LE_UINT16(data.data()+6,1); WRITE_LE_UINT32(data.data()+24,96); WRITE_LE_UINT32(data.data()+56,404);
		data[270] = 32; WRITE_LE_UINT32(data.data()+280,0xd877801b);
		memset(data.data()+308,0,102);
		for (uint v = 0; v < 3; ++v) WRITE_LE_UINT16(data.data()+404+v*2,v);
		WRITE_LE_UINT16(data.data()+340,32767); WRITE_LE_UINT16(data.data()+374,32767);
		WRITE_LE_UINT16(data.data()+324,0x3800); WRITE_LE_UINT16(data.data()+326,0x3400);
		SceneMesh mesh; Common::String error; TS_ASSERT(decodePlayerMesh(data,mesh,error));
		TS_ASSERT_EQUALS(mesh.vertices.size(),3U); TS_ASSERT_DELTA(mesh.vertices[1].x(),3,0.0001f);
		TS_ASSERT_DELTA(mesh.vertices[2].y(),3,0.0001f); TS_ASSERT_EQUALS(mesh.skin[0].bone[0],0U);
		TS_ASSERT_EQUALS(mesh.skin[0].weight[0],1.0f); TS_ASSERT(mesh.uv[0].valid);
		TS_ASSERT_DELTA(mesh.uv[0].u,0.5f,0.0001f); TS_ASSERT_DELTA(mesh.uv[0].v,0.25f,0.0001f);
		WRITE_LE_UINT16(data.data()+314,1); TS_ASSERT(!decodePlayerMesh(data,mesh,error)); TS_ASSERT(mesh.vertices.empty());
	}
	void testOriginalVertexNormalByteChannelsAreDecoded() {
		using namespace Reevengi::HD;Common::Array<byte> data=modelFixture();
		for(uint i=0;i<3;++i){data[308+i*20+8]=128;data[308+i*20+9]=255;data[308+i*20+10]=128;}
		SceneMesh mesh;Common::String error;TS_ASSERT(decodePlayerMesh(data,mesh,error));TS_ASSERT_EQUALS(mesh.normals.size(),3U);
		TS_ASSERT_DELTA(mesh.normals[0].y(),1,.0001f);TS_ASSERT_DELTA(mesh.normals[0].x(),1/255.0f,.0001f);
	}

	void testPlayerBindMeshAndIndices() {
		Common::Array<byte> data = modelFixture();
		WRITE_LE_UINT16(data.data() + 324, 0x3800); // U = 0.5
		WRITE_LE_UINT16(data.data() + 326, 0xb400); // V = -0.25
		Reevengi::HD::SceneMesh mesh;
		Common::String error;
		TS_ASSERT(Reevengi::HD::decodePlayerMesh(data, mesh, error));
		TS_ASSERT_EQUALS(mesh.vertices.size(), 3U);
		TS_ASSERT_EQUALS(mesh.triangles.size(), 1U);
		TS_ASSERT_DELTA(mesh.vertices[1].x(), 3, 0.0001f);
		TS_ASSERT_DELTA(mesh.vertices[2].y(), 3, 0.0001f);
		TS_ASSERT_EQUALS(mesh.triangles[0].vertex[2], 2U);
		TS_ASSERT_EQUALS(mesh.triangles[0].material, 0);
		TS_ASSERT_EQUALS(mesh.materialNames[0], "S035_skin__fixture");
		TS_ASSERT(mesh.uv[0].valid);
		TS_ASSERT_DELTA(mesh.uv[0].u, 0.5f, 0.0001f);
		TS_ASSERT_DELTA(mesh.uv[0].v, -0.25f, 0.0001f);
		WRITE_LE_UINT16(data.data() + 372, 3);
		TS_ASSERT(!Reevengi::HD::decodePlayerMesh(data, mesh, error));
		TS_ASSERT(mesh.vertices.empty());
	}

	void testPlayerHeaderAndBufferFailures() {
		for (uint mode = 0; mode < 6; ++mode) {
			Common::Array<byte> data = modelFixture();
			switch (mode) {
			case 0: data.resize(131); break;
			case 1: WRITE_LE_UINT32(data.data() + 48, 0xfffffff0U); break;
			case 2: WRITE_LE_UINT32(data.data() + 280, 0); break;
			case 3: data[270] = 4; break;
			case 4: WRITE_LE_UINT32(data.data() + 96, 0x7fc00000); break;
			case 5: WRITE_LE_UINT16(data.data() + 324, 0x7c00); break; // Infinite half UV.
			}
			Reevengi::HD::SceneMesh mesh;
			Common::String error;
			TS_ASSERT(!Reevengi::HD::decodePlayerMesh(data, mesh, error));
			TS_ASSERT(mesh.vertices.empty());
		}
	}

	void testPlayerSkinFormatsAndInvalidBoneIndices() {
		const uint32 formats[] = {0xa8fab018, 0xb0983013, 0xc31f201c, 0xdb7da014, 0x14d40020, 0x2f55c03d, 0x0cb68015};
		const uint strides[] = {20, 12, 24, 16, 28, 64, 20};
		for (uint mode = 0; mode < ARRAYSIZE(formats); ++mode) {
			Common::Array<byte> data = modelFixture();
			const uint stride = strides[mode], indexStart = 308 + 3 * stride;
			data.resize(indexStart + 6);
			memset(data.data() + 308, 0, 3 * stride + 6);
			WRITE_LE_UINT16(data.data() + 6, 2);
			WRITE_LE_UINT32(data.data() + 24, 3 * stride);
			WRITE_LE_UINT32(data.data() + 56, indexStart);
			data[270] = stride;
			WRITE_LE_UINT32(data.data() + 280, formats[mode]);
			for (uint v = 0; v < 3; ++v) {
				byte *p = data.data() + 308 + v * stride;
				WRITE_LE_UINT16(data.data() + indexStart + v * 2, v);
				if (mode < 2) WRITE_LE_UINT16(p + 6, 1);
				else if (mode < 4) {
					WRITE_LE_UINT16(p + 6, 8192);
					if (mode == 2) WRITE_LE_UINT16(p + 22, 0x3c00); // Half-float bone index 1.
					else { p[14] = 1; p[13] = p[15] = 255; } // Only even index bytes are used.
				} else if (mode < 6) {
					WRITE_LE_UINT16(p + 6, 8192);
					p[17] = 1; p[19] = 1;
					WRITE_LE_UINT16(p + 24, 0x3400); WRITE_LE_UINT16(p + 26, 0x3400);
				} else {
					p[9] = 1; p[11] = 1;
					p[12] = p[13] = p[14] = 64; p[15] = 63;
				}
			}
			Reevengi::HD::SceneMesh mesh;
			Common::String error;
			TS_ASSERT(Reevengi::HD::decodePlayerMesh(data, mesh, error));
			TS_ASSERT_EQUALS(mesh.skin.size(), 3U);
			if (mesh.skin.size() != 3) continue;
			const float expected = mode < 2 ? 1 : mode == 6 ? 64 / 255.0f : 8192 / 32767.0f;
			TS_ASSERT_DELTA(mesh.skin[0].weight[0], expected, 0.0001f);
			float sum = 0;
			for (uint i = 0; i < 4; ++i) sum += mesh.skin[0].weight[i];
			TS_ASSERT_DELTA(sum, 1, 0.0001f);
			if (mode < 2) WRITE_LE_UINT16(data.data() + 314, 2);
			else if (mode == 2) WRITE_LE_UINT16(data.data() + 328, 0x4000);
			else data[308 + (mode == 3 ? 12 : mode == 6 ? 8 : 16)] = 2;
			TS_ASSERT(!Reevengi::HD::decodePlayerMesh(data, mesh, error));
			TS_ASSERT(mesh.skin.empty());
		}
	}

	void testNonSkinnedArchitectureUsesFloatPositionsAndHalfUVs() {
		Common::Array<byte> d=modelFixture(); d.resize(386); memset(d.data()+308,0,78);
		WRITE_LE_FLOAT32(d.data()+84,-100); WRITE_LE_FLOAT32(d.data()+88,-5000); WRITE_LE_FLOAT32(d.data()+96,10);
		WRITE_LE_UINT32(d.data()+24,72); WRITE_LE_UINT32(d.data()+56,380); d[270]=24;
		WRITE_LE_UINT32(d.data()+280,0x207d6037);
		for (uint i=0;i<3;++i) {
			WRITE_LE_FLOAT32(d.data()+308+i*24,1.25f+i); WRITE_LE_FLOAT32(d.data()+312+i*24,-45.5f);
			WRITE_LE_FLOAT32(d.data()+316+i*24,-4100); WRITE_LE_UINT16(d.data()+324+i*24,0x3800);
			WRITE_LE_UINT16(d.data()+326+i*24,0x3c00); d[328+i*24]=86; d[329+i*24]=78; d[330+i*24]=73;d[331+i*24]=255; WRITE_LE_UINT16(d.data()+380+i*2,i);
		}
		Reevengi::HD::SceneMesh mesh; Common::String error; TS_ASSERT(Reevengi::HD::decodePlayerMesh(d,mesh,error));
		TS_ASSERT_EQUALS(mesh.vertices[1].x(),2.25f); TS_ASSERT_EQUALS(mesh.vertices[1].y(),-45.5f); TS_ASSERT_EQUALS(mesh.vertices[1].z(),-4100);
		TS_ASSERT(mesh.skin.empty()); TS_ASSERT(mesh.uv[1].valid); TS_ASSERT_EQUALS(mesh.uv[1].u,0.5f); TS_ASSERT_EQUALS(mesh.uv[1].v,1);
		TS_ASSERT_DELTA(mesh.bakedLight[0].x(),powf((86/255.f)/(1.001000046f-86/255.f),2.200000047f),.000001f);
		TS_ASSERT(mesh.bakedLight[0].x()>mesh.bakedLight[0].y());
		// IANonSkinTB places UV after the tangent bytes, not at the BC offset.
		WRITE_LE_UINT32(d.data()+280,0xd8297028);
		for (uint i=0;i<3;++i) {
			WRITE_LE_UINT32(d.data()+324+i*24,0xffffffff);
			WRITE_LE_UINT16(d.data()+328+i*24,0x3400); WRITE_LE_UINT16(d.data()+330+i*24,0xb800);
		}
		TS_ASSERT(Reevengi::HD::decodePlayerMesh(d,mesh,error));
		TS_ASSERT_EQUALS(mesh.vertices[1].x(),2.25f); TS_ASSERT_EQUALS(mesh.vertices[1].z(),-4100);
		TS_ASSERT_EQUALS(mesh.uv[1].u,0.25f); TS_ASSERT_EQUALS(mesh.uv[1].v,-0.5f); TS_ASSERT_EQUALS(mesh.bakedLight[0].x(),-1);
		for (uint32 format:{0x207d6037U,0xd8297028U}) {
			WRITE_LE_UINT32(d.data()+280,format); WRITE_LE_UINT16(d.data()+6,0);
			WRITE_LE_UINT32(d.data()+324,0); WRITE_LE_UINT32(d.data()+308,0x7fc00000);
			TS_ASSERT(!Reevengi::HD::decodePlayerMesh(d,mesh,error));
			WRITE_LE_FLOAT32(d.data()+308,1.25f); WRITE_LE_UINT16(d.data()+6,1);
			TS_ASSERT(!Reevengi::HD::decodePlayerMesh(d,mesh,error));
		}
	}

	void testCollisionGeometryAndBVHBounds() {
		Common::Array<byte> data = collisionFixture();
		data[316]=1; data[317]=2; data[318]=4; data[319]=0xee;
		Reevengi::HD::SceneMesh mesh;
		Common::String error;
		TS_ASSERT(Reevengi::HD::decodeCollisionMesh(data, mesh, error));
		TS_ASSERT_EQUALS(mesh.vertices.size(), 3U);
		TS_ASSERT_EQUALS(mesh.triangles[0].vertex[2], 2U);
		TS_ASSERT_EQUALS(mesh.vertices[1].x(), 5);
		TS_ASSERT_EQUALS(mesh.triangles[0].collisionEdges[0],1);
		TS_ASSERT_EQUALS(mesh.triangles[0].collisionEdges[1],2);
		TS_ASSERT_EQUALS(mesh.triangles[0].collisionEdges[2],4);
		WRITE_LE_UINT32(data.data() + 212, 0xffffffffU);
		TS_ASSERT(!Reevengi::HD::decodeCollisionMesh(data, mesh, error));
		data = collisionFixture();
		WRITE_LE_UINT16(data.data() + 308, 3);
		TS_ASSERT(!Reevengi::HD::decodeCollisionMesh(data, mesh, error));
	}

	void testCollisionAttributeTableRetainsFlagsAndRejectsInvalidReferences() {
		using namespace Reevengi::HD;
		Common::Array<byte> data=collisionFixture(); data.resize(404);
		memset(data.data()+372,0,32); WRITE_LE_UINT16(data.data()+18,1);
		WRITE_LE_UINT32(data.data()+372,0x40008200);
		SceneMesh mesh; Common::String error;
		TS_ASSERT(decodeCollisionMesh(data,mesh,error));
		TS_ASSERT_EQUALS(mesh.triangles[0].collisionFlags,0x40008200U);
		WRITE_LE_UINT16(data.data()+310,1);
		TS_ASSERT(!decodeCollisionMesh(data,mesh,error)); TS_ASSERT(mesh.triangles.empty());
		WRITE_LE_UINT16(data.data()+310,0); data.resize(403);
		TS_ASSERT(!decodeCollisionMesh(data,mesh,error)); TS_ASSERT(mesh.vertices.empty());
	}

	void testProjectionAndDepthOrdering() {
		Reevengi::HD::RoomCamera camera = {};
		camera.target[2] = 1;
		camera.fovY = 90;
		Reevengi::HD::RoomProjection projection(camera, 800, 600);
		Reevengi::HD::ProjectedPoint point;
		TS_ASSERT(projection.project(Math::Vector3d(0, 0, 100), point));
		TS_ASSERT_DELTA(point.x, 400, 0.001f);
		TS_ASSERT_DELTA(point.y, 300, 0.001f);
		TS_ASSERT(projection.project(Math::Vector3d(100, 100, 100), point));
		// Looking along +Z, world +X is on the left in the room backgrounds.
		TS_ASSERT_DELTA(point.x, 100, 0.001f);
		TS_ASSERT_DELTA(point.y, 0, 0.001f);
		TS_ASSERT(!projection.project(Math::Vector3d(0, 0, -100), point));
		TS_ASSERT_LESS_THAN(projection.depth(100), projection.depth(200));
	}

	void testCameraBasisLookingAlongNegativeZ() {
		using namespace Reevengi::HD;
		RoomCamera camera = {};
		camera.position[0] = 20; camera.position[1] = 30; camera.position[2] = 200;
		camera.target[0] = 20; camera.target[1] = 30; camera.target[2] = 199;
		camera.fovY = 90;
		RoomProjection projection(camera, 800, 600);
		ProjectedPoint point;
		TS_ASSERT(projection.project(Math::Vector3d(120,130,100), point));
		TS_ASSERT_DELTA(point.x,700,0.001f); TS_ASSERT_DELTA(point.y,0,0.001f);
		TS_ASSERT_DELTA(point.z,100,0.001f);
	}

	void testSceneCropKeepsAllLayersRegisteredAndPreservesPixels() {
		using namespace Reevengi::HD;
		Graphics::Surface scene,wide,original;
		scene.create(8,6,Graphics::PixelFormat::createFormatRGBA32()); wide.create(8,4,scene.format); original.create(8,6,scene.format);
		for (uint y = 0; y < 6; ++y) for (uint x = 0; x < 8; ++x) WRITE_UINT32(scene.getBasePtr(x,y),scene.format.RGBToColor(x*20,y*30,10));
		// A foreground/actor landmark is shifted by the same row crop as the image.
		const uint32 actor = scene.format.RGBToColor(255,255,255); WRITE_UINT32(scene.getBasePtr(3,3),actor);
		for (uint top = 0; top <= 2; ++top) {
			TS_ASSERT(cropScene(scene,wide,top));
			for (uint y = 0; y < 4; ++y) TS_ASSERT_SAME_DATA(wide.getBasePtr(0,y),scene.getBasePtr(0,y+top),32);
			TS_ASSERT_EQUALS(READ_UINT32(wide.getBasePtr(3,3-top)),actor);
		}
		TS_ASSERT(cropScene(scene,original,0)); TS_ASSERT_SAME_DATA(original.getPixels(),scene.getPixels(),8*6*4);
		TS_ASSERT(!cropScene(scene,wide,3)); TS_ASSERT(!cropScene(scene,original,1));
		scene.free(); wide.free(); original.free();
	}

	void testNearClipPreservesPerspectiveUVsAndAlphaDepth() {
		using namespace Reevengi::HD; RoomCamera camera={}; camera.target[2]=1; camera.fovY=90;
		RoomProjection projection(camera,64,64,10,100); SceneMesh mesh;
		mesh.vertices.push_back(Math::Vector3d(-30,-30,20)); mesh.vertices.push_back(Math::Vector3d(30,-30,20)); mesh.vertices.push_back(Math::Vector3d(0,40,5));
		SceneTriangle triangle={}; triangle.material=0;
		for (uint i=0;i<3;++i) { triangle.vertex[i]=i; triangle.color[i]=255; SceneUV uv; uv.valid=true; uv.u=i==2 ? 0.5f : float(i); uv.v=i==2 ? 1 : 0; mesh.uv.push_back(uv); }
		mesh.triangles.push_back(triangle); Common::Array<SceneMaterial> materials; SceneMaterial material; material.texture=0; material.alphaTest=true; material.alphaReference=128; materials.push_back(material);
		Common::Array<SceneTexture> textures; SceneTexture texture; texture.width=texture.height=2; texture.pixels.push_back(0xffff0000); texture.pixels.push_back(0xff00ff00); texture.pixels.push_back(0xff0000ff); texture.pixels.push_back(0xffffffff); textures.push_back(texture);
		Graphics::Surface screen; screen.create(64,64,Graphics::PixelFormat::createFormatRGBA32()); const uint32 black=screen.format.RGBToColor(0,0,0);
		Common::Array<float> depth; depth.resize(4096); for (float &d:depth) d=1; screen.fillRect(screen.getRect(),black);
		drawPlayer(screen,mesh,projection,Math::Vector3d(),0,depth,&materials,&textures);
		byte r,g,b; screen.format.colorToRGB(READ_UINT32(screen.getBasePtr(32,32)),r,g,b); TS_ASSERT(r>0); TS_ASSERT_EQUALS(g,0); TS_ASSERT_EQUALS(b,0);
		screen.format.colorToRGB(READ_UINT32(screen.getBasePtr(32,0)),r,g,b); TS_ASSERT(b>0); TS_ASSERT_EQUALS(r,0); TS_ASSERT_EQUALS(g,0);
		for (float d:depth) TS_ASSERT(d>=-0.00001f && d<=1.00001f);
		textures[0].pixels[2]=0x000000ff; for (float &d:depth) d=1; screen.fillRect(screen.getRect(),black);
		drawPlayer(screen,mesh,projection,Math::Vector3d(),0,depth,&materials,&textures);
		TS_ASSERT_EQUALS(READ_UINT32(screen.getBasePtr(32,0)),black); TS_ASSERT_EQUALS(depth[32],1);
		TS_ASSERT_DIFFERS(READ_UINT32(screen.getBasePtr(32,32)),black); screen.free();
	}
	void testOptInSourceAlphaPreservesColorAndDepthAtTransparentPixels() {
		using namespace Reevengi::HD;RoomCamera camera={};camera.target[2]=1;camera.fovY=90;RoomProjection projection(camera,64,64,10,100);SceneMesh mesh;
		mesh.vertices.push_back(Math::Vector3d(-30,-30,20));mesh.vertices.push_back(Math::Vector3d(30,-30,20));mesh.vertices.push_back(Math::Vector3d(0,40,20));SceneTriangle triangle={};triangle.material=0;
		for(uint i=0;i<3;++i){triangle.vertex[i]=i;SceneUV uv;uv.valid=true;mesh.uv.push_back(uv);}mesh.triangles.push_back(triangle);
		Common::Array<SceneMaterial> materials;SceneMaterial material;material.texture=0;material.sourceAlphaBlend=true;materials.push_back(material);
		Common::Array<SceneTexture> textures;SceneTexture texture;texture.width=texture.height=1;texture.pixels.push_back(0x80ff0000);textures.push_back(texture);
		Graphics::Surface screen;screen.create(64,64,Graphics::PixelFormat::createFormatRGBA32());const uint32 blue=screen.format.RGBToColor(0,0,255);Common::Array<float> depth;depth.resize(4096);
		for(uint alpha:{0U,128U,255U}){textures[0].pixels[0]=(alpha<<24)|0xff0000;for(float &d:depth)d=1;screen.fillRect(screen.getRect(),blue);drawPlayer(screen,mesh,projection,Math::Vector3d(),0,depth,&materials,&textures);
			byte r,g,b;screen.format.colorToRGB(READ_UINT32(screen.getBasePtr(32,32)),r,g,b);TS_ASSERT_EQUALS(b,255-alpha);TS_ASSERT_EQUALS(g,0);TS_ASSERT_EQUALS(depth[32*64+32]<1,alpha==255);if(!alpha){TS_ASSERT_EQUALS(r,0);}else{TS_ASSERT(r>0);}
		}
		// An unvalidated material keeps the pre-existing solid preview path.
		materials[0].sourceAlphaBlend=false;textures[0].pixels[0]=0x00ff0000;for(float &d:depth)d=1;screen.fillRect(screen.getRect(),blue);drawPlayer(screen,mesh,projection,Math::Vector3d(),0,depth,&materials,&textures);TS_ASSERT(depth[32*64+32]<1);screen.free();
	}
	void testAuthoredLibraryBlendDepthOverrides() {
		using namespace Reevengi::HD;RoomCamera camera={};camera.target[2]=1;camera.fovY=90;RoomProjection projection(camera,64,64,10,100);SceneMesh pane,rear;
		pane.vertices.push_back(Math::Vector3d(-30,-30,20));pane.vertices.push_back(Math::Vector3d(30,-30,20));pane.vertices.push_back(Math::Vector3d(0,40,20));SceneTriangle triangle={};triangle.material=0;
		for(uint i=0;i<3;++i){triangle.vertex[i]=i;SceneUV uv;uv.valid=true;pane.uv.push_back(uv);}pane.triangles.push_back(triangle);rear=pane;for(auto &v:rear.vertices)v.z()=40;rear.triangles[0].material=1;
		Common::Array<SceneMaterial> materials;SceneMaterial material;material.texture=0;material.sourceAlphaBlend=true;materials.push_back(material);material=SceneMaterial();material.texture=1;materials.push_back(material);
		Common::Array<SceneTexture> textures;SceneTexture texture;texture.width=texture.height=1;texture.pixels.push_back(0x80ff0000);textures.push_back(texture);texture.pixels[0]=0xff00ff00;textures.push_back(texture);
		Graphics::Surface screen;screen.create(64,64,Graphics::PixelFormat::createFormatRGBA32());const uint32 blue=screen.format.RGBToColor(0,0,255);Common::Array<float> depth;depth.resize(4096);
		for(auto mode:{kSourceAlphaDepthNoWrite,kSourceAlphaDepthWrite})for(uint alpha:{0U,53U,221U,255U}){
			materials[0].sourceAlphaDepth=mode;textures[0].pixels[0]=(alpha<<24)|0xff0000;for(float &d:depth)d=1;screen.fillRect(screen.getRect(),blue);
			drawPlayer(screen,pane,projection,Math::Vector3d(),0,depth,&materials,&textures);
			byte r,g,b;screen.format.colorToRGB(READ_UINT32(screen.getBasePtr(32,32)),r,g,b);TS_ASSERT_EQUALS(b,255-alpha);TS_ASSERT_EQUALS(g,0);
			const bool writes=alpha!=0 && mode==kSourceAlphaDepthWrite;TS_ASSERT_EQUALS(depth[32*64+32]<1,writes);
			const uint32 paneColor=READ_UINT32(screen.getBasePtr(32,32));
			// A rear opaque fragment passes DSZTest's unchanged depth, but
			// fails DSZTestWrite even at authored partial alpha53/221.
			drawPlayer(screen,rear,projection,Math::Vector3d(),0,depth,&materials,&textures);
			const uint32 afterRear=READ_UINT32(screen.getBasePtr(32,32));
			if(writes){TS_ASSERT_EQUALS(afterRear,paneColor);}else{screen.format.colorToRGB(afterRear,r,g,b);TS_ASSERT_EQUALS(r,0);TS_ASSERT(g>0);TS_ASSERT_EQUALS(b,0);}
		}
		screen.free();
	}
	void testLibraryPaneAfterOpaqueBookPreservesForegroundActor() {
		using namespace Reevengi::HD;RoomCamera camera={};camera.target[2]=1;camera.fovY=90;RoomProjection projection(camera,64,64,10,100);
		const auto mesh=[](float z,bool left,int material){SceneMesh m;
			m.vertices.push_back(Math::Vector3d(left?-20:-30,left?-20:-30,z));m.vertices.push_back(Math::Vector3d(left?-1:30,left?-20:-30,z));m.vertices.push_back(Math::Vector3d(left?-1:0,left?20:40,z));SceneTriangle t={};t.material=material;
			for(uint i=0;i<3;++i){t.vertex[i]=i;SceneUV uv;uv.valid=true;m.uv.push_back(uv);}m.triangles.push_back(t);return m;};
		const SceneMesh book=mesh(40,false,1),actor=mesh(15,true,2),pane=mesh(20,false,0);
		ProjectedPoint frontPoint;TS_ASSERT(projection.project(Math::Vector3d(-4,0,15),frontPoint));const uint frontX=uint(frontPoint.x),frontY=uint(frontPoint.y);
		Common::Array<SceneMaterial> materials;for(uint i=0;i<3;++i){SceneMaterial m;m.texture=i;materials.push_back(m);}materials[0].sourceAlphaBlend=true;
		Common::Array<SceneTexture> textures;for(uint color:{0x35ff0000U,0xff00ff00U,0xff0000ffU}){SceneTexture t;t.width=t.height=1;t.pixels.push_back(color);textures.push_back(t);}
		Graphics::Surface screen;screen.create(64,64,Graphics::PixelFormat::createFormatRGBA32());Common::Array<float> depth;depth.resize(4096);
		for(auto mode:{kSourceAlphaDepthNoWrite,kSourceAlphaDepthWrite})for(uint alpha:{53U,221U}){
			for(float &d:depth)d=1;screen.fillRect(screen.getRect(),0);materials[0].sourceAlphaDepth=mode;textures[0].pixels[0]=(alpha<<24)|0xff0000;
			drawPlayer(screen,book,projection,Math::Vector3d(),0,depth,&materials,&textures);drawPlayer(screen,actor,projection,Math::Vector3d(),0,depth,&materials,&textures);
			const uint32 front=READ_UINT32(screen.getBasePtr(frontX,frontY));byte r,g,b;screen.format.colorToRGB(front,r,g,b);TS_ASSERT(b>0);TS_ASSERT_EQUALS(r,0);TS_ASSERT_EQUALS(g,0);
			drawPlayer(screen,pane,projection,Math::Vector3d(),0,depth,&materials,&textures);
			TS_ASSERT_EQUALS(READ_UINT32(screen.getBasePtr(frontX,frontY)),front);screen.format.colorToRGB(READ_UINT32(screen.getBasePtr(32,32)),r,g,b);TS_ASSERT(r>0);TS_ASSERT(g>0);TS_ASSERT_EQUALS(b,0);
		}
		screen.free();
	}
	void testPrelitArchitectureRetainsBakedHDRWithoutRelightingAndClipsIt() {
		using namespace Reevengi::HD;RoomCamera camera={};camera.target[2]=1;camera.fovY=90;RoomProjection projection(camera,64,64,10,100);SceneMesh mesh;
		mesh.vertices.push_back(Math::Vector3d(-30,-30,20));mesh.vertices.push_back(Math::Vector3d(30,-30,20));mesh.vertices.push_back(Math::Vector3d(0,40,5));SceneTriangle triangle={};triangle.material=0;
		for(uint i=0;i<3;++i){triangle.vertex[i]=i;SceneUV uv;uv.valid=true;mesh.uv.push_back(uv);mesh.normals.push_back(Math::Vector3d(0,0,-1));mesh.bakedLight.push_back(Math::Vector3d(.25f,.0625f,1));}mesh.triangles.push_back(triangle);
		Common::Array<SceneMaterial> materials;SceneMaterial material;material.texture=0;material.bakedVertexLight=true;materials.push_back(material);
		Common::Array<SceneTexture> textures;SceneTexture texture;texture.width=texture.height=1;texture.pixels.push_back(0xffc8c8c8);textures.push_back(texture);
		Graphics::Surface screen;screen.create(64,64,Graphics::PixelFormat::createFormatRGBA32());Common::Array<float> depth;depth.resize(4096);RoomDiffuseLighting dark;
		for(bool lit:{false,true}){for(float &d:depth)d=1;screen.fillRect(screen.getRect(),0);if(lit)dark.ambient.channel[0][0]=100;
			drawPlayer(screen,mesh,projection,Math::Vector3d(),0,depth,&materials,&textures,nullptr,nullptr,nullptr,nullptr,0,&dark);
			byte r,g,b;screen.format.colorToRGB(READ_UINT32(screen.getBasePtr(32,32)),r,g,b);TS_ASSERT_DELTA(r,100,1);TS_ASSERT_DELTA(g,50,1);TS_ASSERT_DELTA(b,200,1);TS_ASSERT(depth[32*64+32]<1);
		}
		materials[0].bakedVertexLight=false;dark=RoomDiffuseLighting();for(float &d:depth)d=1;screen.fillRect(screen.getRect(),0);drawPlayer(screen,mesh,projection,Math::Vector3d(),0,depth,&materials,&textures,nullptr,nullptr,nullptr,nullptr,0,&dark);TS_ASSERT_EQUALS(READ_UINT32(screen.getBasePtr(32,32)),screen.format.RGBToColor(0,0,0));screen.free();
	}
	void testFarClipRetainsVisiblePartAndRejectsFullyOutsideTriangles() {
		using namespace Reevengi::HD; RoomCamera camera={}; camera.target[2]=1; camera.fovY=90; RoomProjection projection(camera,64,64,10,100);
		SceneMesh mesh; mesh.vertices.push_back(Math::Vector3d(-30,-30,50)); mesh.vertices.push_back(Math::Vector3d(30,-30,50)); mesh.vertices.push_back(Math::Vector3d(0,40,150));
		SceneTriangle triangle={}; triangle.color[0]=255; for (uint i=0;i<3;++i) triangle.vertex[i]=i; mesh.triangles.push_back(triangle);
		Graphics::Surface screen; screen.create(64,64,Graphics::PixelFormat::createFormatRGBA32()); const uint32 black=screen.format.RGBToColor(0,0,0);
		Common::Array<float> depth; depth.resize(4096); for (float &d:depth) d=1; screen.fillRect(screen.getRect(),black);
		drawPlayer(screen,mesh,projection,Math::Vector3d(),0,depth); TS_ASSERT_DIFFERS(READ_UINT32(screen.getBasePtr(32,32)),black);
		for (float d:depth) TS_ASSERT(d>=-0.00001f && d<=1.00001f);
		for (float z:{-50.0f,5.0f,150.0f}) {
			for (Math::Vector3d &p:mesh.vertices) p.z()=z;
			for (float &d:depth) d=1; screen.fillRect(screen.getRect(),black);
			drawPlayer(screen,mesh,projection,Math::Vector3d(),0,depth);
			for (uint y=0;y<64;++y) for (uint x=0;x<64;++x) TS_ASSERT_EQUALS(READ_UINT32(screen.getBasePtr(x,y)),black);
		}
		screen.free();
	}
	void testTriangleCanCrossBothDepthPlanesWithoutAnyOriginalVertexInside() {
		using namespace Reevengi::HD; RoomCamera camera={}; camera.target[2]=1; camera.fovY=90; RoomProjection projection(camera,32,32,10,100);
		SceneMesh mesh; mesh.vertices.push_back(Math::Vector3d(-100,-30,5)); mesh.vertices.push_back(Math::Vector3d(100,-30,150)); mesh.vertices.push_back(Math::Vector3d(0,100,150));
		SceneTriangle triangle={}; triangle.color[0]=255; for (uint i=0;i<3;++i) triangle.vertex[i]=i; mesh.triangles.push_back(triangle);
		Graphics::Surface screen; screen.create(32,32,Graphics::PixelFormat::createFormatRGBA32()); const uint32 black=screen.format.RGBToColor(0,0,0); screen.fillRect(screen.getRect(),black);
		Common::Array<float> depth; depth.resize(1024); for (float &d:depth) d=1;
		drawPlayer(screen,mesh,projection,Math::Vector3d(),0,depth); uint count=0;
		for (uint y=0;y<32;++y) for (uint x=0;x<32;++x) if (READ_UINT32(screen.getBasePtr(x,y))!=black) ++count;
		TS_ASSERT(count>100); screen.free();
	}

	void testRasterDepthOcclusion() {
		Reevengi::HD::RoomCamera camera = {};
		camera.target[2] = 1;
		camera.fovY = 90;
		Reevengi::HD::RoomProjection projection(camera, 32, 32);
		Reevengi::HD::SceneMesh mesh;
		mesh.vertices.push_back(Math::Vector3d(-50, -50, 100));
		mesh.vertices.push_back(Math::Vector3d(50, -50, 100));
		mesh.vertices.push_back(Math::Vector3d(0, 50, 100));
		Reevengi::HD::SceneTriangle triangle = {};
		for (uint i = 0; i < 3; ++i) triangle.vertex[i] = i;
		triangle.color[0] = 255;
		mesh.triangles.push_back(triangle);
		Graphics::Surface surface;
		surface.create(32, 32, Graphics::PixelFormat::createFormatRGBA32());
		const uint32 black = surface.format.RGBToColor(0, 0, 0);
		surface.fillRect(surface.getRect(), black);
		Common::Array<float> depths;
		depths.resize(1024);
		for (uint i = 0; i < depths.size(); ++i) depths[i] = 1;
		Reevengi::HD::drawPlayer(surface, mesh, projection, Math::Vector3d(0, 0, 0), 0, depths);
		TS_ASSERT_DIFFERS(READ_UINT32(surface.getBasePtr(16, 16)), black);
		surface.fillRect(surface.getRect(), black);
		for (uint i = 0; i < depths.size(); ++i) depths[i] = projection.depth(50);
		Reevengi::HD::drawPlayer(surface, mesh, projection, Math::Vector3d(0, 0, 0), 0, depths);
		TS_ASSERT_EQUALS(READ_UINT32(surface.getBasePtr(16, 16)), black);
		surface.free();
	}

	void testFlashSaturatesDiagnosticAndTexturedFacesWithoutBypassingDepth() {
		using namespace Reevengi::HD;
		RoomCamera camera = {}; camera.target[2] = 1; camera.fovY = 90;
		RoomProjection projection(camera,32,32);
		SceneMesh mesh;
		mesh.vertices.push_back(Math::Vector3d(-50,-50,100)); mesh.vertices.push_back(Math::Vector3d(50,-50,100)); mesh.vertices.push_back(Math::Vector3d(0,50,100));
		SceneTriangle triangle = {}; triangle.material = 0;
		for (uint i = 0; i < 3; ++i) { triangle.vertex[i] = i; triangle.color[i] = 255; SceneUV uv; uv.valid = true; mesh.uv.push_back(uv); }
		mesh.triangles.push_back(triangle);
		Common::Array<SceneMaterial> materials; SceneMaterial material; material.texture = 0; materials.push_back(material);
		Common::Array<SceneTexture> textures; SceneTexture texture; texture.width = texture.height = 1; texture.pixels.push_back(0xffffffffU); textures.push_back(texture);
		ActorFlash flash; flash.direction = Math::Vector3d(0,0,1); flash.color = Math::Vector3d(10,10,10); flash.strength = 1;
		Graphics::Surface surface; surface.create(32,32,Graphics::PixelFormat::createFormatRGBA32());
		Common::Array<float> depths; depths.resize(1024);
		const uint32 black = surface.format.RGBToColor(0,0,0), white = surface.format.RGBToColor(255,255,255);
		for (uint mode = 0; mode < 4; ++mode) {
			surface.fillRect(surface.getRect(),black);
			for (uint i = 0; i < depths.size(); ++i) depths[i] = mode >= 2 ? projection.depth(50) : 1;
			drawPlayer(surface,mesh,projection,Math::Vector3d(),0,depths,mode%2 ? &materials : nullptr,mode%2 ? &textures : nullptr,nullptr,&flash);
			TS_ASSERT_EQUALS(READ_UINT32(surface.getBasePtr(16,16)),mode >= 2 ? black : white);
			if (mode >= 2) TS_ASSERT_EQUALS(depths[16*32+16],projection.depth(50));
		}
		surface.free();
	}

 void testOnlyTheKnownArmoryNaNSampleIsTreatedAsUncovered(){
  Common::Array<byte> data;data.resize(20+1920*1440*4);memset(data.data(),0,data.size());WRITE_BE_UINT32(data.data(),MKTAG('T','E','X',0));data[4]=157;data[7]=0x20;WRITE_LE_UINT32(data.data()+8,1U|(1920U<<6)|(1440U<<19));WRITE_LE_UINT32(data.data()+12,0x00010e01);WRITE_LE_UINT32(data.data()+16,20);const uint at=20+(1028*1920+156)*4;WRITE_LE_UINT32(data.data()+at,0xffc00000U);
  Reevengi::HD::DepthTexture depth;Common::String error;TS_ASSERT(!Reevengi::HD::decodeDepthTexture(data,depth,error));TS_ASSERT(!Reevengi::HD::decodeRoomDepthTexture(data,2,5,1,depth,error));TS_ASSERT(Reevengi::HD::decodeRoomDepthTexture(data,2,5,0,depth,error));TS_ASSERT_EQUALS(depth.uncoveredSamples,1U);TS_ASSERT_EQUALS(READ_LE_UINT32(data.data()+at),0xffc00000U);WRITE_LE_UINT32(data.data()+at+4,0xffc00000U);TS_ASSERT(!Reevengi::HD::decodeRoomDepthTexture(data,2,5,0,depth,error));
 }
	void testDepthTextureSentinelsAndNaN() {
		Common::Array<byte> data;
		data.resize(28);
		memset(data.data(), 0, data.size());
		memcpy(data.data(), "TEX", 3);
		data[4] = 157;
		data[7] = 0x20;
		WRITE_LE_UINT32(data.data() + 8, 1 | (2 << 6) | (1 << 19));
		WRITE_LE_UINT32(data.data() + 12, 1 | (14 << 8) | (1 << 16));
		WRITE_LE_UINT32(data.data() + 16, 20);
		WRITE_LE_FLOAT32(data.data() + 20, 0.9f);
		WRITE_LE_UINT32(data.data() + 24, 0xff800000U);
		Reevengi::HD::DepthTexture depth;
		Common::String error;
		TS_ASSERT(Reevengi::HD::decodeDepthTexture(data, depth, error));
		TS_ASSERT_EQUALS(depth.uncoveredSamples, 1U);
		TS_ASSERT_DELTA(depth.values[0], 0.9f, 0.0001f);
		TS_ASSERT_EQUALS(depth.values[1], 0);
		WRITE_LE_UINT32(data.data() + 24, 0x7fc00000);
		TS_ASSERT(!Reevengi::HD::decodeDepthTexture(data, depth, error));
		TS_ASSERT(depth.values.empty());
	}

	void testFloatDepthPreservesFiniteBeyondFarSamplesAndRejectsOtherInvalidFloats() {
		Common::Array<byte> data; data.resize(24); memset(data.data(),0,data.size()); memcpy(data.data(),"TEX",3);
		data[4]=157; data[7]=0x20; WRITE_LE_UINT32(data.data()+8,1|(1<<6)|(1<<19));
		WRITE_LE_UINT32(data.data()+12,1|(14<<8)|(1<<16)); WRITE_LE_UINT32(data.data()+16,20);
		Reevengi::HD::DepthTexture depth; Common::String error;
		for (uint32 bits:{0x3f8020cdU,0x40000000U,0x7f7fffffU}) {
			WRITE_LE_UINT32(data.data()+20,bits);
			TS_ASSERT(Reevengi::HD::decodeDepthTexture(data,depth,error));
			TS_ASSERT_EQUALS(depth.values[0],READ_LE_FLOAT32(data.data()+20)); TS_ASSERT_EQUALS(depth.beyondFarSamples,1U);
		}
		for (uint32 bits:{0x7f800000U,0x7fc00000U,0xbf800000U}) {
			WRITE_LE_UINT32(data.data()+20,bits); TS_ASSERT(!Reevengi::HD::decodeDepthTexture(data,depth,error));
			TS_ASSERT(depth.values.empty()); TS_ASSERT_EQUALS(depth.beyondFarSamples,0U);
		}
	}

	void testPerspectiveTextureAndCutoutDepth() {
		using namespace Reevengi::HD;
		RoomCamera camera = {};
		camera.target[2] = 1; camera.fovY = 90;
		RoomProjection projection(camera, 32, 32);
		SceneMesh mesh;
		mesh.vertices.push_back(Math::Vector3d(-50, -50, 100));
		mesh.vertices.push_back(Math::Vector3d(100, -100, 200));
		mesh.vertices.push_back(Math::Vector3d(0, 50, 100));
		for (uint i = 0; i < 3; ++i) {
			SceneUV uv;
			uv.valid = true; uv.u = i == 1 ? 1 : 0;
			mesh.uv.push_back(uv);
		}
		SceneTriangle triangle = {};
		for (uint i = 0; i < 3; ++i) triangle.vertex[i] = i;
		triangle.color[2] = 255;
		triangle.material = 0;
		mesh.triangles.push_back(triangle);
		Common::Array<SceneMaterial> materials;
		SceneMaterial material;
		material.texture = 0; material.alphaTest = true; material.alphaReference = 30;
		materials.push_back(material);
		Common::Array<SceneTexture> textures;
		SceneTexture texture;
		texture.width = 4; texture.height = 1;
		texture.pixels.push_back(0xffff0000U); texture.pixels.push_back(0xff00ff00U);
		texture.pixels.push_back(0xff0000ffU); texture.pixels.push_back(0xffffffffU);
		textures.push_back(texture);
		Graphics::Surface surface;
		surface.create(32, 32, Graphics::PixelFormat::createFormatRGBA32());
		const uint32 black = surface.format.RGBToColor(0, 0, 0);
		Common::Array<float> depths;
		depths.resize(1024);
		for (uint mode = 0; mode < 4; ++mode) {
			if (mode == 1) textures[0].pixels[0] = 0x1dff0000U; // Below alpha reference.
			if (mode == 2) textures[0].pixels[0] = 0x1eff0000U; // At alpha reference.
			if (mode == 3) for (uint i = 0; i < 3; ++i) mesh.uv[i].u = -0.75f;
			surface.fillRect(surface.getRect(), black);
			for (uint i = 0; i < depths.size(); ++i) depths[i] = 1;
			drawPlayer(surface, mesh, projection, Math::Vector3d(0, 0, 0), 0, depths, &materials, &textures);
			byte r, g, b;
			surface.format.colorToRGB(READ_UINT32(surface.getBasePtr(16, 16)), r, g, b);
			if (mode == 1 || mode == 2) {
				TS_ASSERT_EQUALS(depths[16 * 32 + 16], 1);
				TS_ASSERT_EQUALS(r, 0);
			} else {
				TS_ASSERT_LESS_THAN(depths[16 * 32 + 16], 1);
				if (mode == 3) { TS_ASSERT_EQUALS(r, 0); TS_ASSERT_LESS_THAN(0, g); }
				else { TS_ASSERT_LESS_THAN(0, r); TS_ASSERT_EQUALS(g, 0); }
			}
			TS_ASSERT_EQUALS(b, 0);
		}
		surface.free();
	}
};
