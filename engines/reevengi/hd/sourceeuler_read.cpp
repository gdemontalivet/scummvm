/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sourceeuler.h"
#include "sourceworld.h"
#include <cmath>
#include <cstring>
namespace Reevengi { namespace HD {
namespace {
float negative(float value){uint32 bits;memcpy(&bits,&value,4);bits^=0x80000000U;memcpy(&value,&bits,4);return value;}
float angle(float y,float x){return float(atan2l(static_cast<long double>(y),static_cast<long double>(x)));}
}
bool sourceEuler78D2B0(uint32 order,const Math::Vector4d&q,Math::Vector3d&out,Common::String&error){
 // The actual78CE50 actor constructor selects order4. Other inverse
 //orders have separate6C3xxx owners; never use a host Euler convention.
 if((order&0xffff)!=4){error="Source Euler reader requires actual actor order4";return false;}
 SourceActorWorldState local;memcpy(local.quaternion,q.getData(),16);
 //78D2B0 expands the SAME scalar quaternion matrix as78DFE0. This is
 //a local temporary; it never publishes actor70/B0 or physical bones.
 if(!sourceLocalMatrix78DFE0(local,error))return false;
 SourceEulerMatrix matrix;memcpy(matrix.words,local.local.words,sizeof(matrix.words));return sourceMatrixEuler6C41F0(matrix,out,error);
}
bool sourceMatrixEuler6C41F0(const SourceEulerMatrix&matrix,Math::Vector3d&out,Common::String&error){
 const float*m=matrix.words;Math::Vector3d result;
 // Literal6C41F0: float-rounded x87 atan2 then SSE sign flips, CRT
 //__libm_sse2_asinf, strict +/-1 gates, and original gimbal branches.
 if(m[9]<1.f){
  if(m[9]>-1.f){result.y()=negative(angle(negative(m[8]),m[10]));result.x()=negative(asinf(m[9]));result.z()=negative(angle(negative(m[1]),m[5]));}
  else{result.x()=1.5707963705062866f;result.z()=angle(m[8],m[0]);}
 }else{result.x()=-1.5707963705062866f;result.z()=negative(angle(m[2],m[0]));}
 for(uint i=0;i<3;++i)if(!std::isfinite(result.getData()[i])){error="Nonfinite source Euler read result";return false;}
 out=result;error.clear();return true;
}
bool sourceYaw78DF50(uint32 order,const Math::Vector4d&q,float yaw,SourcePackedTrigBackend backend,Math::Vector4d&out,Common::String&error){
 Math::Vector3d angles;if(!sourceEuler78D2B0(order,q,angles,error))return false;
 angles.y()=yaw;return sourceEuler78D510(order,angles,backend,out,error);
}
} }
