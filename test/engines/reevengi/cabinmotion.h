/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/cabinrootloop.h"
#include "engines/reevengi/hd/cabinmirror.h"
#include "engines/reevengi/hd/cabinposecache.h"
#include "engines/reevengi/hd/cabintransition.h"
#include "engines/reevengi/hd/cabinordinarypose.h"
#include "common/endian.h"
#include <cmath>
using namespace Reevengi::HD;
class CabinMotionNativeTest:public CxxTest::TestSuite {
 static float f(uint32 v){float x;memcpy(&x,&v,4);return x;}
 static uint32 w(float f){uint32 v;memcpy(&v,&f,4);return v;}
 static Math::Vector3d v3(const uint32*v){return Math::Vector3d(f(v[0]),f(v[1]),f(v[2]));}
 static Math::Vector4d v4(const uint32*v){return Math::Vector4d(f(v[0]),f(v[1]),f(v[2]),f(v[3]));}
public:
 void testActualOriginalForwardQuaternionMultiWrap(){
  const uint32 v[]={0x0U,0x0U,0x0U,0x3f800000U,0x437c44ceU,0xc25031aaU,0x4214d461U,0x3f2148a4U,0xbee1b4ccU,0xbf114420U,0xbe96cde3U,0xc0ae09ceU,0x40d95bf9U,0xc0eafb00U,0x0U,0x2U};
  const uint32 expected[]={0x3ebe048cU,0xbe84f575U,0xbeab257eU,0xbf53950aU,0x43537356U,0x42c2c5f9U,0xc30425d7U};
  MotionRootState state;state.previousRotation=v4(v);state.previousPosition=v3(v+4);Common::String error;TS_ASSERT(wrapCabinMotionRoots(state,v3(v+11),v4(v+7),v[14],v[15],error));for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(w(state.previousRotation.getData()[i]),expected[i]);for(uint i=0;i<3;++i)TS_ASSERT_EQUALS(w(state.previousPosition.getData()[i]),expected[4+i]);
 }
 void testActualOriginalReverseQuaternionMultiWrap(){
  const uint32 v[]={0x3de6675cU,0xbd46b2a1U,0xbf32c5f3U,0xbf3488a5U,0x432003e0U,0x42c9e28dU,0x43816c2aU,0xbe59cca9U,0x3ed6be7cU,0xbda5226bU,0xbf60fb17U,0x4092a3a5U,0x3fff8c59U,0xc0c97cb5U,0x1U,0x4U};
  const uint32 expected[]={0x3e7103b2U,0x3f6349e3U,0x3e7b929bU,0x3e9e9debU,0x42cf059eU,0xc1f67dd7U,0xc393e933U};
  MotionRootState state;state.previousRotation=v4(v);state.previousPosition=v3(v+4);Common::String error;TS_ASSERT(wrapCabinMotionRoots(state,v3(v+11),v4(v+7),v[14],v[15],error));for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(w(state.previousRotation.getData()[i]),expected[i]);for(uint i=0;i<3;++i)TS_ASSERT_EQUALS(w(state.previousPosition.getData()[i]),expected[4+i]);
 }
 void testActualOriginalMirrorNoParents(){
  const uint32 v[]={0x0U,0xc30df29bU,0x437869dbU,0x42b47628U,0x0U,0x3f131f3dU,0xbf35a7c0U,0x4036e3dcU,0x0U,0x3e301b63U,0x3dd035ceU,0xbc190d9cU,0x0U,0x0U,0x0U,0x0U,0x3f800000U,0xc154c30fU,0xc344c810U,0xc3620db7U,0x0U,0x3de963b5U,0x3df6f6edU,0xbde4b6beU,0x0U,0x43762d2bU,0xc3083aecU,0x42d0375dU,0x0U,0x0U,0x0U,0x0U,0x3f800000U,0xc244a158U,0xc3903a69U,0x42844f5fU,0x0U,0x3eced80cU,0x3e0dd9fdU,0x3f677a7dU,0x0U,0xbf66643fU,0x3e72f1a9U,0x3ebb4355U,0x0U,0x0U,0x0U,0x0U,0x3f800000U,0x4037b76cU,0xbf51e02eU,0x3e97a241U,0x0U,0xbd612d9bU,0xbe44e907U,0x3a0eafa4U,0x0U,0x3dc0ddd4U,0xbcf3a0e7U,0xbf7ebfa1U,0x0U,0x0U,0x0U,0x0U,0x3f800000U,0xc3089b08U,0xc38158e3U,0x42ab40baU,0xbf035288U,0x3ed408f0U,0xbe88e0baU,0xbf33e86bU};
  const uint32 expected[]={0x43089b08U,0xc38158e3U,0x42ab40baU,0x3e2c5a43U,0x3e8a47c6U,0x3f719ec9U,0xbdb63394U};
  CabinMirrorInput in;CabinMirrorMatrix *m[]={&in.targetInverse,&in.sourceInverse,&in.targetParentInverse,&in.sourceParentInverse};for(uint b=0;b<4;++b)for(uint k=0;k<16;++k)m[b]->rows[k/4][k%4]=f(v[1+b*16+k]);in.targetParentPresent=v[0]&1;in.sourceParentPresent=v[0]&2;auto p=v3(v+65);auto q=v4(v+68);Common::String error;TS_ASSERT(mirrorCabinLocalPose(in,p,q,error));for(uint i=0;i<3;++i)TS_ASSERT_EQUALS(w(p.getData()[i]),expected[i]);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(w(q.getData()[i]),expected[i+3]);
 }
 void testActualOriginalMirrorBothParents(){
  const uint32 v[]={0x3U,0xbd79e61eU,0xbfd16909U,0xc020e3d6U,0x0U,0x3df8767eU,0x3e0711cdU,0xbdb5d542U,0x0U,0x40189774U,0xbfc6a87aU,0x3f73c157U,0x0U,0x0U,0x0U,0x0U,0x3f800000U,0xbdc107e0U,0xbe3323f3U,0xbcb94df7U,0x0U,0xbd29faf1U,0xbb406c0dU,0x3e4851f7U,0x0U,0xbf5b73d1U,0x3ef806abU,0xbe32c501U,0x0U,0x0U,0x0U,0x0U,0x3f800000U,0xc22101e3U,0xc38865edU,0x42ec524eU,0x0U,0xbda86e2bU,0x3da90c8dU,0x3e2673dbU,0x0U,0xbe38a681U,0xbc2d61b3U,0xbdafd6cbU,0x0U,0x0U,0x0U,0x0U,0x3f800000U,0xbf1d4945U,0x3ef1a160U,0x3f21ddceU,0x0U,0xbfdf330eU,0x3f5044c4U,0xc0134dddU,0x0U,0xbfcce101U,0xc0211129U,0x3ea56bf6U,0x0U,0x0U,0x0U,0x0U,0x3f800000U,0xc3562c27U,0x41bfe584U,0x420e4a41U,0x3eb8c2dcU,0x3ea4efb6U,0x3ebb81fbU,0xbf4b7f3dU};
  const uint32 expected[]={0xc2d993aeU,0x433c043bU,0xc1b763f0U,0xbe32834fU,0xbf1028bcU,0x3e63c2c9U,0x3f46cc0fU};
  CabinMirrorInput in;CabinMirrorMatrix *m[]={&in.targetInverse,&in.sourceInverse,&in.targetParentInverse,&in.sourceParentInverse};for(uint b=0;b<4;++b)for(uint k=0;k<16;++k)m[b]->rows[k/4][k%4]=f(v[1+b*16+k]);in.targetParentPresent=v[0]&1;in.sourceParentPresent=v[0]&2;auto p=v3(v+65);auto q=v4(v+68);Common::String error;TS_ASSERT(mirrorCabinLocalPose(in,p,q,error));for(uint i=0;i<3;++i)TS_ASSERT_EQUALS(w(p.getData()[i]),expected[i]);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(w(q.getData()[i]),expected[i+3]);
 }
 void testActualOriginalNonidentityBindDefault(){
 const uint32 matrixWords[]={0x3f40828cU,0xbf16b5b8U,0x3ea740afU,0x0U,0x3ec81b00U,0x3f592943U,0x3f00f532U,0x0U,0xbf0c57e9U,0xbe7aab6eU,0x3f657ba7U,0x0U,0x0U,0x0U,0x0U,0x3f800000U};
 const uint32 expected[]={0x3e4cf3e6U,0xbe6f8bfbU,0xbe8619ffU,0x3f6f5a5fU};
 Math::Matrix4 m;for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)m(r,c)=f(matrixWords[c*4+r]);Math::Vector4d out;Common::String e;TS_ASSERT(cabinBindQuaternion(m,out,e));for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(w(out.getData()[i]),expected[i]);
 }
 void testLoopRefusalPreservesPose(){MotionRootState state;state.previousPosition=Math::Vector3d(1,2,3);state.previousRotation=Math::Vector4d(.1f,.2f,.3f,.4f);auto old=state;Common::String e;TS_ASSERT(!wrapCabinMotionRoots(state,Math::Vector3d(),Math::Vector4d(),false,1,e));TS_ASSERT(!e.empty());TS_ASSERT_EQUALS(state.previousPosition,old.previousPosition);TS_ASSERT_EQUALS(state.previousRotation,old.previousRotation);TS_ASSERT(wrapCabinMotionRoots(state,Math::Vector3d(NAN,0,0),Math::Vector4d(),false,0,e));TS_ASSERT_EQUALS(state.previousRotation,old.previousRotation);}
 void testMirrorMalformedRefusalPreservesBothOutputs(){CabinMirrorInput in;in.targetInverse.rows[0][0]=0;auto p=Math::Vector3d(1,2,3);auto q=Math::Vector4d(.1f,.2f,.3f,.4f);auto old=q;Common::String e;TS_ASSERT(!mirrorCabinLocalPose(in,p,q,e));TS_ASSERT(!e.empty());TS_ASSERT_EQUALS(p,Math::Vector3d(1,2,3));TS_ASSERT_EQUALS(q,old);}
 void testRawModInverseRowsAndFailureConservation(){Common::Array<byte> data;data.resize(132+2*152+256,0);memcpy(data.data(),"MOD",3);data[4]=210;WRITE_LE_UINT16(data.data()+6,2);WRITE_LE_UINT32(data.data()+36,132);data[132]=8;data[133]=255;data[134]=1;data[156]=13;data[157]=0;data[158]=0;for(uint b=0;b<2;++b)for(uint i=0;i<16;++i)WRITE_LE_FLOAT32(data.data()+132+2*88+b*64+i*4,float(i+b*16));CabinMirrorModel m;Common::String e;TS_ASSERT(decodeCabinMirrorModel(data,m,e));TS_ASSERT_EQUALS(m.bones[1].animationId,13);TS_ASSERT_EQUALS(m.bones[1].parent,0);TS_ASSERT_EQUALS(m.bones[1].inverse.rows[2][3],27.f);data[156]=8;TS_ASSERT(!decodeCabinMirrorModel(data,m,e));TS_ASSERT(!e.empty());TS_ASSERT_EQUALS(m.bones.size(),2U);TS_ASSERT_EQUALS(m.bones[1].animationId,13);TS_ASSERT_EQUALS(m.bones[1].inverse.rows[2][3],27.f);}
 void testBodyCacheDoesNotMoveRootOrRebasePreviousParts(){CabinParentPoseFrame frame;frame.modelClockAndHierarchyComplete=true;frame.root.words[12]=55;frame.physicalJoints.resize(1);frame.physicalJoints[0].words[12]=1;frame.physicalJoints[0].words[13]=2;frame.physicalJoints[0].words[14]=3;frame.animationMap[8]=0;Common::Array<CabinPreviousPartPoint> parts;CabinPreviousPartPoint a;a.selector=8;a.position=Math::Vector3d(90,91,92);parts.push_back(a);a.selector=1;parts.push_back(a);Common::String e;TS_ASSERT(translateCabinCachedWorldJoints(frame,Math::Vector3d(10,20,30),e));TS_ASSERT_EQUALS(frame.root.words[12],55.f);TS_ASSERT_EQUALS(parts[0].position,Math::Vector3d(90,91,92));TS_ASSERT(snapshotCabinPartPoints5E2E60(frame,parts,e));TS_ASSERT_EQUALS(cabinPreviousPartPoint5E2550(parts,8),Math::Vector3d(11,22,33));TS_ASSERT_EQUALS(cabinPreviousPartPoint5E2550(parts,1),Math::Vector3d(55,0,0));TS_ASSERT_EQUALS(cabinPreviousPartPoint5E2550(parts,99),Math::Vector3d());}
 void testPreviousLookupReturnsFirstDuplicateAndZeroWhenMissing(){Common::Array<CabinPreviousPartPoint> parts;CabinPreviousPartPoint p;p.selector=8;p.position=Math::Vector3d(1,2,3);parts.push_back(p);p.position=Math::Vector3d(4,5,6);parts.push_back(p);TS_ASSERT_EQUALS(cabinPreviousPartPoint5E2550(parts,8),Math::Vector3d(1,2,3));TS_ASSERT_EQUALS(cabinPreviousPartPoint5E2550(parts,0xffffffff),Math::Vector3d());}
 void testTransitionUnboundOwnerRefusesWithoutChangingAnyPose(){MotionRefreshState s;s.channelCount=2;s.bones.resize(1);s.transitions.resize(1);s.transitions[0].owner=2;s.bones[0].position=Math::Vector3d(1,2,3);auto old=s.bones[0];MotionControllerModel m;m.slots[0].status=0x100;Common::Array<byte> flags;flags.push_back(0);Common::String e;TS_ASSERT(!applyCabinMotionTransitions(s,m,flags,e));TS_ASSERT(!e.empty());TS_ASSERT_EQUALS(s.bones[0].position,old.position);TS_ASSERT_EQUALS(s.bones[0].rotation,old.rotation);}
};
