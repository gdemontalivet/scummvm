/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/sourceworld.h"
#include <limits>
using namespace Reevengi::HD;
class HDSourceWorldTestSuite:public CxxTest::TestSuite {
static CabinSourceWorldMatrix identity(){CabinSourceWorldMatrix m;for(uint i=0;i<16;++i)m.words[i]=i%5==0?1.f:0.f;return m;}
static SourceActorWorldState fixture(){SourceActorWorldState s;s.local=s.world=identity();s.modelFlags108=0xa5a5ffff;for(float&v:s.boundsCache)v=71;return s;}
static bool same(const SourceActorWorldState&a,const SourceActorWorldState&b){return memcmp(&a,&b,sizeof(a))==0;}
struct Owner:public SourceParentMatrixOwner {uint calls=0;int32 last=0;bool refuse=false;CabinSourceWorldMatrix result=identity();bool matrix50(int32 s,CabinSourceWorldMatrix&m,Common::String&e)override{++calls;last=s;if(refuse){e="Actual matrix owner refused";return false;}m=result;return true;}};
static SourceWorldParent parent(SourceParentMatrixOwner *o=nullptr){SourceWorldParent p;p.token=1;p.flags0c=2;p.epoch=12;p.worldAndHierarchyComplete=true;p.root=identity();p.matrixOwner=o;return p;}

public:
 void testRawQuaternionAndIgnoredWPreserveOtherOwners(){Common::String e;const float nan=std::numeric_limits<float>::quiet_NaN();
auto s=fixture();s.quaternion[3]=.9999999403953552f;s.position[0]=4;s.position[3]=nan;s.scale[3]=nan;const auto before=s;TS_ASSERT(sourceLocalMatrix78DFE0(s,e)&&s.local.words[0]==1&&s.local.words[12]==4&&s.local.words[15]==1&&s.quaternion[3]==before.quaternion[3]&&s.modelFlags108==before.modelFlags108&&s.boundsCache[0]==71);
 }
 void testNonUnitQuaternionRemainsUnnormalized(){Common::String e;
auto s=fixture();s.quaternion[0]=1;s.quaternion[1]=2;s.quaternion[2]=3;s.quaternion[3]=4;TS_ASSERT(sourceLocalMatrix78DFE0(s,e)&&s.local.words[0]==-25&&s.local.words[1]==28&&s.local.words[2]==-10);
 }
 void testUnattachedScaleAndTranslationRemainSourceOwned(){Common::String e;
auto s=fixture();s.orderAndFlags=4;s.local.words[0]=.5;s.local.words[12]=9;s.scale[0]=-2;s.scale[1]=2;s.scale[2]=3;TS_ASSERT(sourceWorldMatrix78E180(s,nullptr,12,e)&&s.world.words[0]==-1&&s.world.words[12]==9&&s.world.words[5]==2&&s.world.words[10]==3&&s.modelFlags108==0xa5a5ffff&&s.boundsCache[0]==71);
 }
 void testInvalidParentKindDetachesWithoutReadingHierarchy(){Common::String e;
auto s=fixture();s.parentToken=1;auto p=parent();p.flags0c=3;p.worldAndHierarchyComplete=false;s.scale[1]=2;TS_ASSERT(sourceWorldMatrix78E180(s,&p,12,e)&&s.parentToken==0&&s.world.words[5]==2);
 }
 void testBoneOwnerRequiredWhileNegativeSelectorReadsRoot(){Common::String e;
auto s=fixture();s.parentToken=1;s.parentSelector=22;const auto before=s;auto p=parent();TS_ASSERT(!sourceWorldMatrix78E180(s,&p,12,e)&&same(s,before));s.parentSelector=-1;p.root.words[12]=17;TS_ASSERT(sourceWorldMatrix78E180(s,&p,12,e)&&s.world.words[12]==17);
 }
 void testUnfinishedOrStaleParentEpochRefusesAtomically(){Common::String e;
for(bool completed:{false,true}){auto s=fixture();s.parentToken=1;const auto before=s;auto p=parent();p.worldAndHierarchyComplete=completed;p.epoch=completed?11:12;TS_ASSERT(!sourceWorldMatrix78E180(s,&p,12,e)&&same(s,before));}
 }
 void testWrongParentHandleRefusesAtomically(){Common::String e;
auto s=fixture();s.parentToken=2;const auto before=s;auto p=parent();TS_ASSERT(!sourceWorldMatrix78E180(s,&p,12,e)&&same(s,before));
 }
 void testSelectorRefusalPreservesStateAndFullSelector(){Common::String e;
auto s=fixture();s.parentToken=1;s.parentSelector=22;const auto before=s;Owner o;o.refuse=true;auto p=parent(&o);TS_ASSERT(!sourceWorldMatrix78E180(s,&p,12,e)&&same(s,before)&&o.calls==1&&o.last==22);
 }
 void testActualAnimationIdMapAndRootFallback(){Common::String e;
CabinParentPoseFrame frame;frame.epoch=12;frame.modelClockAndHierarchyComplete=true;frame.root=identity();frame.root.words[12]=100;frame.physicalJoints.resize(3);for(uint i=0;i<3;++i){frame.physicalJoints[i]=identity();frame.physicalJoints[i].words[12]=float(i+1);}frame.animationMap[22]=2;CabinPoseWorldMatrixOwner o(frame,12);auto p=parent(&o);p.root=frame.root;auto s=fixture();s.parentToken=1;s.parentSelector=0x116;TS_ASSERT(sourceWorldMatrix78E180(s,&p,12,e)&&s.world.words[12]==3);s.parentSelector=24;TS_ASSERT(sourceWorldMatrix78E180(s,&p,12,e)&&s.world.words[12]==100);
 }
 void testFullSelectorReachesActualParentOwner(){Common::String e;
auto s=fixture();s.parentToken=1;s.parentSelector=0x116;Owner o;auto p=parent(&o);TS_ASSERT(sourceWorldMatrix78E180(s,&p,12,e)&&o.calls==1&&o.last==0x116);
 }
 void testNumericIdentityIncludesSignedZero(){Common::String e;
auto s=fixture();for(uint i=0;i<16;++i)if(i%5!=0)s.local.words[i]=-0.f;TS_ASSERT(sourceModelWorld7F41D0(s,nullptr,12,nullptr,e)&&s.modelFlags108==(0xa5a5ffffU&~0x1c0U));
 }
 void testBoundsUseSignedScaleAndSourceExtents(){Common::String e;
auto s=fixture();SourceModelBounds b;b.sphere[3]=6;b.minimum[0]=5;b.maximum[0]=-5;s.scale[0]=-2;s.scale[1]=-3;s.scale[2]=-4;TS_ASSERT(sourceModelBounds7F3DD0(s,&b,e)&&s.boundsCache[3]==-12&&s.boundsCache[20]==-5&&s.boundsCache[19]==1&&s.boundsCache[23]==0);
 }
 void testNullBoundsOwnerIsLegalNoOp(){Common::String e;const float nan=std::numeric_limits<float>::quiet_NaN();
auto s=fixture();s.world.words[0]=nan;const auto before=s;TS_ASSERT(sourceModelBounds7F3DD0(s,nullptr,e)&&same(s,before));
 }
 void testNonfiniteQuaternionRefusesAtomically(){Common::String e;const float nan=std::numeric_limits<float>::quiet_NaN();
auto s=fixture();s.quaternion[0]=nan;const auto before=s;TS_ASSERT(!sourceLocalMatrix78DFE0(s,e)&&same(s,before));
 }
 void testNonfiniteParentMatrixRefusesAtomically(){Common::String e;const float nan=std::numeric_limits<float>::quiet_NaN();
auto s=fixture();s.parentToken=1;s.parentSelector=22;const auto before=s;Owner o;o.result.words[0]=nan;auto p=parent(&o);TS_ASSERT(!sourceWorldMatrix78E180(s,&p,12,e)&&same(s,before));
 }
 void testAttachmentModesNormalizeFourComponents(){Common::String e;
for(uint mode:{1U,2U}){auto s=fixture();s.parentToken=1;s.parentSelector=-1;s.orderAndFlags=mode<<16|4;auto p=parent();p.root.words[0]=0;p.root.words[3]=2;TS_ASSERT(sourceWorldMatrix78E180(s,&p,12,e));if(mode==1){TS_ASSERT(s.world.words[0]==0&&s.world.words[3]==1);}else{TS_ASSERT(s.world.words[0]==2&&s.world.words[3]==0);}}
 }
 void testBasisThresholdEqualityNormalizes(){Common::String e;
for(float a:{5.9604644775390625e-8f,1.1920928955078125e-7f}){auto s=fixture();s.parentToken=1;s.parentSelector=-1;s.orderAndFlags=0x10004;auto p=parent();p.root.words[0]=a;TS_ASSERT(sourceWorldMatrix78E180(s,&p,12,e)&&s.world.words[0]==(a==1.1920928955078125e-7f?1:a));}
 }
 void testBadBoundsRefusesWholeModelWrapperAtomically(){Common::String e;
auto s=fixture();s.local.words[12]=31;const auto before=s;SourceModelBounds b;b.maximum[0]=std::numeric_limits<float>::infinity();TS_ASSERT(!sourceModelWorld7F41D0(s,nullptr,12,&b,e)&&same(s,before));
 }
 void testQuaternionOverflowRefusesAtomically(){Common::String e;
auto s=fixture();s.quaternion[0]=std::numeric_limits<float>::max();const auto before=s;TS_ASSERT(!sourceLocalMatrix78DFE0(s,e)&&same(s,before));
 }
 void testUnusedScaleWDoesNotReject(){Common::String e;const float nan=std::numeric_limits<float>::quiet_NaN();
auto s=fixture();s.scale[3]=nan;TS_ASSERT(sourceWorldMatrix78E180(s,nullptr,12,e)&&s.world.words[0]==1);
 }
 void testRealPoseAdapterRejectsStaleHierarchy(){Common::String e;
CabinParentPoseFrame frame;frame.epoch=11;frame.modelClockAndHierarchyComplete=true;frame.root=identity();CabinPoseWorldMatrixOwner o(frame,12);auto p=parent(&o);auto s=fixture();s.parentToken=1;s.parentSelector=22;const auto before=s;TS_ASSERT(!sourceWorldMatrix78E180(s,&p,12,e)&&same(s,before));
 }
};
