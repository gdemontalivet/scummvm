#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/chain.h"
#include "engines/reevengi/hd/animation.h"

class HDChainTestSuite : public CxxTest::TestSuite {
	Common::Array<byte> chainFixture() {
		Common::Array<byte> data; data.resize(60+2*80+3*96); memset(data.data(),0xcd,data.size());
		memcpy(data.data(),"CTC\0",4); WRITE_LE_UINT32(data.data()+4,22);
		WRITE_LE_UINT32(data.data()+8,0x89abcdefU); WRITE_LE_UINT32(data.data()+12,1234);
		WRITE_LE_UINT32(data.data()+16,2); WRITE_LE_UINT32(data.data()+20,3); WRITE_LE_UINT32(data.data()+24,17);
		const float header[]={0.02f,2,0.25f,3,4,5};
		for (uint i=0;i<6;++i) { WRITE_LE_FLOAT32(data.data()+28+i*4,header[i]); data[52+i]=i+1; }
		for (uint g=0;g<2;++g) {
			byte *p=data.data()+60+g*80; WRITE_LE_UINT32(p,g ? 1 : 2);
			for (uint i=1;i<5;++i) WRITE_LE_UINT32(p+i*4,100*g+i);
			for (uint i=0;i<3;++i) WRITE_LE_FLOAT32(p+32+i*4,i==1 ? -100 : 0);
			for (uint i=0;i<7;++i) WRITE_LE_FLOAT32(p+48+i*4,0.125f*(i+1));
		}
		for (uint n=0;n<3;++n) {
			byte *p=data.data()+220+n*96; p[0]=200+n;
			for (uint i=0;i<7;++i) p[i+1]=i;
			WRITE_LE_FLOAT32(p+8,n+2);
			for (uint i=0;i<16;++i) WRITE_LE_FLOAT32(p+16+i*4,i%5==0 ? 1 : 0);
			WRITE_LE_FLOAT32(p+16+48,n+5);
			WRITE_LE_FLOAT32(p+80,0.5f+n*0.25f); WRITE_LE_FLOAT32(p+84,0.75f); WRITE_LE_FLOAT32(p+88,2);
		}
		return data;
	}
	Common::Array<byte> collisionFixture() {
		Common::Array<byte> data; data.resize(144); memset(data.data(),0xcd,data.size());
		memcpy(data.data(),"CCL\0",4); WRITE_LE_UINT32(data.data()+4,0x80618); WRITE_LE_UINT32(data.data()+8,2); WRITE_LE_UINT32(data.data()+12,128);
		for (uint i=0;i<2;++i) {
			byte *p=data.data()+16+i*64; WRITE_LE_UINT32(p,3+i);
			WRITE_LE_UINT16(p+4,i ? 200 : 12); WRITE_LE_UINT16(p+6,i ? 202 : 65535); p[8]=i;
			for (uint c=0;c<3;++c) { WRITE_LE_FLOAT32(p+16+c*4,c+i); WRITE_LE_FLOAT32(p+32+c*4,c+10+i); }
			WRITE_LE_FLOAT32(p+44,i+2);
		}
		return data;
	}
	Common::Array<Reevengi::HD::PlayerBone> skeletonFixture() {
		using namespace Reevengi::HD; Common::Array<PlayerBone> bones;
		const byte ids[]={17,200,201,202,12,13}, parents[]={255,0,1,2,0,4};
		for (uint i=0;i<6;++i) { PlayerBone bone; bone.animationId=ids[i]; bone.parent=parents[i]; bones.push_back(bone); }
		return bones;
	}
public:
 void testSourceCallbackResourceFields(){
  Reevengi::HD::ChainDefinition d;Common::String e;TS_ASSERT(Reevengi::HD::decodeChain(chainFixture(),d,e));
  TS_ASSERT_EQUALS(d.callbackFlags48,0x89abcdefU);TS_ASSERT_EQUALS(d.callbackPriority50,1234U);
 }
	void testFrameFinalizationOriginalQuarterTurnOppositeAndZeroEdges() {
		using namespace Reevengi::HD;
		struct Golden { Math::Vector3d rest,target; Math::Quaternion q; };
		const Golden golden[]={
			{Math::Vector3d(1,0,0),Math::Vector3d(0,1,0),Math::Quaternion(0,0,0.7071067690849304f,0.7071067690849304f)},
			{Math::Vector3d(0,1,0),Math::Vector3d(0,0,-1),Math::Quaternion(-0.7071067690849304f,0,0,0.7071067690849304f)},
			{Math::Vector3d(0,0,1),Math::Vector3d(0,0,-1),Math::Quaternion(0,1,0,-4.371138828673793e-8f)},
			{Math::Vector3d(0,1,0),Math::Vector3d(0,0,0),Math::Quaternion()},
		};
		for (const auto &row:golden) {
			ChainDefinition def; ChainGroup group; group.count=2; def.groups.push_back(group); def.nodes.resize(2);
			Common::Array<ChainPoint> points; points.resize(2); points[1].position=row.target;
			Common::Array<ChainFrame> frames; frames.resize(2);
			for (uint n=0;n<2;++n) { frames[n].restDirection=row.rest; frames[n].currentLength=99; frames[n].frame.setPosition(Math::Vector3d(10+n,20,30)); }
			Math::Matrix4 reference; TS_ASSERT(finalizeChainFrames(def,0,reference,false,points,frames));
			for (uint c=0;c<4;++c) { TS_ASSERT_EQUALS(frames[0].rotation.getData()[c],row.q.getData()[c]); TS_ASSERT_EQUALS(frames[1].rotation.getData()[c],c==3 ? 1 : 0); }
			TS_ASSERT_EQUALS(frames[0].currentLength,99); TS_ASSERT_EQUALS(frames[1].currentLength,row.target.length());
			for (uint n=0;n<2;++n) TS_ASSERT_EQUALS(frames[n].frame.getPosition(),Math::Vector3d(10+n,20,30));
			for (uint r=0;r<4;++r) for (uint c=0;c<3;++c) TS_ASSERT_EQUALS(frames[0].frame(r,c),frames[1].frame(r,c));
			if (row.target.length()>0) {
				Math::Vector3d direction=row.rest; frames[0].frame.transform(&direction,false); direction*=row.target.length();
				TS_ASSERT_DELTA((direction-row.target).length(),0,0.000001f);
			}
		}
	}
	void testFrameTransportTailModeReferenceNormalizationAndFailurePreservation() {
		using namespace Reevengi::HD;
		ChainDefinition def; ChainGroup outside,group; outside.count=1; group.first=1; group.count=3; def.groups.push_back(outside); def.groups.push_back(group); def.nodes.resize(4);
		Common::Array<ChainPoint> points; points.resize(4); points[2].position=Math::Vector3d(1,0,0); points[3].position=Math::Vector3d(1,0,1);
		Common::Array<ChainFrame> initial; initial.resize(4);
		for (uint n=0;n<4;++n) { initial[n].restDirection=Math::Vector3d(0,1,0); initial[n].currentLength=17; initial[n].rotation=Math::Quaternion(0.1f,0.2f,0.3f,0.4f); initial[n].frame.setPosition(Math::Vector3d(10+n,20,30)); }
		def.nodes[3].flags[2]=1; Math::Matrix4 reference; reference(0,0)=reference(1,1)=reference(2,2)=2;
		Common::Array<ChainFrame> frames=initial; TS_ASSERT(finalizeChainFrames(def,1,reference,true,points,frames));
		TS_ASSERT_EQUALS(frames[0].rotation,initial[0].rotation); TS_ASSERT_EQUALS(frames[0].currentLength,17);
		TS_ASSERT_EQUALS(frames[3].rotation,initial[3].rotation); TS_ASSERT_EQUALS(frames[3].frame,initial[3].frame);
		TS_ASSERT_EQUALS(frames[2].currentLength,1); TS_ASSERT_EQUALS(frames[3].currentLength,1);
		// The second rotation is relative to the transported first frame.
		for (uint n=1;n<3;++n) {
			Math::Vector3d direction(0,1,0); frames[n].frame.transform(&direction,false);
			TS_ASSERT_DELTA((direction-(points[n+1].position-points[n].position)*2).length(),0,0.000002f);
			TS_ASSERT_EQUALS(frames[n].frame.getPosition(),initial[n].frame.getPosition());
		}
		const Common::Array<ChainFrame> kept=frames;
		def.attributes=0x1000; TS_ASSERT(!finalizeChainFrames(def,1,reference,true,points,frames)); def.attributes=0;
		Math::Matrix4 zero; for (uint r=0;r<3;++r) for (uint c=0;c<3;++c) zero(r,c)=0;
		TS_ASSERT(!finalizeChainFrames(def,1,zero,true,points,frames));
		points[2].position.x()=2000000; TS_ASSERT(!finalizeChainFrames(def,1,reference,true,points,frames));
		TS_ASSERT(!finalizeChainFrames(def,2,reference,true,points,frames));
		for (uint n=0;n<frames.size();++n) { TS_ASSERT_EQUALS(frames[n].rotation,kept[n].rotation); TS_ASSERT_EQUALS(frames[n].frame,kept[n].frame); TS_ASSERT_EQUALS(frames[n].currentLength,kept[n].currentLength); }
	}
	void testSelfContactsMatchOriginalScaleWeightsAndPinnedShares() {
		using namespace Reevengi::HD;
		struct Golden { float scale; byte pinA,pinB; float x[3]; uint flags[3]; };
		const Golden golden[]={
			{0.5f,0,0,{-0.375f,100.0f,1.125f},{5,4,5}},
			{0.5f,1,0,{0.0f,100.0f,1.125f},{5,4,5}},
			{0.5f,0,1,{-0.375f,100.0f,1.0f},{5,4,5}},
			{0.5f,1,1,{0.0f,100.0f,1.0f},{5,4,5}},
			{1.0f,0,0,{-1.5f,100.0f,1.5f},{5,4,5}},
			{1.0f,1,0,{0.0f,100.0f,1.5f},{5,4,5}},
			{1.0f,0,1,{-1.5f,100.0f,1.0f},{5,4,5}},
			{1.0f,1,1,{0.0f,100.0f,1.0f},{5,4,5}},
			{2.0f,0,0,{-3.75f,100.0f,2.25f},{5,4,5}},
			{2.0f,1,0,{0.0f,100.0f,2.25f},{5,4,5}},
			{2.0f,0,1,{-3.75f,100.0f,1.0f},{5,4,5}},
			{2.0f,1,1,{0.0f,100.0f,1.0f},{5,4,5}},
		};
		for (const auto &row:golden) {
			ChainDefinition def; ChainGroup group; group.count=3; def.groups.push_back(group); Common::Array<ChainPoint> points;
			const float x[]={0,100,1},previous[]={-0.1f,99,0.9f};
			for (uint n=0;n<3;++n) {
				ChainNode node; node.radius=n==2 ? 1 : 2; node.parameters[0]=n==2 ? 3 : 1; node.flags[1]=n==0 ? row.pinA : n==2 ? row.pinB : 0; node.flags[5]=1; def.nodes.push_back(node);
				ChainPoint point; point.position=Math::Vector3d(x[n],0,0); point.previous=Math::Vector3d(previous[n],0,0); point.contactFlags=4; points.push_back(point);
			}
			TS_ASSERT(resolveChainSelfContacts(def,0,row.scale,points));
			for (uint n=0;n<3;++n) { TS_ASSERT_DELTA(points[n].position.x(),row.x[n],0.000001f); TS_ASSERT_EQUALS(points[n].contactFlags,row.flags[n]); TS_ASSERT_EQUALS(points[n].previous.x(),previous[n]); TS_ASSERT_EQUALS(points[n].position.y(),0); TS_ASSERT_EQUALS(points[n].position.z(),0); }
		}
	}
	void testSelfContactSnapshotOrderNeighborExclusionAndFailurePreservation() {
		using namespace Reevengi::HD; ChainDefinition def; ChainGroup group; group.count=4; def.groups.push_back(group); Common::Array<ChainPoint> initial;
		const float x[]={0,100,1,2};
		for (uint n=0;n<4;++n) {
			ChainNode node; node.radius=n<2 ? 2 : 1; node.parameters[0]=n<2 ? 1 : 3; node.flags[5]=1; def.nodes.push_back(node);
			ChainPoint point; point.position=Math::Vector3d(x[n],0,0); point.previous=Math::Vector3d(x[n]-0.1f,0,0); point.contactFlags=4; initial.push_back(point);
		}
		Common::Array<ChainPoint> points=initial; TS_ASSERT(resolveChainSelfContacts(def,0,1,points));
		// Original 0x934a10/0x9357a0 keeps A's initial query center while
		// correcting A against both later links. Re-querying would differ.
		const float expected[]={-2.25f,100,1.5f,2.25f};
		for (uint n=0;n<4;++n) { TS_ASSERT_EQUALS(points[n].position.x(),expected[n]); TS_ASSERT_EQUALS(points[n].previous.x(),initial[n].previous.x()); }
		def.nodes.resize(3); def.groups[0].count=3; points=initial; points.resize(3); def.nodes[0].parameters[0]=def.nodes[2].parameters[0]=0;
		TS_ASSERT(resolveChainSelfContacts(def,0,1,points)); TS_ASSERT_EQUALS(points[0].position.x(),-1); TS_ASSERT_EQUALS(points[2].position.x(),2);
		def.nodes.remove_at(1); def.groups[0].count=2; points=initial; points.remove_at(1); points.resize(2);
		TS_ASSERT(resolveChainSelfContacts(def,0,1,points)); TS_ASSERT_EQUALS(points[0].position.x(),0); TS_ASSERT_EQUALS(points[1].position.x(),1); TS_ASSERT_EQUALS(points[0].contactFlags,4U); TS_ASSERT_EQUALS(points[1].contactFlags,4U);
		def.nodes[1].flags[5]=2; const auto before=points;
		TS_ASSERT(!resolveChainSelfContacts(def,0,1,points)); TS_ASSERT_EQUALS(points[0].position.x(),before[0].position.x()); TS_ASSERT_EQUALS(points[1].contactFlags,before[1].contactFlags);
	}
	void testContactHistoryResponseMatchesOriginalFunction() {
		using namespace Reevengi::HD;
		struct Golden { float input[13], output[6]; };
		const Golden golden[]={
			{{0.0f,0.0f,1.0f,0.0f,0.0f,0.0f,0.0f,1.0f,-1.0f,0.0f,2.0f,0.0f,0.0f},{2.0f,0.0f,0.0f,1.0f,-1.0f,0.0f}},
			{{0.1f,0.0f,1.0f,0.0f,0.0f,0.0f,0.0f,1.0f,-1.0f,0.0f,2.0f,0.0f,0.0f},{2.0f,0.0f,0.0f,1.899999976f,-1.0f,0.0f}},
			{{0.1f,0.2f,1.0f,0.0f,0.0f,0.0f,0.0f,1.0f,-1.0f,0.0f,2.0f,0.0f,0.0f},{2.0f,0.0f,0.0f,1.899999976f,-0.8190025091f,0.0f}},
			{{0.1f,0.2f,0.5f,0.0f,0.0f,0.0f,0.0f,1.0f,-1.0f,0.0f,2.0f,0.0f,0.0f},{2.0f,0.0f,0.0f,1.950000048f,-0.8097501397f,0.0f}},
			{{0.1f,0.2f,1.0f,1.0f,0.0f,0.0f,0.0f,1.0f,-1.0f,0.0f,2.0f,0.0f,0.0f},{0.0f,0.0f,0.0f,1.0f,-1.0f,0.0f}},
			{{0.0f,0.5f,1.0f,0.0f,0.0f,0.0f,0.0f,1.0f,-1.0f,0.0f,2.0f,0.0f,0.0f},{2.0f,0.0f,0.0f,1.0f,-0.7928932309f,0.0f}},
		};
		for (const auto &row:golden) {
			ChainDefinition def; def.reflectionScale=row.input[2]; ChainGroup group; group.count=1; group.parameters[5]=row.input[1]; group.parameters[6]=row.input[0]; def.groups.push_back(group);
			ChainNode node; node.flags[1]=uint(row.input[3]); def.nodes.push_back(node); ChainPoint point;
			point.position=Math::Vector3d(row.input[4],row.input[5],row.input[6]); point.previous=Math::Vector3d(row.input[7],row.input[8],row.input[9]);
			TS_ASSERT(applyChainContact(def,0,0,Math::Vector3d(row.input[10],row.input[11],row.input[12]),point));
			for (uint c=0;c<3;++c) { TS_ASSERT_DELTA(point.position.getData()[c],row.output[c],0.000001f); TS_ASSERT_DELTA(point.previous.getData()[c],row.output[c+3],0.000001f); }
		}
	}
	void testBodyPassRetainsOriginalOverlappingQueryOrderPinningAndFlags() {
		using namespace Reevengi::HD;
		ChainDefinition def; ChainGroup group; group.count=1; def.groups.push_back(group); ChainNode node; node.radius=1; node.flags[5]=1; def.nodes.push_back(node);
		Common::Array<ChainCapsule> capsules;
		for (uint i=0;i<2;++i) { ChainCapsule capsule; capsule.start=capsule.end=Math::Vector3d(i*0.5f,0,0); capsule.radius=2; capsules.push_back(capsule); def.collisions.push_back(ChainCollision()); }
		for (uint pin=0;pin<2;++pin) {
			def.nodes[0].flags[1]=pin; Common::Array<ChainPoint> points; ChainPoint point; point.position=point.previous=Math::Vector3d(1,0,0); point.contactFlags=4; points.push_back(point);
			TS_ASSERT(resolveChainBodyContacts(def,0,capsules,points));
			// Original 0x933c10 uses the initial node center for both queries.
			// Re-querying after each push would incorrectly stop at x=3.5.
			TS_ASSERT_EQUALS(points[0].position.x(),pin ? 1 : 5.5f); TS_ASSERT_EQUALS(points[0].previous.x(),1); TS_ASSERT_EQUALS(points[0].contactFlags,6U);
		}
		def.nodes[0].flags[1]=0;
		for (uint mode=0;mode<3;++mode) {
			Common::Array<ChainPoint> points; ChainPoint point; point.position=point.previous=Math::Vector3d(1,0,0); point.contactFlags=4; points.push_back(point);
			Common::Array<ChainCapsule> invalid=capsules;
			if (mode==0) def.nodes[0].flags[5]=2;
			if (mode==1) { def.nodes[0].flags[5]=1; invalid[1].radius=-1; }
			if (mode==2) def.groups[0].parameters[6]=NAN;
			TS_ASSERT(!resolveChainBodyContacts(def,0,invalid,points)); TS_ASSERT_EQUALS(points[0].position.x(),1); TS_ASSERT_EQUALS(points[0].previous.x(),1); TS_ASSERT_EQUALS(points[0].contactFlags,4U);
		}
	}
	void testCapsuleContactMatchesOriginalNarrowPhaseIncludingDegeneracy() {
		using namespace Reevengi::HD;
		struct Golden { float input[11], output[8]; };
		const Golden golden[]={
			{{0.0f,0.0f,0.0f,0.0f,10.0f,0.0f,2.0f,3.0f,5.0f,0.0f,1.0f},{1.0f,2.0f,5.0f,0.0f,-1.0f,-0.0f,-0.0f,0.0f}},
			{{0.0f,0.0f,0.0f,0.0f,10.0f,0.0f,2.0f,4.0f,5.0f,0.0f,1.0f},{0.0f,3.0f,5.0f,0.0f,-1.0f,-0.0f,-0.0f,1.0f}},
			{{0.0f,0.0f,0.0f,0.0f,10.0f,0.0f,2.0f,2.0f,12.0f,0.0f,1.0f},{1.0f,1.292893171f,11.29289341f,0.0f,-0.7071067691f,-0.7071067691f,-0.0f,-0.1715729237f}},
			{{0.0f,0.0f,0.0f,0.0f,10.0f,0.0f,2.0f,0.0f,5.0f,0.0f,1.0f},{1.0f,0.0f,5.0f,0.0f,-0.0f,-0.0f,-0.0f,-3.0f}},
			{{0.0f,0.0f,0.0f,0.0f,10.0f,0.0f,2.0f,0.0001f,5.0f,0.0002f,1.0f},{1.0f,-0.4471136332f,5.0f,-0.8942272663f,-0.4472136199f,0.0f,-0.8944272399f,-2.999776363f}},
			{{0.0f,0.0f,0.0f,0.0f,0.0f,0.0f,2.0f,0.0f,0.0f,0.0f,1.0f},{1.0f,-1.0f,0.0f,0.0f,-1.0f,-0.0f,-0.0f,-3.0f}},
			{{0.0f,0.0f,0.0f,0.0f,0.0f,0.0f,2.0f,0.02f,0.0f,0.0f,1.0f},{1.0f,-0.9800000191f,0.0f,0.0f,-1.0f,-0.0f,-0.0f,-3.0f}},
			{{1.0f,-2.0f,3.0f,4.0f,5.0f,-6.0f,1.0f,2.0f,0.0f,-1.0f,0.5f},{1.0f,2.080871582f,0.3760531545f,-0.6805570126f,0.1617432833f,0.7521063089f,0.6388859749f,-0.610411942f}},
		};
		for (const auto &row:golden) {
			ChainCapsule capsule; capsule.start=Math::Vector3d(row.input[0],row.input[1],row.input[2]); capsule.end=Math::Vector3d(row.input[3],row.input[4],row.input[5]); capsule.radius=row.input[6];
			ChainContact contact; TS_ASSERT(chainCapsuleContact(capsule,Math::Vector3d(row.input[7],row.input[8],row.input[9]),row.input[10],contact));
			TS_ASSERT_EQUALS(contact.hit,row.output[0]!=0); TS_ASSERT_DELTA(contact.separation,row.output[7],0.000001f);
			for (uint c=0;c<3;++c) { TS_ASSERT_DELTA(contact.point.getData()[c],row.output[c+1],0.000001f); TS_ASSERT_DELTA(contact.normal.getData()[c],row.output[c+4],0.000001f); }
		}
		ChainContact retained; retained.point=Math::Vector3d(7,8,9); retained.hit=true; ChainCapsule invalid; invalid.radius=-1;
		TS_ASSERT(!chainCapsuleContact(invalid,Math::Vector3d(),1,retained)); TS_ASSERT_EQUALS(retained.point.x(),7); TS_ASSERT(retained.hit);
		invalid.radius=1; TS_ASSERT(!chainCapsuleContact(invalid,Math::Vector3d(NAN,0,0),1,retained)); TS_ASSERT_EQUALS(retained.point.z(),9);
	}
	void testBodyCapsulesScaleOffsetsBeforeDistinctBoneTransforms() {
		using namespace Reevengi::HD;
		ChainDefinition def; ChainCollision collision; collision.type=1; collision.offsetA=Math::Vector3d(1,2,3); collision.offsetB=Math::Vector3d(-3,4,5); collision.radius=7; def.collisions.push_back(collision);
		ChainBinding binding; binding.collisionA.push_back(0); binding.collisionB.push_back(1);
		Common::Array<Math::Matrix4> bones; Math::Matrix4 a,b; a.setToIdentity(); b.setToIdentity();
		a(0,0)=a(2,2)=0; a(0,2)=1; a(2,0)=-1; a.setPosition(Math::Vector3d(10,20,30));
		b(0,0)=b(1,1)=0; b(0,1)=-1; b(1,0)=1; b.setPosition(Math::Vector3d(-10,5,15)); bones.push_back(a); bones.push_back(b);
		Common::Array<ChainCapsule> capsules; TS_ASSERT(buildChainCapsules(def,binding,bones,2,capsules)); TS_ASSERT_EQUALS(capsules.size(),1U);
		if (capsules.empty()) return;
		TS_ASSERT_EQUALS(capsules[0].start.x(),16); TS_ASSERT_EQUALS(capsules[0].start.y(),24); TS_ASSERT_EQUALS(capsules[0].start.z(),28);
		TS_ASSERT_EQUALS(capsules[0].end.x(),-18); TS_ASSERT_EQUALS(capsules[0].end.y(),-1); TS_ASSERT_EQUALS(capsules[0].end.z(),25); TS_ASSERT_EQUALS(capsules[0].radius,14);
		def.collisions[0].type=0; TS_ASSERT(buildChainCapsules(def,binding,bones,2,capsules)); TS_ASSERT_EQUALS((capsules[0].end-capsules[0].start).length(),0);
		binding.collisionA[0]=2; TS_ASSERT(!buildChainCapsules(def,binding,bones,2,capsules)); TS_ASSERT_EQUALS(capsules.size(),1U); TS_ASSERT_EQUALS(capsules[0].radius,14);
		binding.collisionA[0]=0; bones[0](0,0)=NAN; TS_ASSERT(!buildChainCapsules(def,binding,bones,2,capsules)); TS_ASSERT_EQUALS(capsules[0].start.x(),16);
	}
	void testChainForcesMatchOriginalGravityDampingWindCapAndAnchorTransfer() {
		using namespace Reevengi::HD;
		struct Golden { uint32 owner,flags; float control[11], point[18]; };
		// Original 0x927b00, with only the model-lookup callback stubbed.
		const Golden golden[]={
			{0x0,0x0,{0.01666666667f,0.01666666667f,0.01666666667f,1.0f,0.1f,0.01f,1.0f,1.0f,1.0f,1.0f,100.0f},{0.267716676f,6.572077751f,-0.0001388889068f,0.0f,7.0f,0.0f,0.0f,7.0f,0.0f,0.000416666735f,-6.249722481f,-0.0001388889068f,0.0f,-6.0f,0.0f,0.0f,-6.0f,0.0f}},
			{0x0,0x2000,{0.01666666667f,0.01666666667f,0.01666666667f,1.0f,0.1f,0.01f,1.0f,1.0f,1.0f,1.0f,100.0f},{0.267716676f,6.572077751f,-0.0001388889068f,0.0f,7.0f,0.0f,0.0f,7.0f,0.0f,0.000416666735f,-6.249722481f,-0.0001388889068f,0.0f,-6.0f,0.0f,0.0f,-6.0f,0.0f}},
			{0x0,0x241f,{0.01666666667f,0.01666666667f,0.01666666667f,1.0f,0.1f,0.01f,1.0f,1.0f,1.0f,1.0f,100.0f},{0.267716676f,6.572077751f,-0.0001388889068f,0.0f,7.0f,0.0f,0.0f,7.0f,0.0f,0.000416666735f,-6.249722481f,-0.0001388889068f,0.0f,-6.0f,0.0f,0.0f,-6.0f,0.0f}},
			{0x200,0x0,{0.01666666667f,0.01666666667f,0.01666666667f,1.0f,0.1f,0.01f,1.0f,1.0f,1.0f,1.0f,100.0f},{0.2694067359f,6.583871841f,-0.0001388889068f,0.0f,7.0f,0.0f,0.0f,7.0f,0.0f,0.000416666735f,-6.236801624f,-0.0001388889068f,0.0f,-6.0f,0.0f,0.0f,-6.0f,0.0f}},
			{0x200,0x2000,{0.01666666667f,0.01666666667f,0.01666666667f,1.0f,0.1f,0.01f,1.0f,1.0f,1.0f,1.0f,100.0f},{0.2694067359f,6.583871841f,-0.0001388889068f,0.0f,7.0f,0.0f,0.0f,7.0f,0.0f,0.000416666735f,-6.236801624f,-0.0001388889068f,0.0f,-6.0f,0.0f,0.0f,-6.0f,0.0f}},
			{0x200,0x241f,{0.01666666667f,0.01666666667f,0.01666666667f,1.0f,0.1f,0.01f,1.0f,1.0f,1.0f,1.0f,100.0f},{0.2694067359f,6.583871841f,-0.0001388889068f,0.0f,7.0f,0.0f,0.0f,7.0f,0.0f,0.000416666735f,-6.236801624f,-0.0001388889068f,0.0f,-6.0f,0.0f,0.0f,-6.0f,0.0f}},
			{0x0,0x241f,{0.01666666667f,0.01666666667f,0.01666666667f,1.0f,0.1f,0.01f,1.0f,1.0f,1.0f,1.0f,1.0f},{0.008839615621f,6.985870838f,-4.585910119e-06f,0.0f,7.0f,0.0f,0.0f,7.0f,0.0f,2.780863542e-05f,-6.016666412f,-9.269544535e-06f,0.0f,-6.0f,0.0f,0.0f,-6.0f,0.0f}},
			{0x0,0x241f,{0.01666666667f,0.01666666667f,0.01666666667f,1.0f,0.1f,0.01f,1.0f,0.5f,1.0f,1.0f,100.0f},{0.7677166462f,7.072077751f,-0.0001388889068f,0.5f,7.5f,0.0f,0.0f,7.0f,0.0f,0.5004166961f,-5.749722481f,-0.0001388889068f,0.5f,-5.5f,0.0f,0.0f,-6.0f,0.0f}},
			{0x0,0x241f,{0.03333333333f,0.01666666667f,0.01666666667f,1.0f,0.1f,0.01f,1.0f,1.0f,1.0f,1.0f,100.0f},{0.5362666845f,5.644711494f,-0.0005555556272f,0.0f,7.0f,0.0f,0.0f,7.0f,0.0f,0.00166666694f,-6.998888969f,-0.0005555556272f,0.0f,-6.0f,0.0f,0.0f,-6.0f,0.0f}},
			{0x200,0x241f,{0.01666666667f,0.01666666667f,0.01666666667f,1.0f,1.0f,0.01f,1.0f,1.0f,1.0f,1.0f,100.0f},{0.1004166752f,6.766944408f,-0.0001388889068f,0.0f,7.0f,0.0f,0.0f,7.0f,0.0f,0.000416666735f,-6.166388988f,-0.0001388889068f,0.0f,-6.0f,0.0f,0.0f,-6.0f,0.0f}},
		};
		for (const auto &row:golden) {
			ChainDefinition def; def.attributes=row.owner; ChainGroup group; group.count=3; group.attributes=row.flags;
			ChainForceInput input; input.delta=row.control[0]; input.previousDelta=row.control[1]; def.step=row.control[2];
			def.gravityScale=row.control[3]; def.damping=row.control[4]; group.parameters[0]=row.control[5]; def.translationForce=row.control[6]; group.parameters[1]=row.control[7];
			def.windScale=row.control[8]; group.parameters[3]=row.control[9]; group.parameters[4]=row.control[10];
			group.gravity=Math::Vector3d(0,-900,0); input.wind=Math::Vector3d(3,2,-1); def.groups.push_back(group);
			Common::Array<ChainPoint> points;
			for (uint n=0;n<3;++n) {
				ChainNode node; node.flags[1]=n==0; def.nodes.push_back(node); ChainPoint point;
				point.position=Math::Vector3d(0,20-13*int(n),0);
				point.previous=n==0 ? Math::Vector3d(-1,19,0) : n==1 ? Math::Vector3d(-0.3f,7.2f,0) : point.position;
				points.push_back(point);
			}
			TS_ASSERT(advanceChainForces(def,0,input,points));
			TS_ASSERT_EQUALS(points[0].position.y(),20); TS_ASSERT_EQUALS(points[0].previous.x(),0); TS_ASSERT_EQUALS(points[0].previous.y(),20);
			for (uint n=1;n<3;++n) for (uint c=0;c<3;++c) {
				TS_ASSERT_DELTA(points[n].position.getData()[c],row.point[(n-1)*9+c],0.000001f);
				TS_ASSERT_DELTA(points[n].previous.getData()[c],row.point[(n-1)*9+c+3],0.000001f);
				TS_ASSERT_DELTA(points[n].beforeForces.getData()[c],row.point[(n-1)*9+c+6],0.000001f);
			}
		}
	}
	void testPausedUnsupportedAndInvalidForcesPreservePointHistory() {
		using namespace Reevengi::HD;
		for (uint mode=0;mode<7;++mode) {
			ChainDefinition def; def.step=1.0f/60; ChainGroup group; group.count=1; group.gravity=Math::Vector3d(0,-900,0); def.groups.push_back(group); def.nodes.push_back(ChainNode());
			Common::Array<ChainPoint> points; ChainPoint point; point.position=Math::Vector3d(1,2,3); point.previous=Math::Vector3d(4,5,6); point.beforeForces=Math::Vector3d(7,8,9); points.push_back(point);
			ChainForceInput input; input.delta=input.previousDelta=def.step;
			if (mode==0) input.delta=0;
			if (mode==1) input.previousDelta=0;
			if (mode==2) def.attributes=4;
			if (mode==3) def.attributes=0x40;
			if (mode==4) def.groups[0].attributes=0x200;
			if (mode==5) input.wind.x()=NAN;
			if (mode==6) def.gravityScale=INFINITY;
			TS_ASSERT(!advanceChainForces(def,0,input,points));
			TS_ASSERT_EQUALS(points[0].position.x(),1); TS_ASSERT_EQUALS(points[0].position.y(),2); TS_ASSERT_EQUALS(points[0].position.z(),3);
			TS_ASSERT_EQUALS(points[0].previous.x(),4); TS_ASSERT_EQUALS(points[0].previous.y(),5); TS_ASSERT_EQUALS(points[0].previous.z(),6);
			TS_ASSERT_EQUALS(points[0].beforeForces.x(),7); TS_ASSERT_EQUALS(points[0].beforeForces.y(),8); TS_ASSERT_EQUALS(points[0].beforeForces.z(),9);
		}
	}
	void testStretchConstraintMatchesOriginalFunctionAcrossPinsAndFlags() {
		using namespace Reevengi::HD;
		struct Golden { uint32 flags; byte pinA,pinB; float point[12]; };
		// Original 0x934a80 executed with synthetic points. Includes its
		// rational correction and changes to previous-position history.
		const Golden golden[]={
			{0x0,0,0,{1.590909004f,1.193181753f,-0.7954545021f,-0.1000000015f,0.0f,0.0f,3.469696999f,2.602272749f,-1.734848499f,4.0f,2.900000095f,-2.0f}},
			{0x0,1,0,{0.0f,0.0f,0.0f,-0.1000000015f,0.0f,0.0f,1.878787994f,1.409090996f,-0.9393939972f,4.0f,2.900000095f,-2.0f}},
			{0x0,0,1,{2.121212006f,1.590909004f,-1.060606003f,-0.1000000015f,0.0f,0.0f,4.0f,3.0f,-2.0f,4.0f,2.900000095f,-2.0f}},
			{0x0,1,1,{0.0f,0.0f,0.0f,-0.1000000015f,0.0f,0.0f,4.0f,3.0f,-2.0f,4.0f,2.900000095f,-2.0f}},
			{0x400,0,0,{0.0f,0.0f,0.0f,-1.690909028f,-1.193181753f,0.7954545021f,1.878787994f,1.409090996f,-0.9393939972f,2.409090996f,1.706818342f,-1.204545498f}},
			{0x400,1,0,{0.0f,0.0f,0.0f,-0.1000000015f,0.0f,0.0f,1.878787994f,1.409090996f,-0.9393939972f,4.0f,2.900000095f,-2.0f}},
			{0x400,0,1,{2.121212006f,1.590909004f,-1.060606003f,-0.1000000015f,0.0f,0.0f,4.0f,3.0f,-2.0f,4.0f,2.900000095f,-2.0f}},
			{0x400,1,1,{0.0f,0.0f,0.0f,-0.1000000015f,0.0f,0.0f,4.0f,3.0f,-2.0f,4.0f,2.900000095f,-2.0f}},
			{0x1000,0,0,{0.0f,0.0f,0.0f,-0.1000000015f,0.0f,0.0f,1.878787994f,1.409090996f,-0.9393939972f,4.0f,2.900000095f,-2.0f}},
			{0x1000,1,0,{0.0f,0.0f,0.0f,-0.1000000015f,0.0f,0.0f,1.878787994f,1.409090996f,-0.9393939972f,4.0f,2.900000095f,-2.0f}},
			{0x1000,0,1,{2.121212006f,1.590909004f,-1.060606003f,-0.1000000015f,0.0f,0.0f,4.0f,3.0f,-2.0f,4.0f,2.900000095f,-2.0f}},
			{0x1000,1,1,{0.0f,0.0f,0.0f,-0.1000000015f,0.0f,0.0f,4.0f,3.0f,-2.0f,4.0f,2.900000095f,-2.0f}},
			{0x20000,0,0,{1.590909004f,1.193181753f,-0.7954545021f,-0.1000000015f,0.0f,0.0f,3.469696999f,2.602272749f,-1.734848499f,4.0f,2.900000095f,-2.0f}},
			{0x20000,1,0,{0.0f,0.0f,0.0f,-0.1000000015f,0.0f,0.0f,1.878787994f,1.409090996f,-0.9393939972f,4.0f,2.900000095f,-2.0f}},
			{0x20000,0,1,{2.121212006f,1.590909004f,-1.060606003f,-0.1000000015f,0.0f,0.0f,4.0f,3.0f,-2.0f,4.0f,2.900000095f,-2.0f}},
			{0x20000,1,1,{0.0f,0.0f,0.0f,-0.1000000015f,0.0f,0.0f,4.0f,3.0f,-2.0f,4.0f,2.900000095f,-2.0f}},
			{0x20400,0,0,{0.0f,0.0f,0.0f,-0.1000000015f,0.0f,0.0f,4.0f,3.0f,-2.0f,4.0f,2.900000095f,-2.0f}},
			{0x20400,1,0,{0.0f,0.0f,0.0f,-0.1000000015f,0.0f,0.0f,1.878787994f,1.409090996f,-0.9393939972f,4.0f,2.900000095f,-2.0f}},
			{0x20400,0,1,{2.121212006f,1.590909004f,-1.060606003f,-0.1000000015f,0.0f,0.0f,4.0f,3.0f,-2.0f,4.0f,2.900000095f,-2.0f}},
			{0x20400,1,1,{0.0f,0.0f,0.0f,-0.1000000015f,0.0f,0.0f,4.0f,3.0f,-2.0f,4.0f,2.900000095f,-2.0f}},
			{0x40000,0,0,{1.590909004f,1.193181753f,-0.7954545021f,-0.1000000015f,0.0f,0.0f,3.469696999f,2.602272749f,-1.734848499f,4.0f,2.900000095f,-2.0f}},
			{0x40000,1,0,{0.0f,0.0f,0.0f,-0.1000000015f,0.0f,0.0f,1.878787994f,1.409090996f,-0.9393939972f,4.0f,2.900000095f,-2.0f}},
			{0x40000,0,1,{2.121212006f,1.590909004f,-1.060606003f,-0.1000000015f,0.0f,0.0f,4.0f,3.0f,-2.0f,4.0f,2.900000095f,-2.0f}},
			{0x40000,1,1,{0.0f,0.0f,0.0f,-0.1000000015f,0.0f,0.0f,4.0f,3.0f,-2.0f,4.0f,2.900000095f,-2.0f}},
			{0x241f,0,0,{0.0f,0.0f,0.0f,-1.690909028f,-1.193181753f,0.7954545021f,1.878787994f,1.409090996f,-0.9393939972f,2.409090996f,1.706818342f,-1.204545498f}},
			{0x241f,1,0,{0.0f,0.0f,0.0f,-0.1000000015f,0.0f,0.0f,1.878787994f,1.409090996f,-0.9393939972f,4.0f,2.900000095f,-2.0f}},
			{0x241f,0,1,{2.121212006f,1.590909004f,-1.060606003f,-0.1000000015f,0.0f,0.0f,4.0f,3.0f,-2.0f,4.0f,2.900000095f,-2.0f}},
			{0x241f,1,1,{0.0f,0.0f,0.0f,-0.1000000015f,0.0f,0.0f,4.0f,3.0f,-2.0f,4.0f,2.900000095f,-2.0f}},
		};
		for (const auto &row:golden) {
			ChainDefinition definition; ChainGroup group; group.count=2; group.attributes=row.flags; definition.groups.push_back(group);
			ChainNode a,b; a.flags[1]=row.pinA; b.flags[1]=row.pinB; a.parameters[0]=1; b.parameters[0]=3; a.parameters[1]=0.7f; b.parameters[1]=1;
			definition.nodes.push_back(a); definition.nodes.push_back(b);
			Common::Array<ChainPoint> points; ChainPoint first,last;
			first.position=Math::Vector3d(); first.previous=Math::Vector3d(-0.1f,0,0); first.length=2;
			last.position=Math::Vector3d(4,3,-2); last.previous=Math::Vector3d(4,2.9f,-2); points.push_back(first); points.push_back(last);
			TS_ASSERT(solveChainStretch(definition,0,points));
			for (uint n=0;n<2;++n) for (uint c=0;c<3;++c) {
				TS_ASSERT_DELTA(points[n].position.getData()[c],row.point[n*6+c],0.000001f);
				TS_ASSERT_DELTA(points[n].previous.getData()[c],row.point[n*6+c+3],0.000001f);
			}
		}
	}
	void testMultiLinkStretchRetainsOriginalOrderAndVelocityCoupling() {
		using namespace Reevengi::HD;
		const uint32 flags[]={0,0x20000,0x241f};
		const float golden[][12]={
			{4.115439415f,-0.341092587f,0.096817076f,4,2.900000095f,-2,5.854257584f,-0.931634665f,0.418334424f,8.899999619f,-2,1},
			{1.160700321f,0.230970532f,-0.178344369f,4,2.900000095f,-2,7.161764622f,-0.161764741f,-0.102941155f,8.899999619f,-2,1},
			{0.969696999f,0.727272749f,-0.484848499f,0.854257822f,3.968365431f,-2.581665516f,2.708515644f,0.136730671f,-0.163331151f,5.754257202f,-0.931634665f,0.418334424f}
		};
		for (uint mode=0;mode<3;++mode) {
			ChainDefinition definition; ChainGroup group; group.count=3; group.attributes=flags[mode]; definition.groups.push_back(group);
			Common::Array<ChainPoint> points;
			for (uint n=0;n<3;++n) {
				ChainNode node; node.flags[1]=n==0; node.parameters[0]=node.parameters[1]=1; definition.nodes.push_back(node);
				ChainPoint point; point.length=n ? 3 : 2;
				point.position=n==0 ? Math::Vector3d() : n==1 ? Math::Vector3d(4,3,-2) : Math::Vector3d(9,-2,1);
				point.previous=n==0 ? Math::Vector3d() : n==1 ? Math::Vector3d(4,2.9f,-2) : Math::Vector3d(8.9f,-2,1); points.push_back(point);
			}
			TS_ASSERT(solveChainStretch(definition,0,points)); TS_ASSERT_EQUALS(points[0].position.length(),0);
			for (uint n=1;n<3;++n) for (uint c=0;c<3;++c) {
				TS_ASSERT_DELTA(points[n].position.getData()[c],golden[mode][(n-1)*6+c],0.000001f);
				TS_ASSERT_DELTA(points[n].previous.getData()[c],golden[mode][(n-1)*6+c+3],0.000001f);
			}
		}
	}
	void testInvalidStretchPreservesTheCompletePointHistory() {
		using namespace Reevengi::HD;
		for (uint mode=0;mode<6;++mode) {
			ChainDefinition definition; ChainGroup group; group.count=2; definition.groups.push_back(group);
			ChainNode node; node.parameters[0]=node.parameters[1]=1; definition.nodes.push_back(node); definition.nodes.push_back(node);
			Common::Array<ChainPoint> points; ChainPoint a,b; a.length=2; a.previous=Math::Vector3d(7,8,9); b.position=Math::Vector3d(4,0,0); b.previous=Math::Vector3d(3,2,1); points.push_back(a); points.push_back(b);
			if (mode==0) definition.groups[0].first=1;
			if (mode==1) definition.nodes.pop_back();
			if (mode==2) points[1].position.x()=NAN;
			if (mode==3) definition.nodes[1].parameters[0]=INFINITY;
			if (mode==4) { points[1].position=Math::Vector3d(); points[0].length=0; }
			if (mode==5) definition.nodes[0].parameters[1]=999999;
			const auto before=points;
			TS_ASSERT(!solveChainStretch(definition,0,points)); TS_ASSERT_EQUALS(points.size(),before.size());
			for (uint n=0;n<points.size();++n) {
				for (uint c=0;c<3;++c) {
					TS_ASSERT(points[n].position.getData()[c]==before[n].position.getData()[c] || (mode==2 && n==1 && c==0 && std::isnan(points[n].position.x())));
					TS_ASSERT_EQUALS(points[n].previous.getData()[c],before[n].previous.getData()[c]);
				}
			}
		}
	}
	void testChainFileRetainsGroupsFramesFlagsAndPhysicsParameters() {
		using namespace Reevengi::HD; ChainDefinition chain; Common::String error;
		TS_ASSERT(decodeChain(chainFixture(),chain,error)); TS_ASSERT(error.empty());
		TS_ASSERT_EQUALS(chain.attributes,17U); TS_ASSERT_EQUALS(chain.step,0.02f); TS_ASSERT_EQUALS(chain.gravityScale,2);
		TS_ASSERT_EQUALS(chain.damping,0.25f); TS_ASSERT_EQUALS(chain.translationForce,3); TS_ASSERT_EQUALS(chain.springScale,4); TS_ASSERT_EQUALS(chain.windScale,5);
		for (uint i=0;i<6;++i) TS_ASSERT_EQUALS(chain.iterations[i],i+1);
		TS_ASSERT_EQUALS(chain.groups.size(),2U); TS_ASSERT_EQUALS(chain.nodes.size(),3U);
		if (chain.groups.size()!=2 || chain.nodes.size()!=3) return;
		TS_ASSERT_EQUALS(chain.groups[0].first,0U); TS_ASSERT_EQUALS(chain.groups[0].count,2U);
		TS_ASSERT_EQUALS(chain.groups[1].first,2U); TS_ASSERT_EQUALS(chain.groups[1].count,1U);
		TS_ASSERT_EQUALS(chain.groups[1].collisionFilter,102U); TS_ASSERT_EQUALS(chain.groups[0].gravity.y(),-100);
		TS_ASSERT_EQUALS(chain.groups[1].parameters[6],0.875f);
		for (uint n=0;n<3;++n) {
			TS_ASSERT_EQUALS(chain.nodes[n].animationId,200+n); TS_ASSERT_EQUALS(chain.nodes[n].radius,n+2);
			TS_ASSERT_EQUALS(chain.nodes[n].frame(0,3),n+5); TS_ASSERT_EQUALS(chain.nodes[n].frame(3,0),0);
			TS_ASSERT_EQUALS(chain.nodes[n].angleLimit,0.5f+n*0.25f); TS_ASSERT_EQUALS(chain.nodes[n].parameters[0],0.75f); TS_ASSERT_EQUALS(chain.nodes[n].parameters[1],2);
			for (uint i=0;i<7;++i) TS_ASSERT_EQUALS(chain.nodes[n].flags[i],i);
		}
	}
	void testChainRejectsMalformedCountsFramesAndNumbersWithoutPublishingPartialData() {
		using namespace Reevengi::HD;
		for (uint mode=0;mode<12;++mode) {
			Common::Array<byte> data=chainFixture();
			if (mode==0) data.resize(59);
			if (mode==1) WRITE_LE_UINT32(data.data()+4,21);
			if (mode==2) WRITE_LE_UINT32(data.data()+16,257);
			if (mode==3) WRITE_LE_UINT32(data.data()+20,4097);
			if (mode==4) WRITE_LE_UINT32(data.data()+60,1);
			if (mode==5) WRITE_LE_FLOAT32(data.data()+28,0);
			if (mode==6) WRITE_LE_FLOAT32(data.data()+60+36,NAN);
			if (mode==7) WRITE_LE_FLOAT32(data.data()+220+8,-1);
			if (mode==8) WRITE_LE_FLOAT32(data.data()+220+16+12,1);
			if (mode==9) WRITE_LE_FLOAT32(data.data()+220+80,INFINITY);
			if (mode==10) data[220+96]=255;
			if (mode==11) data.push_back(0);
			ChainDefinition retained; ChainNode node; node.animationId=42; retained.nodes.push_back(node); Common::String error;
			TS_ASSERT(!decodeChain(data,retained,error)); TS_ASSERT(!error.empty());
			TS_ASSERT_EQUALS(retained.nodes.size(),1U); TS_ASSERT_EQUALS(retained.nodes[0].animationId,42);
		}
	}
	void testCollisionFileUsesDistinctEndpointIdsAndIgnoresPadding() {
		using namespace Reevengi::HD; Common::Array<ChainCollision> collisions; Common::String error;
		TS_ASSERT(decodeChainCollisions(collisionFixture(),collisions,error)); TS_ASSERT_EQUALS(collisions.size(),2U);
		if (collisions.size()!=2) return;
		TS_ASSERT_EQUALS(collisions[0].type,0); TS_ASSERT_EQUALS(collisions[0].boneA,12U); TS_ASSERT_EQUALS(collisions[0].boneB,65535U);
		TS_ASSERT_EQUALS(collisions[1].type,1); TS_ASSERT_EQUALS(collisions[1].boneA,200U); TS_ASSERT_EQUALS(collisions[1].boneB,202U);
		TS_ASSERT_EQUALS(collisions[1].offsetA.x(),1); TS_ASSERT_EQUALS(collisions[1].offsetB.y(),12); TS_ASSERT_EQUALS(collisions[1].radius,3);
		for (uint mode=0;mode<6;++mode) {
			Common::Array<byte> data=collisionFixture();
			if (mode==0) WRITE_LE_UINT32(data.data()+8,0xffffffff);
			if (mode==1) WRITE_LE_UINT32(data.data()+12,64);
			if (mode==2) data[16+8]=2;
			if (mode==3) WRITE_LE_UINT16(data.data()+16+64+6,255);
			if (mode==4) WRITE_LE_FLOAT32(data.data()+16+44,-1);
			if (mode==5) WRITE_LE_FLOAT32(data.data()+16+32,NAN);
			TS_ASSERT(!decodeChainCollisions(data,collisions,error)); TS_ASSERT_EQUALS(collisions.size(),2U); TS_ASSERT_EQUALS(collisions[1].radius,3);
		}
	}
	void testChainBindingUsesAnimationIdsRatherThanBoneArrayIndices() {
		using namespace Reevengi::HD; ChainDefinition chain; ChainBinding binding; Common::String error;
		TS_ASSERT(decodeChain(chainFixture(),chain,error)); TS_ASSERT(decodeChainCollisions(collisionFixture(),chain.collisions,error));
		TS_ASSERT(bindChainSkeleton(chain,skeletonFixture(),binding,error));
		TS_ASSERT_EQUALS(binding.nodes.size(),3U); TS_ASSERT_EQUALS(binding.collisionA.size(),2U); TS_ASSERT_EQUALS(binding.collisionB.size(),2U);
		if (binding.nodes.size()==3) { TS_ASSERT_EQUALS(binding.nodes[0],1U); TS_ASSERT_EQUALS(binding.nodes[1],2U); TS_ASSERT_EQUALS(binding.nodes[2],3U); }
		if (binding.collisionA.size()==2 && binding.collisionB.size()==2) {
			TS_ASSERT_EQUALS(binding.collisionA[0],4U); TS_ASSERT_EQUALS(binding.collisionB[0],4U);
			TS_ASSERT_EQUALS(binding.collisionA[1],1U); TS_ASSERT_EQUALS(binding.collisionB[1],3U);
		}
		for (uint mode=0;mode<5;++mode) {
			ChainDefinition invalid=chain; Common::Array<PlayerBone> bones=skeletonFixture();
			if (mode==0) invalid.nodes[0].animationId=254;
			if (mode==1) invalid.nodes[1].animationId=200;
			if (mode==2) invalid.collisions[1].boneB=254;
			if (mode==3) bones[2].animationId=200;
			if (mode==4) invalid.groups[1].first=0;
			TS_ASSERT(!bindChainSkeleton(invalid,bones,binding,error));
			TS_ASSERT_EQUALS(binding.nodes.size(),3U); TS_ASSERT_EQUALS(binding.nodes[0],1U);
		}
	}
};
