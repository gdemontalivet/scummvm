/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sourceeuler-body-extension.h"
#include <cmath>
#include <cstring>
namespace Reevengi { namespace HD { namespace {
struct F4 {float v[4]={};};
static float add(float a,float b){volatile float x=a+b;return x;}
static float sub(float a,float b){volatile float x=a-b;return x;}
static float mul(float a,float b){volatile float x=a*b;return x;}
static float divide(float a,float b){volatile float x=a/b;return x;}
static float flip(float v,uint32 mask){uint32 b;memcpy(&b,&v,4);b^=mask;memcpy(&v,&b,4);return v;}
static F4 scalar(float x){F4 r;r.v[0]=x;return r;}
static F4 load(const float*p){F4 r;memcpy(r.v,p,16);return r;}
static void store(float*p,F4 a){memcpy(p,a.v,16);}
static F4 bitXor(F4 a,F4 b){for(uint i=0;i<4;++i){uint32 n;memcpy(&n,b.v+i,4);a.v[i]=flip(a.v[i],n);}return a;}
static F4 unpackLow(F4 a,F4 b){F4 r;r.v[0]=a.v[0];r.v[1]=b.v[0];r.v[2]=a.v[1];r.v[3]=b.v[1];return r;}
static F4 shuffle(F4 a,F4 b,uint imm){F4 r;r.v[0]=a.v[imm&3];r.v[1]=a.v[(imm>>2)&3];r.v[2]=b.v[(imm>>4)&3];r.v[3]=b.v[(imm>>6)&3];return r;}
static F4 constant(uint32 address){F4 r;if(address==0xc227b0)r.v[0]=flip(0,0x80000000U);else if(address==0xc228e0)r.v[3]=1;return r;}
static float legacySine(float value){
 const float scaled=mul(value,.31830987334251404f),base=std::floor(scaled),fraction=sub(scaled,base);
 int whole=int(base);if(fraction>.5f||(fraction==.5f&&(whole&1)))++whole;
 const float n=float(whole);float r=sub(value,mul(n,3.140625f));r=sub(r,mul(n,.0009675025939941406f));r=sub(r,mul(n,1.5099067240953445e-7f));
 const float precise=sub(r,mul(n,5.126688136514179e-12f)),square=mul(r,r);
 float result=add(mul(2.6079999315697933e-6f,square),-.0001981069945031777f);
 result=add(mul(result,square),.008333074860274792f);result=add(mul(result,square),-.16666658222675323f);
 result=add(mul(mul(result,square),precise),precise);return flip(result,uint32(whole)<<31);
}
static float modernSine(float value){
 const float a=std::fabs(value);const float roundWord=add(mul(a,.31830987334251404f),12582912.f);const float n=sub(roundWord,12582912.f);
 uint32 roundBits;memcpy(&roundBits,&roundWord,4);float r=sub(a,mul(n,3.140625f));r=sub(r,mul(n,.0009675025939941406f));r=sub(r,mul(n,1.5099067240953445e-7f));r=sub(r,mul(n,5.126688136514179e-12f));
 const float square=mul(r,r);r=flip(r,roundBits<<31);float p=add(mul(2.605780537123792e-6f,square),-.00019809602235909551f);
 p=add(mul(p,square),.008333062753081322f);p=add(mul(p,square),-.16666659712791443f);
 const float answer=add(r,mul(mul(square,p),r));uint32 sign;memcpy(&sign,&value,4);return flip(answer,sign&0x80000000U);
}
static float sine(float v,SourcePackedTrigBackend b){return b==kSourceLegacyPacked?legacySine(v):modernSine(v);}
static F4 packedXY(float x,float y,SourcePackedTrigBackend b){F4 r;r.v[0]=sine(add(x,0),b);r.v[1]=sine(add(x,1.5707963705062866f),b);r.v[2]=sine(add(y,0),b);r.v[3]=sine(add(y,1.5707963705062866f),b);return r;}
static F4 scalarPair(float z,SourcePackedTrigBackend b){F4 r;if(std::fabs(z)<.0001220703125f){r.v[0]=z;r.v[1]=sub(1,mul(mul(std::fabs(z),std::fabs(z)),.5f));}else{r.v[0]=sine(z,b);r.v[1]=sine(add(std::fabs(z),1.5707963705062866f),b);r.v[2]=sine(0,b);r.v[3]=sine(0,b);}return r;}
static SourceEulerMatrix matrix(uint order,const float*e,SourcePackedTrigBackend backend){
 float t[56]={};F4 xmm0,xmm1,xmm2,xmm3,xmm4,xmm5,xmm6,xmm7;
 switch(order){
#include "eulersetter-matrix.inc"
 }
 SourceEulerMatrix m;memcpy(m.words,t+32,16);store(m.words+4,xmm6);store(m.words+8,xmm7);store(m.words+12,xmm0);return m;
}
static Math::Vector4d quaternion(const SourceEulerMatrix&m){const float *r=m.words;float q[4]={};
 const float trace=add(add(r[5],r[0]),r[10]);
 if(trace>0){const float root=std::sqrt(add(trace,1)),ratio=divide(.5f,root);q[3]=mul(root,.5f);q[0]=mul(sub(r[6],r[9]),ratio);q[1]=mul(sub(r[8],r[2]),ratio);q[2]=mul(sub(r[1],r[4]),ratio);}
 else{uint i=r[0]<r[5]?1:0;if(r[4*i+i]<r[10])i=2;static const uint next[]={1,2,0};const uint j=next[i],k=next[j];const float root=std::sqrt(add(sub(sub(r[i*4+i],r[j*4+j]),r[k*4+k]),1)),ratio=divide(.5f,root);q[i]=mul(root,.5f);q[3]=mul(sub(r[j*4+k],r[k*4+j]),ratio);q[j]=mul(add(r[i*4+j],r[j*4+i]),ratio);q[k]=mul(add(r[i*4+k],r[k*4+i]),ratio);}
 if(q[3]<0)for(float&v:q)v=mul(-1,v);return Math::Vector4d(q[0],q[1],q[2],q[3]);
}
} // anonymous
bool sourceEuler78D510(uint32 orderWord,const Math::Vector3d&angles,SourcePackedTrigBackend backend,Math::Vector4d&out,Common::String&error,SourceEulerMatrix*temporary){
 const uint order=orderWord&0xffff;error="Unsupported original Euler order or packed-trig backend";if(order>5||(backend!=kSourceLegacyPacked&&backend!=kSourceModernPacked))return false;
 const float e[]={angles.x(),angles.y(),angles.z()};error="Euler angles require finite source fast-domain packed lanes";
 for(float v:e)if(!std::isfinite(v))return false;
 for(uint i=0;i<2;++i)if(std::fabs(add(e[i],0))>10000.f||std::fabs(add(e[i],1.5707963705062866f))>10000.f)return false;
 if(std::fabs(e[2])>=.0001220703125f&&add(std::fabs(e[2]),1.5707963705062866f)>10000.f)return false;
 const auto m=matrix(order,e,backend);const auto q=quaternion(m);for(uint i=0;i<4;++i)if(!std::isfinite(q.getData()[i])){error="Nonfinite source Euler quaternion";return false;}
 out=q;if(temporary)*temporary=m;error.clear();return true;
}
bool sourceEulerBodyTrig(const Math::Vector3d &angles,SourcePackedTrigBackend backend,SourceBodyTrig &out,Common::String &error){
 error="Unsupported body packed-trig backend";if(backend!=kSourceLegacyPacked&&backend!=kSourceModernPacked)return false;
 const float e[]={angles.x(),angles.y(),angles.z()};error="Body angles require finite source fast-domain packed lanes";
 for(float v:e)if(!std::isfinite(v))return false;
 for(uint i=0;i<2;++i)if(std::fabs(add(e[i],0))>10000.f||std::fabs(add(e[i],1.5707963705062866f))>10000.f)return false;
 if(std::fabs(e[2])>=.0001220703125f&&add(std::fabs(e[2]),1.5707963705062866f)>10000.f)return false;
 SourceBodyTrig value;const auto xy=packedXY(e[0],e[1],backend),z=scalarPair(e[2],backend);memcpy(value.xy,xy.v,16);memcpy(value.z,z.v,16);out=value;error.clear();return true;
}
} }
