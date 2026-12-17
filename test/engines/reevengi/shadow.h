#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/shadow.h"
#include "common/endian.h"
class HDShadowTestSuite : public CxxTest::TestSuite {
public:
 void testVarianceTargetFlagsSelectTheEncodedPermutationAndSamplingIdentity() {
  using namespace Reevengi::HD;PointShadowTargetLayout layout;Common::String error;
  TS_ASSERT(preparePointShadowTargetLayout(1,544,layout,error));
  TS_ASSERT_EQUALS(layout.color.width,1632U);TS_ASSERT_EQUALS(layout.color.height,1088U);TS_ASSERT_EQUALS(layout.color.levels,1U);
  TS_ASSERT_EQUALS(layout.color.format,12U);TS_ASSERT_EQUALS(layout.color.flags,0xc0e000U);TS_ASSERT_EQUALS(layout.color.resourceKind,2U);
  TS_ASSERT_EQUALS(layout.temporary.flags,layout.color.flags);TS_ASSERT_EQUALS(layout.cachedColor.format,layout.color.format);
  TS_ASSERT_EQUALS(layout.depth.format,15U);TS_ASSERT_EQUALS(layout.depth.resourceKind,5U);TS_ASSERT_EQUALS(layout.depth.flags,0U);TS_ASSERT_EQUALS(layout.cachedDepth.flags,0x80U);
  TS_ASSERT(!preparePointShadowTargetLayout(1,33,layout,error));TS_ASSERT_EQUALS(layout.color.width,1632U);TS_ASSERT_EQUALS(layout.color.flags,0xc0e000U);
  TS_ASSERT(preparePointShadowTargetLayout(0xffffffffU,512,layout,error));TS_ASSERT_EQUALS(layout.color.format,14U);TS_ASSERT_EQUALS(layout.color.flags,0U);
 }
 void testPointReceiverDoesNotOverwriteSpotFilterAndComparisonDoesNotChangePointPlan() {
  using namespace Reevengi::HD;ShadowReceiverState state;state.pcfType=1;const auto point=selectShadowReceiverFunctions(true,state);
  TS_ASSERT_EQUALS(point.words[0],point.words[1]);TS_ASSERT_EQUALS(point.words[3],0U);TS_ASSERT_EQUALS(point.words[4],0xf2eb169bU);
  state.comparison7a=true;auto comparison=selectShadowReceiverFunctions(true,state);for(uint i=0;i<8;++i)TS_ASSERT_EQUALS(point.words[i],comparison.words[i]);
  const auto spot=selectShadowReceiverFunctions(false,state);TS_ASSERT_EQUALS(spot.words[4],0U);TS_ASSERT_EQUALS(spot.words[3],0x73d8e68fU);
  state.mapType=1;state.pcfType=0xffffffffU;state.flag129=true;state.mode118=2;
  const auto variance=selectShadowReceiverFunctions(false,state);TS_ASSERT_EQUALS(variance.words[3],0x4c59a694U);TS_ASSERT_EQUALS(variance.words[7],0x47a52254U);
  const auto pointVariance=selectShadowReceiverFunctions(true,state);TS_ASSERT_EQUALS(pointVariance.words[4],0xcc41169dU);TS_ASSERT_EQUALS(pointVariance.words[7],0x93bbf166U);TS_ASSERT_EQUALS(pointVariance.words[6],0x94b5867dU);
 }
 void testPointReceiverUsesAllocatedAtlasSizeAndKeepsUnwrittenWordsZero() {
  using namespace Reevengi::HD;PointShadowReceiverParameters p;p.position[0]=5;p.position[1]=7;p.position[2]=-3;p.distance=1200;p.distanceBias=2;p.attenuation=.6f;p.borderGradation=.35f;p.mapSize=544;
  p.texturePresent=true;p.textureWidth=1632;p.textureHeight=1088;Common::Array<byte> data;Common::String error;
  TS_ASSERT(preparePointShadowReceiverConstants(p,data,error));TS_ASSERT_EQUALS(data.size(),368U);
  TS_ASSERT_EQUALS(READ_LE_FLOAT32(data.data()),5);TS_ASSERT_EQUALS(READ_LE_FLOAT32(data.data()+4*68),1632);TS_ASSERT_EQUALS(READ_LE_FLOAT32(data.data()+4*69),1088);
  TS_ASSERT_EQUALS(READ_LE_FLOAT32(data.data()+4*64),8.f/1632);TS_ASSERT_EQUALS(READ_LE_FLOAT32(data.data()+4*66),528.f/1632);
  TS_ASSERT_EQUALS(READ_LE_FLOAT32(data.data()+4*90),.6f);TS_ASSERT_EQUALS(READ_LE_UINT32(data.data()+4*91),0U);
  for(uint i=72;i<84;++i)TS_ASSERT_EQUALS(READ_LE_UINT32(data.data()+4*i),0U);
  p.texturePresent=false;TS_ASSERT(preparePointShadowReceiverConstants(p,data,error));for(uint i=68;i<72;++i)TS_ASSERT_EQUALS(READ_LE_FLOAT32(data.data()+4*i),1);
 }
 void testVarianceReceiverUsesVarianceControlsWithoutPublishingInvalidReplacement() {
  using namespace Reevengi::HD;PointShadowReceiverParameters p;p.distance=3000;p.attenuation=1;p.borderGradation=.25f;p.mapSize=1024;p.mapType=1;p.varianceMinimum=.0001f;p.variancePower=4;Common::Array<byte> data;Common::String error;
  TS_ASSERT(preparePointShadowReceiverConstants(p,data,error));TS_ASSERT_EQUALS(READ_LE_FLOAT32(data.data()+87*4),.0001f);TS_ASSERT_EQUALS(READ_LE_FLOAT32(data.data()+88*4),4);
  for(uint i=68;i<72;++i)TS_ASSERT_EQUALS(READ_LE_UINT32(data.data()+i*4),0U);
  const auto valid=data;p.borderGradation=0;TS_ASSERT(!preparePointShadowReceiverConstants(p,data,error));TS_ASSERT(data==valid);
  p.borderGradation=.25f;p.mapSize=33;TS_ASSERT(!preparePointShadowReceiverConstants(p,data,error));TS_ASSERT(data==valid);
 }

 void testCasterUsesAuthoredPartEnableLodAndPassMaskIndependently() {
  using namespace Reevengi::HD;ModelStreamBatch batch;WRITE_LE_UINT16(batch.record,0xffff);batch.record[7]=3;batch.record[8]=1;
  TS_ASSERT(modelBatchInPass(batch,true,1,shadowDrawMasks(0,0).cast));TS_ASSERT(modelBatchInPass(batch,true,2,shadowDrawMasks(1,0).cast));
  TS_ASSERT(!modelBatchInPass(batch,false,1,8));TS_ASSERT(!modelBatchInPass(batch,true,4,8));batch.record[8]=0;TS_ASSERT(!modelBatchInPass(batch,true,1,8));batch.record[8]=1;
  WRITE_LE_UINT16(batch.record,0xfdf7);TS_ASSERT(modelBatchInPass(batch,true,1,1));TS_ASSERT(!modelBatchInPass(batch,true,1,8));TS_ASSERT(!modelBatchInPass(batch,true,1,512));
  WRITE_LE_UINT16(batch.record,0x1020);TS_ASSERT(!modelBatchInPass(batch,true,1,8));
  const auto first=shadowDrawMasks(0,1),second=shadowDrawMasks(7,2),other=shadowDrawMasks(1,3);
  TS_ASSERT_EQUALS(first.cast,8);TS_ASSERT_EQUALS(first.include,0x2008);TS_ASSERT_EQUALS(first.exclude,0x2008);
  TS_ASSERT_EQUALS(second.cast,512);TS_ASSERT_EQUALS(second.include,0x2200);TS_ASSERT_EQUALS(second.exclude,512);TS_ASSERT_EQUALS(other.include,0);TS_ASSERT_EQUALS(other.exclude,0);
 }
 void testSixFaceAtlasMapsEachAxisAndNearFarToTheOriginalClipRange() {
  using namespace Reevengi::HD;const float light[]={17,29,-41};PointShadowViews views;Common::String error;
  TS_ASSERT(preparePointShadowViews(light,.5f,1200,512,views,error));TS_ASSERT_EQUALS(views.width,1536U);TS_ASSERT_EQUALS(views.height,1024U);
  const float axes[][3]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
  for(uint face=0;face<6;++face){const auto &view=views.faces[face];TS_ASSERT_EQUALS(view.left,(face%3)*512+8);TS_ASSERT_EQUALS(view.top,(face/3)*512+8);TS_ASSERT_EQUALS(view.right-view.left,496U);TS_ASSERT_EQUALS(view.bottom-view.top,496U);
   for(float distance:{.5f,100.f,1200.f}){float clip[4]={};const float point[]={light[0]+axes[face][0]*distance,light[1]+axes[face][1]*distance,light[2]+axes[face][2]*distance,1};
    for(uint c=0;c<4;++c)for(uint r=0;r<4;++r)clip[c]+=point[r]*view.viewProjection[r*4+c];
    TS_ASSERT_DELTA(clip[0]/clip[3],0,.00001f);TS_ASSERT_DELTA(clip[1]/clip[3],0,.00001f);TS_ASSERT_DELTA(clip[3],distance,.00001f);
    if(distance==.5f)TS_ASSERT_DELTA(clip[2]/clip[3],0,.00002f);if(distance==1200)TS_ASSERT_DELTA(clip[2]/clip[3],1,.00002f);
   }
  }
  TS_ASSERT(!preparePointShadowViews(light,100,50,512,views,error));TS_ASSERT_EQUALS(views.width,1536U);
  TS_ASSERT(!preparePointShadowViews(light,.5f,1200,510,views,error));TS_ASSERT_EQUALS(views.width,1536U);
  TS_ASSERT(preparePointShadowViews(light,.5f,1200,544,views,error));TS_ASSERT_EQUALS(views.width,1632U);TS_ASSERT_EQUALS(views.faces[5].right,1624U);
 }
 void testLocalShadowAndCastConstantsPreserveUnwrittenScratchWords() {
  using namespace Reevengi::HD;Common::Array<byte> scratch,light,cast;Common::String error;scratch.resize(32);memset(scratch.data(),0xcd,32);const float position[]={1,2,3},direction[]={0,-1,0};
  TS_ASSERT(prepareLocalShadowLightConstants(position,nullptr,200,scratch,light,error));TS_ASSERT_EQUALS(READ_LE_FLOAT32(light.data()+12),.005f);TS_ASSERT_EQUALS(READ_LE_UINT32(light.data()+16),0xcdcdcdcdU);
  TS_ASSERT_EQUALS(READ_LE_FLOAT32(light.data()+20),0);TS_ASSERT(prepareLocalShadowLightConstants(position,direction,200,scratch,light,error));TS_ASSERT_EQUALS(READ_LE_FLOAT32(light.data()+24),-1);
  const auto valid=light;TS_ASSERT(!prepareLocalShadowLightConstants(position,direction,0,scratch,light,error));TS_ASSERT(light==valid);
  scratch.resize(16);TS_ASSERT(prepareShadowCastConstants(2,3,.125f,scratch,cast,error));TS_ASSERT_EQUALS(READ_LE_FLOAT32(cast.data()+8),.125f);TS_ASSERT_EQUALS(READ_LE_UINT32(cast.data()+12),0xcdcdcdcdU);
  TS_ASSERT(!prepareShadowCastConstants(2,3,2,scratch,cast,error));TS_ASSERT_EQUALS(READ_LE_FLOAT32(cast.data()+8),.125f);
 }
};
