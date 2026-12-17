/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/geometry.h"
#include "engines/reevengi/hd/shadow.h"
#include "common/endian.h"

namespace Reevengi {
namespace HD {

bool selectMeshDrawPass(SceneMesh &mesh, byte lod, uint16 pass, Common::String &error) {
	if (!mesh.streams || !lod || !pass) {
		error = "Original model draw-pass metadata is absent";
		return false;
	}
	Common::Array<SceneTriangle> selected;
	for (const auto &triangle : mesh.triangles) {
		const ModelStreamBatch *owner = nullptr;
		for (const auto &batch : mesh.streams->batches) {
			if (triangle.vertex[0] >= batch.firstVertex &&
				uint64(triangle.vertex[0]) < uint64(batch.firstVertex) + batch.vertexCount) {
				owner = &batch;
				break;
			}
		}
		if (!owner) {
			error = "Original model triangle has no draw batch";
			return false;
		}
		for (uint corner = 0; corner < 3; ++corner) {
			if (triangle.vertex[corner] < owner->firstVertex ||
				uint64(triangle.vertex[corner]) >= uint64(owner->firstVertex) + owner->vertexCount ||
				triangle.vertex[corner] >= mesh.vertices.size()) {
				error = "Original model triangle crosses draw batches";
				return false;
			}
		}
		if (modelBatchInPass(*owner, true, lod, pass))
			selected.push_back(triangle);
	}
	mesh.triangles = selected;
	error.clear();
	return true;
}

static bool boundedFloat(float value) {
	return value >= -1000000 && value <= 1000000;
}

static bool readVector(const byte *data, Math::Vector3d &value) {
	const float x = READ_LE_FLOAT32(data);
	const float y = READ_LE_FLOAT32(data + 4);
	const float z = READ_LE_FLOAT32(data + 8);
	if (!boundedFloat(x) || !boundedFloat(y) || !boundedFloat(z))
		return false;
	value.set(x, y, z);
	return true;
}

static bool halfFloat(uint16 bits, float &value) {
	const uint exponent = (bits >> 10) & 31;
	if (exponent == 31)
		return false;
	const uint mantissa = bits & 1023;
	value = exponent ? ldexpf(1 + mantissa / 1024.0f, int(exponent) - 15) : ldexpf(float(mantissa), -24);
	if (bits & 0x8000)
		value = -value;
	return true;
}

static bool readSkin(const byte *p, uint32 format, uint bones, SkinWeights &skin) {
	if (format == 0xa8fab018 || format == 0xb0983013 || format == 0xd877801b || format==0xcbf6c01a) {
		skin.bone[0] = READ_LE_UINT16(p + 6);
		skin.weight[0] = 1;
	} else if (format == 0xc31f201c || format == 0xdb7da014 || format==0xa013501e) {
		skin.weight[0] = int16(READ_LE_UINT16(p + 6)) / 32767.0f;
		skin.weight[1] = 1 - skin.weight[0];
		for (uint i = 0; i < 2; ++i) {
			if (format == 0xc31f201c || format==0xa013501e) {
				float index;
				if (!halfFloat(READ_LE_UINT16(p + 20 + i * 2), index) || index < 0 || index > 255 || floorf(index) != index)
					return false;
				skin.bone[i] = uint16(index);
			} else {
				skin.bone[i] = p[12 + i * 2];
			}
		}
	} else if (format == 0x0cb68015 || format == 0xa320c016) {
		// IASkinBridge4wt/8wt: short4 position, byte indices, byte weights.
		const uint influences=format==0xa320c016 ? 8 : 4;
		for (uint i = 0; i < influences; ++i) {
			skin.bone[i] = p[8 + i];
			skin.weight[i] = p[8 + influences + i] / 255.0f;
		}
	} else if (format == 0xbb424024 || format==0xd84e3026) {
		for (uint i=0;i<8;++i) skin.bone[i]=p[16+i];
		skin.weight[0]=int16(READ_LE_UINT16(p+6))/32767.0f;
		for (uint i=1;i<5;++i) skin.weight[i]=p[11+i]/255.0f;
		if (!halfFloat(READ_LE_UINT16(p+28),skin.weight[5]) || !halfFloat(READ_LE_UINT16(p+30),skin.weight[6])) return false;
		skin.weight[7]=1;
		for (uint i=0;i<7;++i) skin.weight[7]-=skin.weight[i];
	} else {
		for (uint i = 0; i < 4; ++i) skin.bone[i] = p[16 + i];
		skin.weight[0] = int16(READ_LE_UINT16(p + 6)) / 32767.0f;
		if (!halfFloat(READ_LE_UINT16(p + 24), skin.weight[1]) || !halfFloat(READ_LE_UINT16(p + 26), skin.weight[2]))
			return false;
		skin.weight[3] = 1 - skin.weight[0] - skin.weight[1] - skin.weight[2];
	}
	float sum = 0;
	for (uint i = 0; i < ARRAYSIZE(skin.weight); ++i) {
		if (!(skin.weight[i] >= -0.002f && skin.weight[i] <= 1.002f))
			return false;
		skin.weight[i] = CLIP(skin.weight[i], 0.0f, 1.0f);
		if (skin.weight[i] > 0 && skin.bone[i] >= bones)
			return false;
		sum += skin.weight[i];
	}
	if (!(sum > 0.99f && sum < 1.01f))
		return false;
	for (uint i = 0; i < ARRAYSIZE(skin.weight); ++i) skin.weight[i] /= sum;
	return true;
}

static void materialColor(const Common::String &name, byte *color) {
	color[0] = 80; color[1] = 85; color[2] = 75;
	if (name.contains("skin")) {
		color[0] = 200; color[1] = 150; color[2] = 116;
	} else if (name.contains("hair")) {
		color[0] = 38; color[1] = 29; color[2] = 24;
	} else if (name.contains("cloth")) {
		color[0] = 99; color[1] = 112; color[2] = 76;
	} else if (name.contains("leather")) {
		color[0] = 55; color[1] = 43; color[2] = 32;
	}
}

bool decodePlayerMesh(const Common::Array<byte> &data, SceneMesh &mesh, Common::String &error, const Common::Array<uint> *groups) {
	mesh = SceneMesh();
	error = "Unsupported or malformed MOD v210 base mesh";
	if (data.size() < 132 || READ_BE_UINT32(data.data()) != MKTAG('M', 'O', 'D', 0) || data[4] != 210)
		return false;
	const uint count = READ_LE_UINT16(data.data() + 8);
	const uint bones = READ_LE_UINT16(data.data() + 6);
	const uint materials = READ_LE_UINT16(data.data() + 10);
	const uint32 vertexBytes = READ_LE_UINT32(data.data() + 24);
	const uint32 materialOffset = READ_LE_UINT32(data.data() + 44);
	const uint32 meshOffset = READ_LE_UINT32(data.data() + 48);
	const uint32 vertexOffset = READ_LE_UINT32(data.data() + 52);
	const uint32 indexOffset = READ_LE_UINT32(data.data() + 56);
	const uint32 indices = READ_LE_UINT32(data.data() + 16);
	if (!count || count > 1024 || bones > 256 || !materials || materials > 1024 ||
	    uint64(materialOffset) + materials * 128 > data.size() ||
	    uint64(meshOffset) + count * 48 > data.size() ||
	    uint64(vertexOffset) + vertexBytes > data.size() ||
	    uint64(indexOffset) + uint64(indices) * 2 > data.size())
		return false;
	SceneMesh result;
	Common::SharedPtr<ModelStreams> streams(new ModelStreams());
	if (!decodeModelStreams(data,*streams,error,groups)) return false;
	result.streams=streams;
	error = "Unsupported or malformed MOD v210 base mesh";
	if (!readVector(data.data() + 80, result.minimum) || !readVector(data.data() + 96, result.maximum))
		return false;
	// Same source quantization as decodeSkeleton (original 8a9730).
	const float dimension = MAX(result.maximum.x(), MAX(result.maximum.y(), result.maximum.z())) -
		MIN(result.minimum.x(), MIN(result.minimum.y(), result.minimum.z()));
	if (!(dimension > 0 && dimension <= 2000000))
		return false;
	for (uint i = 0; i < materials; ++i) {
		const byte *name = data.data() + materialOffset + i * 128;
		if (!memchr(name, 0, 128))
			return false;
		result.materialNames.push_back(Common::String((const char *)name));
	}
	for (uint i = 0; i < count; ++i) {
		const byte *record = data.data() + meshOffset + i * 48;
		const uint32 parts = READ_LE_UINT32(record + 4);
		bool selected=(parts & 4095)==0;
		if (groups) {
			selected=false;
			for (uint g=0;g<groups->size();++g) if ((*groups)[g]==(parts & 4095)) selected=true;
		}
		if (!selected)
			continue; // Alternate hand/item groups are not all simultaneously visible.
		const uint vertices = READ_LE_UINT16(record + 2);
		const uint material = (parts >> 12) & 4095;
		const uint stride = record[10];
		const uint32 format = READ_LE_UINT32(record + 20);
		uint minimumStride = 0;
		switch (format) {
		case 0xa8fab018: case 0x0cb68015: minimumStride = 20; break;
		case 0xc31f201c: minimumStride = 24; break;
		case 0xd877801b: minimumStride = 32; break;
		case 0x2f55c03d: minimumStride = 64; break;
		case 0x14d40020: minimumStride = 28; break;
		case 0xdb7da014: minimumStride = 16; break;
		case 0xb0983013: minimumStride = 12; break;
		case 0xa320c016: minimumStride = 28; break;
		case 0xbb424024: minimumStride = 36; break;
		case 0x207d6037: minimumStride = 24; if (bones) return false; break; // IANonSkinBC, Albam MOD21 schema.
		case 0xd8297028: minimumStride = 24; if (bones) return false; break; // IANonSkinTB: float XYZ, tangent before UV.
		case 0xa7d7d036: minimumStride = 20; if (bones) return false; break; // IANonSkinB.
		case 0xcbf6c01a: minimumStride = 24; break; // IASkinTBC1wt.
		case 0xa013501e: minimumStride = 28; break; // IASkinTBC2wt.
		case 0x77d87022: minimumStride = 32; break; // IASkinTBC4wt.
		case 0xd84e3026: minimumStride = 40; break; // IASkinTBC8wt.
		default: error = Common::String::format("Unsupported player vertex format %08x", format); return false;
		}
		const uint32 position = READ_LE_UINT32(record + 12);
		const uint32 offset = READ_LE_UINT32(record + 16);
		const uint32 facePosition = READ_LE_UINT32(record + 24);
		const uint32 numIndices = READ_LE_UINT32(record + 28);
		const uint32 faceBase = READ_LE_UINT32(record + 32);
		const uint minIndex = READ_LE_UINT16(record + 40);
		const uint64 start = uint64(offset) + (uint64(faceBase) + position) * stride;
		if (stride < minimumStride || (record[11] & 63) != 3 || material >= materials ||
		    start + uint64(vertices) * stride > vertexBytes ||
		    uint64(facePosition) + numIndices > indices || numIndices % 3 ||
		    uint64(result.vertices.size()) + vertices > 100000 || result.triangles.size() + numIndices / 3 > 100000)
			return false;
		byte color[3];
		materialColor(result.materialNames[material], color);
		const uint base = result.vertices.size();
		for (uint v = 0; v < vertices; ++v) {
			const byte *p = data.data() + vertexOffset + start + v * stride;
			if (format==0x207d6037 || format==0xd8297028 || format==0xa7d7d036) {
				Math::Vector3d point; if (!readVector(p,point)) return false;
				result.vertices.push_back(point);
			} else result.vertices.push_back(Math::Vector3d(
				int16(READ_LE_UINT16(p)) / 32767.0f * dimension + result.minimum.x(),
				int16(READ_LE_UINT16(p + 2)) / 32767.0f * dimension + result.minimum.y(),
				int16(READ_LE_UINT16(p + 4)) / 32767.0f * dimension + result.minimum.z()));
			// MFX Normal fields use three unsigned normalized bytes, remapped
			// from [0,1] to [-1,1]. Bridge formats pack the same bytes in a word.
			const uint normalOffset=format==0x0cb68015 ? 16 : format==0xa320c016 ? 24 :
				(format==0x207d6037 || format==0xd8297028 || format==0xa7d7d036) ? 12 : 8;
			if (normalOffset+3>stride) return false;
			Math::Vector3d normal(p[normalOffset]/127.5f-1,p[normalOffset+1]/127.5f-1,p[normalOffset+2]/127.5f-1);
			if (normal.length()>0.0001f) normal.normalize();
			result.normals.push_back(normal);
			Math::Vector3d baked(-1,-1,-1);
			const uint colorOffset=format==0x207d6037 || format==0xcbf6c01a ? 20 : format==0xa013501e ? 24 : format==0x77d87022 ? 28 : format==0xd84e3026 ? 36 : ~0U;
			if(colorOffset!=~0U)for(uint c=0;c<3;++c){
				// Original Game VS57: inverse HDR packing, then FLinearColorSRGB.
				// The skinned TBC layouts carry the same COLOR channel after
				// their joint/weight fields; outdoor trees use these layouts.
				const float value=p[colorOffset+c]/255.f;
				baked.getData()[c]=powf(value/(1.001000046f-value),2.200000047f);
			}
			result.bakedLight.push_back(baked);
			uint tangentOffset=~0U;
			switch(format){
			case 0xa8fab018:case 0xc31f201c:case 0xd877801b:case 0x2f55c03d:case 0x14d40020:
			case 0xcbf6c01a:case 0xa013501e:case 0x77d87022:tangentOffset=12;break;
			case 0xbb424024:case 0xd84e3026:tangentOffset=32;break;
			case 0xd8297028:tangentOffset=16;break;
			}
			Math::Vector3d tangent;float sign=0;
			if(tangentOffset!=~0U){
				if(tangentOffset+4>stride)return false;
				tangent=Math::Vector3d(p[tangentOffset]/127.5f-1,p[tangentOffset+1]/127.5f-1,p[tangentOffset+2]/127.5f-1);
				sign=p[tangentOffset+3]/127.5f-1;
			}
			result.tangents.push_back(tangent);result.tangentSigns.push_back(sign);
			SceneUV uv;
			const uint uvOffset = (format==0xbb424024 || format==0xd84e3026) ? 24 :
				(format == 0x2f55c03d || format == 0x14d40020 || format==0xd8297028 || format==0x77d87022) ? 20 :
				(format == 0xa8fab018 || format == 0xc31f201c || format == 0xd877801b || format==0x207d6037 || format==0xa7d7d036 || format==0xcbf6c01a || format==0xa013501e) ? 16 : 0;
			if (uvOffset) {
				if (!halfFloat(READ_LE_UINT16(p + uvOffset), uv.u) ||
				    !halfFloat(READ_LE_UINT16(p + uvOffset + 2), uv.v))
					return false;
				uv.valid = true;
			}
			result.uv.push_back(uv);
			if (bones) {
				SkinWeights skin;
				if (!readSkin(p, format, bones, skin))
					return false;
				result.skin.push_back(skin);
			}
		}
		for (uint f = 0; f < numIndices; f += 3) {
			SceneTriangle triangle;
			triangle.material = material;
			triangle.part=parts&4095;
			for (uint c = 0; c < 3; ++c) {
				const uint index = READ_LE_UINT16(data.data() + indexOffset + (facePosition + f + c) * 2);
				if (index < minIndex || index - minIndex >= vertices)
					return false;
				triangle.vertex[c] = base + index - minIndex;
				triangle.color[c] = color[c];
			}
			result.triangles.push_back(triangle);
		}
	}
	if (result.triangles.empty())
		return false;
	mesh = result;
	error.clear();
	return true;
}

bool decodeCollisionMesh(const Common::Array<byte> &data, SceneMesh &mesh, Common::String &error) {
	mesh = SceneMesh();
	error = "Unsupported or malformed single-object SBC mesh";
	if (data.size() < 164 || READ_BE_UINT32(data.data()) != MKTAG('S', 'B', 'C', 0xff) ||
	    READ_LE_UINT16(data.data() + 16) != 1)
		return false;
	const uint32 faces = READ_LE_UINT32(data.data() + 24);
	const uint32 vertices = READ_LE_UINT32(data.data() + 28);
	if (!faces || faces > 100000 || !vertices || vertices > 65535)
		return false;
	uint64 offset = 164;
	for (uint tree = 0; tree < 2; ++tree) {
		if (offset + 64 > data.size())
			return false;
		const uint32 nodes = READ_LE_UINT32(data.data() + offset + 48);
		offset += 64 + uint64(nodes) * 112;
	}
	const uint64 vertexStart = offset + uint64(faces) * 32;
	if (vertexStart + uint64(vertices) * 16 > data.size())
		return false;
	const uint stages=READ_LE_UINT16(data.data()+18);
	const uint64 attributes=vertexStart+uint64(vertices)*16;
	if (attributes+uint64(stages)*32>data.size()) return false;
	SceneMesh result;
	if (!readVector(data.data() + 48, result.minimum) || !readVector(data.data() + 64, result.maximum))
		return false;
	for (uint v = 0; v < vertices; ++v) {
		Math::Vector3d point;
		if (!readVector(data.data() + vertexStart + v * 16, point))
			return false;
		result.vertices.push_back(point);
	}
	for (uint f = 0; f < faces; ++f) {
		SceneTriangle triangle;
		if (stages) {
			const uint attribute=READ_LE_UINT16(data.data()+offset+f*32+18);
			if (attribute>=stages) return false;
			triangle.collisionFlags=READ_LE_UINT32(data.data()+attributes+attribute*32);
		}
		if (!readVector(data.data() + offset + f * 32, triangle.surfaceNormal))
			return false;
		for (uint c = 0; c < 3; ++c) {
			triangle.vertex[c] = READ_LE_UINT16(data.data() + offset + f * 32 + 12 + c * 2);
			triangle.collisionEdges[c] = data[offset + f * 32 + 24 + c];
			triangle.color[c] = c == 1 ? 220 : 80;
			if (triangle.vertex[c] >= vertices)
				return false;
		}
		result.triangles.push_back(triangle);
	}
	mesh = result;
	error.clear();
	return true;
}

} // namespace HD
} // namespace Reevengi
