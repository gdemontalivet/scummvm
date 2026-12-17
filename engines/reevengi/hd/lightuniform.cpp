/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/lightuniform.h"
#include "common/endian.h"
namespace Reevengi { namespace HD {
static float shConstant(uint32 bits){float value;memcpy(&value,&bits,4);return value;}
// Keep the original float32 products separate from following additions/FMA.
static float shProduct(float a,float b){volatile float product=a*b;return product;}
static bool shFinite(float value){return value>=-1000000&&value<=1000000;}
static bool shVector(const float *values){if(!values)return false;for(uint i=0;i<3;++i)if(!shFinite(values[i]))return false;return true;}
bool prepareHemisphereSH(const float direction[3],const float color[3],const float reverse[3],ShaderSHCoefficients &coefficients,Common::String &error){
	error="Invalid original hemisphere SH input";if(!shVector(direction)||!shVector(color)||!shVector(reverse))return false;
	ShaderSHCoefficients result;const float basis[]={shProduct(direction[1],shConstant(0xc0447a8c)),shProduct(direction[2],shConstant(0x40447a8c)),shProduct(direction[0],shConstant(0xc0447a8c))};
	for(uint c=0;c<3;++c){const float difference=shProduct(color[c]-reverse[c],.5f);result.channel[c][0]=shProduct(color[c]+reverse[c],shConstant(0x402a27d5));for(uint i=0;i<3;++i)result.channel[c][i+1]=shProduct(difference,basis[i]);}
	coefficients=result;error.clear();return true;
}
bool prepareDirectionalSH(const float direction[3],const float color[3],ShaderSHCoefficients &coefficients,Common::String &error){
	error="Invalid original directional SH input";if(!shVector(direction)||!shVector(color))return false;
	const float x=direction[0],y=direction[1],z=direction[2];float basis[9];basis[0]=shConstant(0x3f558759);
	basis[1]=shProduct(y,shConstant(0xbefa2a2c));basis[2]=shProduct(z,shConstant(0x3efa2a2c));basis[3]=shProduct(x,shConstant(0xbefa2a2c));
	basis[4]=shProduct(shProduct(y,x),shConstant(0x3f8c314f));basis[5]=shProduct(shProduct(y,shConstant(0xbf8c314f)),z);
	basis[6]=shProduct(shProduct(z,shConstant(0x3f723896)),z)-shConstant(0x3ea17b0f);basis[7]=shProduct(shProduct(x,shConstant(0xbf8c314f)),z);
	basis[8]=shProduct(shProduct(x,x)-shProduct(y,y),shConstant(0x3f0bd89d));ShaderSHCoefficients result;
	for(uint c=0;c<3;++c){result.channel[c][0]=shProduct(color[c],basis[0]);for(uint i=1;i<9;++i)result.channel[c][i]=shProduct(shProduct(basis[i],color[c]),shConstant(0x403d3c19));}
	coefficients=result;error.clear();return true;
}
bool prepareAmbientShaderConstants(const AmbientShaderInputs &input,const Common::Array<byte> &scratch,Common::Array<byte> &constants,Common::String &error){
	error="Invalid original ambient shader inputs or scratch";
	if(scratch.size()!=160||!shVector(input.color)||!shFinite(input.lightMapMask)||!shFinite(input.environmentMask)||!shFinite(input.lightMask[0])||!shFinite(input.lightMask[1])||!shFinite(input.threshold)||!shFinite(input.halfLambert)||!(input.lightingLogRange>0&&input.lightingLogRange<=1000000))return false;
	ShaderSHCoefficients coefficients=input.sh;
	if(!input.hasSH){coefficients=ShaderSHCoefficients();for(uint c=0;c<3;++c)coefficients.channel[c][0]=input.color[c];}
	for(const auto &channel:coefficients.channel)for(float value:channel)if(!shFinite(value))return false;
	Common::Array<byte> result=scratch;const float prefix[]={input.color[0],input.color[1],input.color[2],input.lightMapMask,input.environmentMask,input.lightMask[0],input.lightMask[1],input.threshold};
	for(uint i=0;i<8;++i)WRITE_LE_FLOAT32(result.data()+i*4,prefix[i]);
	for(uint c=0;c<3;++c){const auto &s=coefficients.channel[c];const float a[]={shProduct(s[3],shConstant(0xbea6c6bd)),shProduct(s[1],shConstant(0xbea6c6bd)),shProduct(s[2],shConstant(0x3ea6c6bd)),shProduct(s[0],shConstant(0x3e906eba))-shProduct(s[6],shConstant(0x3da17b00))};
		const float b[]={shProduct(s[4],shConstant(0x3e8bd8a0)),shProduct(s[5],shConstant(0xbe8bd8a0)),shProduct(s[6],shConstant(0x3e723880)),shProduct(s[7],shConstant(0xbe8bd8a0))};
		for(uint i=0;i<4;++i){WRITE_LE_FLOAT32(result.data()+(8+c*4+i)*4,a[i]);WRITE_LE_FLOAT32(result.data()+(20+c*4+i)*4,b[i]);}
		WRITE_LE_FLOAT32(result.data()+(32+c)*4,shProduct(s[8],shConstant(0x3e0bd8a0)));
	}
	WRITE_LE_FLOAT32(result.data()+35*4,1);WRITE_LE_FLOAT32(result.data()+36*4,1.f/input.lightingLogRange);WRITE_LE_FLOAT32(result.data()+37*4,input.halfLambert);
	constants=result;error.clear();return true;
}
bool preparePointSH(const float position[3],const float color[3],float start,float end,const float sample[4],ShaderSHCoefficients &coefficients,Common::String &error){
	error="Invalid original point SH input";
	if(!shVector(position)||!shVector(color)||!shVector(sample)||!(sample[3]>=0&&sample[3]<=1000000)||!(start>=0&&end>start&&end<=1000000))return false;
	float direction[3];for(uint i=0;i<3;++i)direction[i]=position[i]-sample[i];
	const float distance=sqrtf(direction[0]*direction[0]+direction[1]*direction[1]+direction[2]*direction[2]);
	if(distance<1.1920928955078125e-7f){direction[0]=1;direction[1]=direction[2]=0;}
	else {const float inverse=1.f/distance;for(float &value:direction)value*=inverse;}
	const float surface=distance-sample[3];ShaderSHCoefficients result;
	if(surface<=end){const float gain=surface<start ? 1 : CLIP(1-(surface-start)/(end-start),0.f,1.f);float attenuated[3];for(uint i=0;i<3;++i)attenuated[i]=color[i]*gain;
		if(!prepareDirectionalSH(direction,attenuated,result,error))return false;}
	coefficients=result;error.clear();return true;
}
bool prepareSpotSH(const float position[3],const float direction[3],const float color[3],float start,float end,
		float cone,float spread,const float sample[4],ShaderSHCoefficients &coefficients,Common::String &error){
	error="Invalid original spot SH input";
	if(!shVector(position)||!shVector(direction)||!shVector(color)||!shVector(sample)||!(sample[3]>=0&&sample[3]<=1000000)||
		!(start>=0&&end>start&&end<=1000000)||!(cone>=0&&cone<=360&&spread>=0&&spread<=cone))return false;
	float outgoing[3];for(uint i=0;i<3;++i)outgoing[i]=sample[i]-position[i];
	const float distance=sqrtf(outgoing[1]*outgoing[1]+outgoing[0]*outgoing[0]+outgoing[2]*outgoing[2]);
	if(distance>=1.1920928955078125e-7f){const float inverse=1.f/distance;for(float &value:outgoing)value*=inverse;}
	ShaderSHCoefficients result;const float surface=distance-sample[3];
	if(surface<=end){
		const float cosine=outgoing[1]*direction[1]+outgoing[0]*direction[0]+outgoing[2]*direction[2];
		const float halfDegrees=shConstant(0x3c0efa36); // Source c8af70.
		const float inner=cosf((cone-spread)*halfDegrees),outer=cosf(cone*halfDegrees);
		if(cosine>=outer){
			float gain=surface<start ? 1 : 1-(surface-start)/(end-start);
			if(cosine<inner)gain*=1-(cosine-inner)/(outer-inner);
			float toward[3],attenuated[3];for(uint i=0;i<3;++i){toward[i]=-outgoing[i];attenuated[i]=color[i]*gain;}
			if(!prepareDirectionalSH(toward,attenuated,result,error))return false;
		}
	}
	coefficients=result;error.clear();return true;
}
void evaluateDiffuseSH(const ShaderSHCoefficients &sh,const float n[3],float color[3]){
	const float x=n[0],y=n[1],z=n[2];
	for(uint c=0;c<3;++c){const float *s=sh.channel[c];
		color[c]=MAX(0.f, s[3]*shConstant(0xbea6c6bd)*x+s[1]*shConstant(0xbea6c6bd)*y+s[2]*shConstant(0x3ea6c6bd)*z+
			s[0]*shConstant(0x3e906eba)-s[6]*shConstant(0x3da17b00)+s[4]*shConstant(0x3e8bd8a0)*x*y+
			s[5]*shConstant(0xbe8bd8a0)*y*z+s[6]*shConstant(0x3e723880)*z*z+s[7]*shConstant(0xbe8bd8a0)*z*x+s[8]*shConstant(0x3e0bd8a0)*(x*x-y*y));
	}
}
} }
