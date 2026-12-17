#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/cabinchildpresentation.h"
using namespace Reevengi::HD;
class CabinChildPresentationTest:public CxxTest::TestSuite{
 struct Euler:CabinChildEulerHost{
  Common::Array<Math::Vector3d> calls;uint refuse=0;
  bool setEuler78D510(CabinChildLocalTransform &l,const Math::Vector3d &e)override{
   calls.push_back(e);if(refuse==calls.size())return false;
   // This is a callback-order double, NOT a source Euler implementation.
   l.quaternion[0]=float(calls.size());l.quaternion[3]=float(l.eulerOrder);return true;
  }
 };
public:
 void testAllOriginalProfilesAndAliasPreserveScaleXZ(){
  const uint ids[]={2,3,3,4,24};const float positions[][3]={{-1,34,9},{0,6,-12},{6,5,-5},{-2,-2,-1},{-2,-7,-3}};
  for(uint i=0;i<7;++i){CabinChildPresentation s;s.index=i;s.scaleY=.75f;s.local.eulerOrder=3;s.local.scale[0]=-2;s.local.scale[2]=4;s.local.scale[3]=9;Euler h;
   TS_ASSERT(publishCabinChildLocal(s,h));const uint p=i<5 ? i:0;TS_ASSERT_EQUALS(cabinChildAttachmentProfile(i).animationId,ids[p]);TS_ASSERT_EQUALS(h.calls.size(),1U);
   for(uint j=0;j<3;++j)TS_ASSERT_EQUALS(s.local.position[j],positions[p][j]);TS_ASSERT_EQUALS(s.local.position[3],0.f);TS_ASSERT_EQUALS(s.local.scale[0],-2.f);TS_ASSERT_EQUALS(s.local.scale[1],.75f);TS_ASSERT_EQUALS(s.local.scale[2],4.f);TS_ASSERT_EQUALS(s.local.scale[3],0.f);TS_ASSERT_EQUALS(s.local.quaternion[3],3.f);
  }
 }
 void testMode4CallsRealEulerTwiceAndFailurePreservesLocal(){
  CabinChildPresentation s;s.index=4;s.motionOwnerMode=4;s.scaleY=.01f;s.local.position[0]=777;Euler h;
  TS_ASSERT(publishCabinChildLocal(s,h));TS_ASSERT_EQUALS(h.calls.size(),2U);TS_ASSERT_EQUALS(h.calls[0].x(),1.2217304706573486f);TS_ASSERT_EQUALS(h.calls[1].length(),0.f);TS_ASSERT_EQUALS(s.local.quaternion[0],2.f);
  s.local.position[0]=888;h.calls.clear();h.refuse=2;TS_ASSERT(!publishCabinChildLocal(s,h));TS_ASSERT_EQUALS(s.local.position[0],888.f);
 }
 void testAnimationIdsNeverAssumedPhysicalIndicesAndRootFallback(){
  CabinParentPoseFrame f;f.modelClockAndHierarchyComplete=true;f.epoch=7;f.physicalJoints.resize(6);f.root.words[12]=999;
  const uint ids[]={2,3,4,24,22};for(uint i=0;i<5;++i){f.animationMap[ids[i]]=byte(5-i);f.physicalJoints[5-i].words[12]=float(ids[i]*10);}
  CabinSourceWorldMatrix child[5],chain;Common::String error;TS_ASSERT(cabinAttachmentParentPrerequisites(f,7,child,chain,error));const float expected[]={20,30,30,40,240};for(uint i=0;i<5;++i)TS_ASSERT_EQUALS(child[i].words[12],expected[i]);TS_ASSERT_EQUALS(chain.words[12],220.f);
  CabinSourceWorldMatrix m;bool root=false;TS_ASSERT(selectCabinParentWorldMatrix(f,7,258,m,root,error));TS_ASSERT(!root);TS_ASSERT_EQUALS(m.words[12],20.f);
  TS_ASSERT(selectCabinParentWorldMatrix(f,7,-1,m,root,error));TS_ASSERT(root);TS_ASSERT_EQUALS(m.words[12],999.f);TS_ASSERT(selectCabinParentWorldMatrix(f,7,99,m,root,error));TS_ASSERT(root);
 }
 void testStaleFrameAndCorruptMapPreserveAllAnchors(){
  CabinParentPoseFrame f;f.modelClockAndHierarchyComplete=true;f.epoch=2;CabinSourceWorldMatrix c[5],chain;for(auto &m:c)m.words[0]=777;chain.words[0]=888;Common::String error;
  TS_ASSERT(!cabinAttachmentParentPrerequisites(f,3,c,chain,error));TS_ASSERT(!error.empty());for(const auto &m:c)TS_ASSERT_EQUALS(m.words[0],777.f);TS_ASSERT_EQUALS(chain.words[0],888.f);
  f.animationMap[24]=100;TS_ASSERT(!cabinAttachmentParentPrerequisites(f,2,c,chain,error));for(const auto &m:c)TS_ASSERT_EQUALS(m.words[0],777.f);TS_ASSERT_EQUALS(chain.words[0],888.f);
 }
};
