/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinrootloop.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
float add(float a,float b){volatile float v=a+b;return v;}
float sub(float a,float b){volatile float v=a-b;return v;}
float mul(float a,float b){volatile float v=a*b;return v;}
bool finite(float v){return std::isfinite(v)&&fabsf(v)<1e12f;}
bool vec(const Math::Vector3d &p){return finite(p.x())&&finite(p.y())&&finite(p.z());}
bool quat(const Math::Vector4d &q){return finite(q.x())&&finite(q.y())&&finite(q.z())&&finite(q.w());}
Math::Vector4d product(const Math::Vector4d&a,const Math::Vector4d&b){return Math::Vector4d(
 sub(add(add(mul(a.x(),b.w()),mul(a.w(),b.x())),mul(a.y(),b.z())),mul(a.z(),b.y())),
 sub(add(add(mul(a.y(),b.w()),mul(a.w(),b.y())),mul(a.z(),b.x())),mul(a.x(),b.z())),
 sub(add(add(mul(a.z(),b.w()),mul(a.w(),b.z())),mul(a.x(),b.y())),mul(a.y(),b.x())),
 sub(sub(sub(mul(a.w(),b.w()),mul(a.x(),b.x())),mul(a.y(),b.y())),mul(a.z(),b.z())));}
Math::Vector3d rotate(const float r[3][3],const Math::Vector3d&p,bool delta){Math::Vector3d out;for(uint i=0;i<3;++i)out.getData()[i]=delta?add(add(mul(r[i][2],p.z()),add(mul(r[i][1],p.y()),mul(r[i][0],p.x()))),0.f):add(add(add(mul(r[i][1],p.y()),mul(r[i][0],p.x())),mul(r[i][2],p.z())),0.f);return out;}
}
bool wrapCabinMotionRoots(MotionRootState &state,const Math::Vector3d &loopPosition,const Math::Vector4d &loopRotation,bool reverse,uint count,Common::String &error){
 if(!count){error.clear();return true;}if(count>100000||!vec(state.previousPosition)||!vec(loopPosition)||!quat(state.previousRotation)||!quat(loopRotation)){error="Cabin loop root pose is malformed or unbounded";return false;}
 auto s=state;Math::Vector4d q=loopRotation;
 if(!reverse){const float norm=add(add(mul(q.w(),q.w()),mul(q.z(),q.z())),add(mul(q.x(),q.x()),mul(q.y(),q.y())));if(!(norm>0)||!finite(norm)){error="Unsupported zero/singular loop root inverse";return false;}volatile float inverse=1.f/norm;q=Math::Vector4d(-mul(q.x(),inverse),-mul(q.y(),inverse),-mul(q.z(),inverse),mul(q.w(),inverse));}
 const float x=add(q.x(),q.x()),y=add(q.y(),q.y()),z=add(q.z(),q.z());
 const float r[3][3]={
 {sub(1,add(mul(z,q.z()),mul(y,q.y()))),sub(mul(y,q.x()),mul(z,q.w())),add(mul(z,q.x()),mul(y,q.w()))},
 {add(mul(y,q.x()),mul(z,q.w())),sub(1,add(mul(z,q.z()),mul(x,q.x()))),sub(mul(z,q.y()),mul(x,q.w()))},
 {sub(mul(z,q.x()),mul(y,q.w())),add(mul(z,q.y()),mul(x,q.w())),sub(1,add(mul(y,q.y()),mul(x,q.x())))}};
 Math::Vector3d delta=loopPosition,correction;
 if(!reverse)for(uint k=0;k<3;++k)s.previousPosition.getData()[k]=sub(s.previousPosition.getData()[k],delta.getData()[k]);
 for(uint i=0;i<count;++i){s.previousPosition=rotate(r,s.previousPosition,false);
  if(reverse || i)for(uint k=0;k<3;++k)correction.getData()[k]=reverse?add(correction.getData()[k],delta.getData()[k]):sub(correction.getData()[k],delta.getData()[k]);
  delta=rotate(r,delta,true);s.previousRotation=product(q,s.previousRotation);
  if(!vec(s.previousPosition)||!vec(delta)||!vec(correction)||!quat(s.previousRotation)){error="Cabin loop root arithmetic overflow";return false;}
 }
 for(uint k=0;k<3;++k)s.previousPosition.getData()[k]=add(correction.getData()[k],s.previousPosition.getData()[k]);
 state=s;error.clear();return true;
}
} }
