/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinordinarypose.h"
#include "math/quat.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
float add(float a,float b){volatile float v=a+b;return v;}
float sub(float a,float b){volatile float v=a-b;return v;}
float mul(float a,float b){volatile float v=a*b;return v;}
float lerp(float a,float b,float w){return add(mul(sub(b,a),w),a);}
float weight(const MotionRefreshReader&r){float v;memcpy(&v,&r.words[3],4);return v;}
bool number(float f){return std::isfinite(f)&&fabsf(f)<1e12f;}
bool fail(Common::String&e,const char*s){e=s;return false;}
}
bool cabinBindQuaternion(const Math::Matrix4&m,Math::Vector4d&out,Common::String&e){
 for(uint i=0;i<16;++i)if(!number(m.getData()[i]))return fail(e,"Cabin original local bind matrix is nonfinite/unbounded");Math::Vector4d q;float trace=add(add(m(0,0),m(1,1)),m(2,2));
 if(trace>0){volatile float s=sqrtf(add(trace,1));volatile float reciprocal=.5f/s;q.w()=mul(s,.5f);q.x()=mul(sub(m(2,1),m(1,2)),reciprocal);q.y()=mul(sub(m(0,2),m(2,0)),reciprocal);q.z()=mul(sub(m(1,0),m(0,1)),reciprocal);}
 else{uint a=m(0,0)<m(1,1)?1:0;if(m(a,a)<=m(2,2)&&m(2,2)!=m(a,a))a=2;uint b=(a+1)%3,c=(b+1)%3;volatile float s=sqrtf(add(sub(sub(m(a,a),m(b,b)),m(c,c)),1));if(!(s>0))return fail(e,"Cabin source bind quaternion extraction is singular");volatile float reciprocal=.5f/s;q.getData()[a]=mul(s,.5f);q.w()=mul(sub(m(c,b),m(b,c)),reciprocal);q.getData()[b]=mul(add(m(b,a),m(a,b)),reciprocal);q.getData()[c]=mul(add(m(c,a),m(a,c)),reciprocal);}
 for(uint i=0;i<4;++i)if(!number(q.getData()[i]))return fail(e,"Cabin source bind quaternion is nonfinite");out=q;e.clear();return true;
}
bool sampleCabinOrdinaryLocals(MotionRefreshState &state,const MotionControllerModel &model,const Common::Array<PlayerBone> &bones,const Common::Array<byte> &flags,CabinOrdinaryPoseSampler &host,Common::String &e){
 if(state.channelCount!=2 || state.bones.size()!=bones.size() || flags.size()!=bones.size())return fail(e,"Cabin local-pose readers/model/flags are incomplete");
 if(state.flags&0x10000000)return fail(e,"Unsupported reached Cabin absolute local-pose defaults");
 auto s=state;bool first=true;
 for(uint c=0;c<2;++c){const auto &slot=model.slots[c];if(slot.id==0xffff)continue;
  if(slot.options&0x40000 || slot.options&0x4000)return fail(e,"Unsupported reached Cabin additive local-pose branch");
  if(s.channels[c].bones.size()!=bones.size())return fail(e,"Cabin ordinary cache physical-bone count differs");
  float frame,next;if(!motionRootSampleFrames(slot,model.units,frame,next))return fail(e,"Cabin ordinary source sample interval is invalid");
  for(uint i=0;i<bones.size();++i){if(flags[i]&1)continue;if(s.bones[i].mode)return fail(e,"Unsupported reached Cabin procedural joint mode");
   uint source=i;bool mirror=false;if((slot.options&0x100) && bones[i].mirror!=255){source=bones[i].mirror;mirror=true;if(source>=bones.size())return fail(e,"Cabin source mirror map exceeds actual model");}
   const auto &cache=s.channels[c].bones[source];const bool overwrite=first || (slot.options&0x80000);
   if(!first && !(cache.flags&15))continue;
   const auto &qreader=cache.readers[0],&preader=cache.readers[1],&sreader=cache.readers[2];
   Math::Vector4d q;if(!cache.readers[0].words[0]&&!cabinBindQuaternion(bones[source].localBind,q,e))return false;
   Math::Vector4d p(s.bones[source].bindPosition.x(),s.bones[source].bindPosition.y(),s.bones[source].bindPosition.z(),0),scale(1,1,1,0);
   if((qreader.words[0]&&!host.sampleBone(qreader,frame,q)) || (preader.words[0]&&!host.sampleBone(preader,frame,p)) || (sreader.words[0]&&!host.sampleBone(sreader,frame,scale)))return fail(e,"Cabin concrete bone reader sampler refused");
   if(mirror){Math::Vector3d mirrored(p.x(),p.y(),p.z());if(!host.mirrorBone(i,mirrored,q,e))return false;p=Math::Vector4d(mirrored.x(),mirrored.y(),mirrored.z(),0);}
   for(uint k=0;k<4;++k)if(!number(q.getData()[k]))return fail(e,"Cabin sampled ordinary quaternion is invalid");for(uint k=0;k<3;++k)if(!number(p.getData()[k])||!number(scale.getData()[k]))return fail(e,"Cabin sampled ordinary position/scale is invalid");
   auto &out=s.bones[i];if(overwrite){out.rotation=q;out.position=Math::Vector3d(p.x(),p.y(),p.z());out.scale=Math::Vector3d(scale.x(),scale.y(),scale.z());continue;}
   const float qw=mul(slot.weight,weight(qreader)),pw=mul(slot.weight,weight(preader)),sw=mul(slot.weight,weight(sreader));if(!number(qw)||!number(pw)||!number(sw))return fail(e,"Cabin source ordinary reader/layer weight is invalid");
   const float dot=add(add(mul(out.rotation.w(),q.w()),mul(out.rotation.z(),q.z())),add(mul(out.rotation.x(),q.x()),mul(out.rotation.y(),q.y())));const bool negative=dot<0;
   if(negative)for(uint k=0;k<4;++k)q.getData()[k]=-q.getData()[k];
   for(uint k=0;k<4;++k)q.getData()[k]=lerp(out.rotation.getData()[k],q.getData()[k],qw);
   float square=(!(s.flags&0x82004140) || negative)?add(add(mul(q.w(),q.w()),mul(q.z(),q.z())),add(mul(q.y(),q.y()),mul(q.x(),q.x()))):add(add(mul(q.z(),q.z()),mul(q.w(),q.w())),add(mul(q.y(),q.y()),mul(q.x(),q.x())));
   if(!(square>0)||!number(square))return fail(e,"Cabin ordinary quaternion interpolation is singular");volatile float inverse=1.f/sqrtf(square);for(uint k=0;k<4;++k)out.rotation.getData()[k]=mul(q.getData()[k],inverse);
   for(uint k=0;k<3;++k){out.position.getData()[k]=lerp(out.position.getData()[k],p.getData()[k],pw);out.scale.getData()[k]=lerp(out.scale.getData()[k],scale.getData()[k],sw);}
  }
  first=false;
 }
 state=s;e.clear();return true;
}
} }
