/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/yawnheadbind.h"
#include <cmath>
using namespace Reevengi::HD;
class YawnHeadBindTestSuite:public CxxTest::TestSuite {
 class Host:public YawnHeadBindHost {
 public:
  YawnHeadBindNode nodes[49];bool present[49]={};uint fail=~0U,reads[49]={},physicalReads=0;float physical=.25f;
  bool headBindNode(byte id,YawnHeadBindNode &node,bool &found)override {++reads[id];if(id==fail)return false;node=nodes[id];found=present[id];return true;}
  bool headBindPhysicalHeading(float &yaw)override {++physicalReads;yaw=physical;return true;}
 };
 static Math::Matrix4 yaw(float angle){Math::Matrix4 m;m(0,0)=cosf(angle);m(0,2)=sinf(angle);m(2,0)=-sinf(angle);m(2,2)=cosf(angle);return m;}
 static void node(Host &h,uint id,float current,float parent){h.present[id]=true;h.nodes[id].world=yaw(current);h.nodes[id].parentWorld=yaw(parent);h.nodes[id].parentPresent=true;}
public:
 void testZeroResetsOnlySourceBodyRangeAndUsesPhysicalHeading(){YawnDamageState d;d.headBone=26;YawnFrontState f;Host h;f.heading=2;for(uint i=0;i<49;++i)f.angles[i]=float(i)+1;TS_ASSERT(bindYawnHead(d,f,0,h));TS_ASSERT_EQUALS(d.headBone,0U);TS_ASSERT_EQUALS(f.heading,.25f);TS_ASSERT_EQUALS(h.physicalReads,1U);for(uint i=0;i<16;++i)TS_ASSERT_EQUALS(f.angles[i],float(i)+1);for(uint i=16;i<49;++i)TS_ASSERT_EQUALS(f.angles[i],0.f);}
 void testIncreasingCaptureIncludesOldAndNewAndReReadsSelectedNode(){YawnDamageState d;d.headBone=18;YawnFrontState f;Host h;for(uint i=18;i<=22;++i)node(h,i,.8f,.2f);h.nodes[22].world.setPosition(Math::Vector3d(10,100,20));h.nodes[22].parentWorld.setPosition(Math::Vector3d(11,-50,20));TS_ASSERT(bindYawnHead(d,f,22,h));for(uint i=18;i<=22;++i)TS_ASSERT_DELTA(f.angles[i],.6f,.000001f);TS_ASSERT_EQUALS(h.reads[18],1U);TS_ASSERT_EQUALS(h.reads[22],2U);TS_ASSERT_DELTA(f.heading,1.5707963705062866f,.000001f);}
 void testSameAndDecreasingBindingsStillRecomputeHeadingWithoutAngleCapture(){YawnDamageState d;d.headBone=26;YawnFrontState f;Host h;f.angles[22]=.7f;node(h,22,2,1);h.nodes[22].parentWorld.setPosition(Math::Vector3d(0,0,-1));TS_ASSERT(bindYawnHead(d,f,22,h));TS_ASSERT_EQUALS(h.reads[22],1U);TS_ASSERT_EQUALS(f.angles[22],.7f);TS_ASSERT_DELTA(f.heading,3.1415927410125732f,.000001f);h.nodes[22].parentWorld.setPosition(Math::Vector3d(-1,0,0));TS_ASSERT(bindYawnHead(d,f,22,h));TS_ASSERT_EQUALS(h.reads[22],2U);TS_ASSERT_DELTA(f.heading,-1.5707963705062866f,.000001f);}
 void testMissingMapRetainsAngleAndHeadingButUpdatesBinding(){YawnDamageState d;d.headBone=18;YawnFrontState f;Host h;f.heading=.9f;f.angles[18]=.4f;f.angles[19]=.5f;TS_ASSERT(bindYawnHead(d,f,19,h));TS_ASSERT_EQUALS(d.headBone,19U);TS_ASSERT_EQUALS(f.heading,.9f);TS_ASSERT_EQUALS(f.angles[18],.4f);TS_ASSERT_EQUALS(f.angles[19],.5f);TS_ASSERT_EQUALS(h.physicalReads,0U);}
 void testParentlessCaptureUsesPhysicalYawAndPreservesHeading(){YawnDamageState d;d.headBone=17;YawnFrontState f;Host h;f.heading=2;for(uint id=17;id<=18;++id){node(h,id,1,0);h.nodes[id].parentPresent=false;}TS_ASSERT(bindYawnHead(d,f,18,h));TS_ASSERT_DELTA(f.angles[17],.75f,.000001f);TS_ASSERT_DELTA(f.angles[18],.75f,.000001f);TS_ASSERT_EQUALS(f.heading,2.f);TS_ASSERT_EQUALS(h.physicalReads,2U);}
 void testPiTieAndWrapUseSignedSourceDelta(){YawnDamageState d;d.headBone=17;YawnFrontState f;Host h;node(h,17,0,-3.1415927410125732f);node(h,18,-3,3);TS_ASSERT(bindYawnHead(d,f,18,h));TS_ASSERT_DELTA(f.angles[17],-3.1415927410125732f,.000001f);TS_ASSERT_DELTA(f.angles[18],.2831854820251465f,.000001f);}
 void testGimbalBranchesSupplyZeroYawRatherThanPhysicalHeading(){Math::Matrix4 m=yaw(1);float result=9;for(float pole:{-1.f,1.f,-2.f,2.f}){m(1,2)=pole;TS_ASSERT(sourceYawnHeadMatrixYaw(m,result));TS_ASSERT_EQUALS(result,0.f);}m(1,2)=0;TS_ASSERT(sourceYawnHeadMatrixYaw(m,result));TS_ASSERT_DELTA(result,1.f,.000001f);}
 void testOwnerRefusalPreservesPartialCaptureAndBinding(){YawnDamageState d;d.headBone=18;YawnFrontState f;Host h;f.heading=2;f.angles[18]=.25f;node(h,18,1,0);h.fail=19;TS_ASSERT(!bindYawnHead(d,f,22,h));TS_ASSERT_EQUALS(d.headBone,18U);TS_ASSERT_EQUALS(f.angles[18],.25f);TS_ASSERT_EQUALS(f.heading,2.f);}
};
