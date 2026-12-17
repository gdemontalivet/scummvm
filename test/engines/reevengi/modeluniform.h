#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/modeluniform.h"
#include "engines/reevengi/hd/binding.h"
#include "engines/reevengi/hd/scene.h"
class HDModelUniformTestSuite : public CxxTest::TestSuite {
	Reevengi::HD::ModelStreams fixture(uint count=2) {
		Reevengi::HD::ModelStreams s; s.metadata.resize(132+count*152); memset(s.metadata.data(),0,s.metadata.size());
		memcpy(s.metadata.data(),"MOD",3); s.metadata[4]=210; WRITE_LE_UINT16(s.metadata.data()+6,count); WRITE_LE_UINT32(s.metadata.data()+36,132);
		for (uint j=0;j<count;++j) for (uint i=0;i<4;++i) WRITE_LE_FLOAT32(s.metadata.data()+132+count*88+j*64+i*20,i==3 ? 1 : 10);
		return s;
	}
public:
	void testMatrixMapFirstFitRoundingAndReleaseReuse() {
		using namespace Reevengi::HD; ModelMatrixMapAllocator a; uint32 handle=99; Common::String error;
		TS_ASSERT(allocateModelMatrixMap(a,13,handle,error)); TS_ASSERT_EQUALS(handle,0x02000000U); TS_ASSERT_EQUALS(a.occupied[0],3U);
		uint32 next; TS_ASSERT(allocateModelMatrixMap(a,12,next,error)); TS_ASSERT_EQUALS(next,0x01002000U);
		TS_ASSERT(allocateModelMatrixMap(a,336,next,error)); TS_ASSERT_EQUALS(next,0x1c000001U);
		a.written[0]=1; TS_ASSERT(releaseModelMatrixMap(a,handle,error)); TS_ASSERT_EQUALS(a.occupied[0],4U); TS_ASSERT_EQUALS(a.written[0],1U);
		TS_ASSERT(allocateModelMatrixMap(a,24,next,error)); TS_ASSERT_EQUALS(next,handle);
		TS_ASSERT(!releaseModelMatrixMap(a,0xffffffffU,error)); TS_ASSERT_EQUALS(a.occupied[0],7U);
	}
	void testMatrixMapCapacityAndFragmentationPreserveFailedAllocation() {
		using namespace Reevengi::HD; ModelMatrixMapAllocator a; uint32 handle=0; Common::String error;
		for (uint row=0;row<64;++row) { TS_ASSERT(allocateModelMatrixMap(a,336,handle,error)); TS_ASSERT_EQUALS(handle,0x1c000000U|row); }
		handle=123; TS_ASSERT(!allocateModelMatrixMap(a,1,handle,error)); TS_ASSERT_EQUALS(handle,123U); TS_ASSERT_EQUALS(a.occupied[63],0x0fffffffU);
		TS_ASSERT(releaseModelMatrixMap(a,0x1c000003,error)); TS_ASSERT(allocateModelMatrixMap(a,336,handle,error)); TS_ASSERT_EQUALS(handle,0x1c000003U);
		a.occupied[0]=0x05555555; handle=456; TS_ASSERT(!allocateModelMatrixMap(a,13,handle,error)); TS_ASSERT_EQUALS(handle,456U);
		TS_ASSERT(allocateModelMatrixMap(a,1,handle,error)); TS_ASSERT_EQUALS(handle,0x01001000U);
		TS_ASSERT(!allocateModelMatrixMap(a,337,handle,error)); TS_ASSERT_EQUALS(handle,0x01001000U);
	}
	void testMatrixMapZeroCountAndOriginalCoordinatesAndLimitTag() {
		using namespace Reevengi::HD; ModelMatrixMapAllocator a; uint32 handle=99; Common::String error; ModelMatrixMapPlan p;
		TS_ASSERT(allocateModelMatrixMap(a,0,handle,error)); TS_ASSERT_EQUALS(handle,0U); TS_ASSERT_EQUALS(a.occupied[0],0U);
		TS_ASSERT(planModelMatrixMap(0x0101b03f,32768,p,error)); TS_ASSERT_EQUALS(p.byteOffset,uint64(63)*32768+27*576); TS_ASSERT_EQUALS(p.capacityBytes,576U); TS_ASSERT_EQUALS(p.vectorLimitTag,3U);
		TS_ASSERT_EQUALS(p.constantWords[0],0x3b400000U);
		float x,y; memcpy(&x,&p.constantWords[1],4); memcpy(&y,&p.constantWords[2],4); TS_ASSERT_EQUALS(x,0.94921875f); TS_ASSERT_EQUALS(y,0.984375f);
		TS_ASSERT(planModelMatrixMap(0x06000000,16384,p,error)); TS_ASSERT_EQUALS(p.vectorLimitTag,14U);
		TS_ASSERT(planModelMatrixMap(0x07000000,16384,p,error)); TS_ASSERT_EQUALS(p.vectorLimitTag,16U);
		TS_ASSERT(!planModelMatrixMap(0x0101c000,16384,p,error)); TS_ASSERT_EQUALS(p.handle,0x07000000U);
		TS_ASSERT(!planModelMatrixMap(0x01000040,16384,p,error)); TS_ASSERT(!planModelMatrixMap(0x01000000,16383,p,error));
	}
	void testMatrixMapWritesPreservePaddingAndClaimOnlyOnce() {
		using namespace Reevengi::HD; ModelMatrixMapAllocator a; Common::Array<byte> data; data.resize(16384*64); memset(data.data(),0xa5,data.size());
		ModelJointRows rows; rows.count=13; rows.data.resize(13*48); memset(rows.data.data(),0x5a,rows.data.size()); uint32 handle; Common::String error;
		TS_ASSERT(allocateModelMatrixMap(a,13,handle,error)); TS_ASSERT(writeModelMatrixMap(a,handle,16384,rows,data,error));
		TS_ASSERT_EQUALS(data[0],0x5a); TS_ASSERT_EQUALS(data[623],0x5a); TS_ASSERT_EQUALS(data[624],0xa5); TS_ASSERT_EQUALS(data[1151],0xa5); TS_ASSERT_EQUALS(data[16384],0xa5);
		rows.data[0]=0x33; TS_ASSERT(!writeModelMatrixMap(a,handle,16384,rows,data,error)); TS_ASSERT_EQUALS(data[0],0x5a);
		TS_ASSERT(releaseModelMatrixMap(a,handle,error)); TS_ASSERT(allocateModelMatrixMap(a,13,handle,error)); TS_ASSERT(!writeModelMatrixMap(a,handle,16384,rows,data,error));
		a.written[0]=0; TS_ASSERT(writeModelMatrixMap(a,handle,16384,rows,data,error)); TS_ASSERT_EQUALS(data[0],0x33);
	}
	void testMatrixMapFailedWritesPublishNeitherClaimNorBytes() {
		using namespace Reevengi::HD; ModelMatrixMapAllocator a; uint32 handle; Common::String error; TS_ASSERT(allocateModelMatrixMap(a,12,handle,error));
		ModelJointRows rows; rows.count=13; rows.data.resize(13*48); Common::Array<byte> data; data.resize(16384*64); memset(data.data(),0x66,data.size());
		TS_ASSERT(!writeModelMatrixMap(a,handle,16384,rows,data,error)); TS_ASSERT_EQUALS(a.written[0],0U); TS_ASSERT_EQUALS(data[0],0x66);
		rows.count=12; rows.data.resize(12*48); data.resize(575); TS_ASSERT(!writeModelMatrixMap(a,handle,16384,rows,data,error)); TS_ASSERT_EQUALS(a.written[0],0U);
		data.resize(16384*64); TS_ASSERT(!writeModelMatrixMap(a,0x01001000,16384,rows,data,error)); TS_ASSERT_EQUALS(a.written[0],0U);
	}
	void testCinematicJointRowsPublishWithThePoseAndRootOnlyOnSuccess() {
		using namespace Reevengi::HD; SceneActorModel model; model.bones.resize(1); model.mesh.vertices.push_back(Math::Vector3d(1,0,0)); model.mesh.skin.resize(1); model.mesh.skin[0].weight[0]=1;
		MotionClip clip; clip.frames=1; SceneActorRoot root; root.previousPosition=Math::Vector3d(1,0,0); SceneActorTransform actor; actor.position=Math::Vector3d(5,0,0);
		Common::Array<Math::Vector3d> pose; pose.push_back(Math::Vector3d(99,0,0)); ModelJointRows rows; rows.count=99; Common::String error;
		TS_ASSERT(!poseSceneActor(model,clip,0,root,actor,pose,error,&rows)); TS_ASSERT(!error.empty());
		TS_ASSERT_EQUALS(root.previousPosition.x(),1); TS_ASSERT_EQUALS(actor.position.x(),5); TS_ASSERT_EQUALS(pose[0].x(),99); TS_ASSERT_EQUALS(rows.count,99U);
		model.mesh.streams=Common::SharedPtr<const ModelStreams>(new ModelStreams(fixture(1)));
		TS_ASSERT(poseSceneActor(model,clip,0,root,actor,pose,error,&rows)); TS_ASSERT_EQUALS(root.previousPosition.x(),0); TS_ASSERT_EQUALS(actor.position.x(),4);
		TS_ASSERT_EQUALS(pose[0].x(),5); TS_ASSERT_EQUALS(rows.count,1U); TS_ASSERT_EQUALS(READ_LE_FLOAT32(rows.data.data()+12),0);
	}
	void testJointRowsRetainNormalizedInverseBindAndOriginalPacking() {
		using namespace Reevengi::HD; auto streams=fixture(); Common::Array<Math::Matrix4> pose; pose.resize(2); pose[0](0,3)=7; pose[1](1,3)=-3;
		ModelJointRows rows; Common::String error; TS_ASSERT(prepareModelJointRows(streams,pose,rows,error));
		TS_ASSERT_EQUALS(rows.count,2U); TS_ASSERT_EQUALS(rows.data.size(),96U);
		TS_ASSERT_EQUALS(READ_LE_FLOAT32(rows.data.data()),10); TS_ASSERT_EQUALS(READ_LE_FLOAT32(rows.data.data()+12),7);
		TS_ASSERT_EQUALS(READ_LE_FLOAT32(rows.data.data()+48+16+4),10); TS_ASSERT_EQUALS(READ_LE_FLOAT32(rows.data.data()+48+16+12),-3);
		// Header bounds do not unscale the authored inverse bind for GPU use.
		WRITE_LE_FLOAT32(streams.metadata.data()+80,-999); WRITE_LE_FLOAT32(streams.metadata.data()+96,999);
		TS_ASSERT(prepareModelJointRows(streams,pose,rows,error)); TS_ASSERT_EQUALS(READ_LE_FLOAT32(rows.data.data()),10);
	}
	void testJointRowsKeepPairwiseFloatAddOrder() {
		using namespace Reevengi::HD; auto streams=fixture(1); const uint at=132+88;
		for (uint i=0;i<4;++i) WRITE_LE_FLOAT32(streams.metadata.data()+at+i*4,1000000);
		Common::Array<Math::Matrix4> pose; pose.resize(1); pose[0](0,0)=1000000; pose[0](0,1)=1; pose[0](0,2)=-1000000; pose[0](0,3)=1;
		ModelJointRows rows; Common::String error; TS_ASSERT(prepareModelJointRows(streams,pose,rows,error));
		TS_ASSERT_EQUALS(READ_LE_FLOAT32(rows.data.data()),1966080.0f);
	}
	void testInvalidJointInputsPreservePublishedRows() {
		using namespace Reevengi::HD; auto streams=fixture(1); Common::Array<Math::Matrix4> pose; pose.resize(1); ModelJointRows rows; Common::String error;
		TS_ASSERT(prepareModelJointRows(streams,pose,rows,error)); const auto original=rows.data;
		for (uint mode=0;mode<6;++mode) {
			auto bad=streams; auto matrices=pose;
			if (!mode) bad.metadata.resize(131);
			if (mode==1) WRITE_LE_UINT32(bad.metadata.data()+36,0xfffffff0);
			if (mode==2) bad.metadata.pop_back();
			if (mode==3) matrices.clear();
			if (mode==4) WRITE_LE_UINT32(bad.metadata.data()+220,0x7fc00000);
			if (mode==5) matrices[0](0,0)=1000001;
			TS_ASSERT(!prepareModelJointRows(bad,matrices,rows,error)); TS_ASSERT_EQUALS(rows.count,1U); TS_ASSERT_EQUALS(rows.data,original);
		}
	}
	void testZeroAndMaximumJointCounts() {
		using namespace Reevengi::HD; ModelJointRows rows; Common::Array<Math::Matrix4> pose; Common::String error;
		TS_ASSERT(prepareModelJointRows(fixture(0),pose,rows,error)); TS_ASSERT_EQUALS(rows.count,0U); TS_ASSERT(rows.data.empty());
		pose.resize(256); TS_ASSERT(prepareModelJointRows(fixture(256),pose,rows,error)); TS_ASSERT_EQUALS(rows.data.size(),256U*48);
		pose.resize(257); TS_ASSERT(!prepareModelJointRows(fixture(257),pose,rows,error)); TS_ASSERT_EQUALS(rows.count,256U);
	}
	void testJointFunctionBoundaryAndCacheBehavior() {
		using namespace Reevengi::HD; ModelJointFunctions f; Common::String error;
		TS_ASSERT(selectModelJointFunctions(0,32,f,error)); TS_ASSERT_EQUALS(f.matrix,0U);
		TS_ASSERT(selectModelJointFunctions(32,32,f,error)); TS_ASSERT_EQUALS(f.matrix,0x6ade24dbU); TS_ASSERT_EQUALS(f.matrixPF,0xfe3714dcU);
		TS_ASSERT(selectModelJointFunctions(33,32,f,error)); TS_ASSERT_EQUALS(f.matrix,0x4a1024d9U);
		TS_ASSERT(selectModelJointFunctions(33,64,f,error)); TS_ASSERT_EQUALS(f.matrix,0xbb29d4ddU); TS_ASSERT_EQUALS(f.matrixPF,0x364a94daU);
		TS_ASSERT(!selectModelJointFunctions(257,256,f,error)); TS_ASSERT_EQUALS(f.matrix,0xbb29d4ddU);
		ShaderMetadata m; m.symbols.resize(6); const uint32 ids[]={0,0x4a102001,0x364a9002,0x6ade2003,0xfe371004,0xbb29d005};
		for (uint i=1;i<6;++i) { m.symbols[i].flags=kShaderFunction; m.symbols[i].id=ids[i]; }
		ShaderBindingContext defaults,c; TS_ASSERT(createShaderBindingContext(m,defaults,error)); c=defaults;
		TS_ASSERT(selectModelJointFunctions(32,32,f,error)); TS_ASSERT(applyModelJointFunctions(m,f,defaults,c,error));
		TS_ASSERT_EQUALS(c.slots[1].id,0x20ce0003U); TS_ASSERT_EQUALS(c.slots[2].id,0xc87d8004U);
		c.slots[1].id=999; TS_ASSERT(applyModelJointFunctions(m,f,defaults,c,error)); TS_ASSERT_EQUALS(c.slots[1].id,999U);
		TS_ASSERT(selectModelJointFunctions(0,32,f,error)); TS_ASSERT(applyModelJointFunctions(m,f,defaults,c,error)); TS_ASSERT_EQUALS(c.slots[1].id,999U);
	}
	void testIncompleteJointFunctionPairCannotPartiallyReplaceContext() {
		using namespace Reevengi::HD; ShaderMetadata m; m.symbols.resize(4);
		const uint32 ids[]={0,0x4a102001,0x364a9002,0x6ade2003};
		for (uint i=1;i<4;++i) { m.symbols[i].flags=kShaderFunction; m.symbols[i].id=ids[i]; }
		ShaderBindingContext defaults,c; Common::String error; TS_ASSERT(createShaderBindingContext(m,defaults,error)); c=defaults;
		ModelJointFunctions f; TS_ASSERT(selectModelJointFunctions(1,32,f,error)); TS_ASSERT(!applyModelJointFunctions(m,f,defaults,c,error)); TS_ASSERT_EQUALS(c.slots[1].id,1U);
		f.matrixPF=0x364a94da; TS_ASSERT(!applyModelJointFunctions(m,f,defaults,c,error)); TS_ASSERT_EQUALS(c.slots[1].id,1U);
	}
};
