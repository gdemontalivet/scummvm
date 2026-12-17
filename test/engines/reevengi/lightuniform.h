#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "math/vector3d.h"
#include "engines/reevengi/hd/lightuniform.h"
class HDLightUniformTestSuite:public CxxTest::TestSuite {
	uint32 bits(float value){uint32 b;memcpy(&b,&value,4);return b;}
public:
	void testSpotSHUsesSourceConeSpreadDistanceAndDirection(){
		using namespace Reevengi::HD;const float position[]={0,0,0},axis[]={0,0,1},color[]={1,.5f,.25f},toward[]={0,0,-1};
		float sample[]={0,0,100,0};ShaderSHCoefficients spot,expected;Common::String error;
		TS_ASSERT(prepareSpotSH(position,axis,color,50,150,90,30,sample,spot,error));const float half[]={.5f,.25f,.125f};
		TS_ASSERT(prepareDirectionalSH(toward,half,expected,error));for(uint c=0;c<3;++c)for(uint i=0;i<9;++i)TS_ASSERT_DELTA(spot.channel[c][i],expected.channel[c][i],.000001f);
		sample[3]=50;TS_ASSERT(prepareSpotSH(position,axis,color,50,150,90,30,sample,spot,error));TS_ASSERT(prepareDirectionalSH(toward,color,expected,error));TS_ASSERT_DELTA(spot.channel[0][0],expected.channel[0][0],.000001f);
		sample[3]=0;sample[2]=-100;TS_ASSERT(prepareSpotSH(position,axis,color,50,150,90,30,sample,spot,error));for(const auto &channel:spot.channel)for(float value:channel)TS_ASSERT_EQUALS(value,0);
		// In the cone's penumbra: direction is inside the outer45 degrees,
		// outside the inner30 degrees, with the source cosine-linear blend.
		sample[0]=60;sample[2]=80;TS_ASSERT(prepareSpotSH(position,axis,color,0,200,90,30,sample,spot,error));
		const float gain=.5f*(1-(.8f-cosf(float(M_PI/6)))/(cosf(float(M_PI/4))-cosf(float(M_PI/6))));
		const float tilted[]={-.6f,0,-.8f},tinted[]={gain,gain*.5f,gain*.25f};TS_ASSERT(prepareDirectionalSH(tilted,tinted,expected,error));for(uint c=0;c<3;++c)for(uint i=0;i<9;++i)TS_ASSERT_DELTA(spot.channel[c][i],expected.channel[c][i],.000002f);
		spot.channel[0][0]=123;TS_ASSERT(!prepareSpotSH(position,axis,color,150,150,90,30,sample,spot,error));TS_ASSERT_EQUALS(spot.channel[0][0],123);
	}
	void testPointSHUsesSourceStartEndRadiusAndCoincidentPositiveXFallback(){
		using namespace Reevengi::HD;const float position[]={100,0,0},color[]={1,.5f,.25f};float sample[]={0,0,0,0};ShaderSHCoefficients point,directional;Common::String error;const float direction[]={1,0,0},half[]={.5f,.25f,.125f};
		TS_ASSERT(preparePointSH(position,color,50,150,sample,point,error));TS_ASSERT(prepareDirectionalSH(direction,half,directional,error));for(uint c=0;c<3;++c)for(uint i=0;i<9;++i)TS_ASSERT_EQUALS(point.channel[c][i],directional.channel[c][i]);
		sample[3]=50;TS_ASSERT(preparePointSH(position,color,50,150,sample,point,error));TS_ASSERT(prepareDirectionalSH(direction,color,directional,error));TS_ASSERT_EQUALS(point.channel[0][0],directional.channel[0][0]);
		sample[0]=100;sample[3]=0;TS_ASSERT(preparePointSH(position,color,50,150,sample,point,error));TS_ASSERT_EQUALS(point.channel[0][3],directional.channel[0][3]);
		sample[0]=-100;TS_ASSERT(preparePointSH(position,color,50,150,sample,point,error));for(const auto &channel:point.channel)for(float value:channel)TS_ASSERT_EQUALS(value,0.f);
		point.channel[0][0]=123;TS_ASSERT(!preparePointSH(position,color,150,150,sample,point,error));TS_ASSERT_EQUALS(point.channel[0][0],123.f);
	}
	void testDiffuseSHEvaluationMatchesPackedAmbientPolynomial(){
		using namespace Reevengi::HD;AmbientShaderInputs input;input.hasSH=true;input.lightingLogRange=16;for(uint c=0;c<3;++c)for(uint i=0;i<9;++i)input.sh.channel[c][i]=(i+1)*(c+1)*.01f;
		Common::Array<byte> scratch,packed;scratch.resize(160);memset(scratch.data(),0,160);Common::String error;TS_ASSERT(prepareAmbientShaderConstants(input,scratch,packed,error));
		for(const auto &normal:{Math::Vector3d(0,1,0),Math::Vector3d(1,0,0),Math::Vector3d(.6f,0,.8f)}){float rgb[3];evaluateDiffuseSH(input.sh,normal.getData(),rgb);for(uint c=0;c<3;++c){const uint a=8+c*4,b=20+c*4;const float x=normal.x(),y=normal.y(),z=normal.z();const float expected=MAX(0.f,READ_LE_FLOAT32(packed.data()+(a+0)*4)*x+READ_LE_FLOAT32(packed.data()+(a+1)*4)*y+READ_LE_FLOAT32(packed.data()+(a+2)*4)*z+READ_LE_FLOAT32(packed.data()+(a+3)*4)+READ_LE_FLOAT32(packed.data()+(b+0)*4)*x*y+READ_LE_FLOAT32(packed.data()+(b+1)*4)*y*z+READ_LE_FLOAT32(packed.data()+(b+2)*4)*z*z+READ_LE_FLOAT32(packed.data()+(b+3)*4)*z*x+READ_LE_FLOAT32(packed.data()+(32+c)*4)*(x*x-y*y));TS_ASSERT_DELTA(rgb[c],expected,.000001f);}}
	}
	void testHemisphereUsesUnnormalizedDirectionAndSeparateUpperLowerColors(){
		using namespace Reevengi::HD;const float direction[]={0,1,0},color[]={1,.5f,.25f},reverse[]={0,.125f,.25f};ShaderSHCoefficients sh;Common::String error;
		TS_ASSERT(prepareHemisphereSH(direction,color,reverse,sh,error));TS_ASSERT_EQUALS(bits(sh.channel[0][0]),0x402a27d5U);TS_ASSERT_EQUALS(bits(sh.channel[0][1]),0xbfc47a8cU);TS_ASSERT_EQUALS(bits(sh.channel[0][3]),0x80000000U);
		for(uint c=0;c<3;++c)for(uint i=4;i<9;++i)TS_ASSERT_EQUALS(bits(sh.channel[c][i]),0U);
		TS_ASSERT_EQUALS(sh.channel[2][1],0.f);const float twice[]={0,2,0};ShaderSHCoefficients doubled;TS_ASSERT(prepareHemisphereSH(twice,color,reverse,doubled,error));TS_ASSERT_EQUALS(doubled.channel[0][1],sh.channel[0][1]*2);TS_ASSERT_EQUALS(doubled.channel[0][0],sh.channel[0][0]);
	}
	void testDirectionalRetainsDegreeZeroAndQuadraticTerms(){
		using namespace Reevengi::HD;const float direction[]={0,0,0},color[]={1,2,0};ShaderSHCoefficients sh;Common::String error;TS_ASSERT(prepareDirectionalSH(direction,color,sh,error));
		TS_ASSERT_EQUALS(bits(sh.channel[0][0]),0x3f558759U);TS_ASSERT_EQUALS(sh.channel[1][0],sh.channel[0][0]*2);TS_ASSERT(sh.channel[0][6]<0);TS_ASSERT_EQUALS(sh.channel[1][6],sh.channel[0][6]*2);TS_ASSERT_EQUALS(sh.channel[0][8],0.f);TS_ASSERT_EQUALS(sh.channel[2][0],0.f);
	}
	void testAbsentSHUsesSuppliedAmbientAndPreservesUnwrittenScratchWords(){
		using namespace Reevengi::HD;AmbientShaderInputs input;input.color[0]=1;input.color[1]=2;input.color[2]=4;input.lightMapMask=.25f;input.environmentMask=.5f;input.lightMask[0]=.75f;input.lightMask[1]=.125f;input.threshold=.01f;input.lightingLogRange=16;input.halfLambert=.5f;
		Common::Array<byte> data;data.resize(160);memset(data.data(),0xcd,160);Common::String error;TS_ASSERT(prepareAmbientShaderConstants(input,data,data,error));
		TS_ASSERT_EQUALS(READ_LE_FLOAT32(data.data()+12),.25f);TS_ASSERT_EQUALS(READ_LE_FLOAT32(data.data()+16),.5f);TS_ASSERT_EQUALS(READ_LE_FLOAT32(data.data()+20),.75f);TS_ASSERT_EQUALS(READ_LE_FLOAT32(data.data()+24),.125f);
		TS_ASSERT_EQUALS(READ_LE_UINT32(data.data()+11*4),0x3e906ebaU);TS_ASSERT_EQUALS(READ_LE_FLOAT32(data.data()+15*4),READ_LE_FLOAT32(data.data()+11*4)*2);TS_ASSERT_EQUALS(READ_LE_FLOAT32(data.data()+19*4),READ_LE_FLOAT32(data.data()+11*4)*4);
		TS_ASSERT_EQUALS(READ_LE_FLOAT32(data.data()+35*4),1.f);TS_ASSERT_EQUALS(READ_LE_FLOAT32(data.data()+36*4),.0625f);TS_ASSERT_EQUALS(READ_LE_FLOAT32(data.data()+37*4),.5f);TS_ASSERT_EQUALS(READ_LE_UINT32(data.data()+38*4),0xcdcdcdcdU);TS_ASSERT_EQUALS(READ_LE_UINT32(data.data()+39*4),0xcdcdcdcdU);
	}
	void testSHOverridesOnlyIrradianceAndFailuresKeepEveryPublishedByte(){
		using namespace Reevengi::HD;AmbientShaderInputs input;input.hasSH=true;input.lightingLogRange=8;input.sh.channel[0][0]=1;input.sh.channel[1][8]=2;Common::Array<byte> scratch,out;scratch.resize(160);memset(scratch.data(),0x5a,160);Common::String error;
		TS_ASSERT(prepareAmbientShaderConstants(input,scratch,out,error));TS_ASSERT_EQUALS(READ_LE_FLOAT32(out.data()),0.f);TS_ASSERT_EQUALS(READ_LE_UINT32(out.data()+11*4),0x3e906ebaU);TS_ASSERT_EQUALS(READ_LE_UINT32(out.data()+33*4),0x3e8bd8a0U);auto previous=out;
		for(uint test=0;test<4;++test){auto bad=input;auto shortScratch=scratch;if(test==0)shortScratch.pop_back();if(test==1)bad.lightingLogRange=0;if(test==2)bad.environmentMask=1e30f;if(test==3){uint32 nan=0x7fc12345;memcpy(&bad.sh.channel[2][8],&nan,4);}TS_ASSERT(!prepareAmbientShaderConstants(bad,shortScratch,out,error));TS_ASSERT_EQUALS(out,previous);}
		ShaderSHCoefficients retained;retained.channel[2][8]=123;const float valid[]={0,1,0},invalid[]={0,1e30f,0};TS_ASSERT(!prepareHemisphereSH(valid,valid,invalid,retained,error));TS_ASSERT_EQUALS(retained.channel[2][8],123.f);TS_ASSERT(!prepareDirectionalSH(invalid,valid,retained,error));TS_ASSERT_EQUALS(retained.channel[2][8],123.f);
	}
};
