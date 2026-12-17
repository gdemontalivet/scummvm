#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/geometry.h"
#include "engines/reevengi/hd/vertex.h"
class HDModelStreamTestSuite : public CxxTest::TestSuite {
	Common::Array<byte> fixture(uint format=0xcbf6c01a,uint stride=24,uint bones=1) {
		Common::Array<byte> b; b.resize(308+stride*3+6); memset(b.data(),0,b.size()); memcpy(b.data(),"MOD",3); b[4]=210;
		WRITE_LE_UINT16(b.data()+6,bones); WRITE_LE_UINT16(b.data()+8,1); WRITE_LE_UINT16(b.data()+10,1); WRITE_LE_UINT32(b.data()+12,3); WRITE_LE_UINT32(b.data()+16,3);
		WRITE_LE_UINT32(b.data()+24,stride*3); WRITE_LE_UINT32(b.data()+44,132); WRITE_LE_UINT32(b.data()+48,260); WRITE_LE_UINT32(b.data()+52,308); WRITE_LE_UINT32(b.data()+56,308+stride*3);
		memcpy(b.data()+132,"fixture",8); for (uint i=0;i<3;++i) WRITE_LE_FLOAT32(b.data()+96+i*4,3);
		byte *r=b.data()+260; WRITE_LE_UINT16(r+2,3); r[10]=stride; r[11]=3; WRITE_LE_UINT32(r+20,format); WRITE_LE_UINT32(r+28,3); WRITE_LE_UINT16(r+40,5);
		for (uint v=0;v<3;++v) {
			byte *p=b.data()+308+v*stride; if (v) WRITE_LE_UINT16(p+(v-1)*2,32767);
			for (uint j=8;j<16;++j) p[j]=j*13; WRITE_LE_UINT16(p+16,0x3800); WRITE_LE_UINT16(p+18,0x3400);
			if (stride>=24) { p[stride-4]=0x40; p[stride-3]=0x80; p[stride-2]=0xc0; p[stride-1]=0xff; }
			WRITE_LE_UINT16(b.data()+308+stride*3+v*2,v+5);
		}
		return b;
	}
public:
	void testSceneryTangentsPreserveSourceOffsetsAndHandedness(){
		using namespace Reevengi::HD;Common::String error;
		for(uint format:{0xd8297028U,0xa8fab018U,0xd84e3026U,0xa7d7d036U}){
			const uint stride=format==0xd84e3026U ? 40 : format==0xa7d7d036U ? 20 : 24;
			const bool rigid=format==0xd8297028U || format==0xa7d7d036U;
			auto b=fixture(format,stride,rigid ? 0 : 1);
			const uint offset=rigid ? 16 : format==0xd84e3026U ? 32 : 12;
			for(uint i=0;i<3;++i){byte *p=b.data()+308+i*stride;
				if(rigid){WRITE_LE_FLOAT32(p,i==1 ? 3 : 0);WRITE_LE_FLOAT32(p+4,i==2 ? 3 : 0);WRITE_LE_FLOAT32(p+8,0);const uint uv=format==0xd8297028U ? 20 : 16;WRITE_LE_UINT16(p+uv,0);WRITE_LE_UINT16(p+uv+2,0);}
				if(format!=0xa7d7d036U){p[offset]=255;p[offset+1]=128;p[offset+2]=127;p[offset+3]=i ? 255 : 0;}
				if(format==0xd84e3026U){for(uint j=12;j<24;++j)p[j]=0;WRITE_LE_UINT16(p+24,0);WRITE_LE_UINT16(p+26,0);WRITE_LE_UINT16(p+28,0);WRITE_LE_UINT16(p+30,0);}
			}
			SceneMesh mesh;TS_ASSERT(decodePlayerMesh(b,mesh,error));if(mesh.tangents.size()!=3)continue;
			TS_ASSERT_EQUALS(mesh.tangentSigns.size(),3U);
			if(format==0xa7d7d036U){TS_ASSERT_EQUALS(mesh.tangentSigns[0],0);continue;}
			TS_ASSERT_EQUALS(mesh.tangents[0].x(),1);TS_ASSERT_DELTA(mesh.tangents[0].y(),1/255.f,.000001f);
			TS_ASSERT_EQUALS(mesh.tangentSigns[0],-1);TS_ASSERT_EQUALS(mesh.tangentSigns[1],1);
		}
	}
	void testPackedStreamsKeepAllChannelsAndOriginalDrawRecords() {
		using namespace Reevengi::HD; auto b=fixture(); ModelStreams s; Common::String error; TS_ASSERT(decodeModelStreams(b,s,error));
		TS_ASSERT_EQUALS(s.metadata.size(),308U); TS_ASSERT_SAME_DATA(s.metadata.data(),b.data(),308); TS_ASSERT_EQUALS(s.batches.size(),1U);
		const auto&a=s.batches[0]; TS_ASSERT_SAME_DATA(a.record,b.data()+260,48); TS_ASSERT_SAME_DATA(a.vertices.data(),b.data()+308,72); TS_ASSERT_SAME_DATA(a.indices.data(),b.data()+380,6);
		TS_ASSERT_EQUALS(a.sourceVertexOffset,308U); TS_ASSERT_EQUALS(a.sourceIndexOffset,380U); TS_ASSERT_EQUALS(a.minimumIndex,5U); TS_ASSERT_EQUALS(a.vertexCount,3U); TS_ASSERT_EQUALS(a.vertices[8],104U); TS_ASSERT_EQUALS(a.vertices[23],255U);
	}
	void testImmutableStreamsAreSharedByMeshCopiesAndOwnTheirBytes() {
		using namespace Reevengi::HD; auto b=fixture(); SceneMesh mesh; Common::String error; TS_ASSERT(decodePlayerMesh(b,mesh,error)); TS_ASSERT(mesh.streams);
		SceneMesh copy=mesh; TS_ASSERT_EQUALS(copy.streams.get(),mesh.streams.get()); const byte normal=copy.streams->batches[0].vertices[8];
		memset(b.data(),0,b.size()); mesh=SceneMesh(); TS_ASSERT_EQUALS(copy.streams->batches[0].vertices[8],normal); TS_ASSERT_EQUALS(copy.vertices.size(),3U);
	}
	void testShaderInputUsesOriginalBytesAndRebasesIndicesTransactionally() {
		using namespace Reevengi::HD; ModelStreams s; Common::String error; TS_ASSERT(decodeModelStreams(fixture(),s,error)); ShaderMetadata m; m.symbols.resize(2);
		auto&layout=m.symbols[1]; layout.flags=kShaderInputLayout; layout.id=0xcbf6c001; layout.vertexStride=24; ShaderVertexField f; f.packed=(1<<6)|(6<<11); layout.vertexFields.push_back(f);
		ShaderModelInput input; TS_ASSERT(prepareModelShaderInput(m,s.batches[0],input,error)); TS_ASSERT_EQUALS(input.layoutID,0xcbf6c001U); TS_ASSERT_EQUALS(input.indices.size(),3U); TS_ASSERT_EQUALS(input.indices[0],0U); TS_ASSERT_EQUALS(input.indices[2],2U); TS_ASSERT_EQUALS(input.declaration.elements[1].offset,16U);
		auto bad=s.batches[0]; WRITE_LE_UINT16(bad.indices.data(),4); TS_ASSERT(!prepareModelShaderInput(m,bad,input,error)); TS_ASSERT_EQUALS(input.indices[2],2U);
		layout.vertexStride=20; TS_ASSERT(!prepareModelShaderInput(m,s.batches[0],input,error)); TS_ASSERT_EQUALS(input.vertexCount,3U); TS_ASSERT_EQUALS(READ_LE_UINT16(s.batches[0].indices.data()),5U);
	}
	void testBodyPartSelectionAndMalformedReplacementPreservePublishedStreams() {
		using namespace Reevengi::HD; ModelStreams s; Common::String error; TS_ASSERT(decodeModelStreams(fixture(),s,error)); auto selected=fixture(); WRITE_LE_UINT32(selected.data()+264,2);
		TS_ASSERT(!decodeModelStreams(selected,s,error)); TS_ASSERT_EQUALS(s.batches[0].group,0U); Common::Array<uint>groups; groups.push_back(2); TS_ASSERT(decodeModelStreams(selected,s,error,&groups)); TS_ASSERT_EQUALS(s.batches[0].group,2U);
		for (uint mode=0;mode<7;++mode) {
			auto b=fixture(); if (!mode) b[4]=0; if (mode==1) b[270]=0; if (mode==2) b[271]=2; if (mode==3) WRITE_LE_UINT32(b.data()+288,4);
			if (mode==4) WRITE_LE_UINT16(b.data()+380,8); if (mode==5) WRITE_LE_UINT32(b.data()+272,0xffffffffU); if (mode==6) WRITE_LE_UINT32(b.data()+52,0xfffffff0U);
			TS_ASSERT(!decodeModelStreams(b,s,error)); TS_ASSERT_EQUALS(s.batches[0].group,2U);
		}
	}
	void testRemainingFiveLayoutsDecodeTheirOriginalPositionUVAndWeights() {
		using namespace Reevengi::HD; const uint formats[]={0xa7d7d036,0xcbf6c01a,0xa013501e,0x77d87022,0xd84e3026},strides[]={20,24,28,32,40},bones[]={0,1,2,4,8};
		for (uint t=0;t<5;++t) {
			auto b=fixture(formats[t],strides[t],bones[t]);
			for (uint v=0;v<3;++v) {
				byte *p=b.data()+308+v*strides[t];
				if (!t) { WRITE_LE_FLOAT32(p,v==1 ? 3 : 0); WRITE_LE_FLOAT32(p+4,v==2 ? 3 : 0); WRITE_LE_FLOAT32(p+8,0); }
				if (t==2) { WRITE_LE_UINT16(p+6,8192); WRITE_LE_UINT16(p+20,0); WRITE_LE_UINT16(p+22,0x3c00); }
				if (t==3) { WRITE_LE_UINT16(p+6,8192); for (uint j=0;j<4;++j) p[16+j]=j; WRITE_LE_UINT16(p+20,0x3800); WRITE_LE_UINT16(p+22,0x3400); WRITE_LE_UINT16(p+24,0x3400); WRITE_LE_UINT16(p+26,0x3000); }
				if (t==4) { WRITE_LE_UINT16(p+6,4096); for (uint j=0;j<8;++j) p[16+j]=j; for (uint j=0;j<4;++j) p[12+j]=16; WRITE_LE_UINT16(p+24,0x3800); WRITE_LE_UINT16(p+26,0x3400); WRITE_LE_UINT16(p+28,0x3000); WRITE_LE_UINT16(p+30,0x3000); }
			}
			SceneMesh mesh; Common::String error; TS_ASSERT(decodePlayerMesh(b,mesh,error)); TS_ASSERT_EQUALS(mesh.vertices.size(),3U); TS_ASSERT_EQUALS(mesh.uv[0].u,0.5f); TS_ASSERT_EQUALS(mesh.uv[0].v,0.25f); TS_ASSERT_EQUALS(mesh.streams->batches[0].format,formats[t]);
			if (t) { TS_ASSERT_EQUALS(mesh.skin[0].bone[bones[t]-1],bones[t]-1); float sum=0; for (uint w=0;w<8;++w) sum+=mesh.skin[0].weight[w]; TS_ASSERT_DELTA(sum,1,0.000001f);
    // All four skinned COLOR layouts must preserve their authored HDR
    // illumination rather than falling back to an absent room light group.
    TS_ASSERT(mesh.bakedLight[0].x()>.08f && mesh.bakedLight[0].x()<.10f);
    TS_ASSERT(mesh.bakedLight[0].y()>1.f && mesh.bakedLight[0].y()<1.03f);
    TS_ASSERT(mesh.bakedLight[0].z()>10.f && mesh.bakedLight[0].z()<13.f);
   }
		}
	}
	void testOffOriginPackedBoundsUseSignedExtrema() {
		using namespace Reevengi::HD;
		const float bounds[][2]={{-8,-2},{2,8}};
		for(const auto &pair:bounds){
			auto b=fixture();for(uint i=0;i<3;++i){WRITE_LE_FLOAT32(b.data()+80+i*4,pair[0]);WRITE_LE_FLOAT32(b.data()+96+i*4,pair[1]);}
			SceneMesh mesh;Common::String error;TS_ASSERT(decodePlayerMesh(b,mesh,error));
			if(mesh.vertices.size()!=3)continue;
			TS_ASSERT_DELTA(mesh.vertices[0].x(),pair[0],.00001f);TS_ASSERT_DELTA(mesh.vertices[1].x(),pair[1],.00001f);
		}
	}
	void testLargeAuthoredBoundsDoNotHitTheOldPlayerOnlyScaleLimit() {
		using namespace Reevengi::HD; auto b=fixture(); for (uint i=0;i<3;++i) { WRITE_LE_FLOAT32(b.data()+80+i*4,-6000); WRITE_LE_FLOAT32(b.data()+96+i*4,6000); }
		SceneMesh mesh; Common::String error; TS_ASSERT(decodePlayerMesh(b,mesh,error)); TS_ASSERT_EQUALS(mesh.vertices[0].x(),-6000); TS_ASSERT_EQUALS(mesh.vertices[1].x(),6000);
	}
};
